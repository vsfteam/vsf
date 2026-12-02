#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct vsf_mockstub_eth_t {
    vsf_eth_t use_as__vsf_eth_t;
} vsf_mockstub_eth_t;

#define VSF_ETH_CFG_IMP_PREFIX                          vsf_mockstub
#define VSF_ETH_CFG_IMP_UPCASE_PREFIX                   VSF_MOCKSTUB
#define VSF_ETH_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_ETH_CFG_REIMPLEMENT_API_GET_CONFIGURATION   DISABLED
#define VSF_ETH_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/eth/eth_template.inc"

static int test_default_stubs(void)
{
    vsf_mockstub_eth_t dev;
    vsf_eth_cfg_t cfg;
    memset(&dev, 0, sizeof(dev));
    memset(&cfg, 0, sizeof(cfg));

    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_eth_get_configuration(&dev, &cfg);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL eth_default_stubs[get_configuration]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockstub_eth_irq_clear(&dev, VSF_ETH_IRQ_MASK_TX_COMPLETE);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 1) {
        fprintf(stderr, "FAIL eth_default_stubs[irq_clear]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    printf("PASS eth_default_stubs\n");
    return 0;
}

static int s_op_called = 0;
static vsf_err_t dummy_init(vsf_eth_t *e, vsf_eth_cfg_t *c) { (void)e; (void)c; s_op_called++; return VSF_ERR_NONE; }
static vsf_err_t dummy_send(vsf_eth_t *e, vsf_eth_send_buf_desc_t *b) { (void)e; (void)b; s_op_called++; return VSF_ERR_NONE; }
static vsf_err_t dummy_phy_read(vsf_eth_t *e, uint16_t a, uint32_t *v) { (void)e; (void)a; (void)v; s_op_called++; return VSF_ERR_NONE; }
static vsf_err_t dummy_phy_link(vsf_eth_t *e, vsf_eth_phy_mode_t *m) { (void)e; (void)m; s_op_called++; return VSF_ERR_NONE; }

static int test_common_null_asserts(void)
{
    vsf_eth_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = dummy_init;
    op.send_request = dummy_send;
    op.phy_read_reg = dummy_phy_read;
    op.phy_get_link_status = dummy_phy_link;

    vsf_eth_t dev;
    dev.op = &op;
    s_op_called = 0;
    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_eth_init(&dev, NULL);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL eth_common_null_asserts[init cfg=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_eth_send_request(&dev, NULL);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL eth_common_null_asserts[send buf=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_eth_phy_read_reg(&dev, 0, NULL);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL eth_common_null_asserts[phy_read value=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_eth_phy_get_link_status(&dev, NULL);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL eth_common_null_asserts[phy_link mode=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_catch_assert = false;
    printf("PASS eth_common_null_asserts\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_default_stubs() | test_common_null_asserts();
    }
    if (strcmp(argv[1], "default_stubs") == 0) return test_default_stubs();
    if (strcmp(argv[1], "common_null_asserts") == 0) return test_common_null_asserts();
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
