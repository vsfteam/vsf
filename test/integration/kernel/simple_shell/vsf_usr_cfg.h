#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#define VSF_ARCH_SWI_NUM                           0
#define VSF_DEV_SWI_NUM                            2
#define VSF_OS_CFG_PRIORITY_NUM                    2
#define VSF_KERNEL_USE_SIMPLE_SHELL                ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT        ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER           ENABLED
#define VSF_KERNEL_CFG_TIMER_MODE                  VSF_KERNEL_CFG_TIMER_MODE_TICK
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER      DISABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER_SUPPORT_ISR  DISABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE         ENABLED

#include "kernel_host/vsf_usr_cfg.h"

#endif
