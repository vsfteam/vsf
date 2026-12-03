#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_remapped_dac_t {
    vsf_dac_t use_as__vsf_dac_t;
} vsf_remapped_dac_t;

#define VSF_DAC_CFG_IMP_PREFIX                          vsf_remapped
#define VSF_DAC_CFG_IMP_UPCASE_PREFIX                   VSF_REMAPPED
#define VSF_DAC_CFG_IMP_REMAP_PREFIX                    vsf
#define VSF_DAC_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/dac/dac_template.inc"

#ifdef VSF_DAC_CFG_IMP_REMAP_PREFIX
#   error "VSF_DAC_CFG_IMP_REMAP_PREFIX was not undefined after dac_template.inc"
#endif
#ifdef vsf_imp_dac_irq_clear
#   error "vsf_imp_dac_irq_clear was not undefined after dac_template.inc"
#endif

static int s_init_called = 0;
static vsf_dac_irq_mask_t s_cleared_mask = (vsf_dac_irq_mask_t)0;

static vsf_err_t mock_init(vsf_dac_t *dac_ptr, vsf_dac_cfg_t *cfg_ptr)
{
    (void)dac_ptr;
    (void)cfg_ptr;
    s_init_called++;
    return VSF_ERR_NONE;
}

static vsf_dac_irq_mask_t mock_irq_clear(vsf_dac_t *dac_ptr, vsf_dac_irq_mask_t irq_mask)
{
    (void)dac_ptr;
    s_cleared_mask = irq_mask;
    return irq_mask;
}

int main(void)
{
    vsf_dac_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = mock_init;
    op.irq_clear = mock_irq_clear;

    vsf_remapped_dac_t dev;
    vsf_dac_cfg_t cfg;
    memset(&dev, 0, sizeof(dev));
    memset(&cfg, 0, sizeof(cfg));
    dev.use_as__vsf_dac_t.op = &op;

    if (vsf_remapped_dac_init(&dev, &cfg) != VSF_ERR_NONE || s_init_called != 1) {
        fprintf(stderr, "FAIL dac_remap[init]: init_called=%d\n", s_init_called);
        return 1;
    }
    vsf_dac_irq_mask_t ret = vsf_remapped_dac_irq_clear(&dev, VSF_DAC_IRQ_MASK_CPL);
    if (ret != VSF_DAC_IRQ_MASK_CPL || s_cleared_mask != VSF_DAC_IRQ_MASK_CPL) {
        fprintf(stderr, "FAIL dac_remap[irq_clear]: ret=0x%x cleared=0x%x\n", (unsigned)ret, (unsigned)s_cleared_mask);
        return 1;
    }
    printf("PASS dac_remap\n");
    return 0;
}
