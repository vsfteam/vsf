#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_adc_t hal_proof_adc_t;
#define VSF_ADC_CFG_IMP_PREFIX hal_proof
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_ADC_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures irq_mask: \result.irq_mask == VSF_ADC_IRQ_ALL_BITS_MASK;
    ensures max_data_bits: \result.max_data_bits == 12;
    ensures channel_count: \result.channel_count == 4;
*/
vsf_adc_capability_t hal_proof_adc_capability(hal_proof_adc_t * adc);

/*@
    requires adc != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_adc_ctrl(hal_proof_adc_t * adc, vsf_adc_ctrl_t ctrl, void * param);

/*@
    requires adc_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_adc_get_configuration(hal_proof_adc_t *adc_ptr, vsf_adc_cfg_t *cfg_ptr);

/*@
    requires adc != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_return: \result == 0;
*/
vsf_adc_irq_mask_t hal_proof_adc_irq_clear(hal_proof_adc_t * adc, vsf_adc_irq_mask_t irq_mask);

#include "hal/driver/common/adc/adc_template.inc"
