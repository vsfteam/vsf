#ifndef __VSF_LINUX_TYPES_H__
#define __VSF_LINUX_TYPES_H__

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <errno.h>
#include "utilities/vsf_utilities.h"

#ifndef ENOTSUPP
#   define ENOTSUPP 524
#endif

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
typedef uint64_t u64;
typedef int64_t s64;

typedef unsigned int gfp_t;
#define GFP_KERNEL                      0U

#ifndef ARRAY_SIZE
#   define ARRAY_SIZE(arr)              (sizeof(arr) / sizeof((arr)[0]))
#endif

static inline void *ERR_PTR(long error)
{
    return (void *)(intptr_t)error;
}

static inline long PTR_ERR(const void *ptr)
{
    return (long)(intptr_t)ptr;
}

static inline bool IS_ERR(const void *ptr)
{
    return (uintptr_t)ptr >= (uintptr_t)-4095L;
}

#endif
