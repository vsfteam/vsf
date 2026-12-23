#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_adc_t hal_proof_adc_t;
#define VSF_ADC_CFG_IMP_PREFIX hal_proof
#define VSF_ADC_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_ADC_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/adc/adc_template.inc */
#include "hal/driver/common/adc/adc_template.inc"
