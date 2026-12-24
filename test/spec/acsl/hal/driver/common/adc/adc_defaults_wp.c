/* @acsl-json {"unit": "analog_defaults_adc", "description": "ADC template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_adc_capability", "hal_proof_adc_ctrl", "hal_proof_adc_get_configuration", "hal_proof_adc_irq_clear"], "provers": "qed,alt-ergo,z3", "timeout": 8} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_adc_t hal_proof_adc_t;
#define VSF_ADC_CFG_IMP_PREFIX hal_proof
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_ADC_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/adc/adc_template.inc */
#include "hal/driver/common/adc/adc_template.inc"
