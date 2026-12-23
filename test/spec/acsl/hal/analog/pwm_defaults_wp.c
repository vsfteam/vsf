#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_pwm_t hal_proof_pwm_t;
#define VSF_PWM_CFG_IMP_PREFIX hal_proof
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_PWM_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures min_freq: \result.min_freq == 1000;
    ensures max_freq: \result.max_freq == 10000000;
*/
vsf_pwm_capability_t hal_proof_pwm_capability(hal_proof_pwm_t * pwm_ptr);

/*@
    requires pwm_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_pwm_ctrl(hal_proof_pwm_t * pwm_ptr, vsf_pwm_ctrl_t ctrl, void * param);

/*@
    requires pwm_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_pwm_get_configuration(hal_proof_pwm_t * pwm_ptr, vsf_pwm_cfg_t * cfg_ptr);

/*@
    requires pwm_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
*/
void hal_proof_pwm_irq_enable(hal_proof_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires pwm_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
*/
void hal_proof_pwm_irq_disable(hal_proof_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

/*@
    requires pwm_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_return: \result == 0;
*/
vsf_pwm_irq_mask_t hal_proof_pwm_irq_clear(hal_proof_pwm_t * pwm_ptr, vsf_pwm_irq_mask_t irq_mask);

#include "hal/driver/common/pwm/pwm_template.inc"
