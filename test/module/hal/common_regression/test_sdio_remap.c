#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_remapped_sdio_t {
    vsf_sdio_t use_as__vsf_sdio_t;
} vsf_remapped_sdio_t;

#define VSF_SDIO_CFG_IMP_PREFIX                         vsf_remapped
#define VSF_SDIO_CFG_IMP_UPCASE_PREFIX                  VSF_REMAPPED
#define VSF_SDIO_CFG_IMP_REMAP_PREFIX                   vsf
#define VSF_SDIO_CFG_IMP_EXTERN_OP                      DISABLED
#include "hal/driver/common/sdio/sdio_template.inc"

#ifdef VSF_SDIO_CFG_IMP_REMAP_PREFIX
#   error "VSF_SDIO_CFG_IMP_REMAP_PREFIX was not undefined after sdio_template.inc"
#endif

static int s_clk_calls = 0;
static bool s_last_ddr = false;
static int s_req_calls = 0;
static int s_fini_calls = 0;

static void mock_fini(vsf_sdio_t *p) { (void)p; s_fini_calls++; }
static vsf_err_t mock_set_clock(vsf_sdio_t *p, uint32_t hz, bool is_ddr)
{
    (void)p; (void)hz;
    s_clk_calls++;
    s_last_ddr = is_ddr;
    return VSF_ERR_NONE;
}
static vsf_err_t mock_host_req(vsf_sdio_t *p, vsf_sdio_req_t *r)
{
    (void)p; (void)r;
    s_req_calls++;
    return VSF_ERR_NONE;
}

int main(void)
{
    vsf_sdio_op_t op;
    memset(&op, 0, sizeof(op));
    op.fini = mock_fini;
    op.set_clock = mock_set_clock;
    op.host_request = mock_host_req;

    vsf_remapped_sdio_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_sdio_t.op = &op;

    vsf_sdio_req_t req;
    memset(&req, 0, sizeof(req));

    vsf_remapped_sdio_set_clock(&dev, 25000000, true);
    vsf_remapped_sdio_host_request(&dev, &req);
    vsf_remapped_sdio_fini(&dev);

    if (s_clk_calls != 1 || !s_last_ddr || s_req_calls != 1 || s_fini_calls != 1) {
        fprintf(stderr, "FAIL sdio_remap: clk=%d ddr=%d req=%d fini=%d\n",
                s_clk_calls, (int)s_last_ddr, s_req_calls, s_fini_calls);
        return 1;
    }
    printf("PASS sdio_remap\n");
    return 0;
}
