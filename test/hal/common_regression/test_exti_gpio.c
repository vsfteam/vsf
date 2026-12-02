#include "hal/driver/driver.h"
#include "hal/driver/common/gpio/exti_gpio.h"
#include <stdio.h>
#include <string.h>

typedef void (*vsf_test_hook_fn_t)(void);
extern vsf_test_hook_fn_t g_vsf_test_unprotect_hook;
extern bool g_vsf_test_irq_disabled;

#define MOCK_GPIO_PIN_COUNT 8

typedef struct mock_hw_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_cfg_t pin_cfg[MOCK_GPIO_PIN_COUNT];
    vsf_gpio_pin_mask_t dir_mask;
    vsf_gpio_exti_irq_cfg_t exti_cfg;
    vsf_gpio_pin_mask_t exti_en_mask;
    int exti_cfg_cnt;
    vsf_err_t next_exti_cfg_err;
    void (*on_get_pin_cfg)(struct mock_hw_gpio_t *hw, uint16_t pin_index);
    bool irq_disabled_on_get_cfg;
    bool irq_disabled_on_port_cfg;
} mock_hw_gpio_t;

static vsf_err_t hw_gpio_port_config_pins(vsf_gpio_t *p, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->irq_disabled_on_port_cfg = g_vsf_test_irq_disabled;
    for (int i = 0; i < MOCK_GPIO_PIN_COUNT; i++) {
        if (pin_mask & ((vsf_gpio_pin_mask_t)1 << i)) {
            m->pin_cfg[i] = *cfg;
            if ((cfg->mode & VSF_GPIO_MODE_ALL_BITS_MASK) & VSF_GPIO_OUTPUT_PUSH_PULL) {
                m->dir_mask |= ((vsf_gpio_pin_mask_t)1 << i);
            } else {
                m->dir_mask &= ~((vsf_gpio_pin_mask_t)1 << i);
            }
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t hw_gpio_get_pin_configuration(vsf_gpio_t *p, uint16_t pin_index, vsf_gpio_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->irq_disabled_on_get_cfg = g_vsf_test_irq_disabled;
    *cfg = m->pin_cfg[pin_index];
    if (m->on_get_pin_cfg != NULL) {
        m->on_get_pin_cfg(m, pin_index);
    }
    return VSF_ERR_NONE;
}

static void hw_gpio_set_direction(vsf_gpio_t *p, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t dir_mask)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->dir_mask = (m->dir_mask & ~pin_mask) | (dir_mask & pin_mask);
    for (int i = 0; i < MOCK_GPIO_PIN_COUNT; i++) {
        vsf_gpio_pin_mask_t bit = (vsf_gpio_pin_mask_t)1 << i;
        if (pin_mask & bit) {
            vsf_gpio_mode_t exti_bits = m->pin_cfg[i].mode & VSF_GPIO_EXTI_MODE_MASK;
            if (dir_mask & bit) {
                m->pin_cfg[i].mode = VSF_GPIO_OUTPUT_PUSH_PULL | exti_bits;
            } else {
                m->pin_cfg[i].mode = VSF_GPIO_INPUT | exti_bits;
            }
        }
    }
}

static vsf_gpio_pin_mask_t hw_gpio_get_direction(vsf_gpio_t *p, vsf_gpio_pin_mask_t pin_mask)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    return m->dir_mask & pin_mask;
}

static vsf_err_t hw_gpio_exti_irq_config(vsf_gpio_t *p, vsf_gpio_exti_irq_cfg_t *cfg)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->exti_cfg_cnt++;
    if (m->next_exti_cfg_err != VSF_ERR_NONE) {
        vsf_err_t err = m->next_exti_cfg_err;
        m->next_exti_cfg_err = VSF_ERR_NONE;
        return err;
    }
    m->exti_cfg = *cfg;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_gpio_exti_irq_enable(vsf_gpio_t *p, vsf_gpio_pin_mask_t pin_mask)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->exti_en_mask |= pin_mask;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_gpio_exti_irq_disable(vsf_gpio_t *p, vsf_gpio_pin_mask_t pin_mask)
{
    mock_hw_gpio_t *m = (mock_hw_gpio_t *)p;
    m->exti_en_mask &= ~pin_mask;
    return VSF_ERR_NONE;
}

static void hw_gpio_fire_exti(mock_hw_gpio_t *m, vsf_gpio_pin_mask_t pin_mask)
{
    if (m->exti_cfg.handler_fn != NULL) {
        m->exti_cfg.handler_fn(m->exti_cfg.target_ptr, &m->use_as__vsf_gpio_t, pin_mask);
    }
}

static const vsf_gpio_op_t s_hw_gpio_op = {
    .port_config_pins = hw_gpio_port_config_pins,
    .get_pin_configuration = hw_gpio_get_pin_configuration,
    .set_direction = hw_gpio_set_direction,
    .get_direction = hw_gpio_get_direction,
    .exti_irq_config = hw_gpio_exti_irq_config,
    .exti_irq_enable = hw_gpio_exti_irq_enable,
    .exti_irq_disable = hw_gpio_exti_irq_disable,
};

typedef struct exti_cb_ctx_t {
    int calls;
    void *last_target;
    vsf_gpio_pin_mask_t last_mask;
    bool irq_disabled_in_cb;
    int tag;
} exti_cb_ctx_t;

static void exti_handler_a(void *target, vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    (void)gpio_ptr;
    exti_cb_ctx_t *ctx = (exti_cb_ctx_t *)target;
    ctx->calls++;
    ctx->last_target = target;
    ctx->last_mask = pin_mask;
    ctx->irq_disabled_in_cb = g_vsf_test_irq_disabled;
}

static void exti_handler_b(void *target, vsf_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    (void)gpio_ptr;
    exti_cb_ctx_t *ctx = (exti_cb_ctx_t *)target;
    ctx->calls++;
    ctx->last_target = target;
    ctx->last_mask = pin_mask;
    ctx->irq_disabled_in_cb = g_vsf_test_irq_disabled;
}

static void setup_exti_gpio(mock_hw_gpio_t *hw, vsf_exti_gpio_t *exti,
                            vsf_gpio_irq_distributor_irq_t *irq_table)
{
    memset(hw, 0, sizeof(*hw));
    hw->use_as__vsf_gpio_t.op = &s_hw_gpio_op;
    memset(irq_table, 0, sizeof(vsf_gpio_irq_distributor_irq_t) * MOCK_GPIO_PIN_COUNT);
    memset(exti, 0, sizeof(*exti));
    exti->use_as__vsf_gpio_t.op = &vsf_exti_gpio_op;
    exti->distributor.gpio = &hw->use_as__vsf_gpio_t;
    exti->distributor.prio = vsf_arch_prio_invalid;
    exti->distributor.exti_irq = irq_table;
}

static int test_prio_partial_commit(void)
{
    mock_hw_gpio_t hw;
    vsf_exti_gpio_t exti;
    vsf_gpio_irq_distributor_irq_t irqs[MOCK_GPIO_PIN_COUNT];
    setup_exti_gpio(&hw, &exti, irqs);

    exti_cb_ctx_t ctx_a = { .tag = 1 }, ctx_b = { .tag = 2 };
    vsf_gpio_exti_irq_cfg_t cfg_a = {
        .handler_fn = exti_handler_a,
        .target_ptr = &ctx_a,
        .prio = (vsf_arch_prio_t)1,
    };
    vsf_gpio_exti_irq_cfg_t cfg_b = {
        .handler_fn = exti_handler_b,
        .target_ptr = &ctx_b,
        .prio = (vsf_arch_prio_t)2,
    };

    if (vsf_exti_gpio_config_pin(&exti, 1u << 0, &cfg_a) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL exti_gpio_prio_partial_commit: initial config failed\n");
        return 1;
    }

    vsf_err_t err = vsf_exti_gpio_config_pin(&exti, 1u << 0, &cfg_b);
    if (err != VSF_ERR_INVALID_PARAMETER) {
        fprintf(stderr, "FAIL exti_gpio_prio_partial_commit: expected INVALID_PARAMETER, got %d\n", (int)err);
        return 1;
    }

    hw_gpio_fire_exti(&hw, 1u << 0);
    if (ctx_a.calls != 1 || ctx_b.calls != 0) {
        fprintf(stderr, "FAIL exti_gpio_prio_partial_commit: mismatch config overwrote table (a=%d b=%d)\n",
                ctx_a.calls, ctx_b.calls);
        return 1;
    }

    setup_exti_gpio(&hw, &exti, irqs);
    memset(&ctx_a, 0, sizeof(ctx_a));
    hw.next_exti_cfg_err = VSF_ERR_FAIL;
    err = vsf_exti_gpio_config_pin(&exti, 1u << 0, &cfg_a);
    if (err != VSF_ERR_FAIL || exti.distributor.prio != vsf_arch_prio_invalid || irqs[0].handler_fn != NULL) {
        fprintf(stderr, "FAIL exti_gpio_prio_partial_commit[hw_err]: err=%d prio=%d fn=%p\n",
                (int)err, (int)exti.distributor.prio, (void *)irqs[0].handler_fn);
        return 1;
    }

    printf("PASS exti_gpio_prio_partial_commit\n");
    return 0;
}

static mock_hw_gpio_t *s_eg2_hw = NULL;
static int s_eg2_hook_cnt = 0;

static void eg2_unprotect_fire_hook(void)
{
    s_eg2_hook_cnt++;
    if (s_eg2_hw != NULL) {
        hw_gpio_fire_exti(s_eg2_hw, 1u << 0);
    }
}

static void eg2_unprotect_count_hook(void)
{
    s_eg2_hook_cnt++;
}

static int test_torn_pair(void)
{
    mock_hw_gpio_t hw;
    vsf_exti_gpio_t exti;
    vsf_gpio_irq_distributor_irq_t irqs[MOCK_GPIO_PIN_COUNT];
    setup_exti_gpio(&hw, &exti, irqs);

    exti_cb_ctx_t ctx_a = { .tag = 1 }, ctx_b = { .tag = 2 };
    vsf_gpio_exti_irq_cfg_t cfg_a = {
        .handler_fn = exti_handler_a,
        .target_ptr = &ctx_a,
        .prio = (vsf_arch_prio_t)1,
    };
    vsf_gpio_exti_irq_cfg_t cfg_b = {
        .handler_fn = exti_handler_b,
        .target_ptr = &ctx_b,
        .prio = (vsf_arch_prio_t)1,
    };

    vsf_exti_gpio_config_pin(&exti, 1u << 0, &cfg_a);

    s_eg2_hw = &hw;
    s_eg2_hook_cnt = 0;
    g_vsf_test_unprotect_hook = eg2_unprotect_fire_hook;
    vsf_exti_gpio_config_pin(&exti, 1u << 0, &cfg_b);
    g_vsf_test_unprotect_hook = NULL;
    s_eg2_hw = NULL;

    if (s_eg2_hook_cnt != 1 || ctx_b.calls != 1 || ctx_b.last_target != &ctx_b || ctx_a.calls != 0) {
        fprintf(stderr, "FAIL exti_gpio_torn_pair[write]: hook=%d a=%d b=%d target_ok=%d\n",
                s_eg2_hook_cnt, ctx_a.calls, ctx_b.calls, (int)(ctx_b.last_target == &ctx_b));
        return 1;
    }

    s_eg2_hook_cnt = 0;
    ctx_b.calls = 0;
    ctx_b.irq_disabled_in_cb = true;
    g_vsf_test_unprotect_hook = eg2_unprotect_count_hook;
    hw_gpio_fire_exti(&hw, 1u << 0);
    g_vsf_test_unprotect_hook = NULL;

    if (s_eg2_hook_cnt != 1 || ctx_b.calls != 1 || ctx_b.irq_disabled_in_cb) {
        fprintf(stderr, "FAIL exti_gpio_torn_pair[isr]: hook=%d b=%d irq_disabled_in_cb=%d\n",
                s_eg2_hook_cnt, ctx_b.calls, (int)ctx_b.irq_disabled_in_cb);
        return 1;
    }

    printf("PASS exti_gpio_torn_pair\n");
    return 0;
}

static vsf_exti_gpio_t *s_eg3_exti = NULL;
static void eg3_deferred_set_dir(void)
{
    if (s_eg3_exti != NULL) {
        vsf_exti_gpio_set_direction(s_eg3_exti, 1u << 0, 1u << 0);
    }
}

static void eg3_on_get_pin_cfg(mock_hw_gpio_t *hw, uint16_t pin_index)
{
    (void)hw;
    if (pin_index == 0) {
        if (!g_vsf_test_irq_disabled) {
            vsf_exti_gpio_set_direction(s_eg3_exti, 1u << 0, 1u << 0);
        } else {
            g_vsf_test_unprotect_hook = eg3_deferred_set_dir;
        }
    }
}

static int test_config_mode_rmw(void)
{
    mock_hw_gpio_t hw;
    vsf_exti_gpio_t exti;
    vsf_gpio_irq_distributor_irq_t irqs[MOCK_GPIO_PIN_COUNT];
    setup_exti_gpio(&hw, &exti, irqs);

    hw.pin_cfg[0].mode = VSF_GPIO_INPUT | VSF_GPIO_EXTI_MODE_NONE;
    hw.dir_mask = 0;
    s_eg3_exti = &exti;
    hw.on_get_pin_cfg = eg3_on_get_pin_cfg;

    vsf_err_t err = vsf_exti_gpio_config_mode(&exti, 1u << 0, VSF_GPIO_EXTI_MODE_RISING);
    g_vsf_test_unprotect_hook = NULL;
    s_eg3_exti = NULL;

    if (err != VSF_ERR_NONE
     || !hw.irq_disabled_on_get_cfg
     || !hw.irq_disabled_on_port_cfg
     || (hw.dir_mask & (1u << 0)) == 0
     || (hw.pin_cfg[0].mode & VSF_GPIO_EXTI_MODE_MASK) != VSF_GPIO_EXTI_MODE_RISING) {
        fprintf(stderr, "FAIL exti_gpio_config_mode_rmw: err=%d prot_get=%d prot_set=%d dir=0x%x mode=0x%x\n",
                (int)err, (int)hw.irq_disabled_on_get_cfg, (int)hw.irq_disabled_on_port_cfg,
                (unsigned)hw.dir_mask, (unsigned)hw.pin_cfg[0].mode);
        return 1;
    }

    printf("PASS exti_gpio_config_mode_rmw\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_prio_partial_commit() | test_torn_pair() | test_config_mode_rmw();
    }
    if (strcmp(argv[1], "prio_partial_commit") == 0) return test_prio_partial_commit();
    if (strcmp(argv[1], "torn_pair") == 0) return test_torn_pair();
    if (strcmp(argv[1], "config_mode_rmw") == 0) return test_config_mode_rmw();
    return 2;
}
