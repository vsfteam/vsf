#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__) && !defined(__VSF_HAL_SHOW_VENDOR_INFO__)
#ifndef __STHAL_TEST_DRIVER_H__
#define __STHAL_TEST_DRIVER_H__

#if VSF_HAL_USE_EXTI == ENABLED
#include "hal/driver/common/template/vsf_template_exti.h"
#endif

#if VSF_HAL_USE_TIMER == ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_TYPE_IRQ_MASK     ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_TYPE_CHANNEL_CTRL ENABLED
typedef enum vsf_timer_irq_mask_t {
    VSF_TIMER_IRQ_MASK_OVERFLOW    = (0x01 << 0),
    VSF_TIMER_IRQ_MASK_REQUEST_CPL = (0x01 << 1),
#define VSF_TIMER_IRQ_MASK_REQUEST_CPL VSF_TIMER_IRQ_MASK_REQUEST_CPL
} vsf_timer_irq_mask_t;
typedef enum vsf_timer_channel_ctrl_t {
    __VSF_TIMER_CHANNEL_CTRL_DUMMY              = 0,
    VSF_TIMER_CHANNEL_CTRL_OUTPUT_CAPTURE_CLEAR = (0x01 << 0),
#define VSF_TIMER_CHANNEL_CTRL_OUTPUT_CAPTURE_CLEAR                            \
    VSF_TIMER_CHANNEL_CTRL_OUTPUT_CAPTURE_CLEAR
    VSF_TIMER_CHANNEL_CTRL_READ_CAPTURE_VALUE   = (0x01 << 1),
#define VSF_TIMER_CHANNEL_CTRL_READ_CAPTURE_VALUE                              \
    VSF_TIMER_CHANNEL_CTRL_READ_CAPTURE_VALUE
} vsf_timer_channel_ctrl_t;
#endif

#endif
#endif
