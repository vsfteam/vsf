#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(__EXPR)            assert(__EXPR)
#define VSF_SERVICE_ASSERT(__EXPR)    assert(__EXPR)
#define VSF_USE_KERNEL                DISABLED
#define VSF_USE_HAL                   DISABLED
#define VSF_USE_OSA_SERVICE           DISABLED
#define VSF_USE_SIMPLE_STREAM         DISABLED
#define VSF_USE_TRACE                 DISABLED
#define VSF_USE_POOL                  DISABLED
#define VSF_USE_DYNARR                DISABLED
#define VSF_USE_DYNSTACK              DISABLED
#define VSF_USE_HEAP                  ENABLED
#define VSF_USE_ARCH_HEAP             DISABLED
#define VSF_HEAP_SIZE                 (32u * 1024u)
#define VSF_HEAP_CFG_PROTECT_LEVEL    none
#define VSF_HEAP_CFG_STATISTICS       ENABLED
#define VSF_HEAP_CFG_MCB_MAGIC_EN     ENABLED
#define VSF_HEAP_CFG_MCB_ALIGN_BIT    3
#define VSF_SYSTIMER_CFG_IMPL_MODE    VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_LIMIT_NO_SET_STACK
#define VSF_USE_TEST                  ENABLED
#define VSF_TEST_CFG_PORT_STDIO       ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS     DISABLED

#endif
