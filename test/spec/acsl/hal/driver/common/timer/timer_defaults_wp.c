#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_timer_t hal_proof_timer_t;
#define VSF_TIMER_CFG_IMP_PREFIX hal_proof
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_TIMER_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/timer/timer_template.inc */
#include "hal/driver/common/timer/timer_template.inc"
