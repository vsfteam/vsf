#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_mockcap_wdt_t {
    vsf_wdt_t use_as__vsf_wdt_t;
} vsf_mockcap_wdt_t;

#define VSF_WDT_CFG_IMP_PREFIX                          vsf_mockcap
#define VSF_WDT_CFG_IMP_UPCASE_PREFIX                   VSF_MOCKCAP
#define VSF_WDT_CFG_REIMPLEMENT_API_CAPABILITY          DISABLED
#define VSF_WDT_CFG_CAPABILITY_SUPPORT_RESET_CPU        0
#define VSF_WDT_CFG_CAPABILITY_SUPPORT_MIN_TIMEOUT      1
#define VSF_WDT_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_WDT_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#define VSF_WDT_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/wdt/wdt_template.inc"

typedef struct mock_wdt_t {
    vsf_wdt_t use_as__vsf_wdt_t;
    uint8_t support_disable;
    int disable_cnt;
} mock_wdt_t;

static vsf_wdt_capability_t mock_wdt_capability(vsf_wdt_t *wdt_ptr)
{
    mock_wdt_t *m = (mock_wdt_t *)wdt_ptr;
    vsf_wdt_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.support_disable = m->support_disable;
    return cap;
}

static fsm_rt_t mock_wdt_disable(vsf_wdt_t *wdt_ptr)
{
    mock_wdt_t *m = (mock_wdt_t *)wdt_ptr;
    m->disable_cnt++;
    return fsm_rt_cpl;
}

static int test_disable_no_cap(void)
{
    vsf_wdt_op_t op;
    memset(&op, 0, sizeof(op));
    op.capability = mock_wdt_capability;
    op.disable = mock_wdt_disable;

    mock_wdt_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_wdt_t.op = &op;
    dev.support_disable = 0;

    fsm_rt_t rt = vsf_wdt_disable(&dev.use_as__vsf_wdt_t);
    if (rt != fsm_rt_err || dev.disable_cnt != 0) {
        fprintf(stderr, "FAIL wdt_disable_no_cap: rt=%d disable_cnt=%d (want fsm_rt_err/%d, cnt=0)\n",
                (int)rt, dev.disable_cnt, (int)fsm_rt_err);
        return 1;
    }

    dev.support_disable = 1;
    rt = vsf_wdt_disable(&dev.use_as__vsf_wdt_t);
    if (rt != fsm_rt_cpl || dev.disable_cnt != 1) {
        fprintf(stderr, "FAIL wdt_disable_no_cap[cap=1]: rt=%d disable_cnt=%d\n",
                (int)rt, dev.disable_cnt);
        return 1;
    }

    printf("PASS wdt_disable_no_cap\n");
    return 0;
}

static int test_cap_macros(void)
{
    vsf_mockcap_wdt_t dev;
    memset(&dev, 0, sizeof(dev));

    vsf_wdt_capability_t cap = vsf_mockcap_wdt_capability(&dev);
    if (cap.support_reset_cpu != 0 || cap.support_min_timeout != 1) {
        fprintf(stderr, "FAIL wdt_template_cap_macros: support_reset_cpu=%u (want 0) support_min_timeout=%u (want 1)\n",
                (unsigned)cap.support_reset_cpu, (unsigned)cap.support_min_timeout);
        return 1;
    }

    printf("PASS wdt_template_cap_macros\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_disable_no_cap() | test_cap_macros();
    }
    if (strcmp(argv[1], "disable_no_cap") == 0) {
        return test_disable_no_cap();
    }
    if (strcmp(argv[1], "cap_macros") == 0) {
        return test_cap_macros();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
