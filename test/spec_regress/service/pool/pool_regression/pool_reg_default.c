#include POOL_SOURCE

#include <inttypes.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool g_catch_assert = false;
static int g_assert_count = 0;
static const char *g_last_assert_expr = NULL;
static jmp_buf g_assert_jmp;

void vsf_pool_reg_assert_fail(const char *expr, const char *file, int line)
{
    ++g_assert_count;
    g_last_assert_expr = expr;
    if (g_catch_assert) {
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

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

static bool test_init_target_ptr(void)
{
    vsf_pool_t pool;
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"reg_target",
        .target_ptr = (uintptr_t)0x12345678u,
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    vsf_pool_init(&pool, 32, 8, &cfg);
    uintptr_t tag = vsf_pool_get_tag(&pool);
    if (tag != (uintptr_t)0x12345678u) {
        printf("FAIL item(a) target_ptr: got=0x%" PRIxPTR " expected=0x12345678\n", tag);
        return false;
    }
    printf("PASS item(a) target_ptr preserved\n");
    return true;
}

static bool test_init_null_cfg(void)
{
    vsf_pool_t pool;
    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    printf("RUN item(a) vsf_pool_init(cfg_ptr=NULL)\n");
    fflush(stdout);
    vsf_pool_init(&pool, 32, 8, NULL);
    if (vsf_pool_get_region(&pool) != &vsf_protect_region_int
    ||  vsf_pool_get_tag(&pool) != 0) {
        printf("FAIL item(a) NULL cfg: unexpected region or tag\n");
        return false;
    }
    printf("PASS item(a) NULL cfg handled\n");
    return true;
}

static unsigned item_b_init_calls;

static void item_b_zero_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    VSF_UNUSED_PARAM(target_ptr);
    ++item_b_init_calls;
    memset((void *)item_ptr, 0, item_size);
    if (item_size > sizeof(void *)) {
        ((uint8_t *)item_ptr)[sizeof(void *)] = 0xa5u;
    }
}

static bool test_add_buffer_init_fn_order(void)
{
    vsf_pool_t pool;
    static VSF_CAL_ALIGN(16) uint8_t buf[4 * 32];
    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"reg_init_fn",
        .target_ptr = (uintptr_t)0x55aa1234u,
    };
    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(buf, 0xff, sizeof(buf));
    item_b_init_calls = 0;

    vsf_pool_init(&pool, 32, 8, &cfg);
    if (!vsf_pool_add_buffer_ex(&pool, (uintptr_t)buf, sizeof(buf), 32, item_b_zero_init_cb)) {
        printf("FAIL item(b) add_buffer_ex returned false\n");
        return false;
    }
    if (item_b_init_calls != 4 || vsf_pool_get_count(&pool) != 4) {
        printf("FAIL item(b) init_calls=%u count=%u expected=4/4\n",
               item_b_init_calls, (unsigned)vsf_pool_get_count(&pool));
        return false;
    }
    uintptr_t got[4] = { 0 };
    for (unsigned i = 0; i < 4; ++i) {
        got[i] = vsf_pool_alloc(&pool);
        if (got[i] == 0) {
            printf("FAIL item(b) alloc[%u]=NULL while expected 4 items (free_cnt=%u)\n",
                   i, (unsigned)vsf_pool_get_count(&pool));
            return false;
        }
        if (((const uint8_t *)got[i])[sizeof(void *)] != 0xa5u) {
            printf("FAIL item(b) alloc[%u] missing init marker\n", i);
            return false;
        }
        for (unsigned j = 0; j < i; ++j) {
            if (got[j] == got[i]) {
                printf("FAIL item(b) duplicate pointer on alloc[%u]\n", i);
                return false;
            }
        }
    }
    if (vsf_pool_get_count(&pool) != 0 || vsf_pool_alloc(&pool) != 0) {
        printf("FAIL item(b) pool not empty after 4 allocs\n");
        return false;
    }
    printf("PASS item(b) add_buffer_ex item_init_fn preserves freelist\n");
    return true;
}

static bool test_reinit_statistic_chain(void)
{
    vsf_pool_t p1, p2, p3;
    vsf_pool_cfg_t cfg1 = { .pool_name_str = (const uint8_t *)"p1" };
    vsf_pool_cfg_t cfg2 = { .pool_name_str = (const uint8_t *)"p2" };
    vsf_pool_cfg_t cfg3 = { .pool_name_str = (const uint8_t *)"p3" };

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    vsf_pool_init(&p1, 32, 8, &cfg1);
    vsf_pool_init(&p2, 16, 4, &cfg2);

    g_assert_count = 0;
    g_last_assert_expr = NULL;
    g_catch_assert = true;
    if (setjmp(g_assert_jmp) == 0) {
        vsf_pool_init(&p1, 32, 8, &cfg1);
    }
    g_catch_assert = false;

    if (g_assert_count != 1) {
        printf("FAIL item(d) duplicate vsf_pool_init assert_count=%d expected=1\n", g_assert_count);
        return false;
    }

    unsigned steps = 0;
    bool saw_p1 = false;
    bool saw_p2 = false;
    vsf_pool_t *cur = (vsf_pool_t *)__pool_statistic_chain.pool_list.head;
    while (cur != NULL && steps < 8) {
        if (cur == &p1) {
            saw_p1 = true;
        }
        if (cur == &p2) {
            saw_p2 = true;
        }
        class_internal(cur, cur_ptr, vsf_pool_t);
        cur = (vsf_pool_t *)cur_ptr->statistic.use_as__vsf_slist_node_t.next;
        ++steps;
    }
    if (cur != NULL || __pool_statistic_chain.pool_cnt != 2 || steps != 2 || !saw_p1 || !saw_p2) {
        printf("FAIL item(d) chain corrupted after assert: pool_cnt=%u steps=%u saw_p1=%u saw_p2=%u\n",
               (unsigned)__pool_statistic_chain.pool_cnt, steps,
               (unsigned)saw_p1, (unsigned)saw_p2);
        return false;
    }

    vsf_pool_init(&p3, 8, 4, &cfg3);
    steps = 0;
    cur = (vsf_pool_t *)__pool_statistic_chain.pool_list.head;
    while (cur != NULL && steps < 8) {
        class_internal(cur, cur_ptr, vsf_pool_t);
        cur = (vsf_pool_t *)cur_ptr->statistic.use_as__vsf_slist_node_t.next;
        ++steps;
    }
    if (cur != NULL || steps != 3 || __pool_statistic_chain.pool_cnt != 3) {
        printf("FAIL item(d) post-p3 chain invalid: pool_cnt=%u steps=%u\n",
               (unsigned)__pool_statistic_chain.pool_cnt, steps);
        return false;
    }
    printf("PASS item(d) duplicate vsf_pool_init asserts (%s) and leaves chain intact\n",
           g_last_assert_expr != NULL ? g_last_assert_expr : "");
    return true;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    bool ok = true;
    ok &= test_init_target_ptr();
    ok &= test_init_null_cfg();
    ok &= test_add_buffer_init_fn_order();
    ok &= test_reinit_statistic_chain();
    return ok ? 0 : 1;
}
