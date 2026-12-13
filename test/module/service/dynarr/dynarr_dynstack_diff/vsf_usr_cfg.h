#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                assert(expr)
#define VSF_SERVICE_ASSERT(...)
#define VSF_USE_HEAP                    ENABLED
#define VSF_USE_ARCH_HEAP               DISABLED
#define VSF_HEAP_SIZE                   0
#define VSF_HEAP_CFG_TRACE              DISABLED
#define VSF_USE_DYNARR                  ENABLED
#define VSF_USE_DYNSTACK                ENABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE      VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                0

#endif
