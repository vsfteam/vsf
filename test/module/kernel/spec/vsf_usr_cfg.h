#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                          assert(expr)
#define VSF_KERNEL_ASSERT(expr)                   assert(expr)
#define VSF_USE_KERNEL                            ENABLED
#define VSF_USE_HEAP                              DISABLED
#define VSF_USE_TRACE                             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD             DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL       DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE              DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER          ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER     ENABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER_SUPPORT_ISR ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC               ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE          ENABLED
#define VSF_KERNEL_CFG_EDA_QUEUE_SUPPORT_ISR      ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY       1
#define VSF_KERNEL_CFG_QUEUE_HAS_RX_NOTIFIED      ENABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE                VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_SWI_NUM                          0
#define VSF_DEV_SWI_NUM                           2
#define VSF_OS_CFG_PRIORITY_NUM                   2
#define VSF_USE_TEST                              ENABLED
#define VSF_TEST_CFG_PORT_STDIO                   ENABLED
#define VSF_TEST_CFG_SPEC_RUNNER                  ENABLED
#define VSF_TEST_CFG_SPEC_SEQ                     ENABLED
#define VSF_KERNEL_SPEC_HOST_STUB                 1

#endif
