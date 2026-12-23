#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_usbd_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(__EXPR)                                                      \
    do {                                                                        \
        if (!(__EXPR)) {                                                        \
            vsf_usbd_unit_assert_fail(#__EXPR, __FILE__, __LINE__);             \
        }                                                                       \
    } while (0)

#define VSF_USB_ASSERT(__EXPR)                  VSF_ASSERT(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               VSF_ASSERT(__EXPR)
#define VSF_SERVICE_ASSERT(__EXPR)              VSF_ASSERT(__EXPR)
#define VSF_SCSI_ASSERT(__EXPR)                 VSF_ASSERT(__EXPR)
#define VSF_AV_ASSERT(__EXPR)                   VSF_ASSERT(__EXPR)

/* Kernel & EDA */
#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

/* Stream */
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL        interrupt

/* USB Device & Classes */
#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_CFG_AUTOSETUP                  ENABLED
#define VSF_USBD_CFG_USE_EDA                    ENABLED
#define VSF_USBD_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USBD_CFG_HW_PRIORITY                vsf_arch_prio_0
#define VSF_USBD_CFG_STREAM_EN                  ENABLED
#define VSF_USBD_USE_CDC                        ENABLED
#define VSF_USBD_USE_CDCACM                     ENABLED
#define VSF_USBD_USE_DFU                        ENABLED
#define VSF_USBD_USE_MSC                        ENABLED
#define VSF_USBD_USE_HID                        ENABLED
#define VSF_USBD_USE_UVC                        ENABLED
#define VSF_USBD_UVC_CFG_TRACE_EN               DISABLED
#define VSF_USBD_USE_UAC                        ENABLED
#define VSF_USBD_UAC_CFG_TRACE_EN               DISABLED
#define VSF_USBD_UAC_CFG_UAC1_EN                ENABLED
#define VSF_USBD_UAC_CFG_UAC2_EN                ENABLED

/* Dependencies */
#define VSF_USE_SCSI                            ENABLED
#define VSF_USE_AUDIO                           ENABLED
#define VSF_USE_VIDEO                           ENABLED
#define VSF_AUDIO_USE_PLAYBACK                  DISABLED
#define VSF_AUDIO_USE_CAPTURE                   DISABLED

/* HAL */
#define VSF_HAL_USE_USBD                        DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_EXTI                        DISABLED
#define VSF_HAL_USE_PM                          DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_I2S                         DISABLED
#define VSF_HAL_USE_TIMER                       DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_DAC                         DISABLED
#define VSF_HAL_USE_DMA                         DISABLED
#define VSF_HAL_USE_ETH                         DISABLED
#define VSF_HAL_USE_WDT                         DISABLED
#define VSF_HAL_USE_RTC                         DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_PWM                         DISABLED
#define VSF_HAL_USE_SDIO                        DISABLED
#define VSF_HAL_USE_FB                          DISABLED
#define VSF_HAL_USE_RNG                         DISABLED

#endif
