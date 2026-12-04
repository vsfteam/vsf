#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(expr)                assert(expr)
#define VSF_SERVICE_ASSERT(expr)        assert(expr)
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_POOL                    DISABLED
#define VSF_USE_DYNARR                  DISABLED
#define VSF_USE_DYNSTACK                DISABLED
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_LOADER                  ENABLED
#define VSF_LOADER_USE_ELF              ENABLED
#define VSF_ARCH_CFG_CALLSTACK_TRACE    DISABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE      VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM                0

#endif
