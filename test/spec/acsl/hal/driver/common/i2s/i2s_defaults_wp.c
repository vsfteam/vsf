/* @acsl-json {"unit": "analog_defaults_i2s", "description": "I2S template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_i2s_capability", "hal_proof_i2s_ctrl", "hal_proof_i2s_get_configuration", "hal_proof_i2s_tx_get_configuration", "hal_proof_i2s_rx_get_configuration"], "provers": "qed,alt-ergo,z3", "timeout": 8} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_i2s_t hal_proof_i2s_t;
#define VSF_I2S_CFG_IMP_PREFIX hal_proof
#define VSF_I2S_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_I2S_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/i2s/i2s_template.inc */
#include "hal/driver/common/i2s/i2s_template.inc"
