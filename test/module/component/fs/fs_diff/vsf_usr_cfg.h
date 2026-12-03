#ifndef VSF_FS_DIFF_CFG_H
#define VSF_FS_DIFF_CFG_H

extern void fs_diff_assert_hook(int expr, const char *file, int line);
extern char *itoa(int val, char *buf, int base);
#define VSF_ASSERT(expr)                            fs_diff_assert_hook(!!(expr), __FILE__, __LINE__)
#define VSF_MAL_ASSERT(expr)                        VSF_ASSERT(expr)
#define VSF_FS_ASSERT(expr)                         VSF_ASSERT(expr)

#define VSF_USE_KERNEL                              ENABLED
#define VSF_USE_HEAP                                ENABLED
#define VSF_USE_SIMPLE_STREAM                       DISABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD               DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUBCALL_HAS_RETURN_VALUE ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK             DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT               DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SIMPLE_FSM       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY         1
#define VSF_KERNEL_CFG_EDA_CPU_USAGE                DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     DISABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL            DISABLED

#define VSF_SYSTIMER_CFG_IMPL_MODE                  VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                            0
#define VSF_DEV_SWI_NUM                             2
#define VSF_OS_CFG_PRIORITY_NUM                     2

#define VSF_USE_MAL                                 ENABLED
#define VSF_MAL_USE_MEM_MAL                         ENABLED
#define VSF_MAL_USE_CACHED_MAL                      DISABLED
#define VSF_MAL_USE_MIM_MAL                         DISABLED
#define VSF_MAL_USE_FAKEFAT32_MAL                   DISABLED
#define VSF_MAL_USE_SCSI_MAL                        DISABLED
#define VSF_MAL_USE_FILE_MAL                        DISABLED
#define VSF_MAL_USE_FLASH_MAL                       DISABLED
#define VSF_MAL_USE_SDMMC_MAL                       DISABLED

#define VSF_USE_FS                                  ENABLED
#define VSF_FS_USE_MEMFS                            ENABLED
#define VSF_FS_USE_MALFS                            ENABLED
#define VSF_FS_USE_FATFS                            ENABLED
#define VSF_FS_USE_WINFS                            DISABLED
#define VSF_FS_USE_LINFS                            DISABLED
#define VSF_FS_USE_LITTLEFS                         DISABLED
#define VSF_FS_USE_ROMFS                            DISABLED
#define VSF_FS_CFG_TIME                             DISABLED

#endif
