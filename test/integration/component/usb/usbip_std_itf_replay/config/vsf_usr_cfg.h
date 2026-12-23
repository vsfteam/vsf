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

#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

/*============================ INCLUDES ======================================*/
/*============================ MACROS ========================================*/

#ifdef __WIN__
#ifndef VSF_ARCH_CFG_FIBER_CPU
#define VSF_ARCH_CFG_FIBER_CPU ENABLED
#endif
#define VSF_ARCH_CFG_LOW_LANTECY  ENABLED
#define VSF_ARCH_PRI_NUM          64
#define VSF_ARCH_SWI_NUM          32
#define VSF_OS_CFG_PRIORITY_NUM   3
#define VSF_USBD_CFG_HW_PRIORITY  vsf_arch_prio_1
#define VSF_USBD_CFG_EDA_PRIORITY vsf_prio_2
#else
#define VSF_ARCH_CFG_THREAD_NUM      16
#define VSF_ARCH_CFG_IRQ_REQUEST_NUM 32
#define VSF_ARCH_PRI_NUM             1
#define VSF_ARCH_SWI_NUM             0
#define VSF_OS_CFG_PRIORITY_NUM      1
#define VSF_USBD_CFG_HW_PRIORITY     vsf_arch_prio_0
#define VSF_USBD_CFG_EDA_PRIORITY    vsf_prio_0
#endif

#define VSF_USE_KERNEL                              ENABLED
#define VSF_KERNEL_CFG_NON_STANDALONE               ENABLED
#define VSF_OS_CFG_MAIN_MODE                        VSF_OS_CFG_MAIN_MODE_NONE
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_OS_CFG_EVTQ_POOL_SIZE                   256
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER               ENABLED
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL ENABLED
#endif
#if VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL == ENABLED
#define VSF_OS_CFG_EDA_FRAME_POOL_SIZE       16
#define VSF_OS_CFG_EDA_FRAME_POOL_EXTRA_SIZE 64
#endif
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK         DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT           DISABLED
#ifndef VSF_KERNEL_CFG_EDA_SUPPORT_FSM
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM ENABLED
#endif
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED

#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_USE_LINUX                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_SCSI                            ENABLED
#define VSF_SCSI_USE_VIRTUAL_SCSI               ENABLED
#define VSF_USE_AUDIO                           ENABLED
#define VSF_USE_VIDEO                           ENABLED

#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#define VSF_USE_USB                             ENABLED
#define VSF_USE_USB_DEVICE                      ENABLED
#define VSF_USBD_CFG_USE_EDA                    ENABLED
#define VSF_USBD_USE_DCD_USBIP                  ENABLED
#ifdef __WIN__
#define VSF_USBIP_DCD_CFG_BACKEND               VSF_USBIP_DCD_CFG_BACKEND_WIN
#else
#define VSF_USBIP_DCD_CFG_BACKEND               VSF_USBIP_DCD_CFG_BACKEND_POSIX
#endif
#define VSF_USBIP_DCD_CFG_STATISTICS            DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG              DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_URB          DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC      DISABLED

#define VSF_USBD_USE_HID                        ENABLED
#define VSF_USBD_USE_CDC                        ENABLED
#define VSF_USBD_USE_CDCACM                     ENABLED
#define VSF_USBD_USE_MSC                        ENABLED
#define VSF_USBD_USE_UAC                        ENABLED
#define VSF_USBD_USE_UVC                        ENABLED

#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_USBD                        DISABLED

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_ASSERT(...)                                             \
    do {                                                            \
        if (!(__VA_ARGS__)) {                                       \
            usbip_e2e_assert_fail(#__VA_ARGS__, __FILE__, __LINE__);\
        }                                                           \
    } while (0)

#define VSF_USB_ASSERT(...)       VSF_ASSERT(__VA_ARGS__)
#define VSF_HAL_ASSERT(...)       VSF_ASSERT(__VA_ARGS__)
#define VSF_COMPONENT_ASSERT(...) VSF_ASSERT(__VA_ARGS__)

/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

#if defined(__clang__) || defined(__GNUC__)
__attribute__((noreturn))
#elif defined(_MSC_VER)
__declspec(noreturn)
#endif
extern void usbip_e2e_assert_fail(const char *expr, const char *file, int line);
extern void *vsf_heap_malloc(unsigned int size);
extern void vsf_heap_free(void *buffer);

#endif /* __VSF_USR_CFG_H__ */
