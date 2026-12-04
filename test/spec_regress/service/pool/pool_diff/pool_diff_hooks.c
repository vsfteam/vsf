#include "vsf_pool.h"

#include <stddef.h>

size_t pool_diff_feed_oom_count;

bool vsf_plug_in_on_failed_to_feed_pool_on_heap(vsf_pool_t *obj_ptr)
{
    VSF_UNUSED_PARAM(obj_ptr);
    ++pool_diff_feed_oom_count;
    return false;
}
