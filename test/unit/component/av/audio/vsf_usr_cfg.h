#ifndef VSF_AUDIO_UNIT_CFG_H
#define VSF_AUDIO_UNIT_CFG_H

#include <stdint.h>

#if defined(_MSC_VER) && !defined(__clang__)
__declspec(noreturn)
#else
_Noreturn
#endif
extern void vsf_audio_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                         \
    do {                                                         \
        if (!(expr)) {                                           \
            vsf_audio_unit_assert_fail(#expr, __FILE__, __LINE__); \
        }                                                        \
    } while (0)

#define VSF_AV_ASSERT(expr)                     VSF_ASSERT(expr)
#define VSF_SERVICE_ASSERT(expr)                VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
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
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL        none
#define VSF_USE_AUDIO                           ENABLED
#define VSF_AUDIO_USE_PLAYBACK                  ENABLED
#define VSF_AUDIO_USE_CAPTURE                   ENABLED
#define VSF_AUDIO_USE_DECODER_WAV               ENABLED
#define VSF_AUDIO_USE_DUMMY                     ENABLED
#define VSF_AUDIO_DUMMY_CFG_TRACE               DISABLED
#define VSF_HAL_USE_I2S                         ENABLED
#define VSF_I2S_CFG_MULTI_CLASS                 DISABLED
#define VSF_I2S_CFG_FUNCTION_RENAME             DISABLED

#endif
