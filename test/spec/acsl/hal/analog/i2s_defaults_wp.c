#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_i2s_t hal_proof_i2s_t;
#define VSF_I2S_CFG_IMP_PREFIX hal_proof
#define VSF_I2S_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_I2S_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures i2s_capability_is_src_supported: \result.i2s_capability.is_src_supported == 1;
    ensures i2s_capability_is_dbuffer_supported: \result.i2s_capability.is_dbuffer_supported == 1;
*/
vsf_i2s_capability_t hal_proof_i2s_capability(hal_proof_i2s_t * i2s_ptr);

/*@
    requires i2s_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_i2s_ctrl(hal_proof_i2s_t * i2s_ptr, vsf_i2s_ctrl_t ctrl, void * param);

/*@
    requires i2s_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_i2s_get_configuration(hal_proof_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires i2s_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_i2s_tx_get_configuration(hal_proof_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

/*@
    requires i2s_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_i2s_rx_get_configuration(hal_proof_i2s_t * i2s_ptr, vsf_i2s_cfg_t * cfg_ptr);

#include "hal/driver/common/i2s/i2s_template.inc"
