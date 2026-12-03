#include HEAP_SOURCE

#include <ctype.h>
#include <inttypes.h>
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GRANULE       VSF_HEAP_CFG_MCB_ALIGN
#define HEADER        sizeof(vsf_heap_mcb_t)
#define ARENA_BYTES   16384
#define SLOT_COUNT    32
#define TRACE_STEPS   1024
#define RUN_STEPS     30000
#define ITF_SCALE     8
#define ITF_MAX_ITEMS 16
#define COUNT(a)      (sizeof(a) / sizeof((a)[0]))

typedef enum operation_kind_t {
    MALLOC, MALLOC_ALIGNED, FREE, REALLOC, WRITE, OP_COUNT
} operation_kind_t;

typedef struct operation_t {
    operation_kind_t kind;
    unsigned slot;
    unsigned size;
    unsigned align;
    uint32_t key;
} operation_t;

typedef struct interval_t {
    uint8_t *base;
    size_t size;
    size_t align;
    size_t written;
    uint32_t key;
} interval_t;

typedef struct block_t {
    size_t span;
    unsigned owner;
    bool listed;
} block_t;

typedef struct itf_item_t {
    uint64_t base;
    uint64_t req_size;
    uint64_t align;
    uint64_t content_len;
} itf_item_t;

typedef struct itf_state_t {
    uint64_t all_size;
    size_t count;
    itf_item_t items[ITF_MAX_ITEMS];
} itf_state_t;

static VSF_CAL_ALIGN(256) uint8_t arena[ARENA_BYTES];
static interval_t intervals[SLOT_COUNT];
static interval_t before_intervals[SLOT_COUNT];
static block_t blocks[ARENA_BYTES / GRANULE];
static operation_t trace[TRACE_STEPS + SLOT_COUNT];
static operation_t reduced[COUNT(trace)];
static operation_t trial[COUNT(trace)];
static size_t arena_size;
static size_t managed;
static size_t used;
static size_t peak;
static size_t executed;
static size_t operations[OP_COUNT];
static size_t failed_allocs;
static size_t failed_resizes;
static size_t grows;
static size_t shrinks;
static size_t moved;
static const char *const op_names[] = {
    "malloc", "malloc_aligned", "free", "realloc", "write",
};
static const char invalid_trace[] = "invalid trace";

static vsf_gint_state_t irq_enabled = 1;
static bool irq_in_isr = false;
static bool irq_observer_active = false;
static bool irq_pending = false;
static bool irq_fire_pre_done = false;
static size_t irq_protect_enters = 0;
static size_t irq_protect_exits = 0;
static size_t irq_low_get_fl_seq = 0;
static size_t irq_commit_observed = 0;
static size_t irq_unprotected_commit = 0;
static size_t irq_stale_candidate = 0;
static size_t irq_pre_witness = 0;
static size_t irq_post_witness = 0;
static size_t irq_isr_req_size = 64;
static uint8_t *irq_isr_ptrs[8];
static size_t irq_isr_sizes[8];
static size_t irq_isr_count = 0;
static vsf_dlist_t *(*irq_orig_get_freelist)(vsf_heap_t *, uint_fast32_t, bool) = NULL;

static void fill_content(uint8_t *base, size_t len, uint32_t key);

static void irq_fire_pending(bool is_pre)
{
    if (!irq_observer_active || !irq_pending || irq_enabled == 0 || irq_in_isr) {
        return;
    }
    irq_pending = false;
    irq_in_isr = true;
    if (is_pre) {
        ++irq_pre_witness;
    } else {
        ++irq_post_witness;
    }
    uint8_t *p = vsf_heap_malloc((uint_fast32_t)irq_isr_req_size);
    if (p != NULL && irq_isr_count < COUNT(irq_isr_ptrs)) {
        fill_content(p, irq_isr_req_size, UINT32_C(0x70000000) + (uint32_t)irq_isr_count);
        irq_isr_ptrs[irq_isr_count] = p;
        irq_isr_sizes[irq_isr_count] = irq_isr_req_size;
        ++irq_isr_count;
    }
    irq_in_isr = false;
}

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_gint_state_t vsf_get_interrupt(void)
{
    return irq_enabled;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = irq_enabled;
    irq_enabled = level;
    ++irq_protect_exits;
    if (irq_enabled != 0) {
        irq_fire_pending(false);
    }
    return prev;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = irq_enabled;
    irq_enabled = 0;
    ++irq_protect_enters;
    return prev;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    vsf_gint_state_t prev = irq_enabled;
    irq_enabled = 1;
    irq_fire_pending(false);
    return prev;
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

static size_t round_up(size_t value, size_t align)
{
    return (value + align - 1) & ~(align - 1);
}

static size_t min_size(size_t left, size_t right)
{
    return left < right ? left : right;
}

static size_t max_size(size_t left, size_t right)
{
    return left > right ? left : right;
}

static size_t block_offset(const uint8_t *base)
{
    return ((uintptr_t)base - (uintptr_t)arena - HEADER) & ~(size_t)(GRANULE - 1);
}

static unsigned bucket_of(size_t span)
{
    unsigned bucket = 0;
    for (; span >= 32 && bucket + 1 < VSF_HEAP_CFG_FREELIST_NUM; span >>= 1) {
        ++bucket;
    }
    return bucket;
}

static uint8_t content_byte(uint32_t key, size_t offset)
{
    uint32_t value = key + (uint32_t)offset * UINT32_C(0x9e3779b9);
    return (uint8_t)(value ^ (value >> 16) ^ (value >> 24));
}

static void fill_content(uint8_t *base, size_t len, uint32_t key)
{
    for (size_t i = 0; i < len; ++i) {
        base[i] = content_byte(key, i);
    }
}

static bool verify_content(const uint8_t *base, size_t len, uint32_t key)
{
    for (size_t i = 0; i < len; ++i) {
        if (base[i] != content_byte(key, i)) {
            return false;
        }
    }
    return true;
}

static bool interval_equal(const interval_t *a, const interval_t *b)
{
    return a->base == b->base
        && a->size == b->size
        && a->align == b->align
        && a->written == b->written;
}

static bool heap_step_allows(operation_kind_t kind)
{
    if (kind == WRITE) {
        for (unsigned i = 0; i < SLOT_COUNT; ++i) {
            if (before_intervals[i].base != intervals[i].base
            ||  before_intervals[i].size != intervals[i].size
            ||  before_intervals[i].align != intervals[i].align) {
                return false;
            }
        }
        return true;
    }

    size_t removed_count = 0;
    size_t added_count = 0;
    interval_t removed_item = { 0 };
    interval_t added_item = { 0 };

    for (unsigned i = 0; i < SLOT_COUNT; ++i) {
        if (before_intervals[i].base == NULL) {
            continue;
        }
        bool found = false;
        for (unsigned j = 0; j < SLOT_COUNT; ++j) {
            if (intervals[j].base != NULL && interval_equal(&before_intervals[i], &intervals[j])) {
                found = true;
                break;
            }
        }
        if (!found) {
            removed_item = before_intervals[i];
            ++removed_count;
        }
    }

    for (unsigned i = 0; i < SLOT_COUNT; ++i) {
        if (intervals[i].base == NULL) {
            continue;
        }
        bool found = false;
        for (unsigned j = 0; j < SLOT_COUNT; ++j) {
            if (before_intervals[j].base != NULL && interval_equal(&intervals[i], &before_intervals[j])) {
                found = true;
                break;
            }
        }
        if (!found) {
            added_item = intervals[i];
            ++added_count;
        }
    }

    if (removed_count == 0 && added_count == 0) {
        return true;
    }
    if (removed_count == 0 && added_count == 1) {
        return added_item.written == added_item.size;
    }
    if (removed_count == 1 && added_count == 0) {
        return true;
    }
    if (removed_count == 1 && added_count == 1) {
        return added_item.align == removed_item.align
            && added_item.written == min_size(removed_item.size, added_item.size);
    }
    return false;
}

static const char *check_heap(size_t transient_old_span)
{
    memset(blocks, 0, arena_size / GRANULE * sizeof(blocks[0]));
    unsigned previous = 0;
    size_t parsed_blocks = 0;
    bool saw_sentinel = false;

    for (size_t offset = 0; offset <= managed;) {
        const vsf_heap_mcb_t *mcb = (const void *)(arena + offset);
        size_t span = (size_t)mcb->linear.next * GRANULE;
        if (mcb->magic != VSF_HEAP_MCB_MAGIC
        ||  (offset == managed ? span != 0 : span <= HEADER || span > managed - offset)) {
            return "invLayout: invalid MCB span or magic";
        }
        if (mcb->linear.prev != previous) {
            return "invPrevNext: incorrect backward offset";
        }
        if (offset == managed) {
            if (mcb->node.prev != NULL || mcb->node.next != NULL) {
                return "invFreelistExact: linked sentinel";
            }
            saw_sentinel = true;
            break;
        }
        blocks[offset / GRANULE].span = span;
        previous = mcb->linear.next;
        offset += span;
        ++parsed_blocks;
    }
    if (!saw_sentinel || parsed_blocks == 0) {
        return "invLayout: missing sentinel or empty MCB chain";
    }

    if (__vsf_heap.freelist_num != VSF_HEAP_CFG_FREELIST_NUM
    ||  __vsf_heap.freelist != __vsf_heap.__freelist) {
        return "invFreelistExact: invalid bucket table";
    }
    for (unsigned bucket = 0; bucket < VSF_HEAP_CFG_FREELIST_NUM; ++bucket) {
        const vsf_dlist_t *list = &__vsf_heap.__freelist[bucket];
        const vsf_dlist_node_t *prior = NULL;
        for (const vsf_dlist_node_t *node = list->head; node != NULL; node = node->next) {
            uintptr_t raw = (uintptr_t)node;
            uintptr_t base_addr = (uintptr_t)arena + offsetof(vsf_heap_mcb_t, node);
            if (raw < base_addr) {
                return "invFreelistExact: bucket points before arena";
            }
            size_t offset = (size_t)(raw - base_addr);
            if (offset >= managed || offset % GRANULE != 0) {
                return "invFreelistExact: bucket points outside MCB chain";
            }
            block_t *block = &blocks[offset / GRANULE];
            if (block->span == 0 || block->listed || node->prev != prior
            ||  bucket != bucket_of(block->span)
            ||  __vsf_heap.get_freelist(&__vsf_heap.use_as__vsf_heap_t, (uint_fast32_t)block->span, false) != list) {
                return "invFreelistExact: invalid, duplicate or misbucketed node";
            }
            block->listed = true;
            prior = node;
        }
        if (prior != list->tail) {
            return "invFreelistExact: incorrect bucket tail";
        }
    }

    size_t live_count = 0;
    for (unsigned i = 0; i < SLOT_COUNT; ++i) {
        const interval_t *entry = &intervals[i];
        if (entry->base == NULL) {
            continue;
        }
        ++live_count;
        uintptr_t address = (uintptr_t)entry->base;
        if (address < (uintptr_t)arena + HEADER) {
            return "invAllocPayload: pointer before first payload";
        }
        size_t offset = (size_t)(address - (uintptr_t)arena);
        if (offset >= managed || entry->size == 0 || entry->written == 0
        ||  entry->size > managed - offset || entry->written > entry->size
        ||  (entry->align != 0 && address % entry->align != 0)) {
            return "invAllocPayload: invalid payload bounds, alignment or content length";
        }
        size_t start = block_offset(entry->base);
        size_t buf_off = offset - start;
        if (buf_off < HEADER || buf_off >= HEADER + GRANULE) {
            return "invAllocPayload: bufOff outside [HEADER, HEADER + GRANULE)";
        }
        block_t *block = &blocks[start / GRANULE];
        if (block->span == 0 || block->listed || block->owner != 0) {
            return "invRefinement: live interval lacks a unique allocated MCB";
        }
        size_t end = start + block->span;
        size_t payload_end = round_up(offset + entry->size, GRANULE);
        if (offset + entry->size > end || payload_end > end || end - payload_end > HEADER
        ||  vsf_heap_size(entry->base) != end - offset) {
            return "invAllocPayload: invalid capacity or unclaimed tail";
        }
        for (unsigned j = i + 1; j < SLOT_COUNT; ++j) {
            const interval_t *other = &intervals[j];
            if (other->base == NULL) {
                continue;
            }
            uintptr_t a_lo = (uintptr_t)entry->base;
            uintptr_t a_hi = a_lo + entry->size;
            uintptr_t b_lo = (uintptr_t)other->base;
            uintptr_t b_hi = b_lo + other->size;
            if (a_lo < b_hi && b_lo < a_hi) {
                return "invRefinement: overlapping live intervals";
            }
        }
        block->owner = i + 1;
        if (!verify_content(entry->base, entry->size, entry->key)) {
            return "invRefinement: written prefix changed";
        }
    }

    size_t largest = 0;
    size_t block_count = 0;
    bool previous_free = false;
    used = 0;
    for (size_t offset = 0; offset < managed;) {
        const block_t *block = &blocks[offset / GRANULE];
        const vsf_heap_mcb_t *mcb = (const void *)(arena + offset);
        if (block->listed) {
            if (previous_free) {
                return "invNoAdjacentFree: adjacent free MCBs";
            }
            largest = max_size(largest, block->span);
        } else {
            if (block->owner == 0) {
                return "invRefinement: allocated MCB has no live interval";
            }
            if (mcb->node.prev != NULL || mcb->node.next != NULL) {
                return "invFreelistExact: allocated MCB has freelist links";
            }
            used += block->span;
        }
        previous_free = block->listed;
        ++block_count;
        offset += block->span;
    }
    peak = max_size(peak, used + transient_old_span);
    vsf_heap_statistics_t stats;
    vsf_heap_statistics(&stats);
    if (stats.all_size != arena_size || stats.used_size != used
    ||  stats.max_used_size != peak || peak > managed
    ||  stats.largest_free_block != largest) {
        return "invStats: incorrect total, used, peak or largest free size";
    }
    if (live_count == 0
    &&  (used != 0 || block_count != 1 || !blocks[0].listed || largest != managed)) {
        return "invReclaimComplete: empty heap did not return to one free MCB";
    }
    return NULL;
}

static bool block_can_fit(uintptr_t start, size_t span, size_t size, size_t align)
{
    size_t req = round_up(size, 4);
    uintptr_t buf = align > 1 ? round_up(start + HEADER, align) : start + HEADER;
    if (align > 1) {
        while ((size_t)(buf - start) <= span) {
            uintptr_t mcb_new = (buf - HEADER) & ~(uintptr_t)(GRANULE - 1);
            size_t margin = (size_t)(mcb_new - start);
            if (margin > 0 && margin <= HEADER) {
                buf += align;
            } else {
                break;
            }
        }
    }
    if ((size_t)(buf - start) > span) {
        return false;
    }
    uintptr_t mcb_new = (buf - HEADER) & ~(uintptr_t)(GRANULE - 1);
    size_t margin = (size_t)(mcb_new - start);
    if (margin > 0 && margin <= HEADER) {
        return false;
    }
    return (size_t)(buf - start) + req <= span;
}

static bool can_allocate(size_t size, size_t align)
{
    for (size_t offset = 0; offset < managed;) {
        const block_t *block = &blocks[offset / GRANULE];
        if (block->listed && block_can_fit((uintptr_t)arena + offset, block->span, size, align)) {
            return true;
        }
        offset += block->span;
    }
    return false;
}

static const char *step(const operation_t *op)
{
    interval_t *entry = &intervals[op->slot];
    size_t transient_old_span = 0;
    bool allocation = op->kind == MALLOC || op->kind == MALLOC_ALIGNED;
    if (allocation != (entry->base == NULL)) {
        return invalid_trace;
    }

    memcpy(before_intervals, intervals, sizeof(intervals));
    ++executed;
    ++operations[op->kind];

    if (allocation) {
        size_t align = op->kind == MALLOC ? VSF_HEAP_ALIGN : op->align;
        bool feasible = can_allocate(op->size, align);
        uint8_t *base = op->kind == MALLOC ? vsf_heap_malloc(op->size)
                                           : vsf_heap_malloc_aligned(op->size, align);
        if ((base != NULL) != feasible) {
            return "invAllocFeasibility: malloc result disagrees with free-block fit";
        }
        if (base != NULL) {
            uint32_t key = op->key != 0 ? op->key : UINT32_C(0x13579bdf);
            fill_content(base, op->size, key);
            *entry = (interval_t){
                .base = base,
                .size = op->size,
                .align = align,
                .written = op->size,
                .key = key,
            };
        } else {
            ++failed_allocs;
        }
    } else if (op->kind == REALLOC) {
        uint8_t *old = entry->base;
        size_t old_size = entry->size;
        uint32_t old_key = entry->key;
        size_t offset = block_offset(old);
        size_t span = blocks[offset / GRANULE].span;
        size_t next = offset + span;
        size_t capacity = (uintptr_t)arena + next - (uintptr_t)old;
        if (next < managed && blocks[next / GRANULE].listed) {
            capacity += blocks[next / GRANULE].span;
        }
        bool feasible = op->size <= capacity || can_allocate(op->size, entry->align);
        grows += op->size > old_size;
        shrinks += op->size < old_size;
        uint8_t *base = entry->align == VSF_HEAP_ALIGN
                      ? vsf_heap_realloc(old, op->size)
                      : vsf_heap_realloc_aligned(old, op->size, entry->align);
        if ((base != NULL) != feasible) {
            return "invAllocFeasibility: realloc result disagrees with available capacity";
        }
        if (base != NULL) {
            if (base != old) {
                transient_old_span = span;
                ++moved;
            }
            size_t kept = min_size(old_size, op->size);
            if (!verify_content(base, kept, old_key)) {
                return "invRefinement: realloc corrupted preserved prefix";
            }
            if (op->size > old_size) {
                for (size_t i = old_size; i < op->size; ++i) {
                    base[i] = content_byte(old_key, i);
                }
            }
            entry->base = base;
            entry->size = op->size;
            entry->written = kept;
        } else {
            ++failed_resizes;
            const char *error = check_heap(0);
            if (error != NULL && strncmp(error, "invRefinement:", 14) == 0) {
                return "invRefinement: failed realloc lost the original allocation or content";
            }
            return error;
        }
    } else if (op->kind == FREE) {
        if (!verify_content(entry->base, entry->size, entry->key)) {
            return "invRefinement: content changed before free";
        }
        vsf_heap_free(entry->base);
        *entry = (interval_t){ 0 };
    } else {
        uint32_t key = op->key != 0 ? op->key : UINT32_C(0x2468ace1);
        entry->key = key;
        entry->written = entry->size;
        fill_content(entry->base, entry->written, entry->key);
    }

    if (!heap_step_allows(op->kind)) {
        return "invRefinement: abstract interval transition disallowed";
    }
    return check_heap(transient_old_span);
}

static const char *init_heap(size_t bytes)
{
    if (bytes > ARENA_BYTES || bytes <= 2 * HEADER || bytes % GRANULE != 0) {
        return "invLayout: unsupported arena size";
    }
    arena_size = bytes;
    managed = (bytes - HEADER) & ~(size_t)(GRANULE - 1);
    peak = 0;
    memset(arena, 0, bytes);
    memset(intervals, 0, sizeof(intervals));
    memset(before_intervals, 0, sizeof(before_intervals));
    vsf_heap_init();
    vsf_heap_add_buffer(arena, (uint_fast32_t)bytes);
    return check_heap(0);
}

static const char *replay(const operation_t *ops, size_t count, size_t bytes, size_t *failure)
{
    const char *error = init_heap(bytes);
    *failure = 0;
    while (error == NULL && *failure < count) {
        error = step(&ops[(*failure)++]);
    }
    return error;
}

static size_t minimize(const operation_t *ops, size_t count, size_t bytes, const char *error)
{
    memcpy(reduced, ops, count * sizeof(*ops));
    for (size_t pieces = 2; count != 0;) {
        size_t chunk = (count + pieces - 1) / pieces;
        bool shortened = false;
        for (size_t start = 0; start < count; start += chunk) {
            size_t end = start + chunk < count ? start + chunk : count;
            memcpy(trial, reduced, start * sizeof(*ops));
            memcpy(trial + start, reduced + end, (count - end) * sizeof(*ops));
            size_t failure;
            const char *result = replay(trial, count - (end - start), bytes, &failure);
            if (result != NULL && strcmp(result, error) == 0) {
                count = failure;
                memcpy(reduced, trial, count * sizeof(*ops));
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

static void report(const char *name, uint32_t seed, size_t bytes, size_t step_number,
                   const operation_t *ops, size_t count, const char *error)
{
    printf("FAIL %s seed=0x%08" PRIx32 " arena=%zu step=%zu: %s\n",
           name, seed, bytes, step_number, error);
    count = minimize(ops, count, bytes, error);
    printf("minimized sequence (%zu operations):\n", count);
    for (size_t i = 0; i < count; ++i) {
        const operation_t *op = &reduced[i];
        printf("  %zu %s slot=%u size=%u align=%u key=0x%08" PRIx32 "\n",
               i + 1, op_names[op->kind], op->slot, op->size, op->align, op->key);
    }
}

static uint32_t random_word(uint32_t *state)
{
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    return *state = value;
}

static operation_t next_operation(uint32_t *state, size_t bytes)
{
    static const unsigned alignments[] = { 0, 4, 8, 16, 32, 64, 128, 256 };
    operation_t op = { .slot = random_word(state) % SLOT_COUNT };
    unsigned choice = random_word(state);
    unsigned span = choice % 5 == 0 ? (unsigned)bytes
                  : (choice % 5 == 1 ? (unsigned)(bytes / 3) : (unsigned)(bytes / 8));
    if (span < 16) {
        span = 16;
    }
    unsigned size = 1 + random_word(state) % span;
    if (intervals[op.slot].base == NULL) {
        op.kind = (choice & 1) ? MALLOC : MALLOC_ALIGNED;
        op.size = size;
        op.align = op.kind == MALLOC ? VSF_HEAP_ALIGN
                                     : alignments[random_word(state) % COUNT(alignments)];
        op.key = random_word(state);
    } else if (choice % 5 < 2) {
        op.kind = FREE;
    } else if (choice % 5 < 4) {
        op.kind = REALLOC;
        op.size = size;
        op.align = (unsigned)intervals[op.slot].align;
    } else {
        op.kind = WRITE;
        op.key = random_word(state);
    }
    return op;
}

static bool run_random(uint32_t seed, size_t bytes)
{
    uint32_t state = seed;
    for (size_t done = 0; done < RUN_STEPS;) {
        const char *error = init_heap(bytes);
        size_t count = 0;
        while (error == NULL && done < RUN_STEPS && count < TRACE_STEPS) {
            trace[count] = next_operation(&state, bytes);
            error = step(&trace[count++]);
            ++done;
        }
        for (unsigned i = 0; error == NULL && i < SLOT_COUNT; ++i) {
            if (intervals[i].base != NULL) {
                trace[count] = (operation_t){ .kind = FREE, .slot = i };
                error = step(&trace[count++]);
                ++done;
            }
        }
        if (error != NULL) {
            report("random", seed, bytes, done, trace, count, error);
            return false;
        }
    }
    printf("PASS random seed=0x%08" PRIx32 " arena=%zu steps>=%u\n", seed, bytes, RUN_STEPS);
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

static bool parse_bigint_field(const char *start, const char *end, const char *key, uint64_t *out)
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
    while (pos < end && !isdigit((unsigned char)*pos)) {
        ++pos;
    }
    if (pos >= end) {
        return false;
    }
    uint64_t val = 0;
    while (pos < end && isdigit((unsigned char)*pos)) {
        val = val * 10 + (uint64_t)(*pos - '0');
        ++pos;
    }
    *out = val;
    return true;
}

static bool parse_itf_state(const char *start, const char *end, itf_state_t *out)
{
    memset(out, 0, sizeof(*out));
    if (!parse_bigint_field(start, end, "allSize\"", &out->all_size)) {
        return false;
    }
    const char *abs_key = find_substr(start, end, "absAllocs\"");
    if (abs_key == NULL) {
        return false;
    }
    const char *set_key = find_substr(abs_key, end, "\"#set\"");
    if (set_key == NULL) {
        return false;
    }
    const char *arr_open = find_substr(set_key, end, "[");
    if (arr_open == NULL) {
        return false;
    }
    const char *arr_close = find_matching(arr_open, end, '[', ']');
    if (arr_close == NULL) {
        return false;
    }
    const char *p = arr_open + 1;
    while (p < arr_close) {
        const char *obj_open = find_substr(p, arr_close, "{");
        if (obj_open == NULL) {
            break;
        }
        const char *obj_close = find_matching(obj_open, arr_close, '{', '}');
        if (obj_close == NULL || out->count >= ITF_MAX_ITEMS) {
            return false;
        }
        itf_item_t *item = &out->items[out->count++];
        if (!parse_bigint_field(obj_open, obj_close, "\"align\"", &item->align)
        ||  !parse_bigint_field(obj_open, obj_close, "\"base\"", &item->base)
        ||  !parse_bigint_field(obj_open, obj_close, "\"contentLen\"", &item->content_len)
        ||  !parse_bigint_field(obj_open, obj_close, "\"reqSize\"", &item->req_size)) {
            return false;
        }
        p = obj_close + 1;
    }
    return true;
}

static bool itf_item_equal(const itf_item_t *a, const itf_item_t *b)
{
    return a->base == b->base
        && a->req_size == b->req_size
        && a->align == b->align
        && a->content_len == b->content_len;
}

static bool itf_multiset_matches(const itf_state_t *st, bool require_exact_base)
{
    bool used_slot[SLOT_COUNT] = { 0 };
    size_t live = 0;
    for (unsigned i = 0; i < SLOT_COUNT; ++i) {
        if (intervals[i].base != NULL) {
            ++live;
        }
    }
    if (live != st->count) {
        return false;
    }
    for (size_t i = 0; i < st->count; ++i) {
        const itf_item_t *q = &st->items[i];
        bool matched = false;
        for (unsigned j = 0; j < SLOT_COUNT; ++j) {
            if (used_slot[j] || intervals[j].base == NULL) {
                continue;
            }
            size_t c_base = (size_t)((uintptr_t)intervals[j].base - (uintptr_t)arena);
            if (intervals[j].size == q->req_size * ITF_SCALE
            &&  intervals[j].align == q->align * ITF_SCALE
            &&  intervals[j].written == q->content_len * ITF_SCALE
            &&  (!require_exact_base || c_base == q->base * ITF_SCALE)) {
                used_slot[j] = true;
                matched = true;
                break;
            }
        }
        if (!matched) {
            return false;
        }
    }
    return true;
}

static bool replay_itf_file(const char *path)
{
    if (HEADER != 3 * ITF_SCALE || GRANULE != 2 * ITF_SCALE) {
        printf("FAIL itf %s: incompatible geometry HEADER=%zu GRANULE=%u\n",
               path, HEADER, (unsigned)GRANULE);
        return false;
    }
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

    uint64_t slot_qbase[SLOT_COUNT] = { 0 };
    bool slot_bound[SLOT_COUNT] = { 0 };
    itf_state_t prev = { 0 };
    bool has_prev = false;
    bool diverged = false;
    bool diverged_oom = false;
    size_t state_idx = 0;
    size_t ops_replayed = 0;
    size_t exact_matches = 0;
    size_t multiset_matches = 0;

    const char *p = arr_open + 1;
    while (p < arr_close) {
        const char *st_open = find_substr(p, arr_close, "{");
        if (st_open == NULL) {
            break;
        }
        const char *st_close = find_matching(st_open, arr_close, '{', '}');
        if (st_close == NULL) {
            printf("FAIL itf %s state=%zu: unterminated state\n", path, state_idx);
            free(buf);
            return false;
        }
        itf_state_t cur;
        if (!parse_itf_state(st_open, st_close, &cur)) {
            printf("FAIL itf %s state=%zu: failed to parse state\n", path, state_idx);
            free(buf);
            return false;
        }

        if (!has_prev) {
            const char *err = init_heap((size_t)(cur.all_size * ITF_SCALE));
            if (err != NULL || !itf_multiset_matches(&cur, true)) {
                printf("FAIL itf %s state=0: %s\n", path, err != NULL ? err : "init mismatch");
                free(buf);
                return false;
            }
            ++exact_matches;
            has_prev = true;
        } else {
            size_t rem_cnt = 0;
            size_t add_cnt = 0;
            itf_item_t rem = { 0 };
            itf_item_t add = { 0 };

            for (size_t i = 0; i < prev.count; ++i) {
                bool found = false;
                for (size_t j = 0; j < cur.count; ++j) {
                    if (itf_item_equal(&prev.items[i], &cur.items[j])) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    rem = prev.items[i];
                    ++rem_cnt;
                }
            }
            for (size_t i = 0; i < cur.count; ++i) {
                bool found = false;
                for (size_t j = 0; j < prev.count; ++j) {
                    if (itf_item_equal(&cur.items[i], &prev.items[j])) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    add = cur.items[i];
                    ++add_cnt;
                }
            }

            operation_t op = { 0 };
            bool has_op = false;
            unsigned chosen_slot = SLOT_COUNT;

            if (rem_cnt == 0 && add_cnt == 1) {
                for (unsigned s = 0; s < SLOT_COUNT; ++s) {
                    if (!slot_bound[s]) {
                        chosen_slot = s;
                        break;
                    }
                }
                if (chosen_slot == SLOT_COUNT) {
                    printf("FAIL itf %s state=%zu: no free slot\n", path, state_idx);
                    free(buf);
                    return false;
                }
                op = (operation_t){
                    .kind = MALLOC_ALIGNED,
                    .slot = chosen_slot,
                    .size = (unsigned)(add.req_size * ITF_SCALE),
                    .align = (unsigned)(add.align * ITF_SCALE),
                    .key = (uint32_t)(0x51a70000u + state_idx),
                };
                has_op = true;
            } else if (rem_cnt == 1 && add_cnt == 0) {
                for (unsigned s = 0; s < SLOT_COUNT; ++s) {
                    if (slot_bound[s] && slot_qbase[s] == rem.base) {
                        chosen_slot = s;
                        break;
                    }
                }
                if (chosen_slot == SLOT_COUNT) {
                    printf("FAIL itf %s state=%zu: missing slot for free base=%" PRIu64 "\n",
                           path, state_idx, rem.base);
                    free(buf);
                    return false;
                }
                op = (operation_t){ .kind = FREE, .slot = chosen_slot };
                has_op = true;
            } else if (rem_cnt == 1 && add_cnt == 1) {
                for (unsigned s = 0; s < SLOT_COUNT; ++s) {
                    if (slot_bound[s] && slot_qbase[s] == rem.base) {
                        chosen_slot = s;
                        break;
                    }
                }
                if (chosen_slot == SLOT_COUNT) {
                    printf("FAIL itf %s state=%zu: missing slot for realloc base=%" PRIu64 "\n",
                           path, state_idx, rem.base);
                    free(buf);
                    return false;
                }
                op = (operation_t){
                    .kind = REALLOC,
                    .slot = chosen_slot,
                    .size = (unsigned)(add.req_size * ITF_SCALE),
                    .align = (unsigned)(add.align * ITF_SCALE),
                };
                has_op = true;
            } else if (rem_cnt != 0 || add_cnt != 0) {
                printf("FAIL itf %s state=%zu: unexpected diff rem=%zu add=%zu\n",
                       path, state_idx, rem_cnt, add_cnt);
                free(buf);
                return false;
            }

            if (has_op) {
                const char *err = step(&op);
                if (err != NULL) {
                    printf("FAIL itf %s state=%zu op=%s size=%u align=%u: %s\n",
                           path, state_idx, op_names[op.kind], op.size, op.align, err);
                    free(buf);
                    return false;
                }
                ++ops_replayed;

                if (op.kind == MALLOC_ALIGNED) {
                    if (intervals[chosen_slot].base == NULL) {
                        if (!diverged) {
                            printf("FAIL itf %s state=%zu: unexpected OOM without placement divergence\n",
                                   path, state_idx);
                            free(buf);
                            return false;
                        }
                        diverged_oom = true;
                        break;
                    }
                    slot_bound[chosen_slot] = true;
                    slot_qbase[chosen_slot] = add.base;
                } else if (op.kind == FREE) {
                    slot_bound[chosen_slot] = false;
                    slot_qbase[chosen_slot] = 0;
                } else if (op.kind == REALLOC) {
                    if (intervals[chosen_slot].size != op.size) {
                        if (!diverged) {
                            printf("FAIL itf %s state=%zu: unexpected realloc OOM without placement divergence\n",
                                   path, state_idx);
                            free(buf);
                            return false;
                        }
                        diverged_oom = true;
                        break;
                    }
                    slot_qbase[chosen_slot] = add.base;
                }
            }

            if (itf_multiset_matches(&cur, true)) {
                ++exact_matches;
            } else if (itf_multiset_matches(&cur, false)) {
                diverged = true;
                ++multiset_matches;
            } else {
                printf("FAIL itf %s state=%zu: C allocation set disagrees with Quint ITF\n",
                       path, state_idx);
                free(buf);
                return false;
            }
        }

        prev = cur;
        ++state_idx;
        p = st_close + 1;
    }

    printf("PASS itf %s states=%zu ops=%zu exact=%zu multiset=%zu diverged_oom=%u\n",
           path, state_idx, ops_replayed, exact_matches, multiset_matches,
           (unsigned)diverged_oom);
    free(buf);
    return true;
}

static bool probe_size_and_calloc_overflow(void)
{
    const char *err = init_heap(1024);
    if (err != NULL) {
        printf("FAIL size/calloc overflow: init: %s\n", err);
        return false;
    }

    uint8_t *p = vsf_heap_malloc(64u);
    if (p == NULL) {
        printf("FAIL size/calloc overflow: base malloc failed\n");
        return false;
    }
    fill_content(p, 64u, UINT32_C(0x11223344));
    intervals[0] = (interval_t){
        .base = p,
        .size = 64u,
        .align = VSF_HEAP_ALIGN,
        .written = 64u,
        .key = UINT32_C(0x11223344),
    };
    err = check_heap(0);
    if (err != NULL) {
        printf("FAIL size/calloc overflow: pre-check: %s\n", err);
        return false;
    }

    vsf_heap_statistics_t st0;
    vsf_heap_statistics(&st0);

    const uint_fast32_t bad_malloc_sizes[] = {
        UINT_FAST32_MAX,
        UINT_FAST32_MAX - 1u,
        UINT_FAST32_MAX - 2u,
        (uint_fast32_t)UINT_MAX - 1u,
        UINT_FAST32_MAX - (uint_fast32_t)sizeof(vsf_heap_mcb_t),
    };
    for (size_t i = 0; i < COUNT(bad_malloc_sizes); ++i) {
        void *q = vsf_heap_malloc(bad_malloc_sizes[i]);
        if (q != NULL) {
            printf("FAIL size/calloc overflow: malloc(0x%" PRIxFAST32 ") returned %p\n",
                   bad_malloc_sizes[i], q);
            return false;
        }
    }

    if (vsf_heap_malloc_aligned(UINT_FAST32_MAX - 1u, 16u) != NULL
    ||  vsf_heap_malloc_aligned(UINT_FAST32_MAX - (uint_fast32_t)sizeof(vsf_heap_mcb_t), 0u) != NULL
    ||  vsf_heap_malloc_aligned(UINT_FAST32_MAX - (uint_fast32_t)sizeof(vsf_heap_mcb_t) - 64u, 128u) != NULL) {
        printf("FAIL size/calloc overflow: malloc_aligned overflow returned non-NULL\n");
        return false;
    }

    if (vsf_heap_realloc(p, UINT_FAST32_MAX - 1u) != NULL
    ||  vsf_heap_realloc_aligned(p, UINT_FAST32_MAX - 1u, VSF_HEAP_ALIGN) != NULL) {
        printf("FAIL size/calloc overflow: realloc overflow returned non-NULL\n");
        return false;
    }

    if (vsf_heap_calloc((UINT_FAST32_MAX / 4u) + 1u, 4u) != NULL
    ||  vsf_heap_calloc((UINT_FAST32_MAX / 4u) + 2u, 4u) != NULL) {
        printf("FAIL size/calloc overflow: calloc product overflow returned non-NULL\n");
        return false;
    }

    vsf_heap_statistics_t st1;
    vsf_heap_statistics(&st1);
    if (st1.used_size != st0.used_size || st1.largest_free_block != st0.largest_free_block) {
        printf("FAIL size/calloc overflow: stats changed after failed overflow requests\n");
        return false;
    }
    err = check_heap(0);
    if (err != NULL) {
        printf("FAIL size/calloc overflow: post-check: %s\n", err);
        return false;
    }

    uint8_t *z = vsf_heap_calloc(4u, 16u);
    if (z == NULL || vsf_heap_size(z) < 64u) {
        printf("FAIL size/calloc overflow: normal calloc failed\n");
        return false;
    }
    for (size_t i = 0; i < 64u; ++i) {
        if (z[i] != 0) {
            printf("FAIL size/calloc overflow: calloc memory not zeroed at %zu\n", i);
            return false;
        }
    }
    vsf_heap_statistics(&st1);
    peak = max_size(peak, st1.max_used_size);
    vsf_heap_free(z);

    vsf_heap_free(p);
    intervals[0] = (interval_t){ 0 };
    err = check_heap(0);
    if (err != NULL) {
        printf("FAIL size/calloc overflow: reclaim: %s\n", err);
        return false;
    }
    printf("PASS size/calloc overflow\n");
    return true;
}

static bool probe_strdup_oom(void)
{
    const char *err = init_heap(512);
    if (err != NULL) {
        printf("FAIL strdup OOM: init: %s\n", err);
        return false;
    }

    const char *sample = "vsf_heap";
    char *s1 = vsf_heap_strdup(sample);
    if (s1 == NULL || strcmp(s1, sample) != 0 || vsf_heap_size((uint8_t *)s1) < strlen(sample) + 1u) {
        printf("FAIL strdup OOM: normal strdup failed\n");
        return false;
    }
#if VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED
    if (__vsf_heap_get_mcb((uint8_t *)s1)->caller == 0) {
        printf("FAIL strdup OOM: trace caller not recorded\n");
        return false;
    }
#endif

    void *fillers[32] = { 0 };
    size_t filler_cnt = 0;
    while (filler_cnt < COUNT(fillers)) {
        void *blk = vsf_heap_malloc(32u);
        if (blk == NULL) {
            break;
        }
        memset(blk, 0xA5, 32u);
        fillers[filler_cnt++] = blk;
    }

    vsf_heap_statistics_t st0;
    vsf_heap_statistics(&st0);

    char *s2 = vsf_heap_strdup("exhausted-heap-oom-test-string-0123456789abcdef0123456789abcdef");
    if (s2 != NULL) {
        printf("FAIL strdup OOM: expected NULL on exhausted heap, got %p\n", (void *)s2);
        return false;
    }

    vsf_heap_statistics_t st1;
    vsf_heap_statistics(&st1);
    if (st1.used_size != st0.used_size || strcmp(s1, sample) != 0) {
        printf("FAIL strdup OOM: heap state or existing string corrupted\n");
        return false;
    }

    for (size_t i = 0; i < filler_cnt; ++i) {
        vsf_heap_free(fillers[i]);
    }
    vsf_heap_free(s1);
    peak = max_size(peak, st1.max_used_size);
    err = check_heap(0);
    if (err != NULL) {
        printf("FAIL strdup OOM: reclaim: %s\n", err);
        return false;
    }
    printf("PASS strdup OOM (trace_leakage=%d)\n", (int)(VSF_HEAP_CFG_TRACE_LEAKAGE == ENABLED));
    return true;
}

static vsf_dlist_t *observed_get_freelist(vsf_heap_t *heap, uint_fast32_t size, bool is_fast)
{
    vsf_dlist_t *fl = irq_orig_get_freelist(heap, size, is_fast);
    if (irq_observer_active && !irq_in_isr) {
        size_t seq = irq_low_get_fl_seq++;
        if (seq == 0 && !irq_fire_pre_done) {
            irq_fire_pre_done = true;
            irq_pending = true;
            irq_fire_pending(true);
            fl = irq_orig_get_freelist(heap, size, is_fast);
        } else if (seq == 2) {
            ++irq_commit_observed;
            vsf_heap_mcb_t *cand_mcb = NULL;
            uint_fast32_t cand_span = 0;
            vsf_dlist_peek_head(vsf_heap_mcb_t, node, fl, cand_mcb);
            if (cand_mcb != NULL) {
                cand_span = __vsf_heap_mcb_get_size(cand_mcb);
            }
            irq_pending = true;
            if (irq_enabled != 0) {
                ++irq_unprotected_commit;
                irq_fire_pending(false);
            }
            fl = irq_orig_get_freelist(heap, size, false);
            if (cand_mcb == NULL
            ||  !vsf_dlist_is_in(vsf_heap_mcb_t, node, fl, cand_mcb)
            ||  __vsf_heap_mcb_get_size(cand_mcb) != cand_span) {
                ++irq_stale_candidate;
            }
        }
    }
    return fl;
}

static bool probe_interrupt_protect_interleave(void)
{
    const char *err = init_heap(1024);
    if (err != NULL) {
        printf("FAIL interrupt_protect_interleave: init: %s\n", err);
        return false;
    }

    irq_orig_get_freelist = __vsf_heap.use_as__vsf_heap_t.get_freelist;
    __vsf_heap.use_as__vsf_heap_t.get_freelist = observed_get_freelist;

    irq_enabled = 1;
    irq_in_isr = false;
    irq_pending = false;
    irq_fire_pre_done = false;
    irq_low_get_fl_seq = 0;
    irq_commit_observed = 0;
    irq_unprotected_commit = 0;
    irq_stale_candidate = 0;
    irq_pre_witness = 0;
    irq_post_witness = 0;
    irq_isr_req_size = 64;
    irq_isr_count = 0;
    memset(irq_isr_ptrs, 0, sizeof(irq_isr_ptrs));
    memset(irq_isr_sizes, 0, sizeof(irq_isr_sizes));

    size_t enters_before = irq_protect_enters;
    size_t exits_before = irq_protect_exits;

    irq_observer_active = true;
    uint8_t *low_ptr = vsf_heap_malloc(64);
    irq_observer_active = false;
    __vsf_heap.use_as__vsf_heap_t.get_freelist = irq_orig_get_freelist;

    size_t enters = irq_protect_enters - enters_before;
    size_t exits = irq_protect_exits - exits_before;

    if (irq_commit_observed == 0) {
        printf("FAIL interrupt_protect_interleave: select-to-commit boundary not observed\n");
        return false;
    }
    if (irq_stale_candidate != 0 || irq_unprotected_commit != 0) {
        printf("FAIL interrupt_protect_interleave: invNoStaleCandidate violated "
               "(stale=%zu unprotected=%zu enters=%zu exits=%zu)\n",
               irq_stale_candidate, irq_unprotected_commit, enters, exits);
        return false;
    }
    if (enters == 0 || enters != exits || irq_enabled == 0) {
        printf("FAIL interrupt_protect_interleave: interrupt protect imbalance "
               "(enters=%zu exits=%zu irq_enabled=%u)\n",
               enters, exits, (unsigned)irq_enabled);
        return false;
    }
    if (irq_pre_witness == 0 || irq_post_witness == 0 || irq_isr_count < 2) {
        printf("FAIL interrupt_protect_interleave: missing high-priority witness outside section "
               "(pre=%zu post=%zu isr_allocs=%zu)\n",
               irq_pre_witness, irq_post_witness, irq_isr_count);
        return false;
    }
    if (low_ptr == NULL) {
        printf("FAIL interrupt_protect_interleave: low-priority malloc returned NULL\n");
        return false;
    }

    uint8_t *all_ptrs[9];
    size_t all_sizes[9];
    size_t total = 0;
    all_ptrs[total] = low_ptr;
    all_sizes[total] = 64;
    ++total;
    for (size_t i = 0; i < irq_isr_count; ++i) {
        all_ptrs[total] = irq_isr_ptrs[i];
        all_sizes[total] = irq_isr_sizes[i];
        ++total;
    }

    for (size_t i = 0; i < total; ++i) {
        uintptr_t a0 = (uintptr_t)all_ptrs[i];
        uintptr_t a1 = a0 + all_sizes[i];
        for (size_t j = i + 1; j < total; ++j) {
            uintptr_t b0 = (uintptr_t)all_ptrs[j];
            uintptr_t b1 = b0 + all_sizes[j];
            if (!(a1 <= b0 || b1 <= a0)) {
                printf("FAIL interrupt_protect_interleave: overlapping intervals "
                       "[0x%" PRIxPTR ",0x%" PRIxPTR ") and [0x%" PRIxPTR ",0x%" PRIxPTR ")\n",
                       a0, a1, b0, b1);
                return false;
            }
        }
    }

    fill_content(low_ptr, 64, UINT32_C(0x60000001));
    for (size_t i = 0; i < irq_isr_count; ++i) {
        if (!verify_content(irq_isr_ptrs[i], irq_isr_sizes[i], UINT32_C(0x70000000) + (uint32_t)i)) {
            printf("FAIL interrupt_protect_interleave: ISR interval %zu corrupted\n", i);
            return false;
        }
    }

    vsf_heap_statistics_t st;
    vsf_heap_statistics(&st);
    peak = max_size(peak, st.max_used_size);

    for (size_t i = 0; i < total; ++i) {
        vsf_heap_free(all_ptrs[i]);
    }
    err = check_heap(0);
    if (err != NULL) {
        printf("FAIL interrupt_protect_interleave: reclaim: %s\n", err);
        return false;
    }
    printf("PASS interrupt_protect_interleave (enters=%zu exits=%zu pre_isr=%zu post_isr=%zu allocs=%zu)\n",
           enters, exits, irq_pre_witness, irq_post_witness, total);
    return true;
}

int main(int argc, char **argv)
{
    static const operation_t fit[] = {
        { .kind = MALLOC_ALIGNED, .size = 84, .align = 8, .key = 1 },
    };
    static const operation_t oom[] = {
        { .kind = MALLOC, .size = 128, .key = 1 },
        { .kind = REALLOC, .size = 1024 },
    };
    static const operation_t shrink[] = {
        { .kind = MALLOC, .size = 128, .key = 1 },
        { .kind = REALLOC, .size = 8 },
    };
    static const struct {
        const char *name;
        size_t bytes;
        const operation_t *ops;
        size_t count;
    } cases[] = {
        { "first-fit fallback", 144, fit, COUNT(fit) },
        { "realloc OOM", 1024, oom, COUNT(oom) },
        { "realloc shrink", 1024, shrink, COUNT(shrink) },
    };
    static const struct {
        uint32_t seed;
        size_t bytes;
    } random_runs[] = {
        { UINT32_C(0x51a7c0de), 256 },
        { UINT32_C(0x9e3779b9), 512 },
        { UINT32_C(0xc001d00d), 2048 },
        { UINT32_C(0x243f6a88), 8192 },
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

    bool passed = true;
    for (size_t i = 0; i < COUNT(cases); ++i) {
        size_t failure;
        const char *error = replay(cases[i].ops, cases[i].count, cases[i].bytes, &failure);
        if (error != NULL) {
            report(cases[i].name, 0, cases[i].bytes, failure, cases[i].ops, failure, error);
            passed = false;
        } else {
            printf("PASS %s\n", cases[i].name);
        }
    }

    if (!probe_size_and_calloc_overflow()) {
        passed = false;
    }
    if (!probe_strdup_oom()) {
        passed = false;
    }
    if (!probe_interrupt_protect_interleave()) {
        passed = false;
    }

    if (!directed) {
        for (size_t i = 0; i < COUNT(random_runs); ++i) {
            if (!run_random(random_runs[i].seed, random_runs[i].bytes)) {
                passed = false;
            }
        }
    }

    if (!passed) {
        return 1;
    }
    printf("PASS total=%zu malloc=%zu malloc_aligned=%zu free=%zu realloc=%zu write=%zu\n",
           executed, operations[MALLOC], operations[MALLOC_ALIGNED], operations[FREE],
           operations[REALLOC], operations[WRITE]);
    printf("malloc_oom=%zu realloc_oom=%zu realloc_grow=%zu realloc_shrink=%zu realloc_moved=%zu\n",
           failed_allocs, failed_resizes, grows, shrinks, moved);
    return 0;
}
