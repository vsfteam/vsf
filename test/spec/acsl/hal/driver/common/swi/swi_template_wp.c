#define VSF_ACSL_COUNT_ASSERTS 1
#define VSF_DRIVER_HEADER "swi_wp_driver.h"

/*@ ghost extern unsigned int vsf_acsl_nvic_irq_enabled; */
/*@ ghost extern unsigned int vsf_acsl_nvic_irq_pending; */
/*@ ghost extern unsigned int vsf_acsl_nvic_irq_priority; */
/*@ ghost extern unsigned int vsf_acsl_swi_cb_calls; */

/*@ requires vsf_acsl_swi_cb_calls < 255;
    assigns vsf_acsl_swi_cb_calls;
    ensures vsf_acsl_swi_cb_calls == \old(vsf_acsl_swi_cb_calls) + 1;
*/
void vsf_acsl_swi_user_cb(void *p);

#include "hal/driver/common/swi/arm/vsf_swi_template.inc"
