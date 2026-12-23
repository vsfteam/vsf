#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_timer_t hal_proof_timer_t;
#define VSF_TIMER_CFG_IMP_PREFIX hal_proof
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_TIMER_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures irq_mask: \result.irq_mask == VSF_TIMER_IRQ_MASK_OVERFLOW;
    ensures timer_bitlen: \result.timer_bitlen == 32;
    ensures support_pwm: \result.support_pwm == 0;
    ensures channel_cnt: \result.channel_cnt == 0;
*/
vsf_timer_capability_t hal_proof_timer_capability(hal_proof_timer_t * timer_ptr);

/*@
    requires timer_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_get_configuration(hal_proof_timer_t * timer_ptr, vsf_timer_cfg_t * cfg_ptr);

/*@
    requires timer_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_return: \result == 0;
*/
uint32_t hal_proof_timer_get_counter(hal_proof_timer_t * timer_ptr);

/*@
    requires timer_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_return: \result == 0;
*/
vsf_timer_irq_mask_t hal_proof_timer_irq_clear(hal_proof_timer_t * timer_ptr, vsf_timer_irq_mask_t irq_mask);

/*@
    requires timer_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures zero_status: \result.value == 0;
*/
vsf_timer_status_t hal_proof_timer_status(hal_proof_timer_t * timer_ptr);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_ctrl(hal_proof_timer_t *timer_ptr, vsf_timer_ctrl_t ctrl, void *param);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_set_counter(hal_proof_timer_t * timer_ptr, uint32_t value, vsf_timer_set_counter_mode_t mode);

/*@
    requires timer_ptr != \null;
    requires cfg_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_config(hal_proof_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_cfg_t * cfg_ptr);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_start(hal_proof_timer_t *timer_ptr, uint8_t channel);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_stop(hal_proof_timer_t *timer_ptr, uint8_t channel);

/*@
    requires timer_ptr != \null;
    requires request_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_request_start(hal_proof_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_request_t * request_ptr);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_request_stop(hal_proof_timer_t * timer_ptr, uint8_t channel);

/*@
    requires timer_ptr != \null;
    assigns \nothing;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_timer_channel_ctrl(hal_proof_timer_t * timer_ptr, uint8_t channel, vsf_timer_channel_ctrl_t ctrl, void * param);

#include "hal/driver/common/timer/timer_template.inc"
