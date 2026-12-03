#ifndef VSF_AUDIO_DIFF_CFG_H
#define VSF_AUDIO_DIFF_CFG_H

#include <stdint.h>

extern void audio_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            audio_diff_assert_fail(#expr, __FILE__, __LINE__);                  \
        }                                                                       \
    } while (0)

#define VSF_AV_ASSERT(expr)                     VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_SIMPLE_STREAM                   ENABLED
#define VSF_USE_AUDIO                           ENABLED
#define VSF_AUDIO_USE_PLAYBACK                  ENABLED
#define VSF_AUDIO_USE_CAPTURE                   ENABLED
#define VSF_AUDIO_USE_DUMMY                     ENABLED
#define VSF_AUDIO_DUMMY_CFG_TRACE               DISABLED
#define VSF_AUDIO_CFG_TICKTOCK_STREAM_ADAPTER_DIRECT ENABLED
#define VSF_HAL_USE_I2S                         DISABLED

#endif
