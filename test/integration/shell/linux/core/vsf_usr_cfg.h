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

#include <assert.h>

/*============================ MACROS ========================================*/

#define VSF_ASSERT(__EXPR)                      assert(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               assert(__EXPR)
#define VSF_LINUX_ASSERT(__EXPR)                assert(__EXPR)
#define VSF_USB_ASSERT(__EXPR)                  assert(__EXPR)

#define VSF_ARCH_LIMIT_NO_SET_STACK
#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#ifndef __WIN__
#   define VSF_ARCH_CFG_THREAD_NUM              32
#   define VSF_ARCH_CFG_IRQ_REQUEST_NUM         64
#endif

#define VSF_USE_KERNEL                          ENABLED
#define VSF_KERNEL_CFG_NON_STANDALONE           ENABLED
#define VSF_OS_CFG_MAIN_MODE                    VSF_OS_CFG_MAIN_MODE_NONE
#define VSF_OS_CFG_EVTQ_POOL_SIZE               256
#define VSF_OS_CFG_EDA_FRAME_POOL_SIZE          64
#define VSF_OS_CFG_EDA_FRAME_POOL_EXTRA_SIZE    64
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER           ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT           ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_THREAD_STACK_CHECK       DISABLED
#define VSF_KERNEL_CFG_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED

#define VSF_USE_HEAP                            ENABLED
#define VSF_USE_ARCH_HEAP                       DISABLED
#define VSF_HEAP_SIZE                           (2 * 1024 * 1024)
#define VSF_HEAP_CFG_MCB_ALIGN_BIT              8
#define VSF_HEAP_CFG_MCB_MAGIC_EN               ENABLED
#define VSF_HEAP_CFG_STATISTICS                 ENABLED
#define VSF_USE_POOL                            ENABLED
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_USE_SIMPLE_SSCANF                   DISABLED

#define VSF_USE_MAL                             ENABLED
#define VSF_USE_FS                              ENABLED
#define VSF_FS_USE_MEMFS                        ENABLED
#define VSF_USE_INPUT                           ENABLED
#define VSF_INPUT_CFG_REGISTRATION_MECHANISM    ENABLED
#define VSF_USE_USB_HOST                        ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB            DISABLED
#define VSF_USBH_CFG_PIPE_HAS_EXTRA             ENABLED
#define VSF_USBH_CFG_ISO_EN                     DISABLED
#define VSF_USBH_CFG_EDA_PRIORITY               vsf_prio_0
#define VSF_USE_MBEDTLS                         ENABLED

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_WRAPPER                   ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER              ENABLED
#ifndef __WIN__
#   define __VSF_LINUX_LIBC_STDIO_WRAPPER_SNPRINTF ENABLED
#endif
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_CFG_STACKSIZE                 (16 * 1024)
#define VSF_LINUX_CFG_PRIO_LOWEST               vsf_prio_0
#define VSF_LINUX_CFG_PRIO_HIGHEST              vsf_prio_0
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_USE_STRTOXX     ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING             ENABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON              ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               ENABLED
#define VSF_LINUX_USE_BUSYBOX                   DISABLED
#define VSF_LINUX_USE_DEVFS                     DISABLED
#define VSF_LINUX_USE_PROCFS                    DISABLED
#define VSF_LINUX_USE_USB_HOST                  ENABLED
#define VSF_LINUX_USE_SOCKET                    DISABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_CFG_PRINT_BUFF_SIZE           256

#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#define VSF_HAL_USE_GPIO                        DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_ADC                         DISABLED
#define VSF_HAL_USE_FLASH                       DISABLED
#define VSF_HAL_USE_USBH                        DISABLED
#define VSF_HAL_USE_USBD                        DISABLED

#endif /* __VSF_USR_CFG_H__ */
