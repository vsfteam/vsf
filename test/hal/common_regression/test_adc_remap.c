#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_remapped_adc_t {
    vsf_adc_t use_as__vsf_adc_t;
} vsf_remapped_adc_t;

#define VSF_ADC_CFG_IMP_PREFIX                          vsf_remapped
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX                   VSF_REMAPPED
#define VSF_ADC_CFG_IMP_REMAP_PREFIX                    vsf
#define VSF_ADC_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/adc/adc_template.inc"

#ifdef vsf_imp_adc_ctrl
#   error "vsf_imp_adc_ctrl was not undefined after adc_template.inc"
#endif
#ifdef vsf_imp_adc_irq_clear
#   error "vsf_imp_adc_irq_clear was not undefined after adc_template.inc"
#endif
#ifdef vsf_remap_adc_irq_clear
#   error "vsf_remap_adc_irq_clear was not undefined after adc_template.inc"
#endif

static vsf_adc_irq_mask_t s_cleared_mask = (vsf_adc_irq_mask_t)0;
static vsf_adc_irq_mask_t mock_irq_clear(vsf_adc_t *adc_ptr, vsf_adc_irq_mask_t irq_mask)
{
    (void)adc_ptr;
    s_cleared_mask = irq_mask;
    return irq_mask;
}

int main(void)
{
    vsf_adc_op_t op;
    memset(&op, 0, sizeof(op));
    op.irq_clear = mock_irq_clear;

    vsf_remapped_adc_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_adc_t.op = &op;

    vsf_adc_irq_mask_t ret = vsf_remapped_adc_irq_clear(&dev, VSF_ADC_IRQ_MASK_CPL);
    if (ret != VSF_ADC_IRQ_MASK_CPL || s_cleared_mask != VSF_ADC_IRQ_MASK_CPL) {
        fprintf(stderr, "FAIL adc_remap: ret=0x%x cleared=0x%x\n", (unsigned)ret, (unsigned)s_cleared_mask);
        return 1;
    }
    printf("PASS adc_remap\n");
    return 0;
}
