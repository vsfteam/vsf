#include "hal/driver/driver.h"
#include "hal/driver/common/pwm/timer_to_pwm.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

#ifndef VSF_TIMER_CHANNEL_MODE_PWM
#   define VSF_TIMER_CHANNEL_MODE_PWM ((vsf_timer_channel_mode_t)(0x01 << 0))
#endif

typedef struct mock_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
    vsf_timer_cfg_t cfg;
    vsf_timer_irq_mask_t enabled_irq;
    vsf_timer_irq_mask_t pending_irq;
    int init_cnt;
    int irq_enable_cnt;
    int irq_disable_cnt;
    int irq_clear_cnt;
} mock_timer_t;

static vsf_err_t mock_timer_init(vsf_timer_t *timer_ptr, vsf_timer_cfg_t *cfg_ptr)
{
    mock_timer_t *t = (mock_timer_t *)timer_ptr;
    t->cfg = *cfg_ptr;
    t->init_cnt++;
    return VSF_ERR_NONE;
}

static void mock_timer_fini(vsf_timer_t *timer_ptr)
{
    (void)timer_ptr;
}

static void mock_timer_irq_enable(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    mock_timer_t *t = (mock_timer_t *)timer_ptr;
    t->enabled_irq |= irq_mask;
    t->irq_enable_cnt++;
}

static void mock_timer_irq_disable(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    mock_timer_t *t = (mock_timer_t *)timer_ptr;
    t->enabled_irq &= ~irq_mask;
    t->irq_disable_cnt++;
}

static vsf_timer_irq_mask_t mock_timer_irq_clear(vsf_timer_t *timer_ptr, vsf_timer_irq_mask_t irq_mask)
{
    mock_timer_t *t = (mock_timer_t *)timer_ptr;
    vsf_timer_irq_mask_t prev = t->pending_irq & irq_mask;
    t->pending_irq &= ~irq_mask;
    t->irq_clear_cnt++;
    return prev;
}

static vsf_err_t mock_timer_set_period(vsf_timer_t *timer_ptr, uint32_t period)
{
    (void)timer_ptr;
    (void)period;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_timer_channel_config(vsf_timer_t *timer_ptr, uint8_t ch, vsf_timer_channel_cfg_t *cfg_ptr)
{
    (void)timer_ptr;
    (void)ch;
    (void)cfg_ptr;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_timer_channel_start(vsf_timer_t *timer_ptr, uint8_t ch)
{
    (void)timer_ptr;
    (void)ch;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_timer_channel_stop(vsf_timer_t *timer_ptr, uint8_t ch)
{
    (void)timer_ptr;
    (void)ch;
    return VSF_ERR_NONE;
}

static const vsf_timer_op_t s_mock_timer_op = {
    .init           = mock_timer_init,
    .fini           = mock_timer_fini,
    .irq_enable     = mock_timer_irq_enable,
    .irq_disable    = mock_timer_irq_disable,
    .irq_clear      = mock_timer_irq_clear,
    .set_period     = mock_timer_set_period,
    .channel_config = mock_timer_channel_config,
    .channel_start  = mock_timer_channel_start,
    .channel_stop   = mock_timer_channel_stop,
};

static mock_timer_t s_mock_timer0 = {
    .use_as__vsf_timer_t = { .op = &s_mock_timer_op },
};

#define VSF_HW_PWM_MASK                         0x01
#define VSF_PWM_CFG_IMP_EXTERN_OP               DISABLED
#define VSF_PWM_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    vsf_hw_pwm_t vsf_hw_pwm##__IDX = {                                          \
        .timer = &s_mock_timer0.use_as__vsf_timer_t,                            \
        __HAL_OP                                                                \
    };
#include "hal/driver/common/pwm/timer_to_pwm.inc"

typedef struct pwm_cb_ctx_t {
    int count;
    void *last_target;
    vsf_pwm_t *last_pwm;
    vsf_pwm_irq_mask_t last_mask;
} pwm_cb_ctx_t;

static void on_pwm_wrap_isr(void *target_ptr, vsf_pwm_t *pwm_ptr, vsf_pwm_irq_mask_t irq_mask)
{
    pwm_cb_ctx_t *ctx = (pwm_cb_ctx_t *)target_ptr;
    ctx->count++;
    ctx->last_target = target_ptr;
    ctx->last_pwm = pwm_ptr;
    ctx->last_mask = irq_mask;
}

int main(void)
{
    pwm_cb_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));

    vsf_pwm_cfg_t cfg = {
        .min_freq = 1000000u,
        .isr = {
            .handler_fn = on_pwm_wrap_isr,
            .target_ptr = &ctx,
            .prio = (vsf_arch_prio_t)2,
        },
    };

    vsf_pwm_t *pwm = (vsf_pwm_t *)&vsf_hw_pwm0;
    if (vsf_pwm_init(pwm, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL pwm_timer_to_pwm_isr: init failed\n");
        return 1;
    }

    if (s_mock_timer0.cfg.isr.handler_fn == NULL ||
        s_mock_timer0.cfg.isr.prio != (vsf_arch_prio_t)2) {
        fprintf(stderr, "FAIL pwm_timer_to_pwm_isr: timer_cfg.isr dropped (handler=%p prio=%d)\n",
                (void *)s_mock_timer0.cfg.isr.handler_fn, (int)s_mock_timer0.cfg.isr.prio);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    g_vsf_test_last_assert_expr = NULL;
    g_vsf_test_catch_assert = true;

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_pwm_irq_enable(pwm, VSF_PWM_IRQ_MASK_WRAP);
    }
    if (g_vsf_test_assert_count != 0 || !(s_mock_timer0.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW)) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL pwm_timer_to_pwm_isr[irq_enable]: asserts=%d expr=%s enabled=0x%x\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                (unsigned)s_mock_timer0.enabled_irq);
        return 1;
    }

    s_mock_timer0.cfg.isr.handler_fn(s_mock_timer0.cfg.isr.target_ptr,
                                     &s_mock_timer0.use_as__vsf_timer_t,
                                     VSF_TIMER_IRQ_MASK_OVERFLOW);
    if (ctx.count != 1 || ctx.last_target != &ctx || ctx.last_pwm != pwm ||
        ctx.last_mask != VSF_PWM_IRQ_MASK_WRAP) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL pwm_timer_to_pwm_isr[dispatch]: cnt=%d mask=0x%x pwm_match=%d\n",
                ctx.count, (unsigned)ctx.last_mask, ctx.last_pwm == pwm);
        return 1;
    }

    s_mock_timer0.pending_irq = VSF_TIMER_IRQ_MASK_OVERFLOW;
    vsf_pwm_irq_mask_t cleared = (vsf_pwm_irq_mask_t)0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        cleared = vsf_pwm_irq_clear(pwm, VSF_PWM_IRQ_MASK_WRAP);
        vsf_pwm_irq_disable(pwm, VSF_PWM_IRQ_MASK_WRAP);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 0 || cleared != VSF_PWM_IRQ_MASK_WRAP ||
        (s_mock_timer0.enabled_irq & VSF_TIMER_IRQ_MASK_OVERFLOW) != 0) {
        fprintf(stderr, "FAIL pwm_timer_to_pwm_isr[clear/disable]: asserts=%d cleared=0x%x enabled=0x%x\n",
                g_vsf_test_assert_count, (unsigned)cleared, (unsigned)s_mock_timer0.enabled_irq);
        return 1;
    }

    printf("PASS pwm_timer_to_pwm_isr\n");
    return 0;
}
