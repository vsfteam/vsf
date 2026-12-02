#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct mock_pwm_t {
    vsf_pwm_t use_as__vsf_pwm_t;
    uint32_t freq;
    int fini_cnt;
    int set_cnt;
    uint8_t last_ch;
    uint32_t last_period;
    uint32_t last_pulse;
} mock_pwm_t;

static void mock_pwm_fini(vsf_pwm_t *pwm_ptr)
{
    mock_pwm_t *m = (mock_pwm_t *)pwm_ptr;
    m->fini_cnt++;
}

static uint32_t mock_pwm_get_freq(vsf_pwm_t *pwm_ptr)
{
    mock_pwm_t *m = (mock_pwm_t *)pwm_ptr;
    return m->freq;
}

static vsf_err_t mock_pwm_set(vsf_pwm_t *pwm_ptr, uint8_t channel, uint32_t period, uint32_t pulse)
{
    mock_pwm_t *m = (mock_pwm_t *)pwm_ptr;
    m->set_cnt++;
    m->last_ch = channel;
    m->last_period = period;
    m->last_pulse = pulse;
    return VSF_ERR_NONE;
}

static int test_fini_assert(void)
{
    vsf_pwm_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = NULL;
    op.fini = mock_pwm_fini;

    mock_pwm_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_pwm_t.op = &op;

    g_vsf_test_assert_count = 0;
    g_vsf_test_last_assert_expr = NULL;
    g_vsf_test_catch_assert = true;

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_pwm_fini(&dev.use_as__vsf_pwm_t);
    }
    g_vsf_test_catch_assert = false;

    if (g_vsf_test_assert_count != 0 || dev.fini_cnt != 1) {
        fprintf(stderr, "FAIL pwm_fini_assert: asserts=%d expr=%s fini_cnt=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                dev.fini_cnt);
        return 1;
    }
    printf("PASS pwm_fini_assert\n");
    return 0;
}

static int test_unit_conv(void)
{
    vsf_pwm_op_t op;
    memset(&op, 0, sizeof(op));
    op.get_freq = mock_pwm_get_freq;
    op.set = mock_pwm_set;

    mock_pwm_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_pwm_t.op = &op;
    dev.freq = 100000000u;

    if (vsf_pwm_set_ns(&dev.use_as__vsf_pwm_t, 1, 1000u, 250u) != VSF_ERR_NONE ||
        dev.last_ch != 1 || dev.last_period != 100u || dev.last_pulse != 25u) {
        fprintf(stderr, "FAIL pwm_set_unit_conv[ns@100MHz]: ch=%u period=%u pulse=%u (want 100/25)\n",
                dev.last_ch, dev.last_period, dev.last_pulse);
        return 1;
    }

    if (vsf_pwm_set_us(&dev.use_as__vsf_pwm_t, 2, 10u, 3u) != VSF_ERR_NONE ||
        dev.last_ch != 2 || dev.last_period != 1000u || dev.last_pulse != 300u) {
        fprintf(stderr, "FAIL pwm_set_unit_conv[us@100MHz]: ch=%u period=%u pulse=%u (want 1000/300)\n",
                dev.last_ch, dev.last_period, dev.last_pulse);
        return 1;
    }

    if (vsf_pwm_set_ms(&dev.use_as__vsf_pwm_t, 3, 2u, 1u) != VSF_ERR_NONE ||
        dev.last_ch != 3 || dev.last_period != 200000u || dev.last_pulse != 100000u) {
        fprintf(stderr, "FAIL pwm_set_unit_conv[ms@100MHz]: ch=%u period=%u pulse=%u (want 200000/100000)\n",
                dev.last_ch, dev.last_period, dev.last_pulse);
        return 1;
    }

    dev.freq = 10000u;
    if (vsf_pwm_set_ms(&dev.use_as__vsf_pwm_t, 0, 20u, 5u) != VSF_ERR_NONE ||
        dev.last_ch != 0 || dev.last_period != 200u || dev.last_pulse != 50u) {
        fprintf(stderr, "FAIL pwm_set_unit_conv[ms@10kHz]: ch=%u period=%u pulse=%u (want 200/50)\n",
                dev.last_ch, dev.last_period, dev.last_pulse);
        return 1;
    }

    printf("PASS pwm_set_unit_conv\n");
    return 0;
}

static int test_zero_freq(void)
{
    vsf_pwm_op_t op;
    memset(&op, 0, sizeof(op));
    op.get_freq = mock_pwm_get_freq;
    op.set = mock_pwm_set;

    mock_pwm_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_pwm_t.op = &op;
    dev.freq = 0u;

    vsf_err_t e1 = vsf_pwm_set_ns(&dev.use_as__vsf_pwm_t, 0, 1000u, 500u);
    vsf_err_t e2 = vsf_pwm_set_us(&dev.use_as__vsf_pwm_t, 0, 10u, 5u);
    vsf_err_t e3 = vsf_pwm_set_ms(&dev.use_as__vsf_pwm_t, 0, 2u, 1u);

    if (e1 == VSF_ERR_NONE || e2 == VSF_ERR_NONE || e3 == VSF_ERR_NONE || dev.set_cnt != 0) {
        fprintf(stderr, "FAIL pwm_set_zero_freq: errs=(%d,%d,%d) set_cnt=%d\n",
                (int)e1, (int)e2, (int)e3, dev.set_cnt);
        return 1;
    }
    printf("PASS pwm_set_zero_freq\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_fini_assert() | test_unit_conv() | test_zero_freq();
    }
    if (strcmp(argv[1], "fini_assert") == 0) {
        return test_fini_assert();
    }
    if (strcmp(argv[1], "unit_conv") == 0) {
        return test_unit_conv();
    }
    if (strcmp(argv[1], "zero_freq") == 0) {
        return test_zero_freq();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
