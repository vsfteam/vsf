#define __VSF_I2C_MULTIPLEX_CLASS_IMPLEMENT
#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/multiplex_i2c.h"

#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void (*vsf_test_hook_fn_t)(void);
extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;
extern vsf_test_hook_fn_t g_vsf_test_unprotect_hook;

#define MAX_INST        4
#define BUF_CAP         16

typedef struct mock_hw_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    bool enabled;
    vsf_i2c_irq_mask_t irq_en;
    bool req_active;
    bool bus_open;
    uint32_t init_cnt;
    uint32_t req_started_cnt;
    vsf_i2c_irq_mask_t irq_pending;
    uint32_t irq_clear_cnt;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
    uint8_t *last_buf;
    uint_fast16_t transferred_cnt;
    vsf_err_t next_req_err;
    bool wire_violation;
    bool disable_while_active_violation;
} mock_hw_i2c_t;

typedef enum {
    I2C_OP_REQUEST = 0,
    I2C_OP_HW_CPL,
    I2C_OP_HW_ERR,
    I2C_OP_LATE_STOP_DETECT,
    I2C_OP_IRQ_EN,
    I2C_OP_IRQ_DIS,
    I2C_OP_REENTER_QUEUED,
    I2C_OP_DISABLE,
    I2C_OP_ENABLE,
    I2C_OP_DISABLE_TOCTOU,
    I2C_OP_REINIT,
    I2C_OP_FINI_INIT,
    I2C_OP_IRQ_CLEAR,
    I2C_OP_FINI_QUEUED,
    I2C_OP_INIT,
} i2c_op_kind_t;

typedef struct {
    i2c_op_kind_t kind;
    uint8_t inst;
    uint8_t arg;
    uint8_t flags;
} i2c_op_t;

typedef enum {
    IRS_NONE = 0,
    IRS_QUEUED,
    IRS_RUNNING,
    IRS_OPEN,
    IRS_DONE_CPL,
    IRS_DONE_ERR,
} ref_i2c_state_t;

typedef struct {
    bool inited;
    bool enabled;
    uint32_t clock_hz;
    vsf_i2c_irq_mask_t irq_mask;
    ref_i2c_state_t rstate;
    uint16_t req_addr;
    vsf_i2c_cmd_t req_cmd;
    uint16_t req_cnt;
    uint8_t buf[BUF_CAP];
    uint16_t saved_cnt;
    uint32_t cb_cpl_cnt;
    uint32_t cb_err_cnt;
    uint32_t cb_unexpected_mask;
    uint32_t cb_count_mismatch;
    uint32_t cb_wrong_state;
} ref_i2c_inst_t;

static mock_hw_i2c_t s_hw;
static vsf_multiplexer_i2c_t s_mux;
static vsf_multiplex_i2c_t s_inst[MAX_INST];
static int s_inst_ids[MAX_INST] = { 0, 1, 2, 3 };
static ref_i2c_inst_t s_ref[MAX_INST];
static int s_num_inst = 2;
static int s_ref_holder = -1;
static int s_ref_inited_owner = -1;
static int s_ref_wq[MAX_INST];
static int s_ref_wq_len = 0;
static bool s_ref_hw_active = false;
static bool s_ref_stale_stop = false;
static bool s_in_cb_ptr_mismatch = false;

static int s_cb_action_mode = 0;
static int s_cb_action_target = -1;
static uint8_t s_cb_action_arg = 0;
static bool s_cb_did_action = false;

static int s_toctou_preempt_id = -1;
static bool s_toctou_fired = false;

static char s_err_buf[256];

static uint64_t s_stat_total_ops = 0;
static uint64_t s_stat_kind[15];
static uint64_t s_stat_cb_resub = 0;
static uint64_t s_stat_cb_disable = 0;
static uint64_t s_stat_queued_hits = 0;
static uint64_t s_stat_toctou_hits = 0;
static uint64_t s_stat_late_stop_hits = 0;

static vsf_err_t hw_i2c_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->cfg = *cfg;
    m->irq_en = 0;
    m->init_cnt++;
    return VSF_ERR_NONE;
}

static void hw_i2c_fini(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->enabled = false;
    m->req_active = false;
    m->bus_open = false;
    m->irq_en = 0;
}

static fsm_rt_t hw_i2c_enable(vsf_i2c_t *p)
{
    ((mock_hw_i2c_t *)p)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t hw_i2c_disable(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->req_active) {
        m->disable_while_active_violation = true;
    }
    m->enabled = false;
    m->bus_open = false;
    return fsm_rt_cpl;
}

static void hw_i2c_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    ((mock_hw_i2c_t *)p)->irq_en |= mask;
}

static void hw_i2c_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    ((mock_hw_i2c_t *)p)->irq_en &= ~mask;
}

static vsf_i2c_irq_mask_t hw_i2c_irq_clear(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    vsf_i2c_irq_mask_t cleared = m->irq_pending & mask;
    m->irq_pending &= ~mask;
    m->irq_clear_cnt++;
    return cleared;
}

static vsf_i2c_status_t hw_i2c_status(vsf_i2c_t *p)
{
    vsf_i2c_status_t st = { 0 };
    st.use_as__vsf_peripheral_status_t.is_busy = ((mock_hw_i2c_t *)p)->req_active ? 1 : 0;
    return st;
}

static vsf_err_t hw_i2c_master_req(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                   uint_fast16_t cnt, uint8_t *buf)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->next_req_err != VSF_ERR_NONE) {
        vsf_err_t e = m->next_req_err;
        m->next_req_err = VSF_ERR_NONE;
        return e;
    }
    if (!m->enabled) {
        m->disable_while_active_violation = true;
    }
    if (!m->bus_open && (cmd & VSF_I2C_CMD_START) == 0) {
        m->wire_violation = true;
    }
    m->req_active = true;
    m->req_started_cnt++;
    m->last_addr = addr;
    m->last_cmd = cmd;
    m->last_cnt = cnt;
    m->last_buf = buf;
    m->transferred_cnt = 0;
    return VSF_ERR_NONE;
}

static uint_fast16_t hw_i2c_get_cnt(vsf_i2c_t *p)
{
    return ((mock_hw_i2c_t *)p)->transferred_cnt;
}

static const vsf_i2c_op_t s_hw_i2c_op = {
    .init = hw_i2c_init,
    .fini = hw_i2c_fini,
    .enable = hw_i2c_enable,
    .disable = hw_i2c_disable,
    .irq_enable = hw_i2c_irq_enable,
    .irq_disable = hw_i2c_irq_disable,
    .irq_clear = hw_i2c_irq_clear,
    .status = hw_i2c_status,
    .master_request = hw_i2c_master_req,
    .master_get_transferred_count = hw_i2c_get_cnt,
};

static void ref_wq_push(int id)
{
    s_ref_wq[s_ref_wq_len++] = id;
    ++s_stat_queued_hits;
}

static int ref_wq_pop(void)
{
    if (s_ref_wq_len == 0) {
        return -1;
    }
    int first = s_ref_wq[0];
    for (int i = 0; i + 1 < s_ref_wq_len; ++i) {
        s_ref_wq[i] = s_ref_wq[i + 1];
    }
    --s_ref_wq_len;
    return first;
}

static void user_i2c_cb(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    int id = *(int *)target;
    if (i2c_ptr != &s_inst[id].use_as__vsf_i2c_t) {
        s_in_cb_ptr_mismatch = true;
    }
    if ((mask & ~s_ref[id].irq_mask) != 0) {
        s_ref[id].cb_unexpected_mask++;
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        if (s_ref[id].rstate != IRS_DONE_CPL && s_ref[id].rstate != IRS_OPEN) {
            s_ref[id].cb_wrong_state++;
        }
        s_ref[id].cb_cpl_cnt++;
        uint_fast16_t got = vsf_i2c_master_get_transferred_count(i2c_ptr);
        if (got != s_ref[id].saved_cnt) {
            s_ref[id].cb_count_mismatch++;
        }
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_ERR) {
        if (s_ref[id].rstate != IRS_DONE_ERR) {
            s_ref[id].cb_wrong_state++;
        }
        s_ref[id].cb_err_cnt++;
        uint_fast16_t got = vsf_i2c_master_get_transferred_count(i2c_ptr);
        if (got != s_ref[id].saved_cnt) {
            s_ref[id].cb_count_mismatch++;
        }
    }

    if (s_cb_action_mode != 0 && s_cb_action_target == id && s_ref[id].enabled) {
        int mode = s_cb_action_mode;
        s_cb_action_mode = 0;
        if (mode == 1 && (s_ref[id].rstate == IRS_DONE_CPL || s_ref[id].rstate == IRS_DONE_ERR || s_ref[id].rstate == IRS_OPEN)) {
            uint16_t addr = (uint16_t)(0x40u + id);
            uint16_t cnt = (uint16_t)((s_cb_action_arg % (BUF_CAP - 1)) + 1);
            vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
            vsf_err_t err = vsf_i2c_master_request(i2c_ptr, addr, cmd, cnt, s_ref[id].buf);
            if (err == VSF_ERR_NONE) {
                s_ref[id].req_addr = addr;
                s_ref[id].req_cmd = cmd;
                s_ref[id].req_cnt = cnt;
                s_ref[id].saved_cnt = 0;
                if (s_ref_holder == -1 || s_ref_holder == id) {
                    s_ref_holder = id;
                    s_ref_inited_owner = id;
                    s_ref[id].rstate = IRS_RUNNING;
                    s_ref_hw_active = true;
                } else {
                    s_ref[id].rstate = IRS_QUEUED;
                    ref_wq_push(id);
                }
                s_cb_did_action = true;
                ++s_stat_cb_resub;
            }
        } else if (mode == 2 && (s_ref[id].rstate == IRS_DONE_CPL || s_ref[id].rstate == IRS_DONE_ERR || s_ref[id].rstate == IRS_OPEN)) {
            vsf_i2c_disable(i2c_ptr);
            s_ref[id].enabled = false;
            if (s_ref_holder == id) {
                int next = ref_wq_pop();
                s_ref_holder = next;
                if (next != -1) {
                    s_ref_inited_owner = next;
                    s_ref[next].rstate = IRS_RUNNING;
                    s_ref_hw_active = true;
                } else {
                    s_ref_hw_active = false;
                }
            }
            if (s_ref[id].rstate == IRS_OPEN) {
                s_ref[id].rstate = IRS_DONE_CPL;
            }
            s_cb_did_action = true;
            ++s_stat_cb_disable;
        }
    }
}

static void toctou_preempt_hook(void)
{
    int pid = s_toctou_preempt_id;
    if (pid < 0 || pid >= s_num_inst) {
        return;
    }
    vsf_i2c_enable(&s_inst[pid].use_as__vsf_i2c_t);
    s_ref[pid].enabled = true;
    uint16_t addr = (uint16_t)(0x50u + pid);
    vsf_i2c_cmd_t cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
    vsf_err_t err = vsf_i2c_master_request(&s_inst[pid].use_as__vsf_i2c_t, addr, cmd, 2, s_ref[pid].buf);
    if (err == VSF_ERR_NONE) {
        s_ref[pid].req_addr = addr;
        s_ref[pid].req_cmd = cmd;
        s_ref[pid].req_cnt = 2;
        s_ref[pid].saved_cnt = 0;
        s_ref_holder = pid;
        s_ref_inited_owner = pid;
        s_ref[pid].rstate = IRS_RUNNING;
        s_ref_hw_active = true;
        s_toctou_fired = true;
        ++s_stat_toctou_hits;
    }
}

static void env_reset(int num_inst)
{
    s_num_inst = num_inst;
    memset(&s_hw, 0, sizeof(s_hw));
    memset(&s_mux, 0, sizeof(s_mux));
    memset(s_inst, 0, sizeof(s_inst));
    memset(s_ref, 0, sizeof(s_ref));
    s_ref_holder = -1;
    s_ref_inited_owner = 0;
    s_ref_wq_len = 0;
    s_ref_hw_active = false;
    s_ref_stale_stop = false;
    s_in_cb_ptr_mismatch = false;
    s_cb_action_mode = 0;
    s_cb_action_target = -1;
    s_cb_did_action = false;
    g_vsf_test_unprotect_hook = NULL;

    s_hw.use_as__vsf_i2c_t.op = &s_hw_i2c_op;
    s_mux.i2c_ptr = &s_hw.use_as__vsf_i2c_t;

    for (int i = 0; i < num_inst; ++i) {
        s_inst[i].use_as__vsf_i2c_t.op = &vsf_multiplex_i2c_op;
        *(vsf_multiplexer_i2c_t **)&s_inst[i].multiplexer = &s_mux;
        vsf_i2c_cfg_t cfg = {
            .mode = VSF_I2C_MODE_MASTER,
            .clock_hz = (i & 1) ? 400000u : 100000u,
            .isr = { .handler_fn = user_i2c_cb, .target_ptr = &s_inst_ids[i] },
        };
        vsf_i2c_init(&s_inst[i].use_as__vsf_i2c_t, &cfg);
        vsf_i2c_enable(&s_inst[i].use_as__vsf_i2c_t);
        s_ref[i].inited = true;
        s_ref[i].enabled = true;
        s_ref[i].clock_hz = cfg.clock_hz;
        s_ref[i].rstate = IRS_NONE;
    }
}

static const char *check_invariants(void)
{
    if (s_in_cb_ptr_mismatch) {
        snprintf(s_err_buf, sizeof(s_err_buf), "invUserIrqMask: callback i2c_ptr mismatch");
        return s_err_buf;
    }
    if (s_hw.wire_violation) {
        snprintf(s_err_buf, sizeof(s_err_buf), "invHwWireSafe: HW master_request issued without START on idle bus");
        return s_err_buf;
    }
    if (s_hw.disable_while_active_violation) {
        snprintf(s_err_buf, sizeof(s_err_buf), "invNoDisableWhileActive: HW disabled while active or request while disabled");
        return s_err_buf;
    }

    for (int i = 0; i < s_num_inst; ++i) {
        if (s_ref[i].cb_unexpected_mask != 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invUserIrqMask: inst %d delivered unenabled IRQ mask (%u)",
                     i, s_ref[i].cb_unexpected_mask);
            return s_err_buf;
        }
        if (s_ref[i].cb_count_mismatch != 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invCountWindow: inst %d get_transferred_count mismatched inside callback (%u)",
                     i, s_ref[i].cb_count_mismatch);
            return s_err_buf;
        }
        if (s_ref[i].cb_wrong_state != 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invUserIrqMask: inst %d callback fired in wrong state (%u)",
                     i, s_ref[i].cb_wrong_state);
            return s_err_buf;
        }
    }

    if (s_hw.req_active != s_ref_hw_active) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invNoDeadlock/invMutualExclusion: hw.req_active=%d ref=%d",
                 (int)s_hw.req_active, (int)s_ref_hw_active);
        return s_err_buf;
    }

    const vsf_i2c_irq_mask_t internal_mask =
        VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ERR;
    if (s_ref_hw_active && (s_hw.irq_en & internal_mask) != internal_mask) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invInternalIrqAlwaysOn: hw.req_active=1 but hw.irq_en=0x%x missing internal 0x%x",
                 (unsigned)s_hw.irq_en, (unsigned)internal_mask);
        return s_err_buf;
    }

    bool any_enabled = false;
    int inited_cnt = 0;
    for (int i = 0; i < s_num_inst; ++i) {
        if (s_ref[i].enabled) {
            any_enabled = true;
        }
        if (s_ref[i].inited) {
            ++inited_cnt;
        }
    }
    if (s_hw.enabled != any_enabled) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invStructural/invNoDisableWhileActive: hw.enabled=%d expected=%d",
                 (int)s_hw.enabled, (int)any_enabled);
        return s_err_buf;
    }

    int init_mask_bits = 0;
    for (unsigned b = 0; b < sizeof(s_mux.init_mask) * 8u; ++b) {
        if (s_mux.init_mask & (1u << b)) {
            ++init_mask_bits;
        }
    }
    if (init_mask_bits != inited_cnt) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invStructural: init_mask popcount=%d expected=%d (init_mask=0x%x)",
                 init_mask_bits, inited_cnt, (unsigned)s_mux.init_mask);
        return s_err_buf;
    }

    vsf_multiplex_i2c_t *expect_holder = s_ref_holder >= 0 ? &s_inst[s_ref_holder] : NULL;
    if (s_mux.req_m_i2c != expect_holder) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutualExclusion/invNoDanglingHolder: req_m_i2c=%p expected=%p (ref_holder=%d)",
                 (void *)s_mux.req_m_i2c, (void *)expect_holder, s_ref_holder);
        return s_err_buf;
    }

    if (s_ref_holder >= 0 && s_mux.inited_m_i2c != &s_inst[s_ref_holder]) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invStructural: req_m_i2c=%d but inited_m_i2c mismatch", s_ref_holder);
        return s_err_buf;
    }
    vsf_multiplex_i2c_t *expect_inited = s_ref_inited_owner >= 0 ? &s_inst[s_ref_inited_owner] : NULL;
    if (s_mux.inited_m_i2c != expect_inited) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invStructural: inited_m_i2c=%p expected=%p (ref_inited=%d)",
                 (void *)s_mux.inited_m_i2c, (void *)expect_inited, s_ref_inited_owner);
        return s_err_buf;
    }

    vsf_multiplex_i2c_t *cur = (vsf_multiplex_i2c_t *)s_mux.waiting_queue.head.next;
    vsf_multiplex_i2c_t *last = NULL;
    int q_len = 0;
    bool seen[MAX_INST] = { false };
    while (cur != NULL) {
        if (q_len >= MAX_INST) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutualExclusion: waiting_queue cycle/overflow");
            return s_err_buf;
        }
        int idx = (int)(cur - s_inst);
        if (idx < 0 || idx >= s_num_inst || cur != &s_inst[idx]) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutualExclusion: invalid ptr in waiting_queue");
            return s_err_buf;
        }
        if (seen[idx] || idx == s_ref_holder) {
            snprintf(s_err_buf, sizeof(s_err_buf), "invMutualExclusion: dup or holder %d in waiting_queue", idx);
            return s_err_buf;
        }
        seen[idx] = true;
        if (q_len >= s_ref_wq_len || s_ref_wq[q_len] != idx) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invMutualExclusion: waiting_queue[%d] actual=%d ref=%d",
                     q_len, idx, q_len < s_ref_wq_len ? s_ref_wq[q_len] : -1);
            return s_err_buf;
        }
        last = cur;
        cur = (vsf_multiplex_i2c_t *)cur->slist_node.next;
        ++q_len;
    }
    if (q_len != s_ref_wq_len || (vsf_multiplex_i2c_t *)s_mux.waiting_queue.tail.next != last) {
        snprintf(s_err_buf, sizeof(s_err_buf),
                 "invMutualExclusion: waiting_queue len=%d ref=%d or tail mismatch", q_len, s_ref_wq_len);
        return s_err_buf;
    }

    if (s_ref_hw_active) {
        int h = s_ref_holder;
        if (s_hw.last_addr != s_ref[h].req_addr
        ||  s_hw.last_cmd != s_ref[h].req_cmd
        ||  s_hw.last_cnt != s_ref[h].req_cnt
        ||  s_hw.last_buf != s_ref[h].buf) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoReqCmdCorrupt: active inst %d HW req mismatch (addr=0x%x/0x%x cmd=0x%x/0x%x cnt=%u/%u)",
                     h, (unsigned)s_hw.last_addr, (unsigned)s_ref[h].req_addr,
                     (unsigned)s_hw.last_cmd, (unsigned)s_ref[h].req_cmd,
                     (unsigned)s_hw.last_cnt, (unsigned)s_ref[h].req_cnt);
            return s_err_buf;
        }
    }

    for (int i = 0; i < s_num_inst; ++i) {
        if (!s_ref[i].inited) {
            continue;
        }
        vsf_i2c_status_t st = vsf_i2c_status(&s_inst[i].use_as__vsf_i2c_t);
        bool expect_busy = (s_ref[i].rstate == IRS_RUNNING || s_ref[i].rstate == IRS_QUEUED);
        if ((st.use_as__vsf_peripheral_status_t.is_busy != 0) != expect_busy) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invStatusBusyMatch: inst %d is_busy=%u expected=%u (rstate=%d)",
                     i, (unsigned)st.use_as__vsf_peripheral_status_t.is_busy,
                     (unsigned)expect_busy, (int)s_ref[i].rstate);
            return s_err_buf;
        }
        if (s_ref[i].rstate == IRS_QUEUED || s_ref[i].rstate == IRS_RUNNING) {
            if (s_inst[i].request.address != s_ref[i].req_addr
            ||  s_inst[i].request.cmd != s_ref[i].req_cmd
            ||  s_inst[i].request.count != s_ref[i].req_cnt
            ||  s_inst[i].request.buffer_ptr != s_ref[i].buf) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invNoReqCmdCorrupt: inst %d request struct corrupted", i);
                return s_err_buf;
            }
        }
        if (s_ref[i].rstate == IRS_DONE_CPL || s_ref[i].rstate == IRS_DONE_ERR || s_ref[i].rstate == IRS_OPEN) {
            uint_fast16_t got = vsf_i2c_master_get_transferred_count(&s_inst[i].use_as__vsf_i2c_t);
            if (got != s_ref[i].saved_cnt) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invCountWindow: inst %d get_transferred_count=%u expected=%u (rstate=%d)",
                         i, (unsigned)got, (unsigned)s_ref[i].saved_cnt, (int)s_ref[i].rstate);
                return s_err_buf;
            }
        }
    }

    return NULL;
}

static const char *exec_op(const i2c_op_t *op, bool count_stats)
{
    int id = op->inst % s_num_inst;
    if (count_stats) {
        ++s_stat_total_ops;
        ++s_stat_kind[op->kind];
    }

    switch (op->kind) {
    case I2C_OP_REQUEST: {
        if (!s_ref[id].enabled) {
            return NULL;
        }
        if (s_ref[id].rstate == IRS_RUNNING || s_ref[id].rstate == IRS_QUEUED) {
            return NULL;
        }
        bool is_self_open = (s_ref_holder == id && s_ref[id].rstate == IRS_OPEN);
        bool with_start = (op->flags & 1u) != 0;
        bool with_stop = (op->flags & 2u) != 0;
        bool inject_hw_err = (op->flags & 4u) != 0 && s_ref_holder == -1 && with_start;

        vsf_i2c_cmd_t cmd = VSF_I2C_CMD_WRITE;
        if (with_start) {
            cmd |= VSF_I2C_CMD_START;
        }
        if (with_stop) {
            cmd |= VSF_I2C_CMD_STOP;
        }
        uint16_t addr = (uint16_t)(0x40u + (op->arg & 0x1fu));
        uint16_t cnt = (uint16_t)((op->arg % (BUF_CAP - 1)) + 1);
        for (uint16_t i = 0; i < cnt; ++i) {
            s_ref[id].buf[i] = (uint8_t)(op->arg ^ (i * 7u));
        }

        if (inject_hw_err) {
            s_hw.next_req_err = VSF_ERR_BUSY;
        }
        uint32_t init_before = s_hw.init_cnt;
        vsf_err_t err = vsf_i2c_master_request(&s_inst[id].use_as__vsf_i2c_t, addr, cmd, cnt, s_ref[id].buf);

        if (!is_self_open && !with_start) {
            if (err == VSF_ERR_NONE) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invHwWireSafe: inst %d non-open request without START was accepted (holder=%d)",
                         id, s_ref_holder);
                return s_err_buf;
            }
            break;
        }
        if (inject_hw_err) {
            if (err == VSF_ERR_NONE) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invRefinesContract: HW master_request error was discarded");
                return s_err_buf;
            }
            s_ref_inited_owner = id;
            s_ref[id].saved_cnt = 0;
            s_ref[id].rstate = IRS_NONE;
            break;
        }
        if (err != VSF_ERR_NONE) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invRefinesContract: legal master_request(inst=%d) failed err=%d", id, (int)err);
            return s_err_buf;
        }

        s_ref[id].req_addr = addr;
        s_ref[id].req_cmd = cmd;
        s_ref[id].req_cnt = cnt;
        s_ref[id].saved_cnt = 0;
        if (s_ref_holder == -1 || is_self_open) {
            if (!is_self_open) {
                bool same_cfg = (s_ref_inited_owner >= 0) && (s_ref[s_ref_inited_owner].clock_hz == s_ref[id].clock_hz);
                uint32_t expect_delta = same_cfg ? 0u : 1u;
                if (s_hw.init_cnt != init_before + expect_delta) {
                    snprintf(s_err_buf, sizeof(s_err_buf),
                             "invConfigReuse: inst %d init_cnt delta=%u expected=%u (prev_inited=%d)",
                             id, s_hw.init_cnt - init_before, expect_delta, s_ref_inited_owner);
                    return s_err_buf;
                }
            }
            s_ref_holder = id;
            s_ref_inited_owner = id;
            s_ref[id].rstate = IRS_RUNNING;
            s_ref_hw_active = true;
        } else {
            s_ref[id].rstate = IRS_QUEUED;
            ref_wq_push(id);
        }
        break;
    }

    case I2C_OP_HW_CPL: {
        if (!s_ref_hw_active || s_ref_holder < 0) {
            return NULL;
        }
        if ((s_hw.irq_en & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) == 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoDeadlock: HW CPL cannot fire because hw.irq_en=0x%x lacks CPL",
                     (unsigned)s_hw.irq_en);
            return s_err_buf;
        }
        int h = s_ref_holder;
        bool has_stop = (s_ref[h].req_cmd & VSF_I2C_CMD_STOP) != 0;
        s_hw.transferred_cnt = s_hw.last_cnt;
        s_hw.req_active = false;
        s_hw.bus_open = !has_stop;

        uint32_t prev_cb = s_ref[h].cb_cpl_cnt;
        bool expect_cb = (s_ref[h].irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) != 0;
        s_ref[h].saved_cnt = (uint16_t)s_hw.transferred_cnt;
        int handoff_next = -1;
        uint32_t init_before = s_hw.init_cnt;
        if (has_stop) {
            s_ref[h].rstate = IRS_DONE_CPL;
            int next = ref_wq_pop();
            handoff_next = next;
            s_ref_holder = next;
            if (next != -1) {
                s_ref[next].rstate = IRS_RUNNING;
                s_ref_hw_active = true;
                s_ref_stale_stop = false;
            } else {
                s_ref_hw_active = false;
                s_ref_stale_stop = true;
            }
        } else {
            s_ref[h].rstate = IRS_OPEN;
            s_ref_hw_active = false;
        }

        s_cb_did_action = false;
        if (expect_cb && (op->flags & 3u) != 0) {
            s_cb_action_mode = (int)(op->flags & 3u);
            if (s_cb_action_mode > 2) {
                s_cb_action_mode = 1;
            }
            s_cb_action_target = h;
            s_cb_action_arg = op->arg;
        } else {
            s_cb_action_mode = 0;
        }

        bool expected_handoff_same_cfg = false;
        if (handoff_next != -1) {
            expected_handoff_same_cfg = (s_ref_inited_owner >= 0) && (s_ref[s_ref_inited_owner].clock_hz == s_ref[handoff_next].clock_hz);
            s_ref_inited_owner = handoff_next;
        }

        vsf_i2c_irq_mask_t active = s_hw.irq_en & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
        if (active && s_hw.cfg.isr.handler_fn != NULL) {
            s_hw.cfg.isr.handler_fn(s_hw.cfg.isr.target_ptr, &s_hw.use_as__vsf_i2c_t, active);
        }
        s_cb_action_mode = 0;

        if (handoff_next != -1 && !s_cb_did_action) {
            uint32_t expect_delta = expected_handoff_same_cfg ? 0u : 1u;
            if (s_hw.init_cnt != init_before + expect_delta) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invConfigReuse: CPL handoff to %d init_cnt delta=%u expected=%u",
                         handoff_next, s_hw.init_cnt - init_before, expect_delta);
                return s_err_buf;
            }
        }

        if (s_ref[h].cb_cpl_cnt != prev_cb + (expect_cb ? 1u : 0u)) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invUserIrqMask: inst %d cb_cpl_cnt=%u expected=%u",
                     h, s_ref[h].cb_cpl_cnt, prev_cb + (expect_cb ? 1u : 0u));
            return s_err_buf;
        }
        break;
    }

    case I2C_OP_HW_ERR: {
        if (!s_ref_hw_active || s_ref_holder < 0) {
            return NULL;
        }
        vsf_i2c_irq_mask_t err_bit = (op->arg & 1u) ? VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK
                                                    : VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
        if ((s_hw.irq_en & err_bit) == 0) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoDeadlock: HW ERR 0x%x cannot fire because hw.irq_en=0x%x lacks it",
                     (unsigned)err_bit, (unsigned)s_hw.irq_en);
            return s_err_buf;
        }
        int h = s_ref_holder;
        uint_fast16_t partial = (s_hw.last_cnt > 0) ? (op->arg % s_hw.last_cnt) : 0;
        s_hw.transferred_cnt = partial;
        s_hw.req_active = false;
        s_hw.bus_open = false;

        uint32_t prev_cb = s_ref[h].cb_err_cnt;
        bool expect_cb = (s_ref[h].irq_mask & err_bit) != 0;
        s_ref[h].saved_cnt = (uint16_t)partial;
        s_ref[h].rstate = IRS_DONE_ERR;
        int next = ref_wq_pop();
        uint32_t init_before = s_hw.init_cnt;
        s_ref_holder = next;
        if (next != -1) {
            s_ref[next].rstate = IRS_RUNNING;
            s_ref_hw_active = true;
            s_ref_stale_stop = false;
        } else {
            s_ref_hw_active = false;
            s_ref_stale_stop = true;
        }

        s_cb_did_action = false;
        if (expect_cb && (op->flags & 1u) != 0) {
            s_cb_action_mode = 1;
            s_cb_action_target = h;
            s_cb_action_arg = op->arg;
        } else {
            s_cb_action_mode = 0;
        }

        bool expected_handoff_same_cfg = false;
        if (next != -1) {
            expected_handoff_same_cfg = (s_ref_inited_owner >= 0) && (s_ref[s_ref_inited_owner].clock_hz == s_ref[next].clock_hz);
            s_ref_inited_owner = next;
        }

        vsf_i2c_irq_mask_t active = s_hw.irq_en & err_bit;
        if (active && s_hw.cfg.isr.handler_fn != NULL) {
            s_hw.cfg.isr.handler_fn(s_hw.cfg.isr.target_ptr, &s_hw.use_as__vsf_i2c_t, active);
        }
        s_cb_action_mode = 0;

        if (next != -1 && !s_cb_did_action) {
            uint32_t expect_delta = expected_handoff_same_cfg ? 0u : 1u;
            if (s_hw.init_cnt != init_before + expect_delta) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invConfigReuse: ERR handoff to %d init_cnt delta=%u expected=%u",
                         next, s_hw.init_cnt - init_before, expect_delta);
                return s_err_buf;
            }
        }

        if (s_ref[h].cb_err_cnt != prev_cb + (expect_cb ? 1u : 0u)) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invUserIrqMask: inst %d cb_err_cnt=%u expected=%u",
                     h, s_ref[h].cb_err_cnt, prev_cb + (expect_cb ? 1u : 0u));
            return s_err_buf;
        }
        break;
    }

    case I2C_OP_LATE_STOP_DETECT: {
        if (!s_ref_stale_stop || !s_hw.enabled) {
            return NULL;
        }
        s_ref_stale_stop = false;
        ++s_stat_late_stop_hits;
        uint32_t started_before = s_hw.req_started_cnt;
        vsf_i2c_irq_mask_t active = s_hw.irq_en & VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
        if (active && s_hw.cfg.isr.handler_fn != NULL) {
            s_hw.cfg.isr.handler_fn(s_hw.cfg.isr.target_ptr, &s_hw.use_as__vsf_i2c_t, active);
        }
        if (s_hw.req_started_cnt != started_before) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invNoStaleTermination: late STOP_DETECT prematurely released active holder and started waiter");
            return s_err_buf;
        }
        break;
    }

    case I2C_OP_IRQ_EN: {
        if (!s_ref[id].inited) {
            return NULL;
        }
        vsf_i2c_irq_mask_t m = 0;
        if ((op->arg % 3u) == 0u) {
            m = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
        } else if ((op->arg % 3u) == 1u) {
            m = VSF_I2C_IRQ_MASK_MASTER_ERR;
        } else {
            m = VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
        }
        vsf_i2c_irq_enable(&s_inst[id].use_as__vsf_i2c_t, m);
        s_ref[id].irq_mask |= m;
        break;
    }

    case I2C_OP_IRQ_DIS: {
        if (!s_ref[id].inited) {
            return NULL;
        }
        vsf_i2c_irq_mask_t m = 0;
        if ((op->arg % 3u) == 0u) {
            m = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE;
        } else if ((op->arg % 3u) == 1u) {
            m = VSF_I2C_IRQ_MASK_MASTER_ERR;
        } else {
            m = VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
        }
        vsf_i2c_irq_disable(&s_inst[id].use_as__vsf_i2c_t, m);
        s_ref[id].irq_mask &= ~m;
        break;
    }

    case I2C_OP_REENTER_QUEUED: {
        if (!s_ref[id].enabled || s_ref[id].rstate != IRS_QUEUED) {
            return NULL;
        }
        static uint8_t bad_buf[BUF_CAP] = { 0xaau };
        g_vsf_test_catch_assert = true;
        g_vsf_test_assert_count = 0;
        if (setjmp(g_vsf_test_assert_jmp) == 0) {
            (void)vsf_i2c_master_request(&s_inst[id].use_as__vsf_i2c_t, 0x77,
                                         VSF_I2C_CMD_START | VSF_I2C_CMD_READ, BUF_CAP, bad_buf);
        }
        g_vsf_test_catch_assert = false;
        break;
    }

    case I2C_OP_DISABLE: {
        if (!s_ref[id].enabled) {
            return NULL;
        }
        if (s_ref[id].rstate == IRS_RUNNING || s_ref[id].rstate == IRS_QUEUED) {
            return NULL;
        }
        vsf_i2c_disable(&s_inst[id].use_as__vsf_i2c_t);
        s_ref[id].enabled = false;
        if (s_ref_holder == id) {
            int next = ref_wq_pop();
            s_ref_holder = next;
            if (next != -1) {
                s_ref_inited_owner = next;
                s_ref[next].rstate = IRS_RUNNING;
                s_ref_hw_active = true;
            } else {
                s_ref_hw_active = false;
            }
            if (s_ref[id].rstate == IRS_OPEN) {
                s_ref[id].rstate = IRS_DONE_CPL;
            }
        }
        break;
    }

    case I2C_OP_ENABLE: {
        if (!s_ref[id].inited || s_ref[id].enabled) {
            return NULL;
        }
        vsf_i2c_enable(&s_inst[id].use_as__vsf_i2c_t);
        s_ref[id].enabled = true;
        break;
    }

    case I2C_OP_DISABLE_TOCTOU: {
        if (s_ref_holder != -1 || s_ref_wq_len != 0) {
            return NULL;
        }
        int enabled_cnt = 0;
        int sole = -1;
        int disabled_other = -1;
        for (int i = 0; i < s_num_inst; ++i) {
            if (s_ref[i].enabled) {
                ++enabled_cnt;
                sole = i;
            } else if (s_ref[i].inited && disabled_other < 0) {
                disabled_other = i;
            }
        }
        if (enabled_cnt != 1 || disabled_other < 0) {
            return NULL;
        }
        s_toctou_preempt_id = disabled_other;
        s_toctou_fired = false;
        g_vsf_test_unprotect_hook = toctou_preempt_hook;
        vsf_i2c_disable(&s_inst[sole].use_as__vsf_i2c_t);
        g_vsf_test_unprotect_hook = NULL;
        s_ref[sole].enabled = false;
        break;
    }

    case I2C_OP_REINIT: {
        if (!s_ref[id].inited || s_ref[id].enabled || s_ref_holder != -1) {
            return NULL;
        }
        vsf_i2c_cfg_t cfg = {
            .mode = VSF_I2C_MODE_MASTER,
            .clock_hz = 100000u + (uint32_t)(op->arg & 3u) * 100000u,
            .isr = { .handler_fn = user_i2c_cb, .target_ptr = &s_inst_ids[id] },
        };
        vsf_err_t err = vsf_i2c_init(&s_inst[id].use_as__vsf_i2c_t, &cfg);
        if (err != VSF_ERR_NONE) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invStructural: re-init(inst=%d) failed err=%d (init_mask=0x%x)",
                     id, (int)err, (unsigned)s_mux.init_mask);
            return s_err_buf;
        }
        s_ref[id].clock_hz = cfg.clock_hz;
        s_ref[id].saved_cnt = 0;
        s_ref[id].rstate = IRS_NONE;
        break;
    }

    case I2C_OP_FINI_INIT: {
        if (!s_ref[id].inited || s_ref[id].enabled || s_ref_holder != -1) {
            return NULL;
        }
        vsf_i2c_fini(&s_inst[id].use_as__vsf_i2c_t);
        s_ref[id].inited = false;
        s_ref[id].rstate = IRS_NONE;
        s_ref[id].saved_cnt = 0;
        if (s_ref_inited_owner == id) {
            s_ref_inited_owner = -1;
            if (s_mux.inited_m_i2c != NULL) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invNoDanglingInited: fini(inst=%d) left inited_m_i2c=%p",
                         id, (void *)s_mux.inited_m_i2c);
                return s_err_buf;
            }
        }
        bool any_inited = false;
        for (int i = 0; i < s_num_inst; ++i) {
            if (s_ref[i].inited) {
                any_inited = true;
                break;
            }
        }
        vsf_i2c_cfg_t cfg = {
            .mode = VSF_I2C_MODE_MASTER,
            .clock_hz = 100000u,
            .isr = { .handler_fn = user_i2c_cb, .target_ptr = &s_inst_ids[id] },
        };
        vsf_err_t err = vsf_i2c_init(&s_inst[id].use_as__vsf_i2c_t, &cfg);
        if (err != VSF_ERR_NONE) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invStructural: fini+init(inst=%d) failed err=%d", id, (int)err);
            return s_err_buf;
        }
        s_ref[id].inited = true;
        s_ref[id].clock_hz = cfg.clock_hz;
        if (!any_inited) {
            s_ref_inited_owner = id;
        }
        break;
    }

    case I2C_OP_IRQ_CLEAR: {
        if (!s_ref[id].inited) {
            return NULL;
        }
        vsf_i2c_irq_mask_t bit = (op->arg & 1u)
            ? VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE
            : VSF_I2C_IRQ_MASK_MASTER_STOP_DETECT;
        s_hw.irq_pending |= bit;
        vsf_i2c_irq_mask_t cleared = vsf_i2c_irq_clear(&s_inst[id].use_as__vsf_i2c_t, bit);
        bool allow = (s_ref_holder == -1) || (s_ref_holder == id);
        if (allow) {
            if (cleared != bit || (s_hw.irq_pending & bit) != 0) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invIrqClear: owner/idle inst %d failed to clear 0x%x (cleared=0x%x)",
                         id, (unsigned)bit, (unsigned)cleared);
                return s_err_buf;
            }
        } else {
            if (cleared != 0 || (s_hw.irq_pending & bit) == 0) {
                snprintf(s_err_buf, sizeof(s_err_buf),
                         "invIrqClear: non-owner inst %d cleared holder %d IRQ 0x%x",
                         id, s_ref_holder, (unsigned)bit);
                return s_err_buf;
            }
        }
        s_hw.irq_pending &= ~bit;
        break;
    }

    case I2C_OP_FINI_QUEUED: {
        if (!s_ref[id].inited || s_ref[id].rstate != IRS_QUEUED) {
            return NULL;
        }
        vsf_i2c_fini(&s_inst[id].use_as__vsf_i2c_t);
        s_ref[id].inited = false;
        s_ref[id].enabled = false;
        s_ref[id].rstate = IRS_NONE;
        s_ref[id].saved_cnt = 0;
        if (s_ref_inited_owner == id) {
            s_ref_inited_owner = -1;
        }
        int new_len = 0;
        for (int i = 0; i < s_ref_wq_len; ++i) {
            if (s_ref_wq[i] != id) {
                s_ref_wq[new_len++] = s_ref_wq[i];
            }
        }
        s_ref_wq_len = new_len;
        break;
    }

    case I2C_OP_INIT: {
        if (s_ref[id].inited) {
            return NULL;
        }
        bool any_inited = false;
        for (int i = 0; i < s_num_inst; ++i) {
            if (s_ref[i].inited) {
                any_inited = true;
                break;
            }
        }
        vsf_i2c_cfg_t cfg = {
            .mode = VSF_I2C_MODE_MASTER,
            .clock_hz = (op->arg & 1u) ? 400000u : 100000u,
            .isr = { .handler_fn = user_i2c_cb, .target_ptr = &s_inst_ids[id] },
        };
        vsf_err_t err = vsf_i2c_init(&s_inst[id].use_as__vsf_i2c_t, &cfg);
        if (err != VSF_ERR_NONE) {
            snprintf(s_err_buf, sizeof(s_err_buf),
                     "invStructural: init(inst=%d) failed err=%d", id, (int)err);
            return s_err_buf;
        }
        s_ref[id].inited = true;
        s_ref[id].clock_hz = cfg.clock_hz;
        s_ref[id].saved_cnt = 0;
        s_ref[id].rstate = IRS_NONE;
        if (!any_inited) {
            s_ref_inited_owner = id;
        }
        break;
    }
    }

    return check_invariants();
}

static const char *op_name(i2c_op_kind_t k)
{
    static const char *const names[] = {
        "REQUEST", "HW_CPL", "HW_ERR", "LATE_STOP_DETECT", "IRQ_EN",
        "IRQ_DIS", "REENTER_QUEUED", "DISABLE", "ENABLE", "DISABLE_TOCTOU",
        "REINIT", "FINI_INIT", "IRQ_CLEAR", "FINI_QUEUED", "INIT",
    };
    return names[k];
}

static const char *replay_seq(int num_inst, const i2c_op_t *ops, size_t nops, size_t *fail_idx)
{
    env_reset(num_inst);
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

static void minimize_and_report(const char *suite_name, uint32_t seed, int num_inst,
                                const i2c_op_t *ops, size_t fail_len, const char *orig_err)
{
    char saved_err[256];
    snprintf(saved_err, sizeof(saved_err), "%s", orig_err);

    i2c_op_t *cur = (i2c_op_t *)malloc(fail_len * sizeof(i2c_op_t));
    i2c_op_t *tmp = (i2c_op_t *)malloc(fail_len * sizeof(i2c_op_t));
    if (cur == NULL || tmp == NULL) {
        printf("FAIL %s seed=0x%08" PRIx32 " step=%zu: %s\n", suite_name, seed, fail_len - 1, saved_err);
        free(cur);
        free(tmp);
        return;
    }
    memcpy(cur, ops, fail_len * sizeof(i2c_op_t));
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
            memcpy(tmp, cur, start * sizeof(i2c_op_t));
            memcpy(tmp + start, cur + end, (cur_len - end) * sizeof(i2c_op_t));
            size_t fi = 0;
            const char *e = replay_seq(num_inst, tmp, new_len, &fi);
            if (e != NULL) {
                cur_len = fi + 1;
                memcpy(cur, tmp, cur_len * sizeof(i2c_op_t));
                snprintf(saved_err, sizeof(saved_err), "%s", e);
                reduced = true;
                break;
            }
        }
        if (!reduced) {
            chunk /= 2;
        }
    }

    printf("FAIL %s seed=0x%08" PRIx32 " orig_step=%zu min_len=%zu (num_inst=%d): %s\n",
           suite_name, seed, fail_len - 1, cur_len, num_inst, saved_err);
    for (size_t i = 0; i < cur_len; ++i) {
        printf("  [%zu] %s inst=%u arg=%u flags=0x%x\n",
               i, op_name(cur[i].kind), cur[i].inst % (unsigned)num_inst,
               cur[i].arg, cur[i].flags);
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
        const i2c_op_t seq[] = {
            { I2C_OP_IRQ_EN, 0, 0, 0 },
            { I2C_OP_IRQ_EN, 0, 1, 0 },
            { I2C_OP_IRQ_EN, 1, 0, 0 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_IRQ_DIS, 0, 0, 0 },
            { I2C_OP_IRQ_DIS, 0, 1, 0 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_HW_ERR, 0, 1, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_irq_disable_internal step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_irq_disable_internal\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_REQUEST, 0, 3, 1 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_HW_ERR, 0, 1, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_nak_no_stop_release step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_nak_no_stop_release\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_IRQ_EN, 1, 0, 0 },
            { I2C_OP_IRQ_EN, 1, 2, 0 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_LATE_STOP_DETECT, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_late_stop_detect step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_late_stop_detect\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_DISABLE, 1, 0, 0 },
            { I2C_OP_DISABLE_TOCTOU, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_disable_toctou step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_disable_toctou\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_REENTER_QUEUED, 1, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_unprotected_req_write step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_unprotected_req_write\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_DISABLE, 0, 0, 0 },
            { I2C_OP_REINIT, 0, 1, 0 },
            { I2C_OP_REINIT, 0, 2, 0 },
            { I2C_OP_REINIT, 0, 3, 0 },
            { I2C_OP_REINIT, 0, 1, 0 },
            { I2C_OP_REINIT, 0, 2, 0 },
            { I2C_OP_REINIT, 0, 3, 0 },
            { I2C_OP_REINIT, 0, 1, 0 },
            { I2C_OP_REINIT, 0, 2, 0 },
            { I2C_OP_ENABLE, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_reinit_id_leak step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_reinit_id_leak\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_REQUEST, 0, 2, 7 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_REQUEST, 1, 2, 2 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_queued_no_start_and_err_prop step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_queued_no_start_and_err_prop\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_IRQ_EN, 0, 0, 0 },
            { I2C_OP_REQUEST, 0, 2, 1 },
            { I2C_OP_REQUEST, 1, 3, 3 },
            { I2C_OP_HW_CPL, 0, 0, 2 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(2, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_disable_open_holder_in_cb step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_disable_open_holder_in_cb\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_IRQ_EN, 0, 0, 0 },
            { I2C_OP_IRQ_EN, 2, 0, 0 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_IRQ_CLEAR, 2, 0, 0 },
            { I2C_OP_REQUEST, 2, 2, 3 },
            { I2C_OP_IRQ_CLEAR, 2, 1, 0 },
            { I2C_OP_IRQ_CLEAR, 0, 1, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(3, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_reuse_and_irq_clear step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_reuse_and_irq_clear\n");
        }
    }

    {
        const i2c_op_t seq[] = {
            { I2C_OP_IRQ_EN, 0, 0, 0 },
            { I2C_OP_IRQ_EN, 1, 0, 0 },
            { I2C_OP_IRQ_EN, 2, 0, 0 },
            { I2C_OP_REQUEST, 0, 2, 3 },
            { I2C_OP_REQUEST, 1, 2, 3 },
            { I2C_OP_REQUEST, 2, 2, 3 },
            { I2C_OP_FINI_QUEUED, 1, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_HW_CPL, 0, 0, 0 },
            { I2C_OP_INIT, 1, 0, 0 },
            { I2C_OP_ENABLE, 1, 0, 0 },
        };
        size_t fi = 0;
        const char *e = replay_seq(3, seq, sizeof(seq) / sizeof(seq[0]), &fi);
        if (e != NULL) {
            printf("FAIL directed_fini_queued step=%zu: %s\n", fi, e);
            ok = false;
        } else {
            printf("PASS directed_fini_queued\n");
        }
    }

    return ok;
}

static bool run_random_suite(const char *name, uint32_t seed, int num_inst, size_t steps)
{
    i2c_op_t *trace = (i2c_op_t *)malloc(steps * sizeof(i2c_op_t));
    if (trace == NULL) {
        return false;
    }
    env_reset(num_inst);
    uint32_t rng = seed;

    for (size_t s = 0; s < steps; ++s) {
        uint32_t r = xorshift32(&rng);
        i2c_op_t op = { 0 };
        op.inst = (uint8_t)(r & 3u);
        op.arg = (uint8_t)((r >> 8) & 0xffu);
        uint32_t fl = (r >> 16) & 0xffu;

        uint32_t pick = (r >> 24) % 100u;
        if (pick < 30u) {
            op.kind = I2C_OP_REQUEST;
            uint8_t start_bit = (fl % 8u) == 0u ? 0u : 1u;
            uint8_t stop_bit = ((fl >> 3) % 4u) == 0u ? 0u : 2u;
            uint8_t err_bit = ((fl >> 5) % 16u) == 0u ? 4u : 0u;
            op.flags = (uint8_t)(start_bit | stop_bit | err_bit);
        } else if (pick < 52u) {
            op.kind = I2C_OP_HW_CPL;
            op.flags = (uint8_t)(((fl % 6u) == 0u) ? ((fl & 1u) ? 1u : 2u) : 0u);
        } else if (pick < 66u) {
            op.kind = I2C_OP_HW_ERR;
            op.flags = (uint8_t)(((fl % 8u) == 0u) ? 1u : 0u);
        } else if (pick < 72u) {
            op.kind = I2C_OP_LATE_STOP_DETECT;
        } else if (pick < 77u) {
            op.kind = I2C_OP_IRQ_EN;
        } else if (pick < 82u) {
            op.kind = I2C_OP_IRQ_DIS;
        } else if (pick < 85u) {
            op.kind = I2C_OP_IRQ_CLEAR;
        } else if (pick < 88u) {
            op.kind = I2C_OP_REENTER_QUEUED;
        } else if (pick < 91u) {
            op.kind = I2C_OP_DISABLE;
        } else if (pick < 94u) {
            op.kind = I2C_OP_ENABLE;
        } else if (pick < 96u) {
            op.kind = I2C_OP_DISABLE_TOCTOU;
        } else if (pick < 97u) {
            op.kind = I2C_OP_REINIT;
        } else if (pick < 98u) {
            op.kind = I2C_OP_FINI_INIT;
        } else if (pick < 99u) {
            op.kind = I2C_OP_FINI_QUEUED;
        } else {
            op.kind = I2C_OP_INIT;
        }

        trace[s] = op;
        const char *err = exec_op(&op, true);
        if (err != NULL) {
            minimize_and_report(name, seed, num_inst, trace, s + 1, err);
            free(trace);
            return false;
        }
    }

    printf("PASS random %s seed=0x%08" PRIx32 " inst=%d steps=%zu\n",
           name, seed, num_inst, steps);
    free(trace);
    return true;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool directed_only = (argc == 2 && strcmp(argv[1], "--directed") == 0);
    bool ok = run_directed_tests();
    if (!directed_only) {
        ok &= run_random_suite("i2c_2inst_a", 0x51a7c0deu, 2, 30000);
        ok &= run_random_suite("i2c_2inst_b", 0x9e3779b9u, 2, 30000);
        ok &= run_random_suite("i2c_4inst_a", 0xc001d00du, 4, 30000);
        ok &= run_random_suite("i2c_4inst_b", 0x243f6a88u, 4, 30000);
    }
    printf("summary: total_ops=%" PRIu64 " req=%" PRIu64 " cpl=%" PRIu64 " err=%" PRIu64
           " late_stop=%" PRIu64 " cb_resub=%" PRIu64 " cb_dis=%" PRIu64
           " toctou=%" PRIu64 " queued_hits=%" PRIu64 " ok=%d\n",
           s_stat_total_ops, s_stat_kind[I2C_OP_REQUEST], s_stat_kind[I2C_OP_HW_CPL],
           s_stat_kind[I2C_OP_HW_ERR], s_stat_late_stop_hits, s_stat_cb_resub,
           s_stat_cb_disable, s_stat_toctou_hits, s_stat_queued_hits, ok ? 1 : 0);
    return ok ? 0 : 1;
}
