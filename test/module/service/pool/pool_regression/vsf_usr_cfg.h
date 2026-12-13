#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#ifdef VSF_POOL_REG_CATCH_ASSERT
extern void vsf_pool_reg_assert_fail(const char *expr, const char *file, int line);
#   define VSF_ASSERT(expr) do { if (!(expr)) { vsf_pool_reg_assert_fail(#expr, __FILE__, __LINE__); } } while (0)
#else
#   define VSF_ASSERT(expr) assert(expr)
#endif
#define VSF_USE_HEAP ENABLED
#define VSF_USE_ARCH_HEAP DISABLED
#define VSF_HEAP_SIZE 0
#define VSF_HEAP_CFG_MCB_ALIGN_BIT 4
#define VSF_HEAP_CFG_MCB_MAGIC_EN ENABLED
#define VSF_HEAP_CFG_STATISTICS ENABLED
#define VSF_HEAP_CFG_PROTECT_LEVEL none
#define VSF_USE_POOL ENABLED
#ifndef VSF_POOL_CFG_STATISTIC_MODE
#   define VSF_POOL_CFG_STATISTIC_MODE ENABLED
#endif
#ifndef VSF_POOL_CFG_FEED_ON_HEAP
#   define VSF_POOL_CFG_FEED_ON_HEAP ENABLED
#endif
#ifndef VSF_POOL_CFG_SUPPORT_USER_OBJECT
#   define VSF_POOL_CFG_SUPPORT_USER_OBJECT ENABLED
#endif
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT ENABLED
#define __VSF_I_KNOW_POOL_CFG_FEED_ON_HEAP_WILL_INCREASE_INTERRUPT_LATENCY__
#define VSF_SYSTIMER_CFG_IMPL_MODE VSF_SYSTIMER_IMPL_NONE
#define VSF_ARCH_SWI_NUM 0

#endif
