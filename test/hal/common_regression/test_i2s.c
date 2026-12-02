#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct vsf_mockstub_i2s_t {
    vsf_i2s_t use_as__vsf_i2s_t;
} vsf_mockstub_i2s_t;

#define VSF_I2S_CFG_IMP_PREFIX                              vsf_mockstub
#define VSF_I2S_CFG_IMP_UPCASE_PREFIX                       VSF_MOCKSTUB
#define VSF_I2S_CFG_REIMPLEMENT_API_CAPABILITY              DISABLED
#define VSF_I2S_CFG_REIMPLEMENT_API_GET_CONFIGURATION       DISABLED
#define VSF_I2S_CFG_REIMPLEMENT_API_TX_GET_CONFIGURATION    DISABLED
#define VSF_I2S_CFG_REIMPLEMENT_API_RX_GET_CONFIGURATION    DISABLED
#define VSF_I2S_CFG_REIMPLEMENT_API_CTRL                    DISABLED
#define VSF_I2S_CFG_IMP_EXTERN_OP                           DISABLED
#include "hal/driver/common/i2s/i2s_template.inc"

static int s_fini_called = 0;
static void mock_i2s_fini(vsf_i2s_t *i2s_ptr)
{
    (void)i2s_ptr;
    s_fini_called++;
}

static int test_counts_and_fini(void)
{
    if (VSF_I2S_MODE_COUNT != 2 ||
        VSF_I2S_DATA_BITLEN_COUNT != 3 ||
        VSF_I2S_FRAME_BITLEN_COUNT != 3 ||
        VSF_I2S_STANDARD_COUNT != 3) {
        fprintf(stderr, "FAIL i2s_counts_and_fini[counts]: mode=%d data=%d frame=%d std=%d\n",
                (int)VSF_I2S_MODE_COUNT, (int)VSF_I2S_DATA_BITLEN_COUNT,
                (int)VSF_I2S_FRAME_BITLEN_COUNT, (int)VSF_I2S_STANDARD_COUNT);
        return 1;
    }

    vsf_i2s_op_t op;
    memset(&op, 0, sizeof(op));
    op.fini = mock_i2s_fini;

    vsf_i2s_t dev;
    dev.op = &op;
    s_fini_called = 0;
    vsf_i2s_fini(&dev);
    if (s_fini_called != 1) {
        fprintf(stderr, "FAIL i2s_counts_and_fini[fini]: fini_called=%d\n", s_fini_called);
        return 1;
    }

    printf("PASS i2s_counts_and_fini\n");
    return 0;
}

static int test_default_stubs(void)
{
    vsf_mockstub_i2s_t dev;
    vsf_i2s_cfg_t cfg;
    memset(&dev, 0, sizeof(dev));
    memset(&cfg, 0, sizeof(cfg));

    vsf_i2s_capability_t cap = vsf_mockstub_i2s_capability(&dev);
    if (!cap.i2s_capability.is_src_supported || !cap.i2s_capability.is_dbuffer_supported) {
        fprintf(stderr, "FAIL i2s_default_stubs[capability]\n");
        return 1;
    }

    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_i2s_tx_get_configuration(&dev, &cfg);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL i2s_default_stubs[tx_get_configuration]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_i2s_rx_get_configuration(&dev, &cfg);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL i2s_default_stubs[rx_get_configuration]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_i2s_ctrl(&dev, (vsf_i2s_ctrl_t)0, NULL);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 1) {
        fprintf(stderr, "FAIL i2s_default_stubs[ctrl]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    printf("PASS i2s_default_stubs\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_counts_and_fini() | test_default_stubs();
    }
    if (strcmp(argv[1], "counts_and_fini") == 0) {
        return test_counts_and_fini();
    }
    if (strcmp(argv[1], "default_stubs") == 0) {
        return test_default_stubs();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
