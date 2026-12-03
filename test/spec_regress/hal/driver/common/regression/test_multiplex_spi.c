#include "hal/driver/driver.h"
#include "hal/driver/common/spi/multiplex_spi.h"
#include <stdio.h>
#include <string.h>

typedef struct mock_hw_spi_t {
    vsf_spi_t use_as__vsf_spi_t;
    vsf_spi_cfg_t cfg;
    vsf_spi_irq_mask_t irq_en;
    bool req_active;
    bool clear_irq_on_init;
    vsf_err_t next_cancel_err;
    int req_started_cnt;
    void *last_out;
    uint_fast32_t last_cnt;
    uint8_t cs_active_mask;
} mock_hw_spi_t;

static vsf_err_t hw_spi_init(vsf_spi_t *s, vsf_spi_cfg_t *cfg)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    m->cfg = *cfg;
    if (m->clear_irq_on_init) {
        m->irq_en = 0;
    }
    return VSF_ERR_NONE;
}
static void hw_spi_fini(vsf_spi_t *s) { (void)s; }
static fsm_rt_t hw_spi_enable(vsf_spi_t *s) { (void)s; return fsm_rt_cpl; }
static fsm_rt_t hw_spi_disable(vsf_spi_t *s) { (void)s; return fsm_rt_cpl; }
static void hw_spi_irq_enable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_hw_spi_t *)s)->irq_en |= mask;
}
static void hw_spi_irq_disable(vsf_spi_t *s, vsf_spi_irq_mask_t mask)
{
    ((mock_hw_spi_t *)s)->irq_en &= ~mask;
}
static vsf_spi_status_t hw_spi_status(vsf_spi_t *s)
{
    vsf_spi_status_t st = { 0 };
    st.is_busy = ((mock_hw_spi_t *)s)->req_active;
    return st;
}
static vsf_spi_capability_t hw_spi_capability(vsf_spi_t *s)
{
    (void)s;
    vsf_spi_capability_t cap = { 0 };
    cap.irq_mask = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL;
    cap.cs_count = 4;
    return cap;
}
static vsf_err_t hw_spi_cs_active(vsf_spi_t *s, uint_fast8_t idx)
{
    ((mock_hw_spi_t *)s)->cs_active_mask |= (uint8_t)(1u << idx);
    return VSF_ERR_NONE;
}
static vsf_err_t hw_spi_cs_inactive(vsf_spi_t *s, uint_fast8_t idx)
{
    ((mock_hw_spi_t *)s)->cs_active_mask &= (uint8_t)~(1u << idx);
    return VSF_ERR_NONE;
}
static vsf_err_t hw_spi_req(vsf_spi_t *s, void *out_buf, void *in_buf, uint_fast32_t cnt)
{
    (void)in_buf;
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    m->req_active = true;
    m->req_started_cnt++;
    m->last_out = out_buf;
    m->last_cnt = cnt;
    return VSF_ERR_NONE;
}
static vsf_err_t hw_spi_cancel(vsf_spi_t *s)
{
    mock_hw_spi_t *m = (mock_hw_spi_t *)s;
    if (m->next_cancel_err != VSF_ERR_NONE) {
        vsf_err_t e = m->next_cancel_err;
        m->next_cancel_err = VSF_ERR_NONE;
        return e;
    }
    m->req_active = false;
    return VSF_ERR_NONE;
}
static void hw_spi_fire_cpl(mock_hw_spi_t *m)
{
    if (!m->req_active) {
        return;
    }
    m->req_active = false;
    vsf_spi_irq_mask_t active = m->irq_en & VSF_SPI_IRQ_MASK_CPL;
    if (active && m->cfg.isr.handler_fn) {
        m->cfg.isr.handler_fn(m->cfg.isr.target_ptr, (vsf_spi_t *)m, active);
    }
}

static const vsf_spi_op_t s_hw_spi_op = {
    .init = hw_spi_init,
    .fini = hw_spi_fini,
    .enable = hw_spi_enable,
    .disable = hw_spi_disable,
    .irq_enable = hw_spi_irq_enable,
    .irq_disable = hw_spi_irq_disable,
    .status = hw_spi_status,
    .capability = hw_spi_capability,
    .cs_active = hw_spi_cs_active,
    .cs_inactive = hw_spi_cs_inactive,
    .request_transfer = hw_spi_req,
    .cancel_transfer = hw_spi_cancel,
};

static int s_cb_cnt[2];
static void user_cb(void *target, vsf_spi_t *spi_ptr, vsf_spi_irq_mask_t mask)
{
    (void)spi_ptr;
    int id = *(int *)target;
    if (mask & VSF_SPI_IRQ_MASK_CPL) {
        s_cb_cnt[id]++;
    }
}

static void setup_mspi(mock_hw_spi_t *hw, vsf_multiplex_spi_info_t *info,
                       vsf_multiplex_spi_t *v0, vsf_multiplex_spi_t *v1,
                       vsf_spi_mode_t cs_mode)
{
    static int ids[2] = { 0, 1 };
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_spi_t.op = &s_hw_spi_op;
    memset(info, 0, sizeof(*info));
    info->spi = &hw->use_as__vsf_spi_t;
    memset(v0, 0, sizeof(*v0));
    memset(v1, 0, sizeof(*v1));
    v0->spi_info_ptr = info;
    v0->cs_index = 0;
    v1->spi_info_ptr = info;
    v1->cs_index = 1;
    s_cb_cnt[0] = s_cb_cnt[1] = 0;

    vsf_spi_cfg_t cfg0 = { .mode = VSF_SPI_MASTER | cs_mode, .isr = { user_cb, &ids[0] } };
    vsf_spi_cfg_t cfg1 = { .mode = VSF_SPI_MASTER | cs_mode, .isr = { user_cb, &ids[1] } };
    vsf_multiplex_spi_init(v0, &cfg0);
    vsf_multiplex_spi_init(v1, &cfg1);
    vsf_multiplex_spi_enable(v0);
    vsf_multiplex_spi_enable(v1);
}

static int test_irq_disable_shared(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);

    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);
    vsf_multiplex_spi_irq_disable(&v1, VSF_SPI_IRQ_MASK_CPL);

    hw_spi_fire_cpl(&hw);
    if (s_cb_cnt[0] != 1 || hw.req_started_cnt != 2) {
        fprintf(stderr, "FAIL mspi_irq_disable_shared: v0_cb=%d req_started=%d hw_irq_en=0x%x (expected 1, 2)\n",
                s_cb_cnt[0], hw.req_started_cnt, (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS mspi_irq_disable_shared\n");
    return 0;
}

static int test_cs_inactive_non_holder(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_SOFTWARE_MODE);

    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_cs_active(&v0, 0);
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_cs_active(&v1, 0);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);

    int started_before = hw.req_started_cnt;
    vsf_multiplex_spi_cs_inactive(&v1, 0);
    if (hw.req_started_cnt != started_before || hw.last_out != b0) {
        fprintf(stderr, "FAIL mspi_cs_inactive_non_holder: non-holder v1 hijacked queue (started %d->%d, last_out=%p vs b0=%p)\n",
                started_before, hw.req_started_cnt, hw.last_out, (void *)b0);
        return 1;
    }
    printf("PASS mspi_cs_inactive_non_holder\n");
    return 0;
}

static int test_cancel_queued(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);

    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);
    vsf_multiplex_spi_cancel_transfer(&v1);

    hw_spi_fire_cpl(&hw);
    if (hw.req_started_cnt != 1) {
        fprintf(stderr, "FAIL mspi_cancel_queued: cancelled waiter v1 still started on HW (req_started=%d, expected 1)\n",
                hw.req_started_cnt);
        return 1;
    }
    if (vsf_multiplex_spi_status(&v1).is_busy) {
        fprintf(stderr, "FAIL mspi_cancel_queued: cancelled waiter v1 still reports is_busy=1\n");
        return 1;
    }
    printf("PASS mspi_cancel_queued\n");
    return 0;
}

static int test_issue2_no_user_cpl(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);

    hw_spi_fire_cpl(&hw);
    if (hw.req_started_cnt != 2 || vsf_multiplex_spi_status(&v0).is_busy) {
        fprintf(stderr, "FAIL mspi_issue2_no_user_cpl: req_started=%d hw_irq_en=0x%x (expected 2)\n",
                hw.req_started_cnt, (unsigned)hw.irq_en);
        return 1;
    }
    printf("PASS mspi_issue2_no_user_cpl\n");
    return 0;
}

static int test_auto_cs_repeat(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);
    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    if (hw.cs_active_mask != (1u << 0)) {
        fprintf(stderr, "FAIL mspi_auto_cs_repeat: 1st transfer cs_mask=0x%x expected=0x1\n",
                (unsigned)hw.cs_active_mask);
        return 1;
    }
    hw_spi_fire_cpl(&hw);
    if (hw.cs_active_mask != 0) {
        fprintf(stderr, "FAIL mspi_auto_cs_repeat: post-cpl cs_mask=0x%x expected=0x0\n",
                (unsigned)hw.cs_active_mask);
        return 1;
    }

    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    if (hw.cs_active_mask != (1u << 0)) {
        fprintf(stderr, "FAIL mspi_auto_cs_repeat: 2nd transfer cs_mask=0x%x expected=0x1\n",
                (unsigned)hw.cs_active_mask);
        return 1;
    }
    hw_spi_fire_cpl(&hw);
    printf("PASS mspi_auto_cs_repeat\n");
    return 0;
}

static int test_cancel_head_advances(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);
    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);

    hw.next_cancel_err = VSF_ERR_FAIL;
    vsf_err_t fail_rc = vsf_multiplex_spi_cancel_transfer(&v0);
    if (fail_rc == VSF_ERR_NONE || !hw.req_active || hw.last_out != b0 || hw.cs_active_mask != (1u << 0)) {
        fprintf(stderr, "FAIL mspi_cancel_head_advances: failed HW cancel altered state (rc=%d active=%d cs=0x%x)\n",
                (int)fail_rc, (int)hw.req_active, (unsigned)hw.cs_active_mask);
        return 1;
    }

    vsf_spi_isr_handler_t *old_isr = hw.cfg.isr.handler_fn;
    void *old_target = hw.cfg.isr.target_ptr;

    vsf_err_t ok_rc = vsf_multiplex_spi_cancel_transfer(&v0);
    if (ok_rc != VSF_ERR_NONE || !hw.req_active || hw.last_out != b1
    ||  hw.cs_active_mask != (1u << 1) || s_cb_cnt[0] != 0
    ||  vsf_multiplex_spi_status(&v0).is_busy) {
        fprintf(stderr, "FAIL mspi_cancel_head_advances: rc=%d active=%d last_out=%p(b1=%p) cs=0x%x cb0=%d busy0=%u\n",
                (int)ok_rc, (int)hw.req_active, hw.last_out, (void *)b1,
                (unsigned)hw.cs_active_mask, s_cb_cnt[0], (unsigned)vsf_multiplex_spi_status(&v0).is_busy);
        return 1;
    }

    old_isr(old_target, &hw.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
    if (s_cb_cnt[0] != 0 || !hw.req_active || hw.cs_active_mask != (1u << 1)) {
        fprintf(stderr, "FAIL mspi_cancel_head_advances: stale CPL from cancelled v0 corrupted v1 (cb0=%d active=%d cs=0x%x)\n",
                s_cb_cnt[0], (int)hw.req_active, (unsigned)hw.cs_active_mask);
        return 1;
    }

    hw_spi_fire_cpl(&hw);
    if (s_cb_cnt[1] != 1 || hw.req_active || hw.cs_active_mask != 0) {
        fprintf(stderr, "FAIL mspi_cancel_head_advances: waiter v1 did not finish cleanly (cb1=%d active=%d cs=0x%x)\n",
                s_cb_cnt[1], (int)hw.req_active, (unsigned)hw.cs_active_mask);
        return 1;
    }

    old_isr(old_target, &hw.use_as__vsf_spi_t, VSF_SPI_IRQ_MASK_CPL);
    if (s_cb_cnt[0] != 0) {
        fprintf(stderr, "FAIL mspi_cancel_head_advances: idle stale CPL notified cancelled v0 (cb0=%d)\n", s_cb_cnt[0]);
        return 1;
    }

    printf("PASS mspi_cancel_head_advances\n");
    return 0;
}

static int test_cs_inactive_non_holder_preserves_cs(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_SOFTWARE_MODE);
    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_cs_active(&v0, 0);
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_cs_active(&v1, 0);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);

    vsf_err_t err = vsf_multiplex_spi_cs_inactive(&v1, 0);
    if (err == VSF_ERR_NONE) {
        fprintf(stderr, "FAIL mspi_cs_inactive_non_holder_preserves_cs: expected VSF_ERR_FAIL\n");
        return 1;
    }

    hw_spi_fire_cpl(&hw);
    vsf_multiplex_spi_cs_inactive(&v0, 0);
    if (!hw.req_active || hw.last_out != b1 || hw.cs_active_mask != (1u << 1)) {
        fprintf(stderr, "FAIL mspi_cs_inactive_non_holder_preserves_cs: v1 started with cs_mask=0x%x expected=0x2\n",
                (unsigned)hw.cs_active_mask);
        return 1;
    }
    hw_spi_fire_cpl(&hw);
    vsf_multiplex_spi_cs_inactive(&v1, 0);
    printf("PASS mspi_cs_inactive_non_holder_preserves_cs\n");
    return 0;
}

static int test_reconf_init_clears_irq(void)
{
    mock_hw_spi_t hw;
    vsf_multiplex_spi_info_t info;
    vsf_multiplex_spi_t v0, v1;
    setup_mspi(&hw, &info, &v0, &v1, VSF_SPI_CS_HARDWARE_MODE);
    hw.clear_irq_on_init = true;

    vsf_multiplex_spi_irq_enable(&v0, VSF_SPI_IRQ_MASK_CPL);
    vsf_multiplex_spi_irq_enable(&v1, VSF_SPI_IRQ_MASK_CPL);

    uint8_t b0[2] = { 1, 2 }, b1[2] = { 3, 4 };
    vsf_multiplex_spi_request_transfer(&v0, b0, NULL, 2);
    vsf_multiplex_spi_request_transfer(&v1, b1, NULL, 2);
    hw_spi_fire_cpl(&hw);

    if ((hw.irq_en & VSF_SPI_IRQ_MASK_CPL) == 0) {
        fprintf(stderr, "FAIL mspi_reconf_init_clears_irq: after reconf to v1 hw.irq_en=0x%x lacks CPL\n",
                (unsigned)hw.irq_en);
        return 1;
    }
    hw_spi_fire_cpl(&hw);
    if (s_cb_cnt[1] != 1) {
        fprintf(stderr, "FAIL mspi_reconf_init_clears_irq: v1 cb_cnt=%d expected=1\n", s_cb_cnt[1]);
        return 1;
    }
    printf("PASS mspi_reconf_init_clears_irq\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_irq_disable_shared() | test_cs_inactive_non_holder() | test_cancel_queued()
             | test_issue2_no_user_cpl() | test_auto_cs_repeat() | test_cancel_head_advances()
             | test_cs_inactive_non_holder_preserves_cs() | test_reconf_init_clears_irq();
    }
    if (strcmp(argv[1], "irq_disable_shared") == 0) return test_irq_disable_shared();
    if (strcmp(argv[1], "cs_inactive_non_holder") == 0) return test_cs_inactive_non_holder();
    if (strcmp(argv[1], "cancel_queued") == 0) return test_cancel_queued();
    if (strcmp(argv[1], "issue2_no_user_cpl") == 0) return test_issue2_no_user_cpl();
    if (strcmp(argv[1], "auto_cs_repeat") == 0) return test_auto_cs_repeat();
    if (strcmp(argv[1], "cancel_head_advances") == 0) return test_cancel_head_advances();
    if (strcmp(argv[1], "cs_inactive_non_holder_preserves_cs") == 0) return test_cs_inactive_non_holder_preserves_cs();
    if (strcmp(argv[1], "reconf_init_clears_irq") == 0) return test_reconf_init_clears_irq();
    return 2;
}
