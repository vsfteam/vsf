#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_DRIVER_HEADER                     "kernel_unit_driver.h"
#define VSF_ARCH_HEADER                       "thread_unit_arch.h"
#define VSF_ASSERT(expr)                      assert(expr)

#define VSF_USE_KERNEL                        ENABLED
#define VSF_USE_HEAP                          DISABLED
#define VSF_USE_TRACE                         DISABLED

#define VSF_KERNEL_CFG_SUPPORT_THREAD         ENABLED
#define VSF_KERNEL_CFG_THREAD_SIGNAL          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK       DISABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL      DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE          DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER      ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER DISABLED
#define VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC           ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE      ENABLED
#define VSF_EDA_QUEUE_CFG_SUPPORT_ISR         DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE    DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE    ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY   1

#define VSF_ARCH_SWI_NUM                      0
#define VSF_DEV_SWI_NUM                       2
#define VSF_OS_CFG_PRIORITY_NUM               2

#endif
