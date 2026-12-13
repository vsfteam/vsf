#ifndef VSF_LINUX_FS_DIFF_CFG_H
#define VSF_LINUX_FS_DIFF_CFG_H

extern void linux_fs_diff_assert_hook(int expr, const char *file, int line);
#define VSF_ASSERT(expr)                            linux_fs_diff_assert_hook(!!(expr), __FILE__, __LINE__)
#define VSF_LINUX_ASSERT(expr)                      VSF_ASSERT(expr)
#define VSF_FS_ASSERT(expr)                         VSF_ASSERT(expr)
#define VSF_SIMPLE_STREAM_ASSERT(expr)              VSF_ASSERT(expr)

#define VSF_USE_KERNEL                              ENABLED
#define VSF_USE_HEAP                                ENABLED
#define VSF_USE_TRACE                               DISABLED
#define VSF_USE_SIMPLE_STREAM                       ENABLED
#define VSF_USE_FIFO                                ENABLED
#define VSF_USE_FS                                  ENABLED
#define VSF_FS_CFG_VFS_FILE_HAS_OP                  ENABLED
#define VSF_FS_USE_MEMFS                            DISABLED
#define VSF_FS_USE_MALFS                            DISABLED
#define VSF_FS_USE_FATFS                            DISABLED
#define VSF_FS_USE_WINFS                            DISABLED
#define VSF_FS_USE_LINFS                            DISABLED
#define VSF_FS_USE_LITTLEFS                         DISABLED
#define VSF_FS_USE_ROMFS                            DISABLED
#define VSF_FS_CFG_TIME                             DISABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD               ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUBCALL_HAS_RETURN_VALUE ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK             DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT               DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SIMPLE_FSM       DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL            DISABLED
#define VSF_KERNEL_CFG_THREAD_STACK_PAGE_SIZE       1
#define VSF_KERNEL_CFG_THREAD_STACK_GUARDIAN_SIZE   0
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY         1
#define VSF_SYSTIMER_CFG_IMPL_MODE                  VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                            0
#define VSF_DEV_SWI_NUM                             2
#define VSF_OS_CFG_PRIORITY_NUM                     2

#define VSF_USE_LINUX                               ENABLED
#define VSF_LINUX_CFG_WRAPPER                       ENABLED
#define VSF_LINUX_LIBC_CFG_WRAPPER                  DISABLED
#define VSF_LINUX_CFG_RELATIVE_PATH                 DISABLED
#define VSF_LINUX_USE_SIMPLE_LIBC                   ENABLED
#define VSF_LINUX_USE_SIMPLE_STDLIB                 ENABLED
#define VSF_LINUX_USE_SIMPLE_STRING                 ENABLED
#define VSF_LINUX_USE_SIMPLE_STDIO                  ENABLED
#define VSF_LINUX_USE_SIMPLE_TIME                   ENABLED
#define VSF_LINUX_USE_SIMPLE_CTYPE                  ENABLED
#define VSF_LINUX_SIMPLE_STDLIB_CFG_HEAP_MONITOR    DISABLED
#define VSF_LINUX_LIBC_USE_ENVIRON                  DISABLED
#define VSF_LINUX_USE_SOCKET                        DISABLED
#define VSF_LINUX_USE_PROCFS                        ENABLED
#define VSF_LINUX_USE_DEVFS                         ENABLED
#define VSF_LINUX_DEVFS_USE_RAND                    DISABLED
#define VSF_LINUX_DEVFS_USE_ALSA                    DISABLED
#define VSF_LINUX_USE_DRM                           DISABLED
#define VSF_LINUX_USE_EPOLL                         ENABLED
#define VSF_LINUX_CFG_SUPPORT_SIG                   DISABLED
#define VSF_LINUX_CFG_STDIO_FALLBACK                DISABLED
#define VSF_LINUX_CFG_LINK_FILE                     DISABLED
#define VSF_LINUX_CFG_FD_BITMAP_SIZE                32
#define VSF_LINUX_CFG_FS_CACHE_SIZE                 16
#define VSF_LINUX_CFG_FS_CACHE_THRESHOLD            8
#define VSF_LINUX_CFG_PEOCESS_HEAP_SIZE             0
#define VSF_LINUX_USE_VFORK                         DISABLED

#define VSF_HAL_USE_USART                           DISABLED
#define VSF_HAL_USE_I2C                             DISABLED
#define VSF_HAL_USE_SPI                             DISABLED
#define VSF_HAL_USE_GPIO                            DISABLED
#define VSF_USE_MAL                                 ENABLED
#define VSF_MAL_USE_MEM_MAL                         DISABLED
#define VSF_MAL_USE_CACHED_MAL                      DISABLED
#define VSF_MAL_USE_MIM_MAL                         DISABLED
#define VSF_MAL_USE_FAKEFAT32_MAL                   DISABLED
#define VSF_MAL_USE_SCSI_MAL                        DISABLED
#define VSF_MAL_USE_FILE_MAL                        DISABLED
#define VSF_MAL_USE_FLASH_MAL                       DISABLED
#define VSF_MAL_USE_SDMMC_MAL                       DISABLED
#define VSF_USE_INPUT                               DISABLED
#define VSF_USE_UI                                  DISABLED
#define VSF_USE_BTSTACK                             DISABLED
#define VSF_USE_USB_DEVICE                          DISABLED

#endif
