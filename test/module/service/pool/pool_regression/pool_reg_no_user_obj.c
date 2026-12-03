#include POOL_SOURCE

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static VSF_CAL_ALIGN(64) uint8_t heap_arena[1024];
static unsigned init_cb_count;
static uint32_t init_cb_last_size;
static uintptr_t init_cb_last_target;
static uintptr_t init_cb_last_item;
static unsigned init_cb_nonzero_target;

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_gint_state_t vsf_get_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    return 0;
}

#if VSF_ARCH_PROVIDE_HEAP == ENABLED
void *vsf_arch_heap_malloc(uint_fast32_t size, uint_fast32_t alignment)
{
    VSF_UNUSED_PARAM(size);
    VSF_UNUSED_PARAM(alignment);
    abort();
}

void *vsf_arch_heap_realloc(void *buffer, uint_fast32_t size)
{
    VSF_UNUSED_PARAM(buffer);
    VSF_UNUSED_PARAM(size);
    abort();
}

void vsf_arch_heap_free(void *buffer)
{
    VSF_UNUSED_PARAM(buffer);
    abort();
}

uint_fast32_t vsf_arch_heap_size(void *buffer)
{
    VSF_UNUSED_PARAM(buffer);
    abort();
}
#endif

static void no_user_obj_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    ++init_cb_count;
    init_cb_last_target = target_ptr;
    init_cb_last_item = item_ptr;
    init_cb_last_size = (uint32_t)item_size;
    if (target_ptr != (uintptr_t)NULL) {
        ++init_cb_nonzero_target;
    }
    memset((void *)item_ptr, 0x3cu, item_size);
}

int main(void)
{
    vsf_heap_init();
    vsf_heap_add_buffer(heap_arena, sizeof(heap_arena));

    vsf_pool_t pool;
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"no_user_obj",
        .item_init_fn = no_user_obj_init_cb,
    };
    vsf_pool_init(&pool, 32, 16, &cfg);
    uintptr_t p = vsf_pool_alloc(&pool);
    if (p == 0 || init_cb_count != 1 || init_cb_last_size != 32
    ||  init_cb_last_target != (uintptr_t)NULL || init_cb_last_item != p
    ||  init_cb_nonzero_target != 0) {
        printf("FAIL item(c2) heap feed: ptr=0x%lx calls=%u size=%u target=0x%lx item=0x%lx\n",
               (unsigned long)p, init_cb_count, init_cb_last_size,
               (unsigned long)init_cb_last_target, (unsigned long)init_cb_last_item);
        return 1;
    }
    vsf_pool_free(&pool, p);
    uintptr_t p2 = vsf_pool_alloc(&pool);
    if (p2 != p || init_cb_count != 1) {
        printf("FAIL item(c2) reuse: ptr=0x%lx calls=%u\n", (unsigned long)p2, init_cb_count);
        return 1;
    }
    vsf_pool_free(&pool, p2);
    static VSF_CAL_ALIGN(16) uint8_t buf[2 * 32];
    if (!vsf_pool_add_buffer_ex(&pool, (uintptr_t)buf, sizeof(buf), 32, no_user_obj_init_cb)
    ||  init_cb_count != 3 || init_cb_nonzero_target != 0
    ||  init_cb_last_size != 32 || init_cb_last_item != (uintptr_t)(buf + 32)) {
        printf("FAIL item(c2) add_buffer_ex calls=%u nonzero_target=%u expected=3/0\n",
               init_cb_count, init_cb_nonzero_target);
        return 1;
    }
    printf("PASS item(c2) VSF_POOL_CFG_SUPPORT_USER_OBJECT=DISABLED compiles and runs\n");
    return 0;
}
