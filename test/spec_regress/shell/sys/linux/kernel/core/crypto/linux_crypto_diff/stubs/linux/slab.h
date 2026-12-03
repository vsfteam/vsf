#ifndef __VSF_LINUX_SLAB_H__
#define __VSF_LINUX_SLAB_H__

#include <stdlib.h>
#include <string.h>
#include <linux/types.h>

static inline void *kmalloc(size_t size, gfp_t flags)
{
    (void)flags;
    return malloc(size);
}

static inline void *kzalloc(size_t size, gfp_t flags)
{
    (void)flags;
    return calloc(1, size);
}

static inline void kfree(const void *ptr)
{
    free((void *)ptr);
}

#endif
