#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_dac_t hal_proof_dac_t;
#define VSF_DAC_CFG_IMP_PREFIX hal_proof
#define VSF_DAC_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_DAC_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures irq_mask: \result.irq_mask == VSF_DAC_IRQ_ALL_BITS_MASK;
    ensures min_resolution_bits: \result.min_resolution_bits == 8;
    ensures max_resolution_bits: \result.max_resolution_bits == 12;
    ensures channel_count: \result.channel_count == 4;
*/
vsf_dac_capability_t hal_proof_dac_capability(hal_proof_dac_t * dac);

/*@
    requires dac != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_dac_ctrl(hal_proof_dac_t * dac, vsf_dac_ctrl_t ctrl, void * param);

/*@
    requires dac_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_dac_get_configuration(hal_proof_dac_t *dac_ptr, vsf_dac_cfg_t *cfg_ptr);

/*@
    requires dac != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_return: \result == 0;
*/
vsf_dac_irq_mask_t hal_proof_dac_irq_clear(hal_proof_dac_t * dac, vsf_dac_irq_mask_t irq_mask);

#include "hal/driver/common/dac/dac_template.inc"
