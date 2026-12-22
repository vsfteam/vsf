#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define VSF_ARCH_HEADER                             "vsf_doxygen_arch_stub.h"
#define VSF_DRIVER_HEADER                           "vsf_usr_cfg.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                  VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_OS_CFG_PRIORITY_NUM                     4
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED

/* Kernel */
#define VSF_USE_KERNEL                              ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM              ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT               ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_MSG_QUEUE            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD               ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SIMPLE_FSM       ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                ENABLED

/* Service */
#define VSF_USE_SIMPLE_STREAM                       ENABLED
#define VSF_USE_STREAM                              DISABLED
#define VSF_USE_POOL                                ENABLED
#define VSF_POOL_CFG_STATISTIC_MODE                 ENABLED
#define VSF_POOL_CFG_FEED_ON_HEAP                   ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT            ENABLED
#define VSF_USE_DYNARR                              ENABLED
#define VSF_USE_DYNSTACK                            ENABLED
#define VSF_USE_FIFO                                ENABLED
#define VSF_USE_JSON                                ENABLED
#define VSF_USE_LOADER                              ENABLED
#define VSF_USE_TRACE                               ENABLED
#define VSF_USE_HEAP                                ENABLED
#define VSF_USE_DISTBUS                             ENABLED

/* HAL */
#define VSF_HAL_USE_GPIO                            ENABLED
#define VSF_HAL_USE_EXTI                            ENABLED
#define VSF_HAL_USE_ADC                             ENABLED
#define VSF_HAL_USE_DAC                             ENABLED
#define VSF_HAL_USE_DMA                             ENABLED
#define VSF_HAL_USE_FLASH                           ENABLED
#define VSF_HAL_USE_I2C                             ENABLED
#define VSF_HAL_USE_I2S                             ENABLED
#define VSF_HAL_USE_PM                              ENABLED
#define VSF_HAL_USE_PWM                             ENABLED
#define VSF_HAL_USE_RNG                             ENABLED
#define VSF_HAL_USE_RTC                             ENABLED
#define VSF_HAL_USE_SDIO                            ENABLED
#define VSF_HAL_USE_SPI                             ENABLED
#define VSF_HAL_USE_TIMER                           ENABLED
#define VSF_HAL_USE_USART                           ENABLED
#define VSF_HAL_USE_USBH                            ENABLED
#define VSF_HAL_USE_USBD                            ENABLED
#define VSF_HAL_USE_WDT                             ENABLED
#define VSF_HAL_USE_ETH                             ENABLED
#define VSF_HAL_USE_FB                              ENABLED
#define VSF_HAL_USE_FIFO2REQ_SPI                    ENABLED
#define VSF_HAL_USE_GPIO_I2C                        ENABLED
#define VSF_HAL_USE_MERGER_REQUEST_I2C              ENABLED
#define VSF_HAL_USE_MULTIPLEX_CS_SPI                ENABLED
#define VSF_HAL_USE_MULTIPLEX_I2C                   ENABLED
#define VSF_HAL_USE_MULTIPLEX_RNG                   ENABLED

/* Component */
#define VSF_USE_CRYPTO                              ENABLED
#define VSF_USE_MAL                                 ENABLED
#define VSF_USE_SCSI                                ENABLED
#define VSF_USE_FS                                  ENABLED
#define VSF_USE_AUDIO                               ENABLED
#define VSF_USE_INPUT                               ENABLED
#define VSF_USE_UI                                  ENABLED
#define VSF_USE_TCPIP                               ENABLED
#define VSF_USE_WIFI                                ENABLED
#define VSF_USE_USB_DEVICE                          ENABLED
#define VSF_USE_USB_DEVICE_USE_CDC                  ENABLED
#define VSF_USE_USB_DEVICE_USE_CDCACM               ENABLED
#define VSF_USE_USB_DEVICE_USE_HID                  ENABLED
#define VSF_USE_USB_DEVICE_USE_MSC                  ENABLED
#define VSF_USE_USB_DEVICE_USE_UAC                  ENABLED
#define VSF_USE_USB_DEVICE_USE_UVC                  ENABLED
#define VSF_USE_USB_DEVICE_USE_ECM                  ENABLED
#define VSF_USE_USB_DEVICE_USE_NCM                  ENABLED
#define VSF_USE_USB_DEVICE_USE_DFU                  ENABLED
#define VSF_USE_USB_DEVICE_USE_WEBUSB               ENABLED
#define VSF_USE_USB_HOST                            ENABLED
#define VSF_USE_USB_HOST_USE_HUB                    ENABLED
#define VSF_USE_USB_HOST_USE_HID                    ENABLED
#define VSF_USE_USB_HOST_USE_MSC                    ENABLED
#define VSF_USE_USB_HOST_USE_CDC                    ENABLED
#define VSF_USE_USB_HOST_USE_ECM                    ENABLED
#define VSF_USE_USB_HOST_USE_UAC                    ENABLED
#define VSF_USE_USB_HOST_USE_DS4                    ENABLED
#define VSF_USE_USB_HOST_USE_NSPRO                  ENABLED
#define VSF_USE_USB_HOST_USE_XB360                  ENABLED
#define VSF_USE_USB_HOST_USE_XB1                    ENABLED
#define VSF_USE_USB_HOST_USE_LIBUSB                 ENABLED
#define VSF_USE_USB_HOST_USE_BTHCI                  ENABLED

#endif
