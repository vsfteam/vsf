#include POOL_SOURCE

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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

int main(void)
{
    vsf_pool_t pool;
    static VSF_CAL_ALIGN(16) uint8_t buf[2 * 32];
    vsf_pool_cfg_t cfg = { 0 };
    class_internal(&pool, this_ptr, vsf_pool_t);

    vsf_pool_init(&pool, 32, 8, &cfg);
    if (!vsf_pool_add_buffer(&pool, (uintptr_t)buf, sizeof(buf), 32)) {
        printf("FAIL item(c1) add_buffer returned false\n");
        return 1;
    }
    bool ok = true;
    uintptr_t p = vsf_pool_alloc(&pool);
    if (p == 0 || vsf_this.used_cnt != 1 || vsf_this.free_cnt != 1) {
        printf("FAIL item(c1) after alloc: used_cnt=%u free_cnt=%u expected=1/1\n",
               (unsigned)vsf_this.used_cnt, (unsigned)vsf_this.free_cnt);
        ok = false;
    }
    if (p != 0) {
        vsf_pool_free(&pool, p);
        if (vsf_this.used_cnt != 0 || vsf_this.free_cnt != 2) {
            printf("FAIL item(c1) after free: used_cnt=%u free_cnt=%u expected=0/2\n",
                   (unsigned)vsf_this.used_cnt, (unsigned)vsf_this.free_cnt);
            ok = false;
        }
    }
    if (!ok) {
        return 1;
    }
    printf("PASS item(c1) used_cnt consistent with VSF_POOL_CFG_STATISTIC_MODE=DISABLED\n");
    return 0;
}
