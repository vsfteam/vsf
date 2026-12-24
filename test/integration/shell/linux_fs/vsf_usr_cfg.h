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

/*============================ MACROS ========================================*/

#ifdef __WIN__
#   define VSF_ARCH_LIMIT_NO_SET_STACK
#   define VSF_ARCH_CFG_LOW_LANTECY                     ENABLED
#   define VSF_ARCH_PRI_NUM                             1
#   define VSF_ARCH_SWI_NUM                             0
#   define VSF_OS_CFG_PRIORITY_NUM                      1
#else
#   define VSF_ARCH_CFG_THREAD_NUM                      32
#   define VSF_ARCH_CFG_IRQ_REQUEST_NUM                 64
#   define VSF_ARCH_PRI_NUM                             1
#   define VSF_ARCH_SWI_NUM                             0
#   define VSF_OS_CFG_PRIORITY_NUM                      1
#endif

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_KERNEL_CFG_NON_STANDALONE                   ENABLED
#define VSF_OS_CFG_MAIN_MODE                            VSF_OS_CFG_MAIN_MODE_NONE
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_OS_CFG_EVTQ_POOL_SIZE                       256
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                ENABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER                   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             ENABLED
#define VSF_OS_CFG_EDA_FRAME_POOL_SIZE                  32
#define VSF_OS_CFG_EDA_FRAME_POOL_EXTRA_SIZE            64
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL                    ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK                 ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT                   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM                  ENABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                     ENABLED
#define VSF_KERNEL_CFG_CPU_USAGE                        DISABLED

#define VSF_USE_HEAP                                    ENABLED
#define VSF_USE_ARCH_HEAP                               DISABLED
#define VSF_HEAP_SIZE                                   0x80000
#define VSF_HEAP_CFG_MCB_ALIGN_BIT                      6
#define VSF_HEAP_CFG_STATISTICS                         ENABLED
#define __VSF_I_KNOW_POOL_CFG_FEED_ON_HEAP_WILL_INCREASE_INTERRUPT_LATENCY__

#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_FIFO                                    ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_STREAM_CFG_THRESHOLD                        ENABLED
#define VSF_USE_FS                                      ENABLED
#define VSF_FS_CFG_VFS_FILE_HAS_OP                      ENABLED
#define VSF_USE_MAL                                     ENABLED
#define VSF_USE_SIMPLE_SPRINTF                          ENABLED
#define VSF_USE_SIMPLE_SSCANF                           ENABLED

#define VSF_USE_LINUX                                   ENABLED
#define VSF_LINUX_CFG_WRAPPER                           ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER                      ENABLED
#ifndef __WIN__
#   define __VSF_LINUX_LIBC_STDIO_WRAPPER_SNPRINTF      ENABLED
#endif
#define VSF_LINUX_CFG_RELATIVE_PATH                     ENABLED
#define VSF_LINUX_CFG_FD_BITMAP_SIZE                    32
#define VSF_LINUX_CFG_FS_CACHE_SIZE                     64
#define VSF_LINUX_CFG_FS_CACHE_THRESHOLD                32
#define VSF_LINUX_CFG_LINK_FILE                         ENABLED
#define VSF_LINUX_USE_SIMPLE_LIBC                       ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO                      ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB                     ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING                     ENABLED
#define VSF_LINUX_USE_SIMPLE_TIME                       ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR        DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON                      ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG                       ENABLED
#define VSF_LINUX_CFG_HEAP_SIZE                         0
#define VSF_LINUX_USE_BUSYBOX                           DISABLED
#define VSF_LINUX_USE_DEVFS                             ENABLED
#define VSF_LINUX_DEVFS_USE_RAND                        DISABLED
#define VSF_LINUX_USE_TERMINAL_KEYBOARD                 DISABLED
#define VSF_LINUX_USE_DRM                               DISABLED
#define VSF_LINUX_USE_USB_HOST                          DISABLED
#define VSF_LINUX_USE_LIBUSB                            DISABLED
#define VSF_LINUX_USE_SOCKET                            DISABLED
#define VSF_LINUX_USE_PROCFS                            ENABLED
#define VSF_LINUX_USE_APPLET                            DISABLED
#define VSF_LINUX_USE_TERMINFO                          DISABLED
#define VSF_LINUX_USE_EPOLL                             ENABLED

#define VSF_USE_TEST                                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO                         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS                       DISABLED

#define VSF_USE_INPUT                                   DISABLED
#define VSF_USE_UI                                      DISABLED
#define VSF_DISP_USE_FB                                 DISABLED
#define VSF_USE_TCPIP                                   DISABLED
#define VSF_USE_BTSTACK                                 DISABLED
#define VSF_HAL_USE_GPIO                                DISABLED
#define VSF_HAL_USE_USART                               DISABLED
#define VSF_HAL_USE_SPI                                 DISABLED
#define VSF_HAL_USE_I2C                                 DISABLED
#define VSF_HAL_USE_ADC                                 DISABLED
#define VSF_HAL_USE_FLASH                               DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_USBD                                DISABLED

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_ASSERT(...)                                                         \
    do {                                                                        \
        if (!(__VA_ARGS__)) {                                                   \
            linux_fs_integ_assert_fail(#__VA_ARGS__, __FILE__, __LINE__);       \
        }                                                                       \
    } while (0)

#define VSF_KERNEL_ASSERT(...)                          VSF_ASSERT(__VA_ARGS__)
#define VSF_LINUX_ASSERT(...)                           VSF_ASSERT(__VA_ARGS__)
#define VSF_FS_ASSERT(...)                              VSF_ASSERT(__VA_ARGS__)

/*============================ PROTOTYPES ====================================*/

#if defined(__clang__) || defined(__GNUC__)
__attribute__((noreturn))
#elif defined(_MSC_VER)
__declspec(noreturn)
#endif
extern void linux_fs_integ_assert_fail(const char *expr, const char *file, int line);

#endif /* __VSF_USR_CFG_H__ */
