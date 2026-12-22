#ifndef __VSF_DOXYGEN_ARCH_STUB_H__
#define __VSF_DOXYGEN_ARCH_STUB_H__

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define __BYTE_ORDER                    __LITTLE_ENDIAN
#define VSF_ARCH_PRI_NUM                4
#define VSF_ARCH_SWI_NUM                4
#define VSF_ARCH_PRI_BIT                2
#define VSF_ARCH_SYSTIMER_BITS          32

typedef uint32_t vsf_systimer_tick_t;
typedef int_fast32_t vsf_arch_prio_t;
typedef bool vsf_gint_state_t;

#define vsf_arch_prio_0                 0
#define vsf_arch_prio_1                 1
#define vsf_arch_prio_2                 2
#define vsf_arch_prio_3                 3
#define vsf_arch_prio_invalid           (-1)
#define VSF_ARCH_SET_STACK(__STACK)     do { (void)(__STACK); } while (0)
#define VSF_ARCH_RTOS_MODEL_NONE        0

#endif
