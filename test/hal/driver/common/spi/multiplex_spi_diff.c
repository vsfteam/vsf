#define __VSF_MULTIPLEX_SPI_CLASS_IMPLEMENT
#include "hal/driver/driver.h"
#include "hal/driver/common/spi/multiplex_spi.h"

#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

#define MAX_INST        4
#define HW_CS_COUNT     2
#define BUF_CAP         16
#define MAX_TRACE_OPS   65536

typedef struct mock_hw_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t configured_mask;
    vsf_gpio_pin_mask_t out_high_mask;
} mock_hw_gpio_t;

typedef struct mock_hw_spi_t {
    vsf_spi_t use_as__vsf_spi_t;
    vsf_spi_cfg_t cfg;
    bool enabled;
    vsf_spi_irq_mask_t irq_en;
    bool req_active;
    uint32_t req_started_cnt;
    void *last_out;
    void *last_in;
    uint_fast32_t last_cnt;
    uint_fast32_t transferred_cnt;
    uint8_t cs_active_mask;
} mock_hw_spi_t;

typedef enum {
    SPI_OP_REQUEST = 0,
    SPI_OP_HW_CPL,
    SPI_OP_IRQ_EN,
    SPI_OP_IRQ_DIS,
    SPI_OP_CS_ACTIVE,
    SPI_OP_CS_INACTIVE,
    SPI_OP_CANCEL,
    SPI_OP_REENTER_REQ,
    SPI_OP_DISABLE,
    SPI_OP_ENABLE,
} spi_op_kind_t;

typedef struct {
    spi_op_kind_t kind;
    uint8_t inst;
    uint8_t arg;
    uint8_t cb_resub;
} spi_op_t;

typedef enum {
    RS_IDLE = 0,
    RS_QUEUED,
    RS_RUNNING,
    RS_SOFT_HOLD,
} ref_rstate_t;

typedef struct {
    bool inited;
    bool enabled;
    bool auto_cs;
    vsf_spi_irq_mask_t irq_mask;
    ref_rstate_t rstate;
    bool cs_soft_requested;
    uint8_t tx_buf[BUF_CAP];
    uint8_t rx_buf[BUF_CAP];
    uint32_t req_cnt;
    uint32_t last_transferred;
    uint32_t cb_cpl_cnt;
    uint32_t cb_unexpected_mask;
    uint32_t cb_wrong_state;
    uint8_t tx_seed;
} ref_inst_t;

static mock_hw_spi_t s_hw_spi;
static mock_hw_gpio_t s_hw_gpio;
static vsf_multiplex_spi_info_t s_spi_info;
static vsf_multiplex_spi_t s_inst[MAX_INST];
static int s_inst_ids[MAX_INST] = { 0, 1, 2, 3 };
static ref_inst_t s_ref[MAX_INST];
static int s_num_inst = 2;
static bool s_soft_cs_mode = false;
static int s_ref_q[MAX_INST];
static int s_ref_q_len = 0;
static bool s_ref_hw_active = false;
static bool s_cb_resub_armed = false;
static int s_cb_resub_target = -1;
static uint8_t s_cb_resub_cnt = 0;
static uint8_t s_cb_resub_seed = 0;
static bool s_cb_did_resub = false;
static bool s_in_cb_verify_fail = false;
static char s_err_buf[256];

static uint64_t s_stat_total_ops = 0;
static uint64_t s_stat_kind[10];
static uint64_t s_stat_cb_resub = 0;
static uint64_t s_stat_queued_hits = 0;

static vsf_err_t mock_gpio_port_config_pins(vsf_gpio_t *g, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg)
{
    (void)cfg;
    ((mock_hw_gpio_t *)g)->configured_mask |= pin_mask;
    return VSF_ERR_NONE;
}

static void mock_gpio_output_and_set(vsf_gpio_t *g, vsf_gpio_pin_mask_t pin_mask)
{
    ((mock_hw_gpio_t *)g)->out_high_mask |= pin_mask;
}

static void mock_gpio_set(vsf_gpio_t *g, vsf_gpio_pin_mask_t pin_mask)
{
    ((mock_hw_gpio_t *)g)->out_high_mask |= pin_mask;
}

static void mock_gpio_clear(vsf_gpio_t *g, vsf_gpio_pin_mask_t pin_mask)
{
    ((mock_hw_gpio_t *)g)->out_high_mask &= ~pin_mask;
}

static const vsf_gpio_op_t s_mock_gpio_op = {
    .port_config_pins = mock_gpio_port_config_pins,
    .output_and_set = mock_gpio_output_and_set,
    .set = mock_gpio_set,
    .clear = mock_gpio_clear,
};

static vsf_err_t mock_spi_init(vsf_spi_t *s, vsf_spi_cfg_t *cfg)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    m->cfg = *cfg;
    m->irq_en = 0;
    return VSF_ERR_NONE;
}

static void mock_spi_fini(vsf_spi_t *s)
{
    (void)s;
}

static fsm_rt_t mock_spi_enable(vsf_spi_t *s)
{
    ((mock_hw_spi_t *)s)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t mock_spi_disable(vsf_spi_t *s)
{
    ((mock_hw_spi_t *)s)->enabled = false;
    return fsm_rt_cpl;
}

static void mock_spi_irq_enable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_hw_spi_t *)s)->irq_en |= mask;
}

static void mock_spi_irq_disable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_hw_spi_t *)s)->irq_en &= ~mask;
}

static vsf_spi_status_t mock_spi_status(vsf_spi_t *s)
{
    vsf_spi_status_t st = { 0 };
    st.is_busy = ((mock_hw_spi_t *)s)->req_active ? 1 : 0;
    return st;
}

static vsf_spi_capability_t mock_spi_capability(vsf_spi_t *s)
{
    (void)s;
    vsf_spi_capability_t cap = { 0 };
    cap.irq_mask = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
    cap.cs_count = HW_CS_COUNT;
    return cap;
}

static vsf_err_t mock_spi_cs_active(vsf_spi_t *s, uint_fast8_t idx)
{
    ((mock_hw_spi_t *)s)->cs_active_mask |= (uint8_t)(1u << idx);
    return VSF_ERR_NONE;
}

static vsf_err_t mock_spi_cs_inactive(vsf_spi_t *s, uint_fast8_t idx)
{
    ((mock_hw_spi_t *)s)->cs_active_mask &= (uint8_t)~(1u << idx);
    return VSF_ERR_NONE;
}

static vsf_err_t mock_spi_req(vsf_spi_t *s, void *out_buf, void *in_buf, uint_fast32_t cnt)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    m->req_active = true;
    m->req_started_cnt++;
    m->last_out = out_buf;
    m->last_in = in_buf;
    m->last_cnt = cnt;
    m->transferred_cnt = 0;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_spi_cancel(vsf_spi_t *s)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    m->req_active = false;
    return VSF_ERR_NONE;
}

static void mock_spi_get_transferred_count(vsf_spi_t *s, uint_fast32_t *tx_count, uint_fast32_t *rx_count)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    if (tx_count != NULL) {
        *tx_count = m->transferred_cnt;
    }
    if (rx_count != NULL) {
        *rx_count = m->transferred_cnt;
    }
}

static const vsf_spi_op_t s_mock_spi_op = {
    .init = mock_spi_init,
    .fini = mock_spi_fini,
    .enable = mock_spi_enable,
    .disable = mock_spi_disable,
    .irq_enable = mock_spi_irq_enable,
    .irq_disable = mock_spi_irq_disable,
    .status = mock_spi_status,
    .capability = mock_spi_capability,
    .cs_active = mock_spi_cs_active,
    .cs_inactive = mock_spi_cs_inactive,
    .request_transfer = mock_spi_req,
    .cancel_transfer = mock_spi_cancel,
    .get_transferred_count = mock_spi_get_transferred_count,
};

static bool hw_is_cs_active(int idx)
{
    if (idx < HW_CS_COUNT) {
        return (s_hw_spi.cs_active_mask & (1u << idx)) != 0;
    }
    vsf_gpio_pin_mask_t pm = (vsf_gpio_pin_mask_t)1u << idx;
    return (s_hw_gpio.out_high_mask & pm) == 0;
}

static void fill_tx_pattern(int id, uint32_t cnt, uint8_t seed)
{
    for (uint32_t i = 0; i < cnt; ++i) {
        s_ref[id].tx_buf[i] = (uint8_t)(seed ^ (id * 37u) ^ (i * 13u));
        s_ref[id].rx_buf[i] = 0xeeu;
    }
}

static void ref_q_push(int id)
{
    s_ref_q[s_ref_q_len++] = id;
    if (s_ref_q_len > 1) {
        ++s_stat_queued_hits;
    }
}

static void ref_q_remove_idx(int pos)
{
    for (int i = pos; i + 1 < s_ref_q_len; ++i) {
        s_ref_q[i] = s_ref_q[i + 1];
    }
    --s_ref_q_len;
}

static int ref_q_find(int id)
{
    for (int i = 0; i < s_ref_q_len; ++i) {
        if (s_ref_q[i] == id) {
            return i;
        }
    }
    return -1;
}

static void user_spi_cb(void *target, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    int id = *(int *)target;
    if (spi_ptr != (vsf_spi_t *)&s_inst[id]) {
        s_in_cb_verify_fail = true;
    }
    if ((mask & ~s_ref[id].irq_mask) != 0) {
        s_ref[id].cb_unexpected_mask++;
    }
    if (mask & VSF_SPI_IRQ_MASK_CPL) {
        if (s_ref[id].rstate != RS_IDLE && s_ref[id].rstate != RS_SOFT_HOLD) {
            s_ref[id].cb_wrong_state++;
        }
        s_ref[id].cb_cpl_cnt++;
    }
    if (s_cb_resub_armed && s_cb_resub_target == id && !s_soft_cs_mode && s_ref[id].rstate == RS_IDLE) {
        s_cb_resub_armed = false;
        uint32_t cnt = s_cb_resub_cnt;
        fill_tx_pattern(id, cnt, s_cb_resub_seed);
        vsf_err_t err = vsf_multiplex_spi_request_transfer(&s_inst[id], s_ref[id].tx_buf, s_ref[id].rx_buf, cnt);
        if (err == VSF_ERR_NONE) {
            s_ref[id].req_cnt = cnt;
            s_ref[id].last_transferred = 0;
            s_ref[id].tx_seed = s_cb_resub_seed;
            ref_q_push(id);
            if (s_ref_q_len == 1) {
                s_ref[id].rstate = RS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref[id].rstate = RS_QUEUED;
            }
            s_cb_did_resub = true;
            ++s_stat_cb_resub;
        }
    }
}

static void env_reset(int num_inst, bool soft_cs)
{
    s_num_inst = num_inst;
    s_soft_cs_mode = soft_cs;
    memset(&s_hw_spi, 0, sizeof(s_hw_spi));
    memset(&s_hw_gpio, 0, sizeof(s_hw_gpio));
    memset(&s_spi_info, 0, sizeof(s_spi_info));
    memset(s_inst, 0, sizeof(s_inst));
    memset(s_ref, 0, sizeof(s_ref));
    s_ref_q_len = 0;
    s_ref_hw_active = false;
    s_cb_resub_armed = false;
    s_cb_resub_target = -1;
    s_cb_did_resub = false;
    s_in_cb_verify_fail = false;

    s_hw_spi.use_as__vsf_spi_t.op = &s_mock_spi_op;
    s_hw_gpio.use_as__vsf_gpio_t.op = &s_mock_gpio_op;
    s_hw_gpio.out_high_mask = (vsf_gpio_pin_mask_t)-1;
    s_spi_info.spi = &s_hw_spi.use_as__vsf_spi_t;

    vsf_spi_mode_t cs_mode = soft_cs ? VSF_SPI_CS_SOFTWARE_MODE : VSF_SPI_CS_HARDWARE_MODE;
    for (int i = 0; i < num_inst; ++i) {
        s_inst[i].spi_info_ptr = &s_spi_info;
        s_inst[i].cs_index = (int8_t)i;
        if (i >= HW_CS_COUNT) {
            s_inst[i].gpio = &s_hw_gpio.use_as__vsf_gpio_t;
            s_inst[i].pin_mask = (vsf_gpio_pin_mask_t)1u << i;
        }
        vsf_spi_cfg_t cfg = {
            .mode = VSF_SPI_MASTER | cs_mode,
            .clock_hz = 1000000u + (uint32_t)i * 100000u,
            .isr = { .handler_fn = user_spi_cb, .target_ptr = &s_inst_ids[i] },
        };
        vsf_multiplex_spi_init(&s_inst[i], &cfg);
        vsf_multiplex_spi_enable(&s_inst[i]);
        s_ref[i].inited = true;
        s_ref[i].enabled = true;
        s_ref[i].auto_cs = !soft_cs;
        s_ref[i].irq_mask = 0;
        s_ref[i].rstate = RS_IDLE;
    }
}

static const char *check_invariants(void)
{
    if (s_in_cb_verify_fail) {
        snprintf(s_err_buf, sizeof(s_err_buf), "invMutex: callback spi_ptr mismatch");
        return s_err_buf;
    }

    for (int i = 0; i < s_num_inst; ++i) {
        if (s_ref[i].cb_unexpected_mask != 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invSharedIrqSafe: inst %d got unenabled IRQ mask (%u times)",
                     i, s_ref[i].cb_unexpected_mask);
            return s_err_buf;
        }
        if (s_ref[i].cb_wrong_state != 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutex: inst %d callback fired in wrong state (%u times)",
                     i, s_ref[i].cb_wrong_state);
            return s_err_buf;
        }
    }

    if (s_hw_spi.req_active != s_ref_hw_active) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invNoDeadlock/invMutex: hw.req_active=%d ref_hw_active=%d",
                 (int)s_hw_spi.req_active, (int)s_ref_hw_active);
        return s_err_buf;
    }

    if (s_ref_hw_active && (s_hw_spi.irq_en & VSF_SPI_IRQ_MASK_CPL) == 0) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invNoDeadlock: hw.req_active=1 but hw.irq_en=0x%x missing CPL",
                 (unsigned)s_hw_spi.irq_en);
        return s_err_buf;
    }

    bool any_enabled = false;
    for (int i = 0; i < s_num_inst; ++i) {
        if (s_ref[i].enabled) {
            any_enabled = true;
        }
    }
    if (s_hw_spi.enabled != any_enabled) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutex: hw.enabled=%d expected=%d", (int)s_hw_spi.enabled, (int)any_enabled);
        return s_err_buf;
    }

    vsf_multiplex_spi_t *cur = (vsf_multiplex_spi_t *)s_spi_info.list.head.next;
    vsf_multiplex_spi_t *last = NULL;
    int q_actual_len = 0;
    bool seen[MAX_INST] = { false };
    while (cur != NULL) {
        if (q_actual_len >= MAX_INST) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutex: spi_info.list cycle or overflow");
            return s_err_buf;
        }
        int idx = (int)(cur - s_inst);
        if (idx < 0 || idx >= s_num_inst || cur != &s_inst[idx]) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutex: invalid pointer in spi_info.list");
            return s_err_buf;
        }
        if (seen[idx]) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutex: duplicate inst %d in spi_info.list", idx);
            return s_err_buf;
        }
        seen[idx] = true;
        if (q_actual_len >= s_ref_q_len || s_ref_q[q_actual_len] != idx) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutex: queue[%d] actual=%d ref=%d (ref_len=%d)",
                     q_actual_len, idx,
                     q_actual_len < s_ref_q_len ? s_ref_q[q_actual_len] : -1,
                     s_ref_q_len);
            return s_err_buf;
        }
        last = cur;
        cur = (vsf_multiplex_spi_t *)cur->node.next;
        ++q_actual_len;
    }
    if (q_actual_len != s_ref_q_len) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutex: queue len actual=%d ref=%d", q_actual_len, s_ref_q_len);
        return s_err_buf;
    }
    if ((vsf_multiplex_spi_t *)s_spi_info.list.tail.next != last) {
        snprintf(s_err_buf, sizeof(s_err_buf), "invMutex: spi_info.list.tail mismatch");
        return s_err_buf;
    }

    int active_cs_cnt = 0;
    int active_cs_id = -1;
    for (int i = 0; i < s_num_inst; ++i) {
        if (hw_is_cs_active(i)) {
            ++active_cs_cnt;
            active_cs_id = i;
        }
    }
    if (active_cs_cnt > 1) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutex/invCsOwnerSafe: multiple CS active simultaneously (%d)", active_cs_cnt);
        return s_err_buf;
    }
    if (s_ref_hw_active) {
        int h = s_ref_q[0];
        if (active_cs_id != h) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutex/invCsOwnerSafe: running inst=%d but active CS=%d (auto_cs=%d)",
                     h, active_cs_id, (int)s_ref[h].auto_cs);
            return s_err_buf;
        }
        if (s_hw_spi.last_out != s_ref[h].tx_buf
        ||  s_hw_spi.last_in != s_ref[h].rx_buf
        ||  s_hw_spi.last_cnt != s_ref[h].req_cnt) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoReqCorrupt: running inst=%d HW params mismatch (cnt=%u vs ref=%u)",
                     h, (unsigned)s_hw_spi.last_cnt, (unsigned)s_ref[h].req_cnt);
            return s_err_buf;
        }
    } else if (!s_soft_cs_mode && active_cs_cnt != 0) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutex: idle auto-CS bus still has CS %d active", active_cs_id);
        return s_err_buf;
    }

    for (int i = 0; i < s_num_inst; ++i) {
        vsf_spi_status_t st = vsf_multiplex_spi_status(&s_inst[i]);
        bool expect_busy = (s_ref[i].rstate == RS_RUNNING || s_ref[i].rstate == RS_QUEUED);
        if ((st.is_busy != 0) != expect_busy) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutex: inst %d status.is_busy=%u expected=%u (rstate=%d)",
                     i, (unsigned)st.is_busy, (unsigned)expect_busy, (int)s_ref[i].rstate);
            return s_err_buf;
        }
        if (s_ref[i].rstate == RS_RUNNING || s_ref[i].rstate == RS_QUEUED) {
            if (s_inst[i].request.count != s_ref[i].req_cnt
            ||  s_inst[i].request.out_buffer_ptr != s_ref[i].tx_buf
            ||  s_inst[i].request.in_buffer_ptr != s_ref[i].rx_buf) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invNoReqCorrupt: inst %d request fields corrupted (cnt=%u vs %u)",
                         i, (unsigned)s_inst[i].request.count, (unsigned)s_ref[i].req_cnt);
                return s_err_buf;
            }
        } else {
            if (s_inst[i].request.count != 0) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invCancelWorks/invMutex: idle inst %d has request.count=%u",
                         i, (unsigned)s_inst[i].request.count);
                return s_err_buf;
            }
        }
        if (s_ref[i].rstate == RS_IDLE && s_ref[i].last_transferred > 0) {
            uint_fast32_t tx_c = 0, rx_c = 0;
            vsf_multiplex_spi_get_transferred_count(&s_inst[i], &tx_c, &rx_c);
            if (tx_c != s_ref[i].last_transferred || rx_c != s_ref[i].last_transferred) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invMutex: inst %d transferred_count tx=%u rx=%u expected=%u",
                         i, (unsigned)tx_c, (unsigned)rx_c, (unsigned)s_ref[i].last_transferred);
                return s_err_buf;
            }
        }
    }

    return NULL;
}

static const char *exec_op(const spi_op_t *op, bool count_stats)
{
    int id = op->inst % s_num_inst;
    if (count_stats) {
        ++s_stat_total_ops;
        ++s_stat_kind[op->kind];
    }

    switch (op->kind) {
    case SPI_OP_REQUEST: {
        if (!s_ref[id].enabled) {
            return NULL;
        }
        if (s_ref[id].rstate == RS_QUEUED || s_ref[id].rstate == RS_RUNNING) {
            return NULL;
        }
        if (s_soft_cs_mode && s_ref[id].rstate == RS_IDLE && !s_ref[id].cs_soft_requested) {
            vsf_multiplex_spi_cs_active(&s_inst[id], 0);
            s_ref[id].cs_soft_requested = true;
        }
        uint32_t cnt = (uint32_t)((op->arg % (BUF_CAP - 1)) + 1);
        fill_tx_pattern(id, cnt, op->arg);
        vsf_err_t err = vsf_multiplex_spi_request_transfer(&s_inst[id], s_ref[id].tx_buf, s_ref[id].rx_buf, cnt);
        if (err != VSF_ERR_NONE) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutex: legal request_transfer(inst=%d) failed err=%d", id, (int)err);
            return s_err_buf;
        }
        s_ref[id].req_cnt = cnt;
        s_ref[id].last_transferred = 0;
        s_ref[id].tx_seed = op->arg;
        if (s_ref[id].rstate == RS_SOFT_HOLD) {
            s_ref[id].rstate = RS_RUNNING;
            s_ref_hw_active = true;
        } else {
            ref_q_push(id);
            if (s_ref_q_len == 1) {
                s_ref[id].rstate = RS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref[id].rstate = RS_QUEUED;
            }
        }
        break;
    }

    case SPI_OP_HW_CPL: {
        if (!s_ref_hw_active || s_ref_q_len == 0) {
            return NULL;
        }
        if ((s_hw_spi.irq_en & VSF_SPI_IRQ_MASK_CPL) == 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoDeadlock: HW CPL cannot fire because hw.irq_en=0x%x lacks CPL",
                     (unsigned)s_hw_spi.irq_en);
            return s_err_buf;
        }
        int h = s_ref_q[0];
        uint32_t cnt = s_ref[h].req_cnt;
        uint8_t *out_b = (uint8_t *)s_hw_spi.last_out;
        uint8_t *in_b = (uint8_t *)s_hw_spi.last_in;
        if (out_b != NULL && in_b != NULL) {
            for (uint32_t i = 0; i < s_hw_spi.last_cnt; ++i) {
                in_b[i] = (uint8_t)(out_b[i] ^ 0x5au);
            }
        }
        s_hw_spi.transferred_cnt = s_hw_spi.last_cnt;
        s_hw_spi.req_active = false;

        uint32_t prev_cb = s_ref[h].cb_cpl_cnt;
        bool expect_cb = (s_ref[h].irq_mask & VSF_SPI_IRQ_MASK_CPL) != 0;
        s_ref[h].last_transferred = cnt;
        s_ref[h].req_cnt = 0;
        if (!s_soft_cs_mode) {
            ref_q_remove_idx(0);
            s_ref[h].rstate = RS_IDLE;
            if (s_ref_q_len > 0) {
                s_ref[s_ref_q[0]].rstate = RS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref_hw_active = false;
            }
        } else {
            s_ref[h].rstate = RS_SOFT_HOLD;
            s_ref_hw_active = false;
        }

        s_cb_did_resub = false;
        if (op->cb_resub && !s_soft_cs_mode && expect_cb) {
            s_cb_resub_armed = true;
            s_cb_resub_target = h;
            s_cb_resub_cnt = (uint8_t)((op->arg % (BUF_CAP - 1)) + 1);
            s_cb_resub_seed = (uint8_t)(op->arg ^ 0x33u);
        } else {
            s_cb_resub_armed = false;
        }

        vsf_spi_irq_mask_t active = s_hw_spi.irq_en & VSF_SPI_IRQ_MASK_CPL;
        if (active && s_hw_spi.cfg.isr.handler_fn != NULL) {
            s_hw_spi.cfg.isr.handler_fn(s_hw_spi.cfg.isr.target_ptr, &s_hw_spi.use_as__vsf_spi_t, active);
        }
        s_cb_resub_armed = false;

        if (s_ref[h].cb_cpl_cnt != prev_cb + (expect_cb ? 1u : 0u)) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invSharedIrqSafe: inst %d cb_cpl_cnt=%u expected=%u (irq_mask=0x%x)",
                     h, s_ref[h].cb_cpl_cnt, prev_cb + (expect_cb ? 1u : 0u),
                     (unsigned)s_ref[h].irq_mask);
            return s_err_buf;
        }
        if (!s_cb_did_resub) {
            for (uint32_t i = 0; i < cnt; ++i) {
                uint8_t exp = (uint8_t)(s_ref[h].tx_buf[i] ^ 0x5au);
                if (s_ref[h].rx_buf[i] != exp) {
                    snprintf(s_err_buf, sizeof(s_err_buf),
                             "invMutex: inst %d rx_buf[%u]=0x%02x expected=0x%02x",
                             h, i, s_ref[h].rx_buf[i], exp);
                    return s_err_buf;
                }
            }
        }
        break;
    }

    case SPI_OP_IRQ_EN: {
        vsf_spi_irq_mask_t m = (op->arg & 1u) ? VSF_SPI_IRQ_MASK_CPL : VSF_SPI_IRQ_MASK_TX_CPL;
        vsf_spi_irq_mask_t hw_before = s_hw_spi.irq_en;
        bool is_cfg_holder = (s_spi_info.cfg_spi_ptr == &s_inst[id]);
        vsf_multiplex_spi_irq_enable(&s_inst[id], m);
        s_ref[id].irq_mask |= m;
        if (!is_cfg_holder && s_hw_spi.irq_en != hw_before) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invSharedIrqSafe: non-holder inst %d irq_enable mutated hw.irq_en 0x%x->0x%x",
                     id, (unsigned)hw_before, (unsigned)s_hw_spi.irq_en);
            return s_err_buf;
        }
        break;
    }

    case SPI_OP_IRQ_DIS: {
        vsf_spi_irq_mask_t m = (op->arg & 1u) ? VSF_SPI_IRQ_MASK_CPL : VSF_SPI_IRQ_MASK_TX_CPL;
        vsf_spi_irq_mask_t hw_before = s_hw_spi.irq_en;
        bool is_cfg_holder = (s_spi_info.cfg_spi_ptr == &s_inst[id]);
        vsf_multiplex_spi_irq_disable(&s_inst[id], m);
        s_ref[id].irq_mask &= ~m;
        if (!is_cfg_holder && s_hw_spi.irq_en != hw_before) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invSharedIrqSafe: non-holder inst %d irq_disable mutated hw.irq_en 0x%x->0x%x",
                     id, (unsigned)hw_before, (unsigned)s_hw_spi.irq_en);
            return s_err_buf;
        }
        if ((hw_before & VSF_SPI_IRQ_MASK_CPL) != 0 && (s_hw_spi.irq_en & VSF_SPI_IRQ_MASK_CPL) == 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invSharedIrqSafe: inst %d irq_disable cleared shared HW CPL IRQ", id);
            return s_err_buf;
        }
        break;
    }

    case SPI_OP_CS_ACTIVE: {
        if (!s_soft_cs_mode || !s_ref[id].enabled || s_ref[id].rstate != RS_IDLE) {
            return NULL;
        }
        vsf_multiplex_spi_cs_active(&s_inst[id], 0);
        s_ref[id].cs_soft_requested = true;
        break;
    }

    case SPI_OP_CS_INACTIVE: {
        if (!s_soft_cs_mode || !s_ref[id].enabled) {
            return NULL;
        }
        if (s_ref[id].rstate == RS_RUNNING) {
            return NULL;
        }
        bool is_head_hold = (s_ref_q_len > 0 && s_ref_q[0] == id && s_ref[id].rstate == RS_SOFT_HOLD);
        uint32_t started_before = s_hw_spi.req_started_cnt;
        vsf_err_t err = vsf_multiplex_spi_cs_inactive(&s_inst[id], 0);
        s_ref[id].cs_soft_requested = false;
        if (is_head_hold) {
            if (err != VSF_ERR_NONE) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invCsOwnerSafe: holder inst %d cs_inactive failed err=%d", id, (int)err);
                return s_err_buf;
            }
            ref_q_remove_idx(0);
            s_ref[id].rstate = RS_IDLE;
            if (s_ref_q_len > 0) {
                s_ref[s_ref_q[0]].rstate = RS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref_hw_active = false;
            }
        } else {
            if (s_ref_q_len > 0 && s_hw_spi.req_started_cnt != started_before) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invCsOwnerSafe: non-holder inst %d cs_inactive hijacked queue", id);
                return s_err_buf;
            }
            if (err == VSF_ERR_NONE) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invCsOwnerSafe: non-holder inst %d cs_inactive returned VSF_ERR_NONE", id);
                return s_err_buf;
            }
        }
        break;
    }

    case SPI_OP_CANCEL: {
        if (!s_ref[id].enabled) {
            return NULL;
        }
        if (s_ref[id].rstate != RS_QUEUED && s_ref[id].rstate != RS_RUNNING) {
            return NULL;
        }
        int pos = ref_q_find(id);
        bool was_head = (pos == 0);
        vsf_multiplex_spi_cancel_transfer(&s_inst[id]);
        s_ref[id].req_cnt = 0;
        if (was_head) {
            ref_q_remove_idx(0);
            s_ref[id].rstate = RS_IDLE;
            s_ref[id].cs_soft_requested = false;
            if (s_ref_q_len > 0) {
                s_ref[s_ref_q[0]].rstate = RS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref_hw_active = false;
            }
        } else if (pos > 0) {
            ref_q_remove_idx(pos);
            s_ref[id].rstate = RS_IDLE;
            s_ref[id].cs_soft_requested = false;
        }
        break;
    }

    case SPI_OP_REENTER_REQ: {
        if (!s_ref[id].enabled || (s_ref[id].rstate != RS_QUEUED && s_ref[id].rstate != RS_RUNNING)) {
            return NULL;
        }
        static uint8_t bad_buf[BUF_CAP] = { 0x99u };
        g_vsf_test_catch_assert = true;
        g_vsf_test_assert_count = 0;
        if (setjmp(g_vsf_test_assert_jmp) == 0) {
            (void)vsf_multiplex_spi_request_transfer(&s_inst[id], bad_buf, bad_buf, BUF_CAP);
        }
        g_vsf_test_catch_assert = false;
        break;
    }

    case SPI_OP_DISABLE: {
        if (!s_ref[id].enabled || s_ref[id].rstate != RS_IDLE) {
            return NULL;
        }
        vsf_multiplex_spi_disable(&s_inst[id]);
        s_ref[id].enabled = false;
        s_ref[id].cs_soft_requested = false;
        break;
    }

    case SPI_OP_ENABLE: {
        if (s_ref[id].enabled) {
            return NULL;
        }
        vsf_multiplex_spi_enable(&s_inst[id]);
        s_ref[id].enabled = true;
        break;
    }
    }

    return check_invariants();
}

static const char *op_name(spi_op_kind_t k)
{
    static const char *const names[] = {
        "REQUEST", "HW_CPL", "IRQ_EN", "IRQ_DIS", "CS_ACTIVE",
        "CS_INACTIVE", "CANCEL", "REENTER_REQ", "DISABLE", "ENABLE",
    };
    return names[k];
}

static const char *replay_seq(int num_inst, bool soft_cs, const spi_op_t *ops, size_t nops, size_t *fail_idx)
{
    env_reset(num_inst, soft_cs);
    for (size_t i = 0; i < nops; ++i) {
        const char *err = exec_op(&ops[i], false);
        if (err != NULL) {
            if (fail_idx != NULL) {
                *fail_idx = i;
            }
            return err;
        }
    }
    return NULL;
}

static void minimize_and_report(const char *suite_name, uint32_t seed, int num_inst, bool soft_cs,
                                const spi_op_t *ops, size_t fail_len, const char *orig_err)
{
    char saved_err[256];
    snprintf(saved_err, sizeof(saved_err), "%s", orig_err);

    spi_op_t *cur = (spi_op_t *)malloc(fail_len * sizeof(spi_op_t));
    spi_op_t *tmp = (spi_op_t *)malloc(fail_len * sizeof(spi_op_t));
    if (cur == NULL || tmp == NULL) {
        printf("FAIL %s seed=0x%08" PRIx32 " step=%zu: %s\n", suite_name, seed, fail_len - 1, saved_err);
        free(cur);
        free(tmp);
        return;
    }
    memcpy(cur, ops, fail_len * sizeof(spi_op_t));
    size_t cur_len = fail_len;

    size_t chunk = cur_len / 2;
    while (chunk >= 1) {
        bool reduced = false;
        for (size_t start = 0; start < cur_len; start += chunk) {
            size_t end = start + chunk < cur_len ? start + chunk : cur_len;
            size_t new_len = cur_len - (end - start);
            if (new_len == 0) {
                continue;
            }
            memcpy(tmp, cur, start * sizeof(spi_op_t));
            memcpy(tmp + start, cur + end, (cur_len - end) * sizeof(spi_op_t));
            size_t fi = 0;
            const char *e = replay_seq(num_inst, soft_cs, tmp, new_len, &fi);
            if (e != NULL) {
                cur_len = fi + 1;
                memcpy(cur, tmp, cur_len * sizeof(spi_op_t));
                snprintf(saved_err, sizeof(saved_err), "%s", e);
                reduced = true;
                break;
            }
        }
        if (!reduced) {
            chunk /= 2;
        }
    }

    printf("FAIL %s seed=0x%08" PRIx32 " orig_step=%zu min_len=%zu (num_inst=%d soft_cs=%d): %s\n",
           suite_name, seed, fail_len - 1, cur_len, num_inst, (int)soft_cs, saved_err);
    for (size_t i = 0; i < cur_len; ++i) {
        printf("  [%zu] %s inst=%u arg=%u cb_resub=%u\n",
               i, op_name(cur[i].kind), cur[i].inst % (unsigned)num_inst,
               cur[i].arg, cur[i].cb_resub);
    }
    free(cur);
    free(tmp);
}

static uint32_t xorshift32(uint32_t *st)
{
    uint32_t x = *st;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return x;
}

static bool run_directed_tests(void)
{
    bool ok = true;

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_IRQ_EN, 1, 1, 0 },
            { SPI_OP_REQUEST, 0, 3, 0 },
            { SPI_OP_REQUEST, 1, 4, 0 },
            { SPI_OP_IRQ_DIS, 1, 1, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_irq_disable_shared step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_irq_disable_shared\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_REQUEST, 1, 3, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_no_user_cpl step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_no_user_cpl\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_IRQ_EN, 1, 1, 0 },
            { SPI_OP_CS_ACTIVE, 0, 0, 0 },
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_CS_ACTIVE, 1, 0, 0 },
            { SPI_OP_REQUEST, 1, 3, 0 },
            { SPI_OP_CS_INACTIVE, 1, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_CS_INACTIVE, 0, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_CS_INACTIVE, 1, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, true, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_cs_inactive_non_holder step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_cs_inactive_non_holder\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_IRQ_EN, 1, 1, 0 },
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_REQUEST, 1, 3, 0 },
            { SPI_OP_CANCEL, 1, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_cancel_queued step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_cancel_queued\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_IRQ_EN, 1, 1, 0 },
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_REQUEST, 1, 3, 0 },
            { SPI_OP_REENTER_REQ, 1, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_reenter_no_corrupt step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_reenter_no_corrupt\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_IRQ_EN, 1, 1, 0 },
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_REQUEST, 1, 3, 0 },
            { SPI_OP_CANCEL, 0, 0, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_cancel_head step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_cancel_head\n");
        }
    }

    {
        const spi_op_t seq[] = {
            { SPI_OP_IRQ_EN, 0, 1, 0 },
            { SPI_OP_REQUEST, 0, 2, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
            { SPI_OP_REQUEST, 0, 3, 0 },
            { SPI_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, false, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_auto_cs_repeat_same_inst step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_auto_cs_repeat_same_inst\n");
        }
    }

    return ok;
}

static bool run_random_suite(const char *name, uint32_t seed, int num_inst, bool soft_cs, size_t steps)
{
    spi_op_t *trace = (spi_op_t *)malloc(steps * sizeof(spi_op_t));
    if (trace == NULL) {
        return false;
    }
    env_reset(num_inst, soft_cs);
    uint32_t rng = seed;

    for (size_t s = 0; s < steps; ++s) {
        uint32_t r = xorshift32(&rng);
        spi_op_t op = { 0 };
        op.inst = (uint8_t)(r & 3u);
        op.arg = (uint8_t)((r >> 8) & 0xffu);
        op.cb_resub = (uint8_t)(((r >> 16) % 5u) == 0u ? 1u : 0u);

        uint32_t pick = (r >> 20) % 100u;
        if (pick < 30u) {
            op.kind = SPI_OP_REQUEST;
        } else if (pick < 60u) {
            op.kind = SPI_OP_HW_CPL;
        } else if (pick < 68u) {
            op.kind = SPI_OP_IRQ_EN;
        } else if (pick < 76u) {
            op.kind = SPI_OP_IRQ_DIS;
        } else if (pick < 82u) {
            op.kind = soft_cs ? SPI_OP_CS_INACTIVE : SPI_OP_CANCEL;
        } else if (pick < 87u) {
            op.kind = SPI_OP_CANCEL;
        } else if (pick < 91u) {
            op.kind = SPI_OP_REENTER_REQ;
        } else if (pick < 95u) {
            op.kind = soft_cs ? SPI_OP_CS_ACTIVE : SPI_OP_DISABLE;
        } else if (pick < 98u) {
            op.kind = SPI_OP_DISABLE;
        } else {
            op.kind = SPI_OP_ENABLE;
        }

        trace[s] = op;
        const char *err = exec_op(&op, true);
        if (err != NULL) {
            minimize_and_report(name, seed, num_inst, soft_cs, trace, s + 1, err);
            free(trace);
            return false;
        }
    }

    printf("PASS random %s seed=0x%08" PRIx32 " inst=%d soft_cs=%d steps=%zu\n",
           name, seed, num_inst, (int)soft_cs, steps);
    free(trace);
    return true;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool directed_only = (argc == 2 && strcmp(argv[1], "--directed") == 0);
    bool ok = run_directed_tests();
    if (!directed_only) {
        ok &= run_random_suite("auto_2inst", 0x51a7c0deu, 2, false, 30000);
        ok &= run_random_suite("auto_4inst_gpio", 0x9e3779b9u, 4, false, 30000);
        ok &= run_random_suite("soft_2inst", 0xc001d00du, 2, true, 30000);
        ok &= run_random_suite("soft_4inst_gpio", 0x243f6a88u, 4, true, 30000);
    }
    printf("summary: total_ops=%" PRIu64 " req=%" PRIu64 " cpl=%" PRIu64
           " cancel=%" PRIu64 " cb_resub=%" PRIu64 " queued_hits=%" PRIu64 " ok=%d\n",
           s_stat_total_ops, s_stat_kind[SPI_OP_REQUEST], s_stat_kind[SPI_OP_HW_CPL],
           s_stat_kind[SPI_OP_CANCEL], s_stat_cb_resub, s_stat_queued_hits, ok ? 1 : 0);
    return ok ? 0 : 1;
}
