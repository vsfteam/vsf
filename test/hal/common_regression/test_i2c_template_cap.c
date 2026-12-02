#include "hal/driver/driver.h"
#include <stdio.h>

typedef struct vsf_mockcap_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
} vsf_mockcap_i2c_t;

#define VSF_I2C_CFG_IMP_PREFIX                      vsf_mockcap
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX               VSF_MOCKCAP
#define VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY      DISABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_CTRL            ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_IRQ_CLEAR       ENABLED
#define VSF_I2C_CFG_IMP_EXTERN_OP                   DISABLED
#include "hal/driver/common/i2c/i2c_template.inc"

int main(void)
{
    vsf_mockcap_i2c_t dev = { 0 };
    vsf_i2c_capability_t cap = vsf_mockcap_i2c_capability(&dev);
    if (!cap.support_no_stop) {
        fprintf(stderr, "FAIL i2c_template_cap: support_no_stop=%u\n", (unsigned)cap.support_no_stop);
        return 1;
    }
    printf("PASS i2c_template_cap (support_no_stop=%u)\n", (unsigned)cap.support_no_stop);
    return 0;
}
