#ifndef __VSF_ACSL_USR_CFG_H__
#define __VSF_ACSL_USR_CFG_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef VSF_ACSL_COUNT_ASSERTS
/*@ ghost extern unsigned char vsf_acsl_assert_count; */
/*@ requires vsf_acsl_assert_count < 255;
    assigns vsf_acsl_assert_count;
    ensures vsf_acsl_assert_count == \old(vsf_acsl_assert_count) + 1;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#else
/*@ requires \false;
    assigns \nothing;
*/
extern void vsf_test_assert_fail(const char *expr, const char *file, int line);
#endif

#define VSF_ASSERT(__EXPR)                              do { if (!(__EXPR)) { vsf_test_assert_fail(#__EXPR, __FILE__, __LINE__); } } while (0)
#define VSF_HAL_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

#ifdef VSF_ACSL_SERVICE

#define VSF_DRIVER_HEADER                               <stddef.h>
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE

#ifndef VSF_USE_KERNEL
#define VSF_USE_KERNEL                                  DISABLED
#endif
#ifndef VSF_USE_HEAP
#define VSF_USE_HEAP                                    DISABLED
#endif
#ifndef VSF_USE_TRACE
#define VSF_USE_TRACE                                   DISABLED
#endif
#define VSF_USE_FIFO                                    ENABLED
#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_USE_JSON                                    ENABLED

#define VSF_FIFO_CFG_PROTECT_LEVEL                      none
#define VSF_MEM_STREAM_CFG_PROTECT_LEVEL                none
#define VSF_BLOCK_STREAM_CFG_PROTECT_LEVEL              none

#define VSF_POOL_CFG_FEED_ON_HEAP                       DISABLED
#define VSF_POOL_CFG_STATISTIC_MODE                     DISABLED
#define VSF_POOL_CFG_SUPPORT_USER_OBJECT                ENABLED
#define VSF_POOL_CFG_SUPPORT_USER_ITEM_INIT             ENABLED
#define VSF_POOL_LOCK()                                 0u
#define VSF_POOL_UNLOCK()                               ((void)orig)

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#elif defined(VSF_ACSL_USBD_CDCNCM)

#define VSF_DRIVER_HEADER                               "cdcncm_wp_driver.h"
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE
#define __OOC_DEBUG__                                   1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define VSF_USE_KERNEL                                  DISABLED
#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_TRACE_CFG_LINEEND                           "\n"
#define vsf_trace_info(...)                             ((void)0)
#define vsf_trace_error(...)                            ((void)0)
#define VSF_USE_FIFO                                    DISABLED
#define VSF_USE_POOL                                    DISABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_USE_TCPIP                                   DISABLED

#define VSF_HAL_USE_USBD                                ENABLED
#define VSF_USE_USB_DEVICE                              ENABLED
#define VSF_USBD_CFG_RAW_MODE                           DISABLED
#define VSF_USBD_CFG_STREAM_EN                          ENABLED
#define VSF_USBD_CFG_USE_EDA                            DISABLED
#define VSF_USBD_CFG_PROTECT_LEVEL                      none
#define VSF_USBD_USE_CDC                                ENABLED
#define VSF_USBD_USE_CDCNCM                             ENABLED
#define VSF_USBD_CDCNCM_SUPPORT_NTB32                   ENABLED

#define VSF_ARCH_PRI_NUM                                1
#define VSF_ARCH_SWI_NUM                                0
#define VSF_USB_ASSERT(__EXPR)                          VSF_ASSERT(__EXPR)

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#else

#ifndef VSF_DRIVER_HEADER
#define VSF_DRIVER_HEADER                               <stddef.h>
#endif
#ifndef VSF_ARCH_HEADER
#define VSF_ARCH_HEADER                                 "./template/template_generic.h"
#endif
#ifndef VSF_SYSTIMER_CFG_IMPL_MODE
#define VSF_SYSTIMER_CFG_IMPL_MODE                      VSF_SYSTIMER_IMPL_NONE
#endif
#ifndef VSF_USE_KERNEL
#define VSF_USE_KERNEL                                  DISABLED
#endif
#ifndef VSF_USE_HEAP
#define VSF_USE_HEAP                                    DISABLED
#endif
#ifndef VSF_USE_TRACE
#define VSF_USE_TRACE                                   DISABLED
#endif
#ifndef VSF_ARCH_PRI_NUM
#define VSF_ARCH_PRI_NUM                                1
#endif
#ifndef VSF_ARCH_SWI_NUM
#define VSF_ARCH_SWI_NUM                                0
#endif

#endif

#endif
