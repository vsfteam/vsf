#ifndef VSF_HEAP_CBMC_COMMON_H
#define VSF_HEAP_CBMC_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_HEAP_CLASS_INHERIT__
#include "service/heap/vsf_heap.h"

int_fast8_t vsf_msb32(uint_fast32_t value)
{
    uint32_t v = (uint32_t)value;
    if (v == 0u) {
        return -1;
    }
    int_fast8_t bit = 0;
    if (v >= 0x10000u) { v >>= 16; bit += 16; }
    if (v >= 0x100u)   { v >>= 8;  bit += 8;  }
    if (v >= 0x10u)    { v >>= 4;  bit += 4;  }
    if (v >= 0x4u)     { v >>= 2;  bit += 2;  }
    if (v >= 0x2u)     { bit += 1; }
    return bit;
}

static inline uint_fast32_t __nondet_uf32(void)
{
    uint_fast32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static inline uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

#endif
