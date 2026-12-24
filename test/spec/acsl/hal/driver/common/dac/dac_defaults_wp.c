/* @acsl-json {"unit": "analog_defaults_dac", "description": "DAC template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_dac_capability", "hal_proof_dac_ctrl", "hal_proof_dac_get_configuration", "hal_proof_dac_irq_clear"], "provers": "qed,alt-ergo,z3", "timeout": 8} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_dac_t hal_proof_dac_t;
#define VSF_DAC_CFG_IMP_PREFIX hal_proof
#define VSF_DAC_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_DAC_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/dac/dac_template.inc */
#include "hal/driver/common/dac/dac_template.inc"
