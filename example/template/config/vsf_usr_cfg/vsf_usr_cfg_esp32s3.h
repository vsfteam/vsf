/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/


//! \note User Level Application Configuration

#ifndef __VSF_USR_CFG_ESP32S3_H__
#define __VSF_USR_CFG_ESP32S3_H__

/*============================ INCLUDES ======================================*/
/*============================ MACROS ========================================*/

#define VSF_ARCH_RTOS_CFG_BASE_PRIORITY                 2
// VSF_ARCH_RTOS_CFG_STACK_DEPTH is in unit VSF_ARCH_RTOS_STACK_T
#define VSF_ARCH_RTOS_CFG_STACK_DEPTH                   1024
// VSF_ARCH_RTOS_CFG_MAIN_STACK_DEPTH is in unit VSF_ARCH_RTOS_STACK_T
#define VSF_ARCH_RTOS_CFG_MAIN_STACK_DEPTH              4096

#define VSF_SYSTIMER_FREQ                               (0ul)
#define VSF_OS_CFG_PRIORITY_NUM                         3
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_OS_CFG_MAIN_MODE                            VSF_OS_CFG_MAIN_MODE_IDLE
// VSF_OS_CFG_MAIN_STACK_SIZE is used only in VSF_OS_CFG_MAIN_MODE_THREAD mode,
//  but no harm in other modes
#   define VSF_OS_CFG_MAIN_STACK_SIZE                   4096
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED

extern void vsf_assert(int expression);
#define VSF_ASSERT(__EXPR)                              vsf_assert((int)(__EXPR))
#define VSF_HAL_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

// Application configure
#define APP_USE_LINUX_DEMO                              DISABLED
#   define APP_USE_LINUX_LIBUSB_DEMO                    DISABLED
#   define APP_USE_LINUX_MOUNT_DEMO                     DISABLED
#define APP_USE_USBH_DEMO                               DISABLED
#define APP_USE_USBD_DEMO                               ENABLED
#   define APP_USE_USBD_CDC_DEMO                        DISABLED
#   define APP_USE_USBD_CDC_NCM_DEMO                    ENABLED
#   define APP_USE_USBD_MSC_DEMO                        DISABLED
#   define APP_USE_USBD_UVC_DEMO                        DISABLED
#   define APP_USE_USBD_UAC_DEMO                        DISABLED
#define APP_USE_SCSI_DEMO                               DISABLED
#define APP_USE_AUDIO_DEMO                              DISABLED
#define APP_USE_SDL2_DEMO                               DISABLED
#define APP_USE_TGUI_DEMO                               DISABLED
#define APP_USE_CPP_DEMO                                DISABLED
#define APP_USE_HAL_DEMO                                DISABLED
#define APP_USE_AWTK_DEMO                               DISABLED
#define APP_USE_NNOM_DEMO                               DISABLED
#define APP_USE_LVGL_DEMO                               DISABLED
#define APP_USE_BTSTACK_DEMO                            DISABLED
#define APP_USE_VSFVM_DEMO                              DISABLED
#define APP_USE_VSFIP_DEMO                              DISABLED
#define APP_USE_LWIP_DEMO                               DISABLED

// component configure
#define VSF_USE_HEAP                                    ENABLED
#   define __VSF_I_KNOW_POOL_CFG_FEED_ON_HEAP_WILL_INCREASE_INTERRUPT_LATENCY__
#   define VSF_HEAP_CFG_PROTECT_LEVEL                   interrupt

#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_FIFO                                    ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED

#define VSF_USE_VIDEO                                   DISABLED
#define VSF_USE_AUDIO                                   DISABLED
#define VSF_USE_INPUT                                   DISABLED
#define VSF_USE_MAL                                     DISABLED
#define VSF_USE_SCSI                                    DISABLED
#define VSF_USE_FS                                      DISABLED

#define VSF_USE_TCPIP                                   ENABLED
#define VSF_USE_LWIP                                    DISABLED

// VSF Wi-Fi Core
#define VSF_USE_WIFI                                    ENABLED
#   define VSF_WIFI_USE_RT28XX                          DISABLED
#   define VSF_WIFI_USE_MT76                            DISABLED
#   define VSF_WIFI_USE_AIC8800D                        DISABLED
#   define VSF_WIFI_USE_WPA                             DISABLED
#   define VSF_WIFI_CFG_KEEPALIVE_PERIOD_MS             0
#   define VSF_WIFI_CFG_AUTO_RECONNECT                  DISABLED

// Wi-Fi STA credentials (override via -D or local untracked config)
#ifndef VSF_CDC_NCM_WIFI_SSID
#   define VSF_CDC_NCM_WIFI_SSID                        ""
#endif
#ifndef VSF_CDC_NCM_WIFI_PASSWORD
#   define VSF_CDC_NCM_WIFI_PASSWORD                    ""
#endif
#ifndef APP_CFG_WIFI_SSID
#   define APP_CFG_WIFI_SSID                            VSF_CDC_NCM_WIFI_SSID
#endif
#ifndef APP_CFG_WIFI_PASSWORD
#   define APP_CFG_WIFI_PASSWORD                        VSF_CDC_NCM_WIFI_PASSWORD
#endif

// HAL (USBD HAL + systimer/heap/debug_stream from Espressif common)
#define VSF_HAL_USE_USB                                 ENABLED
#define VSF_HAL_USE_USBD                                ENABLED
#define VSF_HAL_USE_GPIO                                DISABLED
#define VSF_HAL_USE_EXTI                                DISABLED
#define VSF_HAL_USE_USART                               DISABLED
#define VSF_HAL_USE_SPI                                 DISABLED
#define VSF_HAL_USE_I2C                                 DISABLED
#define VSF_HAL_USE_FLASH                               DISABLED
#define VSF_HAL_USE_TIMER                               DISABLED
#define VSF_HAL_USE_PWM                                 DISABLED
#define VSF_HAL_USE_WDT                                 DISABLED
#define VSF_HAL_USE_RTC                                 DISABLED
#define VSF_HAL_USE_ADC                                 DISABLED
#define VSF_HAL_USE_DAC                                 DISABLED
#define VSF_HAL_USE_RNG                                 DISABLED
#define VSF_HAL_USE_DEBUG_STREAM                        ENABLED

#if APP_USE_USBD_DEMO == ENABLED
#   define VSF_USE_USB_DEVICE                           ENABLED
#       define VSF_USBD_CFG_RAW_MODE                    DISABLED
#       define VSF_USBD_CFG_AUTOSETUP                   ENABLED
#       define VSF_USBD_CFG_USE_EDA                     ENABLED
#       define VSF_USBD_CFG_STREAM_EN                   ENABLED
#       define VSF_USBD_CFG_EDA_PRIORITY                vsf_prio_0
#       define VSF_USBD_CFG_HW_PRIORITY                 vsf_arch_prio_0
#       define VSF_USBD_USE_DCD_DWCOTG                  ENABLED
#       define VSF_USBD_CFG_DRV_LV0_OO
#       define VSF_USBD_CFG_DRV_LV0_OO_PREFIX           vk_dwcotg_dcd
#       define VSF_USBD_CFG_DRV_LV0_OO_OBJ              g_esp_dwcotg_dcd
#       define VSF_USBD_CFG_DRV_LV0_OO_OBJ_HEADER       "hal/driver/Espressif/common/usb/esp_usb_dcd.h"
#       define VSF_USBD_USE_CDCNCM                      ENABLED
#           define VSF_USBD_CDCNCM_SUPPORT_NTB32        ENABLED
#           define VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE  (4 * 1024)
#           define VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE (4 * 1024)
#       define USRAPP_CFG_USBD_SPEED                    USB_DC_SPEED_FULL
#       ifndef APP_CFG_USBD_VID
#           define APP_CFG_USBD_VID                     0x1209
#       endif
#       ifndef APP_CFG_USBD_PID
#           define APP_CFG_USBD_PID                     0x0006
#       endif
#       ifndef APP_CFG_USBD_MAC_STR
#           define APP_CFG_USBD_MAC_STR                 u"025653460001"
#       endif
#endif

#define VSF_USE_TRACE                                   ENABLED
#   define VSF_TRACE_CFG_COLOR_EN                       ENABLED
/* Avoid taskENTER_CRITICAL_FROM_ISR around fwrite(stdout) recursive lock in picolibc */
#   define VSF_TRACE_CFG_PROTECT_LEVEL                  none

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/


#endif      // __VSF_USR_CFG_ESP32S3_H__
/* EOF */
