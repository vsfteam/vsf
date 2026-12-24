/* @acsl-json {"unit": "analog_defaults_timer", "description": "TIMER template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_timer_capability", "hal_proof_timer_get_configuration", "hal_proof_timer_get_counter", "hal_proof_timer_irq_clear", "hal_proof_timer_status", "hal_proof_timer_ctrl", "hal_proof_timer_set_counter", "hal_proof_timer_channel_config", "hal_proof_timer_channel_start", "hal_proof_timer_channel_stop", "hal_proof_timer_channel_request_start", "hal_proof_timer_channel_request_stop", "hal_proof_timer_channel_ctrl"], "provers": "qed,alt-ergo,z3", "timeout": 8, "mutants": [{"name": "default_timer_wrong_bitlen", "file": "source/hal/driver/common/timer/timer_template.inc", "old": "#       define VSF_TIMER_CFG_CAPABILITY_TIMER_BITLEN    32", "new": "#       define VSF_TIMER_CFG_CAPABILITY_TIMER_BITLEN    31"}]} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_timer_t hal_proof_timer_t;
#define VSF_TIMER_CFG_IMP_PREFIX hal_proof
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_TIMER_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/timer/timer_template.inc */
#include "hal/driver/common/timer/timer_template.inc"
