/* @acsl-json {"unit": "analog_defaults_pwm", "description": "PWM template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_pwm_capability", "hal_proof_pwm_ctrl", "hal_proof_pwm_get_configuration", "hal_proof_pwm_irq_enable", "hal_proof_pwm_irq_disable", "hal_proof_pwm_irq_clear"], "provers": "qed,alt-ergo,z3", "timeout": 8} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_pwm_t hal_proof_pwm_t;
#define VSF_PWM_CFG_IMP_PREFIX hal_proof
#define VSF_PWM_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_PWM_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/pwm/pwm_template.inc */
#include "hal/driver/common/pwm/pwm_template.inc"
