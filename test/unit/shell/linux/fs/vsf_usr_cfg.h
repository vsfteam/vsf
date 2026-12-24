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

#include <assert.h>

#define VSF_ASSERT(__EXPR)                      assert(__EXPR)
#define VSF_KERNEL_ASSERT(__EXPR)               assert(__EXPR)
#define VSF_LINUX_ASSERT(__EXPR)                assert(__EXPR)

#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_HEAP_SIZE                           4096
#define VSF_HEAP_CFG_STATISTICS               ENABLED
#define __VSF_I_KNOW_POOL_CFG_FEED_ON_HEAP_WILL_INCREASE_INTERRUPT_LATENCY__
#define VSF_USE_ARCH_HEAP                       DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_FIFO                            ENABLED
#define VSF_USE_FS                              ENABLED
#define VSF_FS_CFG_VFS_FILE_HAS_OP              ENABLED
#define VSF_USE_MAL                             ENABLED
#define VSF_USE_INPUT                           DISABLED
#define VSF_USE_UI                              DISABLED
#define VSF_DISP_USE_FB                         DISABLED
#define VSF_USE_TCPIP                           DISABLED
#define VSF_USE_BTSTACK                         DISABLED
#define VSF_HAL_USE_USART                       DISABLED
#define VSF_HAL_USE_I2C                         DISABLED
#define VSF_HAL_USE_SPI                         DISABLED
#define VSF_HAL_USE_GPIO                        DISABLED

#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL            ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE

#define VSF_USE_LINUX                           ENABLED
#define VSF_LINUX_CFG_WRAPPER                   ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER              ENABLED
#ifndef __WIN__
#   define __VSF_LINUX_LIBC_STDIO_WRAPPER_SNPRINTF ENABLED
#endif
#define VSF_LINUX_CFG_RELATIVE_PATH             ENABLED
#define VSF_LINUX_CFG_FD_BITMAP_SIZE            32
#define VSF_LINUX_CFG_FS_CACHE_SIZE             64
#define VSF_LINUX_CFG_FS_CACHE_THRESHOLD        32
#define VSF_LINUX_CFG_LINK_FILE                 ENABLED
#define VSF_LINUX_USE_SIMPLE_LIBC               ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO              ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB             ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING             DISABLED
#define VSF_LINUX_USE_SIMPLE_TIME               ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON              ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG               ENABLED
#define VSF_LINUX_CFG_HEAP_SIZE                 0
#define VSF_LINUX_USE_BUSYBOX                   DISABLED
#define VSF_LINUX_USE_DEVFS                     ENABLED
#define VSF_LINUX_DEVFS_USE_RAND                DISABLED
#define VSF_LINUX_USE_TERMINAL_KEYBOARD         DISABLED
#define VSF_LINUX_USE_USB_HOST                  DISABLED
#define VSF_LINUX_USE_LIBUSB                    DISABLED
#define VSF_LINUX_USE_SOCKET                    DISABLED
#define VSF_LINUX_USE_PROCFS                    ENABLED
#define VSF_LINUX_USE_APPLET                    DISABLED
#define VSF_LINUX_USE_TERMINFO                  DISABLED
#define VSF_LINUX_USE_EPOLL                     ENABLED

#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#endif /* __VSF_USR_CFG_H__ */
