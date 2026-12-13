#include POOL_SOURCE

#include <ctype.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ITEMS       256
#define MAX_ITEM_SIZE   64
#define MAX_HEAP_BYTES  8192
#define TRACE_STEPS     1024
#define ITF_MAX_STATES  512
#define ITF_MAX_ITEMS   8
#define COUNT(a)        (sizeof(a) / sizeof((a)[0]))

typedef enum op_kind_t {
    OP_ADD_BUFFER,
    OP_ALLOC,
    OP_FREE,
    OP_WRITE,
    OP_COUNT,
} op_kind_t;

typedef struct operation_t {
    op_kind_t kind;
    unsigned arg;
    uint32_t key;
} operation_t;

typedef struct item_rec_t {
    uintptr_t ptr;
    bool live;
    bool from_heap;
    bool inited;
    uint32_t key;
} item_rec_t;

typedef struct itf_state_t {
    size_t free_list_len;
    int64_t free_list[ITF_MAX_ITEMS];
    int64_t free_cnt;
    int64_t used_cnt;
    int64_t total_backed;
    int64_t heap_fed;
    bool is_no_feed_on_heap;
    size_t alloc_len;
    int64_t alloc_ids[ITF_MAX_ITEMS];
    int64_t last_alloc_res;
} itf_state_t;

static vsf_pool_t pool_obj;
static VSF_CAL_ALIGN(64) uint8_t heap_arena[MAX_HEAP_BYTES];
static VSF_CAL_ALIGN(64) uint8_t static_arena[MAX_ITEMS * MAX_ITEM_SIZE];
static size_t static_cursor;

static item_rec_t items[MAX_ITEMS];
static size_t item_count;
static size_t heap_fed_count;
extern size_t pool_diff_feed_oom_count;
#define feed_oom_count pool_diff_feed_oom_count
static bool ref_no_feed;
static unsigned cfg_item_size;
static unsigned cfg_align;
static size_t cfg_heap_bytes;
static bool cfg_use_init_cb;
static bool cfg_allow_heap_feed;
static uintptr_t last_alloc_ptr;
static bool last_op_ok;
static bool feed_violation;

static operation_t trace_buf[TRACE_STEPS + MAX_ITEMS + 4];
static operation_t reduced_buf[COUNT(trace_buf)];
static operation_t trial_buf[COUNT(trace_buf)];
static itf_state_t itf_states[ITF_MAX_STATES];

static uint64_t stat_steps;
static uint64_t stat_ops[OP_COUNT];
static uint64_t stat_alloc_from_free;
static uint64_t stat_alloc_from_heap;
static uint64_t stat_alloc_null;
static uint64_t stat_init_calls;

static const char *const op_names[] = {
    "add_buffer", "alloc", "free", "write",
};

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

static uint8_t payload_byte(uint32_t key, size_t off)
{
    uint32_t v = key + (uint32_t)off * UINT32_C(0x9e3779b9);
    return (uint8_t)(v ^ (v >> 16) ^ (v >> 24));
}

static void fill_payload(uintptr_t ptr, size_t len, uint32_t key)
{
    uint8_t *p = (uint8_t *)ptr;
    for (size_t i = 0; i < len; ++i) {
        p[i] = payload_byte(key, i);
    }
}

static bool verify_payload(uintptr_t ptr, size_t len, uint32_t key)
{
    const uint8_t *p = (const uint8_t *)ptr;
    for (size_t i = 0; i < len; ++i) {
        if (p[i] != payload_byte(key, i)) {
            return false;
        }
    }
    return true;
}

static int find_item_by_ptr(uintptr_t ptr)
{
    for (size_t i = 0; i < item_count; ++i) {
        if (items[i].ptr == ptr) {
            return (int)i;
        }
    }
    return -1;
}

static uintptr_t expected_cb_tag;
static uint32_t expected_cb_size;
static size_t cb_tag_mismatches;
static size_t cb_size_mismatches;
static size_t cb_null_items;

static void pool_item_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    ++stat_init_calls;
    if (target_ptr != expected_cb_tag) {
        ++cb_tag_mismatches;
    }
    if ((uint32_t)item_size != expected_cb_size) {
        ++cb_size_mismatches;
    }
    if (item_ptr == 0) {
        ++cb_null_items;
    }
    if (item_size > sizeof(void *)) {
        uint8_t *p = (uint8_t *)item_ptr;
        p[sizeof(void *)] = 0x5au;
    }
    int idx = find_item_by_ptr(item_ptr);
    if (idx >= 0) {
        items[idx].inited = true;
    }
}

static const char *check_pool(void)
{
    class_internal(&pool_obj, this_ptr, vsf_pool_t);
    bool seen_free[MAX_ITEMS] = { 0 };
    size_t fl_len = 0;

    vsf_slist_node_t *node = (vsf_slist_node_t *)vsf_this.free_list.head;
    while (node != NULL) {
        if (fl_len >= MAX_ITEMS) {
            return "invFreelistIntegrity: free_list cycle or length overflow";
        }
        uintptr_t addr = (uintptr_t)node;
        int idx = find_item_by_ptr(addr);
        if (idx < 0) {
            return "invFreelistIntegrity: free_list contains unknown pointer";
        }
        if (seen_free[idx]) {
            return "invUniqueOwnership: duplicate node in free_list";
        }
        if (items[idx].live) {
            return "invUniqueOwnership: node simultaneously in free_list and allocated";
        }
        seen_free[idx] = true;
        ++fl_len;
        node = node->next;
    }

    size_t live_cnt = 0;
    for (size_t i = 0; i < item_count; ++i) {
        if (items[i].live) {
            if (seen_free[i]) {
                return "invUniqueOwnership: live item also on free_list";
            }
            if (cfg_use_init_cb && !items[i].inited) {
                return "invFeedPolicy: allocated item was not initialized";
            }
            if (cfg_align > 0 && (items[i].ptr % cfg_align) != 0) {
                return "invFeedPolicy: allocated item violates alignment";
            }
            if (!verify_payload(items[i].ptr, cfg_item_size, items[i].key)) {
                return "invRefinement: live item payload corrupted";
            }
            ++live_cnt;
        } else {
            if (!seen_free[i]) {
                return "invUniqueOwnership: managed item missing from both free_list and allocated";
            }
        }
    }

    if (fl_len != vsf_this.free_cnt || vsf_pool_get_count(&pool_obj) != vsf_this.free_cnt) {
        return "invCountExact: free_cnt disagrees with free_list length or get_count";
    }
    if (live_cnt != vsf_this.used_cnt) {
        return "invCountExact: used_cnt disagrees with live allocated set";
    }
    if ((size_t)vsf_this.free_cnt + (size_t)vsf_this.used_cnt != item_count) {
        return "invCountExact: free_cnt + used_cnt != totalBacked";
    }

    bool c_no_feed = vsf_this.statistic.is_no_feed_on_heap != 0;
    if (feed_violation || c_no_feed != ref_no_feed) {
        return "invFeedPolicy: is_no_feed_on_heap state or feed policy violated";
    }
    if (!c_no_feed && item_count != heap_fed_count) {
        return "invFeedPolicy: backed count disagrees with heapFed while feed-on-heap active";
    }
    if (cb_tag_mismatches != 0) {
        return "invCallbackTag: item_init_fn received unexpected target_ptr";
    }
    if (cb_size_mismatches != 0 || cb_null_items != 0) {
        return "invCallbackTag: item_init_fn received invalid item_ptr or item_size";
    }

    bool empty_free = (vsf_this.free_cnt == 0);
    if (empty_free != (vsf_this.free_list.head == NULL)) {
        return "invEmptyFull: free_cnt == 0 disagrees with free_list emptiness";
    }
    if ((vsf_this.used_cnt == item_count) != empty_free) {
        return "invEmptyFull: used_cnt == totalBacked disagrees with free_cnt == 0";
    }
    if ((vsf_this.used_cnt == 0) != (vsf_this.free_cnt == item_count)) {
        return "invEmptyFull: used_cnt == 0 disagrees with free_cnt == totalBacked";
    }

    if (!last_op_ok) {
        return "invRefinement: abstract step contract violated";
    }
    if (last_alloc_ptr != 0 && find_item_by_ptr(last_alloc_ptr) < 0) {
        return "invRefinement: lastAllocRes not in knownItems";
    }
    return NULL;
}

static size_t align_up(size_t v, size_t a)
{
    return a > 1 ? ((v + a - 1) & ~(a - 1)) : v;
}

static const char *init_pool_env(unsigned item_size, unsigned align, size_t heap_bytes,
                                 bool use_init_cb, bool allow_heap_feed)
{
    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(&pool_obj, 0, sizeof(pool_obj));
    memset(heap_arena, 0, sizeof(heap_arena));
    memset(static_arena, 0, sizeof(static_arena));
    memset(items, 0, sizeof(items));

    static_cursor = 0;
    item_count = 0;
    heap_fed_count = 0;
    feed_oom_count = 0;
    ref_no_feed = false;
    cfg_item_size = item_size;
    cfg_align = align;
    cfg_heap_bytes = heap_bytes;
    cfg_use_init_cb = use_init_cb;
    cfg_allow_heap_feed = allow_heap_feed;
    last_alloc_ptr = 0;
    last_op_ok = true;
    feed_violation = false;

    if (heap_bytes > 0) {
        vsf_heap_init();
        vsf_heap_add_buffer(heap_arena, (uint_fast32_t)heap_bytes);
    }

    vsf_pool_cfg_t cfg = {
        .pool_name_str = (const uint8_t *)"pool_diff",
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
        .target_ptr = (uintptr_t)0x12345678u,
#endif
        .region_ptr = NULL,
        .item_init_fn = use_init_cb ? pool_item_init_cb : NULL,
    };
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    expected_cb_tag = cfg.target_ptr;
#else
    expected_cb_tag = (uintptr_t)NULL;
#endif
    expected_cb_size = item_size;
    cb_tag_mismatches = 0;
    cb_size_mismatches = 0;
    cb_null_items = 0;
    vsf_pool_init(&pool_obj, item_size, align, &cfg);
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    if (vsf_pool_get_tag(&pool_obj) != cfg.target_ptr) {
        return "invInitTag: initial vsf_pool_get_tag disagrees with cfg.target_ptr";
    }
#endif
    if (!allow_heap_feed) {
        class_internal(&pool_obj, this_ptr, vsf_pool_t);
        vsf_this.statistic.is_no_feed_on_heap = true;
        ref_no_feed = true;
    }
    return check_pool();
}

static const char *exec_op(const operation_t *op)
{
    class_internal(&pool_obj, this_ptr, vsf_pool_t);
    ++stat_steps;
    ++stat_ops[op->kind];
    last_op_ok = true;

    if (op->kind == OP_ADD_BUFFER) {
        unsigned batch = op->arg;
        if (batch == 0 || item_count + batch > MAX_ITEMS) {
            return check_pool();
        }
        size_t start_off = align_up(static_cursor, cfg_align > 0 ? cfg_align : sizeof(void *));
        size_t bytes = (size_t)batch * cfg_item_size;
        if (start_off + bytes > sizeof(static_arena)) {
            return check_pool();
        }
        uintptr_t base = (uintptr_t)(static_arena + start_off);
        static_cursor = start_off + bytes;

        for (unsigned i = 0; i < batch; ++i) {
            uintptr_t addr = base + (size_t)i * cfg_item_size;
            if (find_item_by_ptr(addr) >= 0) {
                last_op_ok = false;
                return "invRefinement: add_buffer produced overlapping address";
            }
            items[item_count++] = (item_rec_t){
                .ptr = addr,
                .live = false,
                .from_heap = false,
                .inited = !cfg_use_init_cb,
                .key = 0,
            };
        }
        ref_no_feed = true;
        bool ok = vsf_pool_add_buffer_ex(&pool_obj, base, (uint32_t)bytes, cfg_item_size,
                                         cfg_use_init_cb ? pool_item_init_cb : NULL);
        if (!ok) {
            last_op_ok = false;
            return "invRefinement: vsf_pool_add_buffer_ex unexpectedly returned false";
        }
    } else if (op->kind == OP_ALLOC) {
        uint16_t free_before = vsf_this.free_cnt;
        uintptr_t expected_head = (uintptr_t)vsf_this.free_list.head;
        bool no_feed_before = ref_no_feed;
        size_t oom_before = feed_oom_count;

        uintptr_t ptr = vsf_pool_alloc(&pool_obj);
        last_alloc_ptr = ptr;

        if (free_before > 0) {
            if (ptr == 0 || ptr != expected_head) {
                last_op_ok = false;
                return "invRefinement: alloc with non-empty free_list did not pop LIFO head";
            }
            int idx = find_item_by_ptr(ptr);
            if (idx < 0 || items[idx].live) {
                last_op_ok = false;
                return "invUniqueOwnership: alloc returned unknown or already-live item";
            }
            uint32_t key = op->key != 0 ? op->key : UINT32_C(0x13579bdf);
            items[idx].live = true;
            items[idx].key = key;
            fill_payload(ptr, cfg_item_size, key);
            ++stat_alloc_from_free;
        } else if (no_feed_before) {
            if (ptr != 0) {
                feed_violation = true;
                last_op_ok = false;
                return "invFeedPolicy: alloc succeeded on empty pool after add_buffer disabled heap feed";
            }
            if (feed_oom_count != oom_before) {
                feed_violation = true;
                return "invFeedPolicy: heap OOM hook invoked while is_no_feed_on_heap is true";
            }
            ++stat_alloc_null;
        } else {
            if (ptr != 0) {
                if (find_item_by_ptr(ptr) >= 0 || item_count >= MAX_ITEMS) {
                    last_op_ok = false;
                    return "invUniqueOwnership: heap feed returned duplicate pointer or exceeded cap";
                }
                if (cfg_use_init_cb && cfg_item_size > sizeof(void *)
                &&  ((const uint8_t *)ptr)[sizeof(void *)] != 0x5au) {
                    return "invFeedPolicy: heap-fed item did not run item_init_fn";
                }
                uint32_t key = op->key != 0 ? op->key : UINT32_C(0x2468ace1);
                items[item_count++] = (item_rec_t){
                    .ptr = ptr,
                    .live = true,
                    .from_heap = true,
                    .inited = true,
                    .key = key,
                };
                fill_payload(ptr, cfg_item_size, key);
                ++heap_fed_count;
                ++stat_alloc_from_heap;
            } else {
                if (feed_oom_count == oom_before) {
                    return "invFeedPolicy: feed-on-heap returned NULL without invoking OOM hook";
                }
                ++stat_alloc_null;
            }
        }
    } else if (op->kind == OP_FREE) {
        size_t live_idxs[MAX_ITEMS];
        size_t nlive = 0;
        for (size_t i = 0; i < item_count; ++i) {
            if (items[i].live) {
                live_idxs[nlive++] = i;
            }
        }
        if (nlive == 0) {
            return check_pool();
        }
        size_t pick = live_idxs[op->arg % nlive];
        if (!verify_payload(items[pick].ptr, cfg_item_size, items[pick].key)) {
            return "invRefinement: live item payload changed before free";
        }
        vsf_pool_free(&pool_obj, items[pick].ptr);
        items[pick].live = false;
        if ((uintptr_t)vsf_this.free_list.head != items[pick].ptr) {
            last_op_ok = false;
            return "invRefinement: free did not push item to LIFO head";
        }
    } else if (op->kind == OP_WRITE) {
        size_t live_idxs[MAX_ITEMS];
        size_t nlive = 0;
        for (size_t i = 0; i < item_count; ++i) {
            if (items[i].live) {
                live_idxs[nlive++] = i;
            }
        }
        if (nlive > 0) {
            size_t pick = live_idxs[op->arg % nlive];
            uint32_t key = op->key != 0 ? op->key : UINT32_C(0x55aa33cc);
            items[pick].key = key;
            fill_payload(items[pick].ptr, cfg_item_size, key);
        }
    }

    return check_pool();
}

static const char *replay_ops(const operation_t *ops, size_t count,
                              unsigned item_size, unsigned align, size_t heap_bytes,
                              bool use_init_cb, bool allow_heap_feed, size_t *failure)
{
    const char *err = init_pool_env(item_size, align, heap_bytes, use_init_cb, allow_heap_feed);
    *failure = 0;
    while (err == NULL && *failure < count) {
        err = exec_op(&ops[(*failure)++]);
    }
    return err;
}

static size_t minimize_ops(const operation_t *ops, size_t count,
                           unsigned item_size, unsigned align, size_t heap_bytes,
                           bool use_init_cb, bool allow_heap_feed, const char *error)
{
    memcpy(reduced_buf, ops, count * sizeof(*ops));
    for (size_t pieces = 2; count != 0;) {
        size_t chunk = (count + pieces - 1) / pieces;
        bool shortened = false;
        for (size_t start = 0; start < count; start += chunk) {
            size_t end = start + chunk < count ? start + chunk : count;
            memcpy(trial_buf, reduced_buf, start * sizeof(*ops));
            memcpy(trial_buf + start, reduced_buf + end, (count - end) * sizeof(*ops));
            size_t failure;
            const char *res = replay_ops(trial_buf, count - (end - start),
                                         item_size, align, heap_bytes, use_init_cb,
                                         allow_heap_feed, &failure);
            if (res != NULL && strcmp(res, error) == 0) {
                count = failure;
                memcpy(reduced_buf, trial_buf, count * sizeof(*ops));
                pieces = 2;
                shortened = true;
                break;
            }
        }
        if (!shortened) {
            if (chunk == 1) {
                break;
            }
            pieces *= 2;
        }
    }
    return count;
}

static void report_fail(const char *name, uint32_t seed, unsigned item_size, unsigned align,
                        size_t heap_bytes, bool use_init_cb, bool allow_heap_feed,
                        size_t step_num, const operation_t *ops, size_t count, const char *error)
{
    printf("FAIL %s seed=0x%08" PRIx32 " item=%u align=%u heap=%zu step=%zu: %s\n",
           name, seed, item_size, align, heap_bytes, step_num, error);
    count = minimize_ops(ops, count, item_size, align, heap_bytes, use_init_cb, allow_heap_feed, error);
    printf("minimized sequence (%zu operations):\n", count);
    for (size_t i = 0; i < count; ++i) {
        printf("  %zu %s arg=%u key=0x%08" PRIx32 "\n",
               i + 1, op_names[reduced_buf[i].kind], reduced_buf[i].arg, reduced_buf[i].key);
    }
}

static uint32_t next_u32(uint32_t *state)
{
    uint32_t v = *state;
    v ^= v << 13;
    v ^= v >> 17;
    v ^= v << 5;
    return *state = v;
}

static bool run_random_suite(uint32_t seed, unsigned item_size, unsigned align,
                             size_t heap_bytes, bool allow_heap_feed,
                             bool allow_add_buffer, size_t target_steps)
{
    uint32_t state = seed;
    for (size_t done = 0; done < target_steps;) {
        const char *err = init_pool_env(item_size, align, heap_bytes, true, allow_heap_feed);
        size_t count = 0;
        if (!allow_heap_feed && allow_add_buffer && err == NULL) {
            trace_buf[count] = (operation_t){ .kind = OP_ADD_BUFFER, .arg = 4 };
            err = exec_op(&trace_buf[count++]);
            ++done;
        }
        while (err == NULL && done < target_steps && count < TRACE_STEPS) {
            uint32_t r = next_u32(&state);
            unsigned pick = r % 100u;
            operation_t op = { 0 };
            if (allow_add_buffer && pick < 4u && item_count + 4 <= 48) {
                op.kind = OP_ADD_BUFFER;
                op.arg = 1u + (next_u32(&state) % 4u);
            } else if (pick < 48u) {
                op.kind = OP_ALLOC;
                op.key = next_u32(&state);
            } else if (pick < 84u) {
                op.kind = OP_FREE;
                op.arg = next_u32(&state);
            } else {
                op.kind = OP_WRITE;
                op.arg = next_u32(&state);
                op.key = next_u32(&state);
            }
            trace_buf[count] = op;
            err = exec_op(&trace_buf[count++]);
            ++done;
        }
        while (err == NULL) {
            size_t live_cnt = 0;
            for (size_t i = 0; i < item_count; ++i) {
                live_cnt += items[i].live ? 1 : 0;
            }
            if (live_cnt == 0) {
                break;
            }
            trace_buf[count] = (operation_t){ .kind = OP_FREE, .arg = 0 };
            err = exec_op(&trace_buf[count++]);
            ++done;
        }
        if (err != NULL) {
            report_fail("random", seed, item_size, align, heap_bytes, true,
                        allow_heap_feed, done, trace_buf, count, err);
            return false;
        }
    }
    printf("PASS random seed=0x%08" PRIx32 " item=%u align=%u heap=%zu feed=%u add=%u steps>=%zu\n",
           seed, item_size, align, heap_bytes, (unsigned)allow_heap_feed,
           (unsigned)allow_add_buffer, target_steps);
    return true;
}

static size_t u16_init_calls;

static void u16_item_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    VSF_UNUSED_PARAM(target_ptr);
    VSF_UNUSED_PARAM(item_ptr);
    VSF_UNUSED_PARAM(item_size);
    ++u16_init_calls;
}

static size_t count_freelist_nodes(vsf_pool_t *pool, size_t max_walk)
{
    class_internal(pool, this_ptr, vsf_pool_t);
    size_t n = 0;
    vsf_slist_node_t *node = (vsf_slist_node_t *)vsf_this.free_list.head;
    while (node != NULL) {
        if (n >= max_walk) {
            return max_walk + 1;
        }
        ++n;
        node = node->next;
    }
    return n;
}

static bool run_u16_capacity_tests(void)
{
    const uint32_t item_size = (uint32_t)sizeof(uintptr_t);
    uint8_t *buf_a = calloc(65536u, item_size);
    uint8_t *buf_b = calloc(32768u, item_size);
    uintptr_t *held = calloc(65535u, sizeof(uintptr_t));
    if (buf_a == NULL || buf_b == NULL || held == NULL) {
        free(held);
        free(buf_b);
        free(buf_a);
        printf("FAIL directed u16_capacity: out of memory\n");
        return false;
    }

    bool ok = true;
    vsf_pool_t p;
    vsf_pool_cfg_t cfg = { .pool_name_str = (const uint8_t *)"u16_cap" };
    class_internal(&p, this_ptr, vsf_pool_t);

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(&p, 0, sizeof(p));
    u16_init_calls = 0;
    vsf_pool_init(&p, item_size, item_size, &cfg);
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_a, 65536u * item_size, item_size, u16_item_init_cb) != false
    ||  vsf_pool_get_count(&p) != 0
    ||  vsf_this.free_cnt != 0
    ||  vsf_this.used_cnt != 0
    ||  vsf_this.free_list.head != NULL
    ||  vsf_this.statistic.is_no_feed_on_heap != 0
    ||  u16_init_calls != 0) {
        printf("FAIL directed u16_capacity: single-batch 65536 not rejected cleanly (cnt=%u init=%zu)\n",
               (unsigned)vsf_pool_get_count(&p), u16_init_calls);
        ok = false;
        goto done;
    }

    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_a, 65535u * item_size, item_size, u16_item_init_cb) != true
    ||  vsf_pool_get_count(&p) != 65535u
    ||  u16_init_calls != 65535u
    ||  count_freelist_nodes(&p, 65536u) != 65535u) {
        printf("FAIL directed u16_capacity: single-batch 65535 failed (cnt=%u init=%zu)\n",
               (unsigned)vsf_pool_get_count(&p), u16_init_calls);
        ok = false;
        goto done;
    }

    vsf_slist_node_t *head_before = vsf_this.free_list.head;
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_b, item_size, item_size, u16_item_init_cb) != false
    ||  vsf_pool_get_count(&p) != 65535u
    ||  vsf_this.free_list.head != head_before
    ||  u16_init_calls != 65535u) {
        printf("FAIL directed u16_capacity: 65535+1 not rejected cleanly (cnt=%u init=%zu)\n",
               (unsigned)vsf_pool_get_count(&p), u16_init_calls);
        ok = false;
        goto done;
    }

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(&p, 0, sizeof(p));
    u16_init_calls = 0;
    vsf_pool_init(&p, item_size, item_size, &cfg);
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_a, 32768u * item_size, item_size, u16_item_init_cb) != true
    ||  vsf_pool_get_count(&p) != 32768u) {
        printf("FAIL directed u16_capacity: batch1 32768 failed\n");
        ok = false;
        goto done;
    }
    head_before = vsf_this.free_list.head;
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_b, 32768u * item_size, item_size, u16_item_init_cb) != false
    ||  vsf_pool_get_count(&p) != 32768u
    ||  vsf_this.free_list.head != head_before
    ||  u16_init_calls != 32768u) {
        printf("FAIL directed u16_capacity: batch2 32768+32768 not rejected cleanly (cnt=%u init=%zu)\n",
               (unsigned)vsf_pool_get_count(&p), u16_init_calls);
        ok = false;
        goto done;
    }
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_b, 32767u * item_size, item_size, u16_item_init_cb) != true
    ||  vsf_pool_get_count(&p) != 65535u
    ||  count_freelist_nodes(&p, 65536u) != 65535u) {
        printf("FAIL directed u16_capacity: batch2 32768+32767 failed (cnt=%u)\n",
               (unsigned)vsf_pool_get_count(&p));
        ok = false;
        goto done;
    }

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(&p, 0, sizeof(p));
    u16_init_calls = 0;
    vsf_pool_init(&p, item_size, item_size, &cfg);
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_a, 40000u * item_size, item_size, u16_item_init_cb) != true
    ||  vsf_pool_get_count(&p) != 40000u) {
        printf("FAIL directed u16_capacity: used-transition initial 40000 failed\n");
        ok = false;
        goto done;
    }
    for (uint32_t i = 0; i < 10000u; ++i) {
        held[i] = vsf_pool_alloc(&p);
        if (held[i] == 0) {
            printf("FAIL directed u16_capacity: alloc %u failed\n", i);
            ok = false;
            goto done;
        }
    }
    if (vsf_pool_get_count(&p) != 30000u || vsf_this.used_cnt != 10000u) {
        printf("FAIL directed u16_capacity: post-alloc counts free=%u used=%u\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt);
        ok = false;
        goto done;
    }
    head_before = vsf_this.free_list.head;
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_b, 25536u * item_size, item_size, u16_item_init_cb) != false
    ||  vsf_pool_get_count(&p) != 30000u
    ||  vsf_this.used_cnt != 10000u
    ||  vsf_this.free_list.head != head_before
    ||  u16_init_calls != 40000u) {
        printf("FAIL directed u16_capacity: free-to-used cumulative 65536 not rejected cleanly (free=%u used=%u init=%zu)\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt, u16_init_calls);
        ok = false;
        goto done;
    }
    if (vsf_pool_add_buffer_ex(&p, (uintptr_t)buf_b, 25535u * item_size, item_size, u16_item_init_cb) != true
    ||  vsf_pool_get_count(&p) != 55535u
    ||  vsf_this.used_cnt != 10000u) {
        printf("FAIL directed u16_capacity: free-to-used cumulative 65535 failed (free=%u used=%u)\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt);
        ok = false;
        goto done;
    }
    for (uint32_t i = 0; i < 10000u; ++i) {
        vsf_pool_free(&p, held[i]);
    }
    if (vsf_pool_get_count(&p) != 65535u
    ||  vsf_this.used_cnt != 0
    ||  count_freelist_nodes(&p, 65536u) != 65535u) {
        printf("FAIL directed u16_capacity: reclaim to 65535 failed (free=%u used=%u)\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt);
        ok = false;
        goto done;
    }
    for (uint32_t i = 0; i < 65535u; ++i) {
        held[i] = vsf_pool_alloc(&p);
        if (held[i] == 0) {
            printf("FAIL directed u16_capacity: full drain alloc %u failed\n", i);
            ok = false;
            goto done;
        }
    }
    if (vsf_pool_get_count(&p) != 0
    ||  vsf_this.used_cnt != 65535u
    ||  vsf_pool_alloc(&p) != 0) {
        printf("FAIL directed u16_capacity: full drain state invalid (free=%u used=%u)\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt);
        ok = false;
        goto done;
    }
    for (uint32_t i = 0; i < 65535u; ++i) {
        vsf_pool_free(&p, held[i]);
    }
    if (vsf_pool_get_count(&p) != 65535u || vsf_this.used_cnt != 0) {
        printf("FAIL directed u16_capacity: final free state invalid (free=%u used=%u)\n",
               (unsigned)vsf_pool_get_count(&p), (unsigned)vsf_this.used_cnt);
        ok = false;
        goto done;
    }

    printf("PASS directed u16 capacity boundary (65535/65536 single, multi-batch, free-to-used)\n");
done:
    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    free(held);
    free(buf_b);
    free(buf_a);
    return ok;
}

static size_t tag_probe_calls;
static uintptr_t tag_probe_tags[16];
static uintptr_t tag_probe_items[16];
static uint32_t tag_probe_sizes[16];

static void tag_probe_init_cb(uintptr_t target_ptr, uintptr_t item_ptr, uint_fast32_t item_size)
{
    if (tag_probe_calls < COUNT(tag_probe_tags)) {
        tag_probe_tags[tag_probe_calls] = target_ptr;
        tag_probe_items[tag_probe_calls] = item_ptr;
        tag_probe_sizes[tag_probe_calls] = (uint32_t)item_size;
    }
    ++tag_probe_calls;
    memset((void *)item_ptr, 0x3cu, item_size);
}

static bool run_tag_and_init_cb_tests(void)
{
    static VSF_CAL_ALIGN(16) uint8_t static_buf_a[2 * 32];
    static VSF_CAL_ALIGN(16) uint8_t static_buf_b[2 * 32];
    vsf_pool_t p;

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    memset(heap_arena, 0, sizeof(heap_arena));
    vsf_heap_init();
    vsf_heap_add_buffer(heap_arena, 1024);

    tag_probe_calls = 0;
    memset(tag_probe_tags, 0, sizeof(tag_probe_tags));
    memset(tag_probe_items, 0, sizeof(tag_probe_items));
    memset(tag_probe_sizes, 0, sizeof(tag_probe_sizes));

    vsf_pool_cfg_t cfg1 = {
        .pool_name_str = (const uint8_t *)"tag_heap",
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
        .target_ptr = (uintptr_t)0x11223344u,
#endif
        .region_ptr = NULL,
        .item_init_fn = tag_probe_init_cb,
    };
    memset(&p, 0, sizeof(p));
    vsf_pool_init(&p, 32, 16, &cfg1);

#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    const uintptr_t tag_a = (uintptr_t)0x11223344u;
    const uintptr_t tag_b = (uintptr_t)0x55667788u;
    if (vsf_pool_get_tag(&p) != tag_a) {
        printf("FAIL directed tag_init: first get_tag=0x%" PRIxPTR " expected=0x%" PRIxPTR "\n",
               vsf_pool_get_tag(&p), tag_a);
        return false;
    }
#else
    const uintptr_t tag_a = (uintptr_t)NULL;
    const uintptr_t tag_b = (uintptr_t)NULL;
#endif

    uintptr_t h1 = vsf_pool_alloc(&p);
    if (h1 == 0 || tag_probe_calls != 1
    ||  tag_probe_tags[0] != tag_a || tag_probe_items[0] != h1 || tag_probe_sizes[0] != 32) {
        printf("FAIL directed tag_init: heap feed #1 mismatch (calls=%zu tag=0x%" PRIxPTR ")\n",
               tag_probe_calls, tag_probe_tags[0]);
        return false;
    }

    vsf_pool_free(&p, h1);
    uintptr_t h1_reuse = vsf_pool_alloc(&p);
    if (h1_reuse != h1 || tag_probe_calls != 1) {
        printf("FAIL directed tag_init: reuse triggered extra init (calls=%zu)\n", tag_probe_calls);
        return false;
    }

#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    vsf_pool_set_tag(&p, tag_b);
    if (vsf_pool_get_tag(&p) != tag_b) {
        printf("FAIL directed tag_init: updated get_tag=0x%" PRIxPTR " expected=0x%" PRIxPTR "\n",
               vsf_pool_get_tag(&p), tag_b);
        return false;
    }
#endif

    uintptr_t h2 = vsf_pool_alloc(&p);
    if (h2 == 0 || h2 == h1 || tag_probe_calls != 2
    ||  tag_probe_tags[1] != tag_b || tag_probe_items[1] != h2 || tag_probe_sizes[1] != 32) {
        printf("FAIL directed tag_init: heap feed #2 mismatch (calls=%zu tag=0x%" PRIxPTR ")\n",
               tag_probe_calls, tag_probe_tags[1]);
        return false;
    }

    if (!vsf_pool_add_buffer_ex(&p, (uintptr_t)static_buf_a, sizeof(static_buf_a), 32, tag_probe_init_cb)
    ||  tag_probe_calls != 4
    ||  tag_probe_tags[2] != tag_b || tag_probe_items[2] != (uintptr_t)static_buf_a || tag_probe_sizes[2] != 32
    ||  tag_probe_tags[3] != tag_b || tag_probe_items[3] != (uintptr_t)(static_buf_a + 32) || tag_probe_sizes[3] != 32) {
        printf("FAIL directed tag_init: static add after heap/tag update mismatch (calls=%zu)\n", tag_probe_calls);
        return false;
    }

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    tag_probe_calls = 0;
    vsf_pool_cfg_t cfg2 = {
        .pool_name_str = (const uint8_t *)"tag_static",
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
        .target_ptr = (uintptr_t)0xabcdef01u,
#endif
        .region_ptr = NULL,
        .item_init_fn = NULL,
    };
    memset(&p, 0, sizeof(p));
    vsf_pool_init(&p, 32, 16, &cfg2);

#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    const uintptr_t stag_a = (uintptr_t)0xabcdef01u;
    const uintptr_t stag_b = (uintptr_t)0x2468ace0u;
    if (vsf_pool_get_tag(&p) != stag_a) {
        printf("FAIL directed tag_init: static pool first get_tag mismatch\n");
        return false;
    }
#else
    const uintptr_t stag_a = (uintptr_t)NULL;
    const uintptr_t stag_b = (uintptr_t)NULL;
#endif

    if (!vsf_pool_add_buffer_ex(&p, (uintptr_t)static_buf_a, sizeof(static_buf_a), 32, tag_probe_init_cb)
    ||  tag_probe_calls != 2
    ||  tag_probe_tags[0] != stag_a || tag_probe_items[0] != (uintptr_t)static_buf_a || tag_probe_sizes[0] != 32
    ||  tag_probe_tags[1] != stag_a || tag_probe_items[1] != (uintptr_t)(static_buf_a + 32) || tag_probe_sizes[1] != 32) {
        printf("FAIL directed tag_init: static add before set_tag mismatch (calls=%zu)\n", tag_probe_calls);
        return false;
    }

#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    vsf_pool_set_tag(&p, stag_b);
    if (vsf_pool_get_tag(&p) != stag_b) {
        printf("FAIL directed tag_init: static pool updated get_tag mismatch\n");
        return false;
    }
#endif

    if (!vsf_pool_add_buffer_ex(&p, (uintptr_t)static_buf_b, sizeof(static_buf_b), 32, tag_probe_init_cb)
    ||  tag_probe_calls != 4
    ||  tag_probe_tags[2] != stag_b || tag_probe_items[2] != (uintptr_t)static_buf_b || tag_probe_sizes[2] != 32
    ||  tag_probe_tags[3] != stag_b || tag_probe_items[3] != (uintptr_t)(static_buf_b + 32) || tag_probe_sizes[3] != 32) {
        printf("FAIL directed tag_init: static add after set_tag mismatch (calls=%zu)\n", tag_probe_calls);
        return false;
    }

    for (unsigned i = 0; i < 4; ++i) {
        if (vsf_pool_alloc(&p) == 0) {
            printf("FAIL directed tag_init: alloc[%u] failed\n", i);
            return false;
        }
    }
    if (tag_probe_calls != 4) {
        printf("FAIL directed tag_init: alloc from static free_list called init_cb (calls=%zu)\n", tag_probe_calls);
        return false;
    }

    memset(&__pool_statistic_chain, 0, sizeof(__pool_statistic_chain));
    printf("PASS directed tag & item_init_fn contract (user_object=%d)\n",
           (int)(VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED));
    return true;
}

static bool run_directed_tests(void)
{
    const char *err = init_pool_env(24, 8, 1024, true, false);
    if (err != NULL) {
        printf("FAIL directed static init: %s\n", err);
        return false;
    }
    uint8_t tiny[4] = { 0 };
    if (vsf_pool_add_buffer(&pool_obj, (uintptr_t)tiny, sizeof(tiny), 4) != false) {
        printf("FAIL directed small item_size rejected check\n");
        return false;
    }
    if (vsf_pool_add_buffer(&pool_obj, (uintptr_t)tiny, 8, 24) != false) {
        printf("FAIL directed buffer_size < item_size rejected check\n");
        return false;
    }
    operation_t static_seq[] = {
        { .kind = OP_ALLOC, .key = 1 },
        { .kind = OP_ADD_BUFFER, .arg = 3 },
        { .kind = OP_ALLOC, .key = 2 },
        { .kind = OP_ALLOC, .key = 3 },
        { .kind = OP_ALLOC, .key = 4 },
        { .kind = OP_ALLOC, .key = 5 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_ALLOC, .key = 6 },
        { .kind = OP_ADD_BUFFER, .arg = 2 },
        { .kind = OP_ALLOC, .key = 7 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_FREE, .arg = 0 },
    };
    for (size_t i = 0; i < COUNT(static_seq); ++i) {
        err = exec_op(&static_seq[i]);
        if (err != NULL) {
            printf("FAIL directed static step=%zu: %s\n", i + 1, err);
            return false;
        }
    }
#if VSF_POOL_CFG_SUPPORT_USER_OBJECT == ENABLED
    vsf_pool_set_tag(&pool_obj, (uintptr_t)0xdeadbeefu);
    expected_cb_tag = (uintptr_t)0xdeadbeefu;
    if (vsf_pool_get_tag(&pool_obj) != (uintptr_t)0xdeadbeefu) {
        printf("FAIL directed tag set/get\n");
        return false;
    }
#endif
    printf("PASS directed static buffer, boundary rejects, LIFO and tag\n");

    err = init_pool_env(32, 16, 160, true, true);
    if (err != NULL) {
        printf("FAIL directed feed init: %s\n", err);
        return false;
    }
    operation_t feed_seq[] = {
        { .kind = OP_ALLOC, .key = 10 },
        { .kind = OP_ALLOC, .key = 11 },
        { .kind = OP_ALLOC, .key = 12 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_ALLOC, .key = 13 },
        { .kind = OP_ADD_BUFFER, .arg = 1 },
        { .kind = OP_ALLOC, .key = 14 },
        { .kind = OP_ALLOC, .key = 15 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_FREE, .arg = 0 },
        { .kind = OP_FREE, .arg = 0 },
    };
    for (size_t i = 0; i < COUNT(feed_seq); ++i) {
        err = exec_op(&feed_seq[i]);
        if (err != NULL) {
            printf("FAIL directed feed-on-heap step=%zu: %s\n", i + 1, err);
            return false;
        }
    }
    if (heap_fed_count != 2 || feed_oom_count != 1) {
        printf("FAIL directed feed counts: heap_fed=%zu feed_oom=%zu\n",
               heap_fed_count, feed_oom_count);
        return false;
    }
    printf("PASS directed feed-on-heap, heap OOM hook, reuse and add_buffer cutoff\n");

    static const unsigned aligns[] = { 8, 16, 32, 64 };
    for (size_t i = 0; i < COUNT(aligns); ++i) {
        err = init_pool_env(32, aligns[i], 2048, true, true);
        if (err != NULL) {
            printf("FAIL directed align=%u init: %s\n", aligns[i], err);
            return false;
        }
        for (unsigned k = 0; k < 4; ++k) {
            operation_t op = { .kind = OP_ALLOC, .key = 100u + k };
            err = exec_op(&op);
            if (err != NULL) {
                printf("FAIL directed align=%u alloc=%u: %s\n", aligns[i], k, err);
                return false;
            }
        }
    }
    printf("PASS directed feed-on-heap alignments (8,16,32,64)\n");
    if (!run_tag_and_init_cb_tests()) {
        return false;
    }
    if (!run_u16_capacity_tests()) {
        return false;
    }
    return true;
}

static const char *find_substr(const char *start, const char *end, const char *needle)
{
    size_t len = strlen(needle);
    if (len == 0 || (size_t)(end - start) < len) {
        return NULL;
    }
    for (const char *p = start; p + len <= end; ++p) {
        if (memcmp(p, needle, len) == 0) {
            return p;
        }
    }
    return NULL;
}

static const char *find_matching(const char *open_pos, const char *end, char open_ch, char close_ch)
{
    int depth = 0;
    bool in_str = false;
    for (const char *p = open_pos; p < end; ++p) {
        if (in_str) {
            if (*p == '\\' && p + 1 < end) {
                ++p;
            } else if (*p == '"') {
                in_str = false;
            }
            continue;
        }
        if (*p == '"') {
            in_str = true;
        } else if (*p == open_ch) {
            ++depth;
        } else if (*p == close_ch) {
            --depth;
            if (depth == 0) {
                return p;
            }
        }
    }
    return NULL;
}

static bool parse_i64_bigint(const char *start, const char *end, const char *key, int64_t *out)
{
    const char *pos = find_substr(start, end, key);
    if (pos == NULL) {
        return false;
    }
    pos = find_substr(pos + strlen(key), end, "#bigint");
    if (pos == NULL) {
        return false;
    }
    pos += 7;
    while (pos < end && *pos != '-' && !isdigit((unsigned char)*pos)) {
        ++pos;
    }
    if (pos >= end) {
        return false;
    }
    bool neg = false;
    if (*pos == '-') {
        neg = true;
        ++pos;
    }
    int64_t val = 0;
    while (pos < end && isdigit((unsigned char)*pos)) {
        val = val * 10 + (int64_t)(*pos - '0');
        ++pos;
    }
    *out = neg ? -val : val;
    return true;
}

static bool parse_bool_field(const char *start, const char *end, const char *key, bool *out)
{
    const char *pos = find_substr(start, end, key);
    if (pos == NULL) {
        return false;
    }
    pos = find_substr(pos + strlen(key), end, ":");
    if (pos == NULL) {
        return false;
    }
    ++pos;
    while (pos < end && isspace((unsigned char)*pos)) {
        ++pos;
    }
    if (end - pos >= 4 && memcmp(pos, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (end - pos >= 5 && memcmp(pos, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool parse_int_array(const char *arr_open, const char *arr_close,
                            int64_t *out, size_t *out_len)
{
    *out_len = 0;
    const char *p = arr_open + 1;
    while (p < arr_close) {
        const char *o1 = find_substr(p, arr_close, "{");
        if (o1 == NULL) {
            break;
        }
        const char *o2 = find_matching(o1, arr_close, '{', '}');
        if (o2 == NULL || *out_len >= ITF_MAX_ITEMS) {
            return false;
        }
        int64_t v = 0;
        if (!parse_i64_bigint(o1, o2, "{", &v)) {
            return false;
        }
        out[(*out_len)++] = v;
        p = o2 + 1;
    }
    return true;
}

static bool parse_itf_state(const char *start, const char *end, itf_state_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!parse_i64_bigint(start, end, "freeCnt\"", &out->free_cnt)) return false;
    if (!parse_i64_bigint(start, end, "usedCnt\"", &out->used_cnt)) return false;
    if (!parse_i64_bigint(start, end, "totalBacked\"", &out->total_backed)) return false;
    if (!parse_i64_bigint(start, end, "heapFed\"", &out->heap_fed)) return false;
    if (!parse_i64_bigint(start, end, "lastAllocRes\"", &out->last_alloc_res)) return false;
    if (!parse_bool_field(start, end, "isNoFeedOnHeap\"", &out->is_no_feed_on_heap)) return false;

    const char *fl_key = find_substr(start, end, "freeList\"");
    const char *fl_open = fl_key != NULL ? find_substr(fl_key, end, "[") : NULL;
    const char *fl_close = fl_open != NULL ? find_matching(fl_open, end, '[', ']') : NULL;
    if (fl_close == NULL || !parse_int_array(fl_open, fl_close, out->free_list, &out->free_list_len)) {
        return false;
    }

    const char *al_key = find_substr(start, end, "allocated\"");
    const char *set_key = al_key != NULL ? find_substr(al_key, end, "\"#set\"") : NULL;
    const char *al_open = set_key != NULL ? find_substr(set_key, end, "[") : NULL;
    const char *al_close = al_open != NULL ? find_matching(al_open, end, '[', ']') : NULL;
    if (al_close == NULL || !parse_int_array(al_open, al_close, out->alloc_ids, &out->alloc_len)) {
        return false;
    }
    return true;
}

static bool itf_alloc_contains(const itf_state_t *st, int64_t id)
{
    for (size_t i = 0; i < st->alloc_len; ++i) {
        if (st->alloc_ids[i] == id) {
            return true;
        }
    }
    return false;
}

static bool replay_itf_file(const char *path)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        printf("FAIL itf %s: cannot open file\n", path);
        return false;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return false;
    }
    long fsize = ftell(fp);
    if (fsize <= 0 || fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return false;
    }
    char *buf = malloc((size_t)fsize + 1);
    if (buf == NULL) {
        fclose(fp);
        return false;
    }
    size_t nread = fread(buf, 1, (size_t)fsize, fp);
    fclose(fp);
    buf[nread] = '\0';

    const char *end = buf + nread;
    const char *states_key = find_substr(buf, end, "\"states\"");
    const char *arr_open = states_key != NULL ? find_substr(states_key, end, "[") : NULL;
    const char *arr_close = arr_open != NULL ? find_matching(arr_open, end, '[', ']') : NULL;
    if (arr_close == NULL) {
        printf("FAIL itf %s: malformed states array\n", path);
        free(buf);
        return false;
    }

    size_t nstates = 0;
    const char *p = arr_open + 1;
    while (p < arr_close) {
        const char *st_open = find_substr(p, arr_close, "{");
        if (st_open == NULL) {
            break;
        }
        const char *st_close = find_matching(st_open, arr_close, '{', '}');
        if (st_close == NULL || nstates >= ITF_MAX_STATES) {
            printf("FAIL itf %s: state parse overflow\n", path);
            free(buf);
            return false;
        }
        if (!parse_itf_state(st_open, st_close, &itf_states[nstates])) {
            printf("FAIL itf %s state=%zu: parse error\n", path, nstates);
            free(buf);
            return false;
        }
        ++nstates;
        p = st_close + 1;
    }
    free(buf);

    if (nstates == 0) {
        printf("FAIL itf %s: empty trace\n", path);
        return false;
    }

    const char *err = init_pool_env(32, 16, 160, true, true);
    if (err != NULL) {
        printf("FAIL itf %s init: %s\n", path, err);
        return false;
    }

    uintptr_t id_to_ptr[ITF_MAX_ITEMS] = { 0 };
    class_internal(&pool_obj, this_ptr, vsf_pool_t);
    size_t ops = 0;

    for (size_t s = 0; s < nstates; ++s) {
        const itf_state_t *cur = &itf_states[s];
        if (s > 0) {
            const itf_state_t *prev = &itf_states[s - 1];
            if (cur->total_backed > prev->total_backed && cur->heap_fed == prev->heap_fed) {
                unsigned batch = (unsigned)(cur->total_backed - prev->total_backed);
                size_t before_cnt = item_count;
                operation_t op = { .kind = OP_ADD_BUFFER, .arg = batch };
                err = exec_op(&op);
                if (err != NULL) {
                    printf("FAIL itf %s state=%zu add_buffer: %s\n", path, s, err);
                    return false;
                }
                for (unsigned i = 0; i < batch; ++i) {
                    id_to_ptr[prev->total_backed + i] = items[before_cnt + i].ptr;
                }
                ++ops;
            } else if (cur->alloc_len > prev->alloc_len) {
                operation_t op = { .kind = OP_ALLOC, .key = (uint32_t)(0x51a70000u + s) };
                err = exec_op(&op);
                if (err != NULL || last_alloc_ptr == 0) {
                    printf("FAIL itf %s state=%zu alloc: %s\n",
                           path, s, err != NULL ? err : "unexpected NULL");
                    return false;
                }
                if (cur->heap_fed > prev->heap_fed) {
                    id_to_ptr[cur->last_alloc_res] = last_alloc_ptr;
                } else if (id_to_ptr[cur->last_alloc_res] != last_alloc_ptr) {
                    printf("FAIL itf %s state=%zu: LIFO alloc pointer mismatch\n", path, s);
                    return false;
                }
                ++ops;
            } else if (cur->alloc_len < prev->alloc_len) {
                int64_t rem_id = -1;
                for (size_t i = 0; i < prev->alloc_len; ++i) {
                    if (!itf_alloc_contains(cur, prev->alloc_ids[i])) {
                        rem_id = prev->alloc_ids[i];
                        break;
                    }
                }
                if (rem_id < 0 || id_to_ptr[rem_id] == 0) {
                    printf("FAIL itf %s state=%zu: cannot identify freed ID\n", path, s);
                    return false;
                }
                int idx = find_item_by_ptr(id_to_ptr[rem_id]);
                if (idx < 0 || !items[idx].live) {
                    printf("FAIL itf %s state=%zu: freed ID not live\n", path, s);
                    return false;
                }
                vsf_pool_free(&pool_obj, items[idx].ptr);
                items[idx].live = false;
                err = check_pool();
                if (err != NULL) {
                    printf("FAIL itf %s state=%zu free: %s\n", path, s, err);
                    return false;
                }
                ++ops;
            } else {
                operation_t op = { .kind = OP_ALLOC, .key = (uint32_t)(0x51a70000u + s) };
                err = exec_op(&op);
                if (err != NULL || last_alloc_ptr != 0) {
                    printf("FAIL itf %s state=%zu reject: %s\n",
                           path, s, err != NULL ? err : "expected NULL");
                    return false;
                }
                ++ops;
            }
        }

        if (vsf_this.free_cnt != cur->free_cnt
        ||  vsf_this.used_cnt != cur->used_cnt
        ||  (int64_t)item_count != cur->total_backed
        ||  (int64_t)heap_fed_count != cur->heap_fed
        ||  (vsf_this.statistic.is_no_feed_on_heap != 0) != cur->is_no_feed_on_heap) {
            printf("FAIL itf %s state=%zu: count or feed flag mismatch\n", path, s);
            return false;
        }
        vsf_slist_node_t *node = (vsf_slist_node_t *)vsf_this.free_list.head;
        for (size_t k = 0; k < cur->free_list_len; ++k) {
            if (node == NULL || (uintptr_t)node != id_to_ptr[cur->free_list[k]]) {
                printf("FAIL itf %s state=%zu: free_list[%zu] order mismatch\n", path, s, k);
                return false;
            }
            node = node->next;
        }
        if (node != NULL) {
            printf("FAIL itf %s state=%zu: free_list longer than Quint state\n", path, s);
            return false;
        }
    }

    printf("PASS itf %s states=%zu/%zu ops=%zu\n", path, nstates, nstates, ops);
    return true;
}

int main(int argc, char **argv)
{
    static const struct {
        uint32_t seed;
        unsigned item_size;
        unsigned align;
        size_t heap_bytes;
        bool allow_heap_feed;
        bool allow_add_buffer;
        size_t steps;
    } suites[] = {
        { UINT32_C(0x51a7c0de), 16, 8,  0,    false, true,  30000 },
        { UINT32_C(0x9e3779b9), 32, 16, 1024, true,  false, 30000 },
        { UINT32_C(0xc001d00d), 24, 8,  2048, true,  true,  30000 },
        { UINT32_C(0x243f6a88), 64, 32, 4096, true,  true,  30000 },
    };

    setvbuf(stdout, NULL, _IONBF, 0);

    if (argc >= 3 && strcmp(argv[1], "--itf") == 0) {
        bool ok = true;
        for (int i = 2; i < argc; ++i) {
            if (!replay_itf_file(argv[i])) {
                ok = false;
            }
        }
        return ok ? 0 : 1;
    }

    bool directed = argc == 2 && strcmp(argv[1], "--directed") == 0;
    if (argc != 1 && !directed) {
        fprintf(stderr, "usage: %s [--directed | --itf <trace.itf.json>...]\n", argv[0]);
        return 2;
    }

    bool passed = run_directed_tests();
    if (!directed && passed) {
        for (size_t i = 0; i < COUNT(suites); ++i) {
            if (!run_random_suite(suites[i].seed, suites[i].item_size, suites[i].align,
                                  suites[i].heap_bytes, suites[i].allow_heap_feed,
                                  suites[i].allow_add_buffer, suites[i].steps)) {
                passed = false;
            }
        }
    }

    if (!passed) {
        return 1;
    }
    printf("PASS total_ops=%" PRIu64 " add_buffer=%" PRIu64 " alloc=%" PRIu64
           " free=%" PRIu64 " write=%" PRIu64 "\n",
           stat_steps, stat_ops[OP_ADD_BUFFER], stat_ops[OP_ALLOC],
           stat_ops[OP_FREE], stat_ops[OP_WRITE]);
    printf("alloc_from_free=%" PRIu64 " alloc_from_heap=%" PRIu64
           " alloc_null=%" PRIu64 " init_calls=%" PRIu64 "\n",
           stat_alloc_from_free, stat_alloc_from_heap, stat_alloc_null, stat_init_calls);
    return 0;
}
