#include <ctype.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *fifo_diff_memcpy(void *dst, const void *src, size_t n);
#undef memcpy
#define memcpy fifo_diff_memcpy
#include FIFO_SOURCE
#undef memcpy

#define __VSF_CLASS_IMPLEMENT__
#include "utilities/ooc_class.h"

dcl_vsf_fifo(u64_align)
def_vsf_fifo(u64_align, uint64_t, 4)

typedef struct typed_align16_t {
    _Alignas(16) uint64_t seq;
    uint64_t tag;
} typed_align16_t;

dcl_vsf_fifo(align16)
def_vsf_fifo(align16, typed_align16_t, 4)

dcl_vsf_fifo(u8_255)
def_vsf_fifo(u8_255, uint8_t, 255)

#ifdef FIFO_DIFF_WIDE_INDEX
_Static_assert((size_t)((vsf_fifo_index_t)-1) >= 256u,
               "wide index configuration must represent depth 256");
dcl_vsf_fifo(u16_256)
def_vsf_fifo(u16_256, uint16_t, 256)
#   define MAX_DEPTH    256
#else
_Static_assert(offsetof(vsf_fifo(u64_align), __mem) != sizeof(vsf_fifo_t),
               "u64_align __mem offset must differ from raw vsf_fifo_t nodes");
#   define MAX_DEPTH    255
#endif

_Static_assert(offsetof(vsf_fifo(align16), __mem) != sizeof(vsf_fifo_t),
               "align16 __mem offset must differ from raw vsf_fifo_t nodes");

#define MAX_ITEM_SIZE   64
#define TRACE_STEPS     1024
#define ITF_MAX_STATES  512
#define ITF_CAP         2
#define COUNT(a)        (sizeof(a) / sizeof((a)[0]))

typedef enum call_phase_t {
    PHASE_IDLE,
    PHASE_COPY,
    PHASE_ADVANCE,
    PHASE_COMMIT,
} call_phase_t;

typedef enum hook_stage_t {
    STAGE_IDLE,
    STAGE_ENTER,
    STAGE_CS1,
    STAGE_COPY,
    STAGE_ADVANCE,
    STAGE_COMMIT,
    STAGE_CS2,
    STAGE_REJECTED,
} hook_stage_t;

typedef enum op_kind_t {
    OP_PUSH,
    OP_POP,
    OP_PEEK_HEAD_PUSH_NULL,
    OP_PEEK_TAIL_POP_NULL,
    OP_POP_DISCARD,
    OP_BATCH_PUSH,
    OP_BATCH_POP,
    OP_PEEK_CHECK,
    OP_COUNT,
} op_kind_t;

typedef struct operation_t {
    op_kind_t kind;
    unsigned count;
    unsigned preempt_win;
    unsigned preempt_cnt;
    bool ctx1_direct;
} operation_t;

typedef struct exp_item_t {
    uint64_t ticket;
    uint8_t bytes[MAX_ITEM_SIZE];
} exp_item_t;

typedef struct call_ctx_t {
    hook_stage_t stage;
    call_phase_t phase;
    bool is_push;
    bool null_item;
    bool is_discard;
    uint64_t ticket;
    uint8_t item_bytes[MAX_ITEM_SIZE];
} call_ctx_t;

typedef struct fifo_storage_t {
    vsf_fifo_t fifo;
    uint8_t data[MAX_DEPTH * MAX_ITEM_SIZE];
} fifo_storage_t;

typedef struct itf_call_t {
    call_phase_t phase;
    int64_t item;
    int64_t pos;
} itf_call_t;

typedef struct itf_state_t {
    bool high_push;
    uint64_t head;
    uint64_t tail;
    uint64_t number;
    uint64_t issued;
    uint64_t delivered;
    uint64_t nodes[ITF_CAP];
    size_t expected_len;
    uint64_t expected[ITF_CAP];
    char last_reject[16];
    itf_call_t calls[2];
} itf_state_t;

_Static_assert(offsetof(fifo_storage_t, data) == offsetof(vsf_fifo_t, nodes),
               "fifo_storage_t data offset must match vsf_fifo_t nodes");

static fifo_storage_t storage;
static call_ctx_t calls[2];
static exp_item_t expected_q[MAX_DEPTH];
static size_t expected_head;
static size_t expected_len;
static uint64_t issued;
static uint64_t delivered;
static bool access_ok;
static bool delivery_ok;
static bool cfg_high_push;
static unsigned cfg_depth;
static unsigned cfg_item_size;
static uint32_t cfg_salt;
static bool itf_item_encoding;
static unsigned active_ctx;
static vsf_gint_state_t irq_state;
static const char *hook_error;
static unsigned sched_preempt_win;
static unsigned sched_preempt_cnt;
static bool two_producers_mode;

static bool itf_mode;
static itf_state_t itf_states[ITF_MAX_STATES];
static size_t itf_len;
static size_t itf_idx;
static bool itf_done;

static operation_t trace_buf[TRACE_STEPS + MAX_DEPTH + 4];
static operation_t reduced_buf[COUNT(trace_buf)];
static operation_t trial_buf[COUNT(trace_buf)];

static uint64_t stat_steps;
static uint64_t stat_ops[OP_COUNT];
static uint64_t stat_preempts;
static uint64_t stat_full_rejects;
static uint64_t stat_empty_rejects;
static uint64_t stat_witness_preemption;
static uint64_t stat_phase_checks;

static const char *const op_names[] = {
    "push", "pop", "peek_head_push_null", "peek_tail_pop_null",
    "pop_discard", "batch_push", "batch_pop", "peek_check",
};

typedef enum typed_preempt_point_t {
    TYPED_PREEMPT_NONE = 0,
    TYPED_PREEMPT_BEFORE_COPY,
    TYPED_PREEMPT_AFTER_COPY,
    TYPED_PREEMPT_BEFORE_COMMIT,
    TYPED_PREEMPT_AFTER_COMMIT,
} typed_preempt_point_t;

typedef struct typed_preempt_t {
    bool active;
    bool in_callback;
    bool fired;
    typed_preempt_point_t point;
    unsigned cs_enter;
    unsigned cs_exit;
    void (*fn)(void *arg);
    void *arg;
} typed_preempt_t;

static typed_preempt_t typed_preempt;

static void typed_preempt_fire(void)
{
    if (!typed_preempt.active || typed_preempt.in_callback || typed_preempt.fired) {
        return;
    }
    typed_preempt.fired = true;
    typed_preempt.in_callback = true;
    typed_preempt.fn(typed_preempt.arg);
    typed_preempt.in_callback = false;
}

static const char *check_fifo(void);
static void on_phase(unsigned ctx_id, call_phase_t phase);
static bool run_ctx_call(unsigned ctx_id, bool is_push, bool null_item, bool is_discard,
                         const uint8_t *push_override, uint8_t *pop_out);

bool vsf_arch_low_level_init(void)
{
    return true;
}

vsf_gint_state_t vsf_get_interrupt(void)
{
    return irq_state;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    if (typed_preempt.active && !typed_preempt.in_callback) {
        ++typed_preempt.cs_enter;
        if (typed_preempt.cs_enter == 3 && typed_preempt.point == TYPED_PREEMPT_BEFORE_COMMIT) {
            typed_preempt_fire();
        }
    }
    call_ctx_t *c = &calls[active_ctx];
    if (c->stage == STAGE_ENTER) {
        c->stage = STAGE_CS1;
    } else if (c->stage == STAGE_COPY || c->stage == STAGE_ADVANCE) {
        c->stage = STAGE_COMMIT;
        c->phase = PHASE_COMMIT;
        on_phase(active_ctx, PHASE_COMMIT);
        c->stage = STAGE_CS2;
    }
    vsf_gint_state_t orig = irq_state;
    irq_state = 1;
    return orig;
}

vsf_gint_state_t vsf_enable_interrupt(void)
{
    vsf_gint_state_t orig = irq_state;
    irq_state = 0;
    return orig;
}

static void fill_item(uint8_t *dst, unsigned item_size, uint64_t ticket)
{
    if (itf_item_encoding) {
        uint32_t v = (uint32_t)ticket;
        memcpy(dst, &v, sizeof(v));
        return;
    }
    for (unsigned i = 0; i < item_size; ++i) {
        uint64_t h = (ticket * UINT64_C(0x9e3779b97f4a7c15)) ^ ((uint64_t)cfg_salt << 32) ^ (uint64_t)i;
        h ^= h >> 33;
        h *= UINT64_C(0xff51afd7ed558ccd);
        h ^= h >> 33;
        dst[i] = (uint8_t)(h & 0xffu);
    }
}

static const exp_item_t *expected_at(size_t offset)
{
    return &expected_q[(expected_head + offset) % MAX_DEPTH];
}

static void expected_push(uint64_t ticket, const uint8_t *bytes)
{
    if (expected_len < MAX_DEPTH) {
        exp_item_t *slot = &expected_q[(expected_head + expected_len) % MAX_DEPTH];
        slot->ticket = ticket;
        memcpy(slot->bytes, bytes, cfg_item_size);
        ++expected_len;
    }
}

static void expected_pop(void)
{
    if (expected_len > 0) {
        expected_head = (expected_head + 1) % MAX_DEPTH;
        --expected_len;
    }
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t orig = irq_state;
    irq_state = level;

    if (typed_preempt.active && !typed_preempt.in_callback) {
        ++typed_preempt.cs_exit;
        if (typed_preempt.cs_exit == 3 && typed_preempt.point == TYPED_PREEMPT_AFTER_COMMIT) {
            typed_preempt_fire();
        }
    }

    call_ctx_t *c = &calls[active_ctx];
    if (c->stage == STAGE_CS1) {
        bool ok = c->is_push ? (storage.fifo.number < storage.fifo.depth)
                             : (storage.fifo.number > 0);
        if (ok) {
            if (c->is_push) {
                ++issued;
                c->ticket = issued;
            }
            c->stage = STAGE_COPY;
            c->phase = PHASE_COPY;
            on_phase(active_ctx, PHASE_COPY);
        } else {
            c->stage = STAGE_REJECTED;
            c->phase = PHASE_IDLE;
        }
    } else if (c->stage == STAGE_CS2) {
        if (c->is_push) {
            expected_push(c->ticket, c->item_bytes);
        } else {
            if (expected_len == 0) {
                delivery_ok = false;
            } else {
                const exp_item_t *front = expected_at(0);
                if (front->ticket != delivered + 1) {
                    delivery_ok = false;
                }
                if (!c->is_discard && memcmp(c->item_bytes, front->bytes, cfg_item_size) != 0) {
                    delivery_ok = false;
                }
                expected_pop();
                ++delivered;
            }
        }
        c->stage = STAGE_IDLE;
        c->phase = PHASE_IDLE;
        on_phase(active_ctx, PHASE_IDLE);
    }
    return orig;
}

static void *fifo_diff_memcpy(void *dst, const void *src, size_t n)
{
    if (typed_preempt.active && !typed_preempt.in_callback) {
        if (typed_preempt.point == TYPED_PREEMPT_BEFORE_COPY) {
            typed_preempt_fire();
        }
        memcpy(dst, src, n);
        if (typed_preempt.point == TYPED_PREEMPT_AFTER_COPY) {
            typed_preempt_fire();
        }
        return dst;
    }
    call_ctx_t *c = &calls[active_ctx];
    if (c->stage == STAGE_IDLE) {
        return memcpy(dst, src, n);
    }
    const uint8_t *ring_lo = storage.data;
    const uint8_t *ring_hi = storage.data + (size_t)cfg_depth * cfg_item_size;
    const uint8_t *slot_ptr = c->is_push ? (const uint8_t *)dst : (const uint8_t *)src;
    if (n != cfg_item_size || slot_ptr < ring_lo || slot_ptr + n > ring_hi
    ||  (size_t)(slot_ptr - ring_lo) % cfg_item_size != 0) {
        access_ok = false;
    }
    memcpy(dst, src, n);
    if (!c->is_push) {
        memcpy(c->item_bytes, dst, n);
    }
    c->stage = STAGE_ADVANCE;
    c->phase = PHASE_ADVANCE;
    on_phase(active_ctx, PHASE_ADVANCE);
    return dst;
}

static const char *check_fifo(void)
{
    ++stat_phase_checks;
    if (!access_ok || storage.fifo.depth != cfg_depth
    ||  storage.fifo.head >= cfg_depth || storage.fifo.tail >= cfg_depth
    ||  storage.fifo.number > cfg_depth) {
        return "invBounds: index, count or slot access out of bounds";
    }
    if (!delivery_ok) {
        return "invDelivery: popped item mismatch or ordering violation";
    }
    if (two_producers_mode) {
        return NULL;
    }

    const call_ctx_t *prod = &calls[cfg_high_push ? 1 : 0];
    const call_ctx_t *cons = &calls[cfg_high_push ? 0 : 1];
    uint64_t published = delivered + storage.fifo.number;
    uint64_t p_off = (prod->phase == PHASE_COMMIT) ? 1 : 0;
    uint64_t c_off = (cons->phase == PHASE_COMMIT) ? 1 : 0;

    if (expected_len != storage.fifo.number) {
        return "invRefinement: expected queue length disagrees with fifo.number";
    }
    if (issued != published + (prod->phase == PHASE_IDLE ? 0 : 1)) {
        return "invRefinement: issued count disagrees with published and in-flight producer";
    }
    if (storage.fifo.head != (published + p_off) % cfg_depth) {
        return "invRefinement: fifo.head disagrees with abstract head";
    }
    if (storage.fifo.tail != (delivered + c_off) % cfg_depth) {
        return "invRefinement: fifo.tail disagrees with abstract tail";
    }
    for (unsigned k = 0; k < storage.fifo.number; ++k) {
        const exp_item_t *exp = expected_at(k);
        if (exp->ticket != delivered + k + 1) {
            return "invRefinement: expected queue ticket sequence broken";
        }
        size_t pos = (size_t)((delivered + k) % cfg_depth);
        const uint8_t *slot = storage.data + pos * cfg_item_size;
        if (memcmp(slot, exp->bytes, cfg_item_size) != 0) {
            return "invRefinement: physical ring slot disagrees with abstract queue";
        }
    }
    if ((cons->phase == PHASE_ADVANCE || cons->phase == PHASE_COMMIT) && !cons->is_discard) {
        if (expected_len == 0) {
            return "invRefinement: in-flight consumer has no live expected head";
        }
        const exp_item_t *front = expected_at(0);
        if (front->ticket != delivered + 1
        ||  memcmp(cons->item_bytes, front->bytes, cfg_item_size) != 0) {
            return "invRefinement: in-flight consumer item disagrees with delivered + 1";
        }
    }
    return NULL;
}

static const char *check_itf_match(const itf_state_t *st)
{
    const char *err = check_fifo();
    if (err != NULL) {
        return err;
    }
    if (storage.fifo.head != st->head || storage.fifo.tail != st->tail
    ||  storage.fifo.number != st->number) {
        return "itf mismatch: head, tail or number disagrees with Quint state";
    }
    if (issued != st->issued || delivered != st->delivered
    ||  expected_len != st->expected_len) {
        return "itf mismatch: issued, delivered or expected length disagrees";
    }
    if (calls[0].phase != st->calls[0].phase || calls[1].phase != st->calls[1].phase) {
        return "itf mismatch: call phase disagrees with Quint state";
    }
    for (size_t k = 0; k < ITF_CAP; ++k) {
        uint32_t v = 0;
        memcpy(&v, storage.data + k * sizeof(uint32_t), sizeof(v));
        if ((uint64_t)v != st->nodes[k]) {
            return "itf mismatch: ring slot value disagrees with Quint nodes";
        }
    }
    for (size_t k = 0; k < expected_len; ++k) {
        if (expected_at(k)->ticket != st->expected[k]) {
            return "itf mismatch: abstract queue disagrees with Quint expected";
        }
    }
    return NULL;
}

static void on_phase(unsigned ctx_id, call_phase_t phase)
{
    if (calls[0].phase == PHASE_COMMIT && calls[1].phase == PHASE_ADVANCE) {
        ++stat_witness_preemption;
    }
    if (hook_error != NULL) {
        return;
    }

    if (itf_mode) {
        if (itf_done) {
            return;
        }
        if (itf_idx + 1 >= itf_len) {
            itf_done = true;
            return;
        }
        ++itf_idx;
        hook_error = check_itf_match(&itf_states[itf_idx]);
        if (hook_error != NULL) {
            return;
        }
        if (ctx_id == 0 && phase != PHASE_IDLE) {
            while (hook_error == NULL && !itf_done && itf_idx + 1 < itf_len
            &&     itf_states[itf_idx + 1].calls[0].phase == phase) {
                bool accepted = run_ctx_call(1, cfg_high_push, false, false, NULL, NULL);
                if (!accepted) {
                    ++itf_idx;
                    hook_error = check_itf_match(&itf_states[itf_idx]);
                }
            }
        }
        return;
    }

    hook_error = check_fifo();
    if (hook_error != NULL) {
        return;
    }

    if (ctx_id == 0 && phase != PHASE_IDLE
    &&  sched_preempt_win == (unsigned)phase && sched_preempt_cnt > 0) {
        unsigned n = sched_preempt_cnt;
        sched_preempt_cnt = 0;
        bool ctx1_push = two_producers_mode ? true : cfg_high_push;
        for (unsigned i = 0; i < n && hook_error == NULL; ++i) {
            ++stat_preempts;
            run_ctx_call(1, ctx1_push, false, false, NULL, NULL);
            if (hook_error == NULL) {
                hook_error = check_fifo();
            }
        }
    }
}

static bool run_ctx_call(unsigned ctx_id, bool is_push, bool null_item, bool is_discard,
                         const uint8_t *push_override, uint8_t *pop_out)
{
    unsigned prev_ctx = active_ctx;
    active_ctx = ctx_id;

    call_ctx_t *c = &calls[ctx_id];
    memset(c, 0, sizeof(*c));
    c->stage = STAGE_ENTER;
    c->phase = PHASE_IDLE;
    c->is_push = is_push;
    c->null_item = null_item;
    c->is_discard = is_discard;

    uint8_t pop_buf[MAX_ITEM_SIZE] = { 0 };
    if (is_push) {
        if (push_override != NULL) {
            memcpy(c->item_bytes, push_override, cfg_item_size);
        } else {
            fill_item(c->item_bytes, cfg_item_size, issued + 1);
        }
    } else if (null_item && !is_discard && pop_out != NULL) {
        memcpy(c->item_bytes, pop_out, cfg_item_size);
    }

    bool ret;
    if (is_push) {
        ret = vsf_fifo_push(&storage.fifo,
                            null_item ? (uintptr_t)NULL : (uintptr_t)c->item_bytes,
                            (vsf_fifo_fast_item_size_t)cfg_item_size);
    } else {
        ret = vsf_fifo_pop(&storage.fifo,
                           null_item ? (uintptr_t)NULL : (uintptr_t)pop_buf,
                           (vsf_fifo_fast_item_size_t)cfg_item_size);
    }

    if (ret && !is_push && !null_item && pop_out != NULL) {
        memcpy(pop_out, pop_buf, cfg_item_size);
    }
    if (!ret) {
        if (is_push) {
            ++stat_full_rejects;
        } else {
            ++stat_empty_rejects;
        }
    }
    if ((ret && c->stage == STAGE_REJECTED) || (!ret && c->stage != STAGE_REJECTED)) {
        if (hook_error == NULL) {
            hook_error = "invRefinement: push/pop return value disagrees with accept/reject";
        }
    }
    c->stage = STAGE_IDLE;
    c->phase = PHASE_IDLE;
    active_ctx = prev_ctx;
    return ret;
}

static const char *init_fifo_env(unsigned depth, unsigned item_size, bool high_push,
                                 uint32_t salt, bool itf_enc)
{
    memset(&storage, 0, sizeof(storage));
    memset(calls, 0, sizeof(calls));
    memset(expected_q, 0, sizeof(expected_q));
    expected_head = 0;
    expected_len = 0;
    issued = 0;
    delivered = 0;
    access_ok = true;
    delivery_ok = true;
    cfg_high_push = high_push;
    cfg_depth = depth;
    cfg_item_size = item_size;
    cfg_salt = salt;
    itf_item_encoding = itf_enc;
    active_ctx = 0;
    irq_state = 0;
    hook_error = NULL;
    sched_preempt_win = 0;
    sched_preempt_cnt = 0;
    two_producers_mode = false;
    itf_mode = false;
    itf_done = false;

    vsf_fifo_init(&storage.fifo, (vsf_fifo_fast_index_t)depth);
    return check_fifo();
}

static const char *check_peek_apis(void)
{
    vsf_fifo_index_t n = vsf_fifo_get_number(&storage.fifo);
    if (n != expected_len) {
        return "invRefinement: vsf_fifo_get_number disagrees with abstract length";
    }
    uintptr_t h = vsf_fifo_get_head(&storage.fifo, (vsf_fifo_fast_item_size_t)cfg_item_size);
    uintptr_t t = vsf_fifo_get_tail(&storage.fifo, (vsf_fifo_fast_item_size_t)cfg_item_size);
    if (expected_len == cfg_depth) {
        if (h != (uintptr_t)NULL) {
            return "invBounds: vsf_fifo_get_head returned non-NULL when full";
        }
    } else {
        uintptr_t exp_h = (uintptr_t)(storage.data + (size_t)storage.fifo.head * cfg_item_size);
        if (h != exp_h) {
            return "invRefinement: vsf_fifo_get_head address mismatch";
        }
    }
    if (expected_len == 0) {
        if (t != (uintptr_t)NULL) {
            return "invBounds: vsf_fifo_get_tail returned non-NULL when empty";
        }
    } else {
        uintptr_t exp_t = (uintptr_t)(storage.data + (size_t)storage.fifo.tail * cfg_item_size);
        if (t != exp_t) {
            return "invRefinement: vsf_fifo_get_tail address mismatch";
        }
        if (memcmp((const void *)t, expected_at(0)->bytes, cfg_item_size) != 0) {
            return "invRefinement: vsf_fifo_get_tail payload mismatch";
        }
    }
    return NULL;
}

static const char *exec_op(const operation_t *op)
{
    ++stat_steps;
    ++stat_ops[op->kind];
    hook_error = NULL;
    sched_preempt_win = 0;
    sched_preempt_cnt = 0;

    if (op->kind == OP_PUSH || op->kind == OP_POP) {
        bool is_push = (op->kind == OP_PUSH);
        unsigned ctx_id = (is_push == cfg_high_push) ? 1 : 0;
        if (ctx_id == 0 && op->preempt_win >= PHASE_COPY && op->preempt_win <= PHASE_COMMIT) {
            sched_preempt_win = op->preempt_win;
            sched_preempt_cnt = op->preempt_cnt;
        }
        bool had_room = is_push ? (expected_len < cfg_depth) : (expected_len > 0);
        uint8_t out[MAX_ITEM_SIZE] = { 0 };
        bool ok = run_ctx_call(ctx_id, is_push, false, false, NULL, out);
        sched_preempt_win = 0;
        sched_preempt_cnt = 0;
        if (hook_error != NULL) {
            return hook_error;
        }
        if (ok != had_room) {
            return "invRefinement: push/pop accept disagrees with pre-call capacity";
        }
    } else if (op->kind == OP_PEEK_HEAD_PUSH_NULL) {
        unsigned ctx_id = cfg_high_push ? 1 : 0;
        uintptr_t slot = vsf_fifo_get_head(&storage.fifo, (vsf_fifo_fast_item_size_t)cfg_item_size);
        bool had_room = expected_len < cfg_depth;
        if ((slot != (uintptr_t)NULL) != had_room) {
            return "invRefinement: vsf_fifo_get_head disagrees with full state";
        }
        if (slot != (uintptr_t)NULL) {
            const uint8_t *ring_lo = storage.data;
            const uint8_t *ring_hi = storage.data + (size_t)cfg_depth * cfg_item_size;
            if ((const uint8_t *)slot < ring_lo || (const uint8_t *)slot + cfg_item_size > ring_hi) {
                access_ok = false;
                return "invBounds: vsf_fifo_get_head out of bounds";
            }
            uint8_t item_buf[MAX_ITEM_SIZE];
            fill_item(item_buf, cfg_item_size, issued + 1);
            memcpy((void *)slot, item_buf, cfg_item_size);
            if (ctx_id == 0 && op->preempt_cnt > 0) {
                for (unsigned i = 0; i < op->preempt_cnt && hook_error == NULL; ++i) {
                    ++stat_preempts;
                    run_ctx_call(1, cfg_high_push, false, false, NULL, NULL);
                    if (hook_error == NULL) {
                        hook_error = check_fifo();
                    }
                }
                if (hook_error != NULL) {
                    return hook_error;
                }
            }
            if (ctx_id == 0 && (op->preempt_win == PHASE_COPY || op->preempt_win == PHASE_COMMIT)) {
                sched_preempt_win = op->preempt_win;
                sched_preempt_cnt = op->preempt_cnt;
            }
            bool ok = run_ctx_call(ctx_id, true, true, false, item_buf, NULL);
            sched_preempt_win = 0;
            sched_preempt_cnt = 0;
            if (hook_error != NULL) {
                return hook_error;
            }
            if (!ok) {
                return "invRefinement: zero-copy push(NULL) unexpectedly failed after get_head";
            }
        }
    } else if (op->kind == OP_PEEK_TAIL_POP_NULL) {
        unsigned ctx_id = cfg_high_push ? 0 : 1;
        uintptr_t slot = vsf_fifo_get_tail(&storage.fifo, (vsf_fifo_fast_item_size_t)cfg_item_size);
        bool had_item = expected_len > 0;
        if ((slot != (uintptr_t)NULL) != had_item) {
            return "invRefinement: vsf_fifo_get_tail disagrees with empty state";
        }
        if (slot != (uintptr_t)NULL) {
            const uint8_t *ring_lo = storage.data;
            const uint8_t *ring_hi = storage.data + (size_t)cfg_depth * cfg_item_size;
            if ((const uint8_t *)slot < ring_lo || (const uint8_t *)slot + cfg_item_size > ring_hi) {
                access_ok = false;
                return "invBounds: vsf_fifo_get_tail out of bounds";
            }
            uint8_t peeked[MAX_ITEM_SIZE];
            memcpy(peeked, (const void *)slot, cfg_item_size);
            if (memcmp(peeked, expected_at(0)->bytes, cfg_item_size) != 0) {
                return "invDelivery: vsf_fifo_get_tail content disagrees with queue head";
            }
            if (ctx_id == 0 && op->preempt_cnt > 0) {
                for (unsigned i = 0; i < op->preempt_cnt && hook_error == NULL; ++i) {
                    ++stat_preempts;
                    run_ctx_call(1, cfg_high_push, false, false, NULL, NULL);
                    if (hook_error == NULL) {
                        hook_error = check_fifo();
                    }
                }
                if (hook_error != NULL) {
                    return hook_error;
                }
            }
            if (ctx_id == 0 && (op->preempt_win == PHASE_COPY || op->preempt_win == PHASE_COMMIT)) {
                sched_preempt_win = op->preempt_win;
                sched_preempt_cnt = op->preempt_cnt;
            }
            bool ok = run_ctx_call(ctx_id, false, true, false, NULL, peeked);
            sched_preempt_win = 0;
            sched_preempt_cnt = 0;
            if (hook_error != NULL) {
                return hook_error;
            }
            if (!ok) {
                return "invRefinement: zero-copy pop(NULL) unexpectedly failed after get_tail";
            }
        }
    } else if (op->kind == OP_POP_DISCARD) {
        unsigned ctx_id = cfg_high_push ? 0 : 1;
        bool had_item = expected_len > 0;
        if (ctx_id == 0 && (op->preempt_win == PHASE_COPY || op->preempt_win == PHASE_COMMIT)) {
            sched_preempt_win = op->preempt_win;
            sched_preempt_cnt = op->preempt_cnt;
        }
        bool ok = run_ctx_call(ctx_id, false, true, true, NULL, NULL);
        sched_preempt_win = 0;
        sched_preempt_cnt = 0;
        if (hook_error != NULL) {
            return hook_error;
        }
        if (ok != had_item) {
            return "invRefinement: pop(NULL) discard disagrees with empty state";
        }
    } else if (op->kind == OP_BATCH_PUSH || op->kind == OP_BATCH_POP) {
        bool is_push = (op->kind == OP_BATCH_PUSH);
        unsigned ctx_id = (is_push == cfg_high_push) ? 1 : 0;
        for (unsigned k = 0; k < op->count; ++k) {
            bool had_room = is_push ? (expected_len < cfg_depth) : (expected_len > 0);
            bool ok = run_ctx_call(ctx_id, is_push, false, false, NULL, NULL);
            if (hook_error != NULL) {
                return hook_error;
            }
            if (ok != had_room) {
                return "invRefinement: batch push/pop accept disagrees with capacity";
            }
            const char *err = check_fifo();
            if (err != NULL) {
                return err;
            }
        }
    } else if (op->kind == OP_PEEK_CHECK) {
        const char *err = check_peek_apis();
        if (err != NULL) {
            return err;
        }
    }

    const char *err = check_fifo();
    if (err != NULL) {
        return err;
    }
    return check_peek_apis();
}

static const char *replay_ops(const operation_t *ops, size_t count,
                              unsigned depth, unsigned item_size, bool high_push,
                              uint32_t salt, size_t *failure)
{
    const char *err = init_fifo_env(depth, item_size, high_push, salt, false);
    *failure = 0;
    while (err == NULL && *failure < count) {
        err = exec_op(&ops[(*failure)++]);
    }
    return err;
}

static size_t minimize_ops(const operation_t *ops, size_t count,
                           unsigned depth, unsigned item_size, bool high_push,
                           uint32_t salt, const char *error)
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
            const char *result = replay_ops(trial_buf, count - (end - start),
                                            depth, item_size, high_push, salt, &failure);
            if (result != NULL && strcmp(result, error) == 0) {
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

static void report_fail(const char *name, uint32_t seed, unsigned depth, unsigned item_size,
                        bool high_push, size_t step_num, const operation_t *ops, size_t count,
                        const char *error)
{
    printf("FAIL %s seed=0x%08" PRIx32 " depth=%u item=%u highPush=%u step=%zu: %s\n",
           name, seed, depth, item_size, (unsigned)high_push, step_num, error);
    count = minimize_ops(ops, count, depth, item_size, high_push, seed, error);
    printf("minimized sequence (%zu operations):\n", count);
    for (size_t i = 0; i < count; ++i) {
        const operation_t *op = &reduced_buf[i];
        printf("  %zu %s count=%u preempt_win=%u preempt_cnt=%u\n",
               i + 1, op_names[op->kind], op->count, op->preempt_win, op->preempt_cnt);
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

static operation_t next_random_op(uint32_t *state, unsigned depth)
{
    uint32_t r = next_u32(state);
    unsigned pick = r % 100u;
    operation_t op = { 0 };
    if (pick < 30u) {
        op.kind = OP_PUSH;
    } else if (pick < 60u) {
        op.kind = OP_POP;
    } else if (pick < 70u) {
        op.kind = OP_PEEK_HEAD_PUSH_NULL;
    } else if (pick < 80u) {
        op.kind = OP_PEEK_TAIL_POP_NULL;
    } else if (pick < 85u) {
        op.kind = OP_POP_DISCARD;
    } else if (pick < 91u) {
        op.kind = OP_BATCH_PUSH;
        unsigned cap_burst = depth < 8 ? depth + 2 : 8;
        op.count = 1 + (next_u32(state) % cap_burst);
    } else if (pick < 97u) {
        op.kind = OP_BATCH_POP;
        unsigned cap_burst = depth < 8 ? depth + 2 : 8;
        op.count = 1 + (next_u32(state) % cap_burst);
    } else {
        op.kind = OP_PEEK_CHECK;
    }
    uint32_t p = next_u32(state);
    if ((p & 3u) == 0u) {
        op.preempt_win = (unsigned)(PHASE_COPY + ((p >> 2) % 3u));
        op.preempt_cnt = 1u + ((p >> 5) % (depth < 4 ? depth + 1 : 4));
    }
    return op;
}

static bool run_random_suite(uint32_t seed, unsigned depth, unsigned item_size,
                             bool high_push, size_t target_steps)
{
    uint32_t state = seed;
    for (size_t done = 0; done < target_steps;) {
        const char *err = init_fifo_env(depth, item_size, high_push, seed, false);
        size_t count = 0;
        while (err == NULL && done < target_steps && count < TRACE_STEPS) {
            trace_buf[count] = next_random_op(&state, depth);
            err = exec_op(&trace_buf[count++]);
            ++done;
        }
        while (err == NULL && expected_len > 0) {
            trace_buf[count] = (operation_t){ .kind = OP_POP };
            err = exec_op(&trace_buf[count++]);
            ++done;
        }
        if (err == NULL && (delivered != issued || storage.fifo.number != 0)) {
            err = "propDrain: FIFO did not drain completely to delivered == issued";
        }
        if (err != NULL) {
            report_fail("random", seed, depth, item_size, high_push, done, trace_buf, count, err);
            return false;
        }
    }
    printf("PASS random seed=0x%08" PRIx32 " depth=%u item=%u highPush=%u steps>=%zu\n",
           seed, depth, item_size, (unsigned)high_push, target_steps);
    return true;
}

typedef struct u64_preempt_cb_arg_t {
    vsf_fifo(u64_align) *fifo;
    bool pop_ok;
    uint64_t pop_val;
    bool push_ok;
    uint64_t push_val;
} u64_preempt_cb_arg_t;

static void u64_preempt_pop_cb(void *arg)
{
    u64_preempt_cb_arg_t *a = (u64_preempt_cb_arg_t *)arg;
    a->pop_ok = VSF_FIFO_POP(a->fifo, &a->pop_val);
}

static void u64_preempt_push_cb(void *arg)
{
    u64_preempt_cb_arg_t *a = (u64_preempt_cb_arg_t *)arg;
    a->push_ok = VSF_FIFO_PUSH(a->fifo, &a->push_val);
}

typedef struct align16_preempt_cb_arg_t {
    vsf_fifo(align16) *fifo;
    bool pop_ok;
    typed_align16_t pop_val;
    bool push_ok;
    typed_align16_t push_val;
} align16_preempt_cb_arg_t;

static void align16_preempt_pop_cb(void *arg)
{
    align16_preempt_cb_arg_t *a = (align16_preempt_cb_arg_t *)arg;
    a->pop_ok = VSF_FIFO_POP(a->fifo, &a->pop_val);
}

static void align16_preempt_push_cb(void *arg)
{
    align16_preempt_cb_arg_t *a = (align16_preempt_cb_arg_t *)arg;
    a->push_ok = VSF_FIFO_PUSH(a->fifo, &a->push_val);
}

static void typed_preempt_arm(typed_preempt_point_t point, void (*fn)(void *), void *arg)
{
    memset(&typed_preempt, 0, sizeof(typed_preempt));
    typed_preempt.active = true;
    typed_preempt.point = point;
    typed_preempt.fn = fn;
    typed_preempt.arg = arg;
}

static bool typed_preempt_disarm(void)
{
    bool fired = typed_preempt.fired;
    memset(&typed_preempt, 0, sizeof(typed_preempt));
    return fired;
}

static bool run_typed_u64_preemption_tests(void)
{
    if (offsetof(vsf_fifo(u64_align), __mem) == sizeof(vsf_fifo_t)) {
        return true;
    }

    static const typed_preempt_point_t points[] = {
        TYPED_PREEMPT_BEFORE_COPY,
        TYPED_PREEMPT_AFTER_COPY,
        TYPED_PREEMPT_BEFORE_COMMIT,
        TYPED_PREEMPT_AFTER_COMMIT,
    };

    for (size_t pi = 0; pi < COUNT(points); ++pi) {
        typed_preempt_point_t pt = points[pi];

        vsf_fifo(u64_align) f;
        memset(&f, 0, sizeof(f));
        VSF_FIFO_INIT(&f);
        for (size_t i = 0; i < 4; ++i) {
            uint64_t stale = UINT64_C(0xdeadbeef00000000) | (uint64_t)i;
            if (!VSF_FIFO_PUSH(&f, &stale)) {
                printf("FAIL typed u64 preempt push setup fill\n");
                return false;
            }
        }
        for (size_t i = 0; i < 4; ++i) {
            uint64_t tmp = 0;
            if (!VSF_FIFO_POP(&f, &tmp)) {
                printf("FAIL typed u64 preempt push setup drain\n");
                return false;
            }
        }

        uint64_t new_val = UINT64_C(0x1122334455667700) | (uint64_t)(pi + 1);
        u64_preempt_cb_arg_t cb = { .fifo = &f, .pop_ok = false, .pop_val = 0 };
        typed_preempt_arm(pt, u64_preempt_pop_cb, &cb);
        bool push_ok = VSF_FIFO_PUSH(&f, &new_val);
        bool fired = typed_preempt_disarm();
        if (!push_ok || !fired) {
            printf("FAIL typed u64 push preempt pt=%u push_ok=%u fired=%u\n",
                   (unsigned)pt, (unsigned)push_ok, (unsigned)fired);
            return false;
        }
        if (pt == TYPED_PREEMPT_AFTER_COMMIT) {
            if (!cb.pop_ok || cb.pop_val != new_val || VSF_FIFO_GET_NUMBER(&f) != 0) {
                printf("FAIL typed u64 push AFTER_COMMIT: pop_ok=%u val=0x%016" PRIx64
                       " expected=0x%016" PRIx64 " num=%u\n",
                       (unsigned)cb.pop_ok, cb.pop_val, new_val, (unsigned)VSF_FIFO_GET_NUMBER(&f));
                return false;
            }
        } else {
            if (cb.pop_ok) {
                printf("FAIL typed u64 push pt=%u: unpublished write readable (val=0x%016" PRIx64 ")\n",
                       (unsigned)pt, cb.pop_val);
                return false;
            }
            uint64_t out = 0;
            if (!VSF_FIFO_POP(&f, &out) || out != new_val) {
                printf("FAIL typed u64 push pt=%u: post-push pop mismatch\n", (unsigned)pt);
                return false;
            }
        }

        memset(&f, 0, sizeof(f));
        VSF_FIFO_INIT(&f);
        for (size_t w = 0; w < 2; ++w) {
            uint64_t warm = UINT64_C(0x0000aaaa00000000) | (uint64_t)w;
            uint64_t out = 0;
            if (!VSF_FIFO_PUSH(&f, &warm) || !VSF_FIFO_POP(&f, &out)) {
                printf("FAIL typed u64 preempt pop warmup\n");
                return false;
            }
        }
        uint64_t full_vals[4];
        for (size_t i = 0; i < 4; ++i) {
            full_vals[i] = UINT64_C(0x2233445566778800) | (uint64_t)(pi * 8 + i);
            if (!VSF_FIFO_PUSH(&f, &full_vals[i])) {
                printf("FAIL typed u64 preempt pop fill[%zu]\n", i);
                return false;
            }
        }
        uint64_t overwrite_val = UINT64_C(0xf0f0f0f0a5a5a500) | (uint64_t)(pi + 1);
        cb = (u64_preempt_cb_arg_t){ .fifo = &f, .push_ok = false, .push_val = overwrite_val };
        uint64_t popped = 0;
        typed_preempt_arm(pt, u64_preempt_push_cb, &cb);
        bool pop_ok = VSF_FIFO_POP(&f, &popped);
        fired = typed_preempt_disarm();
        if (!pop_ok || !fired) {
            printf("FAIL typed u64 pop preempt pt=%u pop_ok=%u fired=%u\n",
                   (unsigned)pt, (unsigned)pop_ok, (unsigned)fired);
            return false;
        }
        if (popped != full_vals[0]) {
            printf("FAIL typed u64 pop pt=%u: popped=0x%016" PRIx64 " expected=0x%016" PRIx64 "\n",
                   (unsigned)pt, popped, full_vals[0]);
            return false;
        }
        if (pt == TYPED_PREEMPT_AFTER_COMMIT) {
            if (!cb.push_ok || VSF_FIFO_GET_NUMBER(&f) != 4) {
                printf("FAIL typed u64 pop AFTER_COMMIT: push_ok=%u num=%u\n",
                       (unsigned)cb.push_ok, (unsigned)VSF_FIFO_GET_NUMBER(&f));
                return false;
            }
            for (size_t i = 1; i < 4; ++i) {
                uint64_t out = 0;
                if (!VSF_FIFO_POP(&f, &out) || out != full_vals[i]) {
                    printf("FAIL typed u64 pop AFTER_COMMIT drain[%zu]\n", i);
                    return false;
                }
            }
            uint64_t out = 0;
            if (!VSF_FIFO_POP(&f, &out) || out != overwrite_val) {
                printf("FAIL typed u64 pop AFTER_COMMIT drain overwrite\n");
                return false;
            }
        } else {
            if (cb.push_ok) {
                printf("FAIL typed u64 pop pt=%u: slot reused before consume completed\n",
                       (unsigned)pt);
                return false;
            }
            for (size_t i = 1; i < 4; ++i) {
                uint64_t out = 0;
                if (!VSF_FIFO_POP(&f, &out) || out != full_vals[i]) {
                    printf("FAIL typed u64 pop pt=%u drain[%zu]\n", (unsigned)pt, i);
                    return false;
                }
            }
        }
    }
    printf("PASS directed typed u64_align fallback preemption (4 points x push/pop)\n");
    return true;
}

static bool run_typed_align16_preemption_tests(void)
{
    static const typed_preempt_point_t points[] = {
        TYPED_PREEMPT_BEFORE_COPY,
        TYPED_PREEMPT_AFTER_COPY,
        TYPED_PREEMPT_BEFORE_COMMIT,
        TYPED_PREEMPT_AFTER_COMMIT,
    };

    for (size_t pi = 0; pi < COUNT(points); ++pi) {
        typed_preempt_point_t pt = points[pi];

        vsf_fifo(align16) f;
        memset(&f, 0, sizeof(f));
        VSF_FIFO_INIT(&f);
        for (size_t i = 0; i < 4; ++i) {
            typed_align16_t stale = { UINT64_C(0xbad00000) + i, UINT64_C(0xdead0000) + i };
            if (!VSF_FIFO_PUSH(&f, &stale)) {
                printf("FAIL typed align16 preempt push setup fill\n");
                return false;
            }
        }
        for (size_t i = 0; i < 4; ++i) {
            typed_align16_t tmp = { 0, 0 };
            if (!VSF_FIFO_POP(&f, &tmp)) {
                printf("FAIL typed align16 preempt push setup drain\n");
                return false;
            }
        }

        typed_align16_t new_val = { UINT64_C(0x10000000) + pi, UINT64_C(0x55aa0000) + pi };
        align16_preempt_cb_arg_t cb = { .fifo = &f };
        typed_preempt_arm(pt, align16_preempt_pop_cb, &cb);
        bool push_ok = VSF_FIFO_PUSH(&f, &new_val);
        bool fired = typed_preempt_disarm();
        if (!push_ok || !fired) {
            printf("FAIL typed align16 push preempt pt=%u push_ok=%u fired=%u\n",
                   (unsigned)pt, (unsigned)push_ok, (unsigned)fired);
            return false;
        }
        if (pt == TYPED_PREEMPT_AFTER_COMMIT) {
            if (!cb.pop_ok || cb.pop_val.seq != new_val.seq || cb.pop_val.tag != new_val.tag
            ||  VSF_FIFO_GET_NUMBER(&f) != 0) {
                printf("FAIL typed align16 push AFTER_COMMIT mismatch\n");
                return false;
            }
        } else {
            if (cb.pop_ok) {
                printf("FAIL typed align16 push pt=%u: unpublished write readable\n", (unsigned)pt);
                return false;
            }
            typed_align16_t out = { 0, 0 };
            if (!VSF_FIFO_POP(&f, &out) || out.seq != new_val.seq || out.tag != new_val.tag) {
                printf("FAIL typed align16 push pt=%u: post-push pop mismatch\n", (unsigned)pt);
                return false;
            }
        }

        memset(&f, 0, sizeof(f));
        VSF_FIFO_INIT(&f);
        for (size_t w = 0; w < 3; ++w) {
            typed_align16_t warm = { w, w + 100 };
            typed_align16_t out = { 0, 0 };
            if (!VSF_FIFO_PUSH(&f, &warm) || !VSF_FIFO_POP(&f, &out)) {
                printf("FAIL typed align16 preempt pop warmup\n");
                return false;
            }
        }
        typed_align16_t full_vals[4];
        for (size_t i = 0; i < 4; ++i) {
            full_vals[i] = (typed_align16_t){ UINT64_C(0x20000000) + pi * 8 + i,
                                              UINT64_C(0x30000000) + pi * 8 + i };
            if (!VSF_FIFO_PUSH(&f, &full_vals[i])) {
                printf("FAIL typed align16 preempt pop fill[%zu]\n", i);
                return false;
            }
        }
        typed_align16_t overwrite_val = { UINT64_C(0xf0000000) + pi, UINT64_C(0x0f000000) + pi };
        cb = (align16_preempt_cb_arg_t){ .fifo = &f, .push_val = overwrite_val };
        typed_align16_t popped = { 0, 0 };
        typed_preempt_arm(pt, align16_preempt_push_cb, &cb);
        bool pop_ok = VSF_FIFO_POP(&f, &popped);
        fired = typed_preempt_disarm();
        if (!pop_ok || !fired) {
            printf("FAIL typed align16 pop preempt pt=%u pop_ok=%u fired=%u\n",
                   (unsigned)pt, (unsigned)pop_ok, (unsigned)fired);
            return false;
        }
        if (popped.seq != full_vals[0].seq || popped.tag != full_vals[0].tag) {
            printf("FAIL typed align16 pop pt=%u: popped corrupted\n", (unsigned)pt);
            return false;
        }
        if (pt == TYPED_PREEMPT_AFTER_COMMIT) {
            if (!cb.push_ok || VSF_FIFO_GET_NUMBER(&f) != 4) {
                printf("FAIL typed align16 pop AFTER_COMMIT: push_ok=%u num=%u\n",
                       (unsigned)cb.push_ok, (unsigned)VSF_FIFO_GET_NUMBER(&f));
                return false;
            }
            for (size_t i = 1; i < 4; ++i) {
                typed_align16_t out = { 0, 0 };
                if (!VSF_FIFO_POP(&f, &out) || out.seq != full_vals[i].seq || out.tag != full_vals[i].tag) {
                    printf("FAIL typed align16 pop AFTER_COMMIT drain[%zu]\n", i);
                    return false;
                }
            }
            typed_align16_t out = { 0, 0 };
            if (!VSF_FIFO_POP(&f, &out) || out.seq != overwrite_val.seq || out.tag != overwrite_val.tag) {
                printf("FAIL typed align16 pop AFTER_COMMIT drain overwrite\n");
                return false;
            }
        } else {
            if (cb.push_ok) {
                printf("FAIL typed align16 pop pt=%u: slot reused before consume completed\n",
                       (unsigned)pt);
                return false;
            }
            for (size_t i = 1; i < 4; ++i) {
                typed_align16_t out = { 0, 0 };
                if (!VSF_FIFO_POP(&f, &out) || out.seq != full_vals[i].seq || out.tag != full_vals[i].tag) {
                    printf("FAIL typed align16 pop pt=%u drain[%zu]\n", (unsigned)pt, i);
                    return false;
                }
            }
        }
    }
    printf("PASS directed typed align16 fallback preemption (4 points x push/pop)\n");
    return true;
}

static bool run_capacity_tests(void)
{
    vsf_fifo(u8_255) f255;
    memset(&f255, 0, sizeof(f255));
    VSF_FIFO_INIT(&f255);
    if (f255.depth != 255) {
        printf("FAIL def_vsf_fifo(uint8_t, 255): depth=%u expected=255\n", (unsigned)f255.depth);
        return false;
    }
    for (unsigned i = 0; i < 255; ++i) {
        uint8_t v = (uint8_t)((i * 37u + 13u) & 0xffu);
        if (!VSF_FIFO_PUSH(&f255, &v) || VSF_FIFO_GET_NUMBER(&f255) != i + 1) {
            printf("FAIL def_vsf_fifo(uint8_t, 255): fill[%u] failed\n", i);
            return false;
        }
    }
    uint8_t extra8 = 0xee;
    if (VSF_FIFO_PUSH(&f255, &extra8) || VSF_FIFO_GET_HEAD(&f255) != (uintptr_t)NULL) {
        printf("FAIL def_vsf_fifo(uint8_t, 255): full reject failed\n");
        return false;
    }
    for (unsigned i = 0; i < 100; ++i) {
        uint8_t out = 0;
        uint8_t exp = (uint8_t)((i * 37u + 13u) & 0xffu);
        if (!VSF_FIFO_POP(&f255, &out) || out != exp) {
            printf("FAIL def_vsf_fifo(uint8_t, 255): partial pop[%u] failed\n", i);
            return false;
        }
    }
    for (unsigned i = 0; i < 100; ++i) {
        uint8_t v = (uint8_t)(((255u + i) * 37u + 13u) & 0xffu);
        if (!VSF_FIFO_PUSH(&f255, &v)) {
            printf("FAIL def_vsf_fifo(uint8_t, 255): wrap push[%u] failed\n", i);
            return false;
        }
    }
    if (VSF_FIFO_GET_NUMBER(&f255) != 255 || VSF_FIFO_PUSH(&f255, &extra8)) {
        printf("FAIL def_vsf_fifo(uint8_t, 255): wrap full check failed\n");
        return false;
    }
    for (unsigned i = 100; i < 355; ++i) {
        uint8_t out = 0;
        uint8_t exp = (uint8_t)((i * 37u + 13u) & 0xffu);
        if (!VSF_FIFO_POP(&f255, &out) || out != exp) {
            printf("FAIL def_vsf_fifo(uint8_t, 255): drain[%u] failed\n", i);
            return false;
        }
    }
    uint8_t empty8 = 0;
    if (VSF_FIFO_GET_NUMBER(&f255) != 0 || VSF_FIFO_GET_TAIL(&f255) != (uintptr_t)NULL
    ||  VSF_FIFO_POP(&f255, &empty8)) {
        printf("FAIL def_vsf_fifo(uint8_t, 255): empty check failed\n");
        return false;
    }
    printf("PASS directed def_vsf_fifo(uint8_t, 255) fill/wrap/drain\n");

#ifdef FIFO_DIFF_WIDE_INDEX
    vsf_fifo(u16_256) f256;
    memset(&f256, 0, sizeof(f256));
    VSF_FIFO_INIT(&f256);
    if (f256.depth != 256) {
        printf("FAIL def_vsf_fifo(uint16_t, 256): depth=%u expected=256\n", (unsigned)f256.depth);
        return false;
    }
    for (unsigned i = 0; i < 256; ++i) {
        uint16_t v = (uint16_t)(0x1000u + i);
        if (!VSF_FIFO_PUSH(&f256, &v) || VSF_FIFO_GET_NUMBER(&f256) != i + 1) {
            printf("FAIL def_vsf_fifo(uint16_t, 256): fill[%u] failed\n", i);
            return false;
        }
    }
    uint16_t extra16 = 0xffffu;
    if (VSF_FIFO_PUSH(&f256, &extra16) || VSF_FIFO_GET_HEAD(&f256) != (uintptr_t)NULL) {
        printf("FAIL def_vsf_fifo(uint16_t, 256): full reject failed\n");
        return false;
    }
    for (unsigned i = 0; i < 128; ++i) {
        uint16_t out = 0;
        uint16_t exp = (uint16_t)(0x1000u + i);
        if (!VSF_FIFO_POP(&f256, &out) || out != exp) {
            printf("FAIL def_vsf_fifo(uint16_t, 256): partial pop[%u] failed\n", i);
            return false;
        }
    }
    for (unsigned i = 0; i < 128; ++i) {
        uint16_t v = (uint16_t)(0x1000u + 256u + i);
        if (!VSF_FIFO_PUSH(&f256, &v)) {
            printf("FAIL def_vsf_fifo(uint16_t, 256): wrap push[%u] failed\n", i);
            return false;
        }
    }
    if (VSF_FIFO_GET_NUMBER(&f256) != 256 || VSF_FIFO_PUSH(&f256, &extra16)) {
        printf("FAIL def_vsf_fifo(uint16_t, 256): wrap full check failed\n");
        return false;
    }
    for (unsigned i = 128; i < 384; ++i) {
        uint16_t out = 0;
        uint16_t exp = (uint16_t)(0x1000u + i);
        if (!VSF_FIFO_POP(&f256, &out) || out != exp) {
            printf("FAIL def_vsf_fifo(uint16_t, 256): drain[%u] failed\n", i);
            return false;
        }
    }
    uint16_t empty16 = 0;
    if (VSF_FIFO_GET_NUMBER(&f256) != 0 || VSF_FIFO_GET_TAIL(&f256) != (uintptr_t)NULL
    ||  VSF_FIFO_POP(&f256, &empty16)) {
        printf("FAIL def_vsf_fifo(uint16_t, 256): empty check failed\n");
        return false;
    }
    printf("PASS directed def_vsf_fifo(uint16_t, 256) fill/wrap/drain\n");
#endif
    return true;
}

static bool run_directed_tests(void)
{
#ifdef FIFO_DIFF_WIDE_INDEX
    static const unsigned depths[] = { 1, 2, 3, 7, 16, 255, 256 };
#else
    static const unsigned depths[] = { 1, 2, 3, 7, 16, 255 };
#endif
    static const unsigned sizes[] = { 1, 3, 4, 12, 32 };

    for (size_t di = 0; di < COUNT(depths); ++di) {
        unsigned d = depths[di];
        unsigned sz = sizes[di % COUNT(sizes)];
        for (unsigned hp = 0; hp < 2; ++hp) {
            const char *err = init_fifo_env(d, sz, hp != 0, 0x100u + (uint32_t)di, false);
            if (err != NULL) {
                printf("FAIL directed init depth=%u item=%u: %s\n", d, sz, err);
                return false;
            }
            operation_t ops[4] = {
                { .kind = OP_POP },
                { .kind = OP_BATCH_PUSH, .count = d + 1 },
                { .kind = OP_PEEK_CHECK },
                { .kind = OP_BATCH_POP, .count = d + 1 },
            };
            for (size_t i = 0; i < COUNT(ops); ++i) {
                err = exec_op(&ops[i]);
                if (err != NULL) {
                    printf("FAIL directed boundary depth=%u item=%u highPush=%u: %s\n",
                           d, sz, hp, err);
                    return false;
                }
            }
            if (delivered != issued || storage.fifo.number != 0) {
                printf("FAIL directed drain depth=%u item=%u\n", d, sz);
                return false;
            }
        }
    }
    printf("PASS directed boundaries (depths 1,2,3,7,16,255)\n");

    for (unsigned hp = 0; hp < 2; ++hp) {
        for (unsigned win = PHASE_COPY; win <= PHASE_COMMIT; ++win) {
            const char *err = init_fifo_env(2, 4, hp != 0, 0x200u + win, false);
            if (err != NULL) {
                printf("FAIL directed preemption init: %s\n", err);
                return false;
            }
            operation_t seq[] = {
                { .kind = OP_PUSH },
                { .kind = hp ? OP_POP : OP_PUSH, .preempt_win = win, .preempt_cnt = 3 },
                { .kind = OP_PEEK_HEAD_PUSH_NULL, .preempt_win = win, .preempt_cnt = 2 },
                { .kind = OP_PEEK_TAIL_POP_NULL, .preempt_win = win, .preempt_cnt = 2 },
                { .kind = OP_POP_DISCARD, .preempt_win = win, .preempt_cnt = 2 },
                { .kind = OP_BATCH_POP, .count = 4 },
            };
            for (size_t i = 0; i < COUNT(seq); ++i) {
                err = exec_op(&seq[i]);
                if (err != NULL) {
                    printf("FAIL directed preemption highPush=%u win=%u step=%zu: %s\n",
                           hp, win, i + 1, err);
                    return false;
                }
            }
        }
    }
    printf("PASS directed preemption (all 3 windows, both directions, witnessPreemption=%" PRIu64 ")\n",
           stat_witness_preemption);

    const char *err = init_fifo_env(2, 4, false, 0xbad00001u, false);
    if (err != NULL) {
        printf("FAIL counterexample setup: %s\n", err);
        return false;
    }
    two_producers_mode = true;
    sched_preempt_win = PHASE_COMMIT;
    sched_preempt_cnt = 2;
    run_ctx_call(0, true, false, false, NULL, NULL);
    const char *ce_err = hook_error != NULL ? hook_error : check_fifo();
    two_producers_mode = false;
    sched_preempt_win = 0;
    sched_preempt_cnt = 0;
    if (ce_err == NULL || strncmp(ce_err, "invBounds:", 10) != 0) {
        printf("FAIL counterexample two_producers: expected invBounds, got %s\n",
               ce_err != NULL ? ce_err : "NULL");
        return false;
    }
    printf("PASS counterexample two_producers: caught %s (fifo.number=%u > depth=%u)\n",
           ce_err, (unsigned)storage.fifo.number, cfg_depth);

    vsf_fifo(u64_align) f;
    memset(&f, 0, sizeof(f));
    VSF_FIFO_INIT(&f);

    static const uint64_t vals[6] = {
        UINT64_C(0x1122334455667788),
        UINT64_C(0x99aabbccddeeff00),
        UINT64_C(0x0123456789abcdef),
        UINT64_C(0xfedcba9876543210),
        UINT64_C(0x55aa55aa12345678),
        UINT64_C(0xa5a5a5a587654321),
    };
    for (size_t i = 0; i < 4; ++i) {
        uintptr_t head = VSF_FIFO_GET_HEAD(&f);
        uintptr_t expected_slot = (uintptr_t)&f.__mem[i];
        if (head != expected_slot) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): get_head[%zu]=0x%" PRIxPTR " expected &f.__mem[%zu]=0x%" PRIxPTR
                   " (delta=%" PRIdPTR ")\n",
                   i, head, i, expected_slot, (intptr_t)(head - expected_slot));
            return false;
        }
        uint64_t v = vals[i];
        if (!VSF_FIFO_PUSH(&f, &v)) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): push[%zu] returned false\n", i);
            return false;
        }
        if (f.__mem[i] != v) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): __mem[%zu]=0x%016" PRIx64 " expected 0x%016" PRIx64 "\n",
                   i, f.__mem[i], v);
            return false;
        }
    }
    if (VSF_FIFO_GET_NUMBER(&f) != 4 || VSF_FIFO_GET_HEAD(&f) != (uintptr_t)NULL) {
        printf("FAIL def_vsf_fifo(uint64_t, 4): full state check failed\n");
        return false;
    }
    for (size_t i = 0; i < 4; ++i) {
        uintptr_t tail = VSF_FIFO_GET_TAIL(&f);
        uintptr_t expected_slot = (uintptr_t)&f.__mem[i];
        if (tail != expected_slot) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): get_tail[%zu]=0x%" PRIxPTR " expected &f.__mem[%zu]=0x%" PRIxPTR "\n",
                   i, tail, i, expected_slot);
            return false;
        }
        uint64_t out = 0;
        if (!VSF_FIFO_POP(&f, &out) || out != vals[i]) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): pop[%zu]=0x%016" PRIx64 " expected 0x%016" PRIx64 "\n",
                   i, out, vals[i]);
            return false;
        }
    }
    for (size_t i = 0; i < 2; ++i) {
        uint64_t v = vals[4 + i];
        uintptr_t head = VSF_FIFO_GET_HEAD(&f);
        if (head != (uintptr_t)&f.__mem[i] || !VSF_FIFO_PUSH(&f, &v) || f.__mem[i] != v) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): wrap push[%zu] failed\n", i);
            return false;
        }
    }
    for (size_t i = 0; i < 2; ++i) {
        uint64_t out = 0;
        if (!VSF_FIFO_POP(&f, &out) || out != vals[4 + i]) {
            printf("FAIL def_vsf_fifo(uint64_t, 4): wrap pop[%zu] failed\n", i);
            return false;
        }
    }
    printf("PASS directed def_vsf_fifo(uint64_t, 4) alignment and round-trip\n");
    if (!run_capacity_tests()) {
        return false;
    }
    if (!run_typed_u64_preemption_tests()) {
        return false;
    }
    if (!run_typed_align16_preemption_tests()) {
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

static bool parse_string_field(const char *start, const char *end, const char *key,
                               char *out, size_t out_cap)
{
    const char *pos = find_substr(start, end, key);
    if (pos == NULL) {
        return false;
    }
    pos = find_substr(pos + strlen(key), end, ":");
    if (pos == NULL) {
        return false;
    }
    const char *q1 = find_substr(pos + 1, end, "\"");
    if (q1 == NULL) {
        return false;
    }
    const char *q2 = find_substr(q1 + 1, end, "\"");
    if (q2 == NULL || (size_t)(q2 - q1 - 1) >= out_cap) {
        return false;
    }
    memcpy(out, q1 + 1, (size_t)(q2 - q1 - 1));
    out[q2 - q1 - 1] = '\0';
    return true;
}

static bool parse_phase_str(const char *s, call_phase_t *out)
{
    if (strcmp(s, "idle") == 0) {
        *out = PHASE_IDLE;
        return true;
    }
    if (strcmp(s, "copy") == 0) {
        *out = PHASE_COPY;
        return true;
    }
    if (strcmp(s, "advance") == 0) {
        *out = PHASE_ADVANCE;
        return true;
    }
    if (strcmp(s, "commit") == 0) {
        *out = PHASE_COMMIT;
        return true;
    }
    return false;
}

static bool parse_itf_state(const char *start, const char *end, itf_state_t *out)
{
    memset(out, 0, sizeof(*out));
    const char *hp_key = find_substr(start, end, "highPush\"");
    if (hp_key == NULL) {
        return false;
    }
    const char *colon = find_substr(hp_key, end, ":");
    if (colon == NULL) {
        return false;
    }
    const char *p = colon + 1;
    while (p < end && isspace((unsigned char)*p)) {
        ++p;
    }
    if (end - p >= 4 && memcmp(p, "true", 4) == 0) {
        out->high_push = true;
    } else if (end - p >= 5 && memcmp(p, "false", 5) == 0) {
        out->high_push = false;
    } else {
        return false;
    }

    int64_t v = 0;
    if (!parse_i64_bigint(start, end, "\"head\"", &v)) return false;
    out->head = (uint64_t)v;
    if (!parse_i64_bigint(start, end, "\"tail\"", &v)) return false;
    out->tail = (uint64_t)v;
    if (!parse_i64_bigint(start, end, "\"number\"", &v)) return false;
    out->number = (uint64_t)v;
    if (!parse_i64_bigint(start, end, "\"issued\"", &v)) return false;
    out->issued = (uint64_t)v;
    if (!parse_i64_bigint(start, end, "\"delivered\"", &v)) return false;
    out->delivered = (uint64_t)v;
    if (!parse_string_field(start, end, "\"lastReject\"", out->last_reject, sizeof(out->last_reject))) {
        return false;
    }

    const char *exp_key = find_substr(start, end, "\"expected\"");
    const char *exp_open = exp_key != NULL ? find_substr(exp_key, end, "[") : NULL;
    const char *exp_close = exp_open != NULL ? find_matching(exp_open, end, '[', ']') : NULL;
    if (exp_close == NULL) {
        return false;
    }
    const char *ep = exp_open + 1;
    while (ep < exp_close) {
        const char *o1 = find_substr(ep, exp_close, "{");
        if (o1 == NULL) {
            break;
        }
        const char *o2 = find_matching(o1, exp_close, '{', '}');
        if (o2 == NULL || out->expected_len >= ITF_CAP) {
            return false;
        }
        if (!parse_i64_bigint(o1, o2, "{", &v)) {
            return false;
        }
        out->expected[out->expected_len++] = (uint64_t)v;
        ep = o2 + 1;
    }

    const char *nodes_key = find_substr(start, end, "\"nodes\"");
    const char *nmap_key = nodes_key != NULL ? find_substr(nodes_key, end, "\"#map\"") : NULL;
    const char *n_open = nmap_key != NULL ? find_substr(nmap_key, end, "[") : NULL;
    const char *n_close = n_open != NULL ? find_matching(n_open, end, '[', ']') : NULL;
    if (n_close == NULL) {
        return false;
    }
    const char *np = n_open + 1;
    while (np < n_close) {
        const char *pair_open = find_substr(np, n_close, "[");
        if (pair_open == NULL) {
            break;
        }
        const char *pair_close = find_matching(pair_open, n_close, '[', ']');
        if (pair_close == NULL) {
            return false;
        }
        const char *k_open = find_substr(pair_open + 1, pair_close, "{");
        const char *k_close = k_open != NULL ? find_matching(k_open, pair_close, '{', '}') : NULL;
        const char *v_open = k_close != NULL ? find_substr(k_close + 1, pair_close, "{") : NULL;
        const char *v_close = v_open != NULL ? find_matching(v_open, pair_close, '{', '}') : NULL;
        int64_t key_idx = 0, node_val = 0;
        if (v_close == NULL
        ||  !parse_i64_bigint(k_open, k_close, "{", &key_idx)
        ||  !parse_i64_bigint(v_open, v_close, "{", &node_val)
        ||  key_idx < 0 || key_idx >= ITF_CAP) {
            return false;
        }
        out->nodes[key_idx] = (uint64_t)node_val;
        np = pair_close + 1;
    }

    const char *calls_key = find_substr(start, end, "\"calls\"");
    const char *cmap_key = calls_key != NULL ? find_substr(calls_key, end, "\"#map\"") : NULL;
    const char *c_open = cmap_key != NULL ? find_substr(cmap_key, end, "[") : NULL;
    const char *c_close = c_open != NULL ? find_matching(c_open, end, '[', ']') : NULL;
    if (c_close == NULL) {
        return false;
    }
    const char *cp = c_open + 1;
    while (cp < c_close) {
        const char *pair_open = find_substr(cp, c_close, "[");
        if (pair_open == NULL) {
            break;
        }
        const char *pair_close = find_matching(pair_open, c_close, '[', ']');
        if (pair_close == NULL) {
            return false;
        }
        const char *k_open = find_substr(pair_open + 1, pair_close, "{");
        const char *k_close = k_open != NULL ? find_matching(k_open, pair_close, '{', '}') : NULL;
        const char *v_open = k_close != NULL ? find_substr(k_close + 1, pair_close, "{") : NULL;
        const char *v_close = v_open != NULL ? find_matching(v_open, pair_close, '{', '}') : NULL;
        int64_t cid = 0;
        char ph[16];
        if (v_close == NULL || !parse_i64_bigint(k_open, k_close, "{", &cid) || cid < 0 || cid > 1) {
            return false;
        }
        if (!parse_string_field(v_open, v_close, "\"phase\"", ph, sizeof(ph))
        ||  !parse_phase_str(ph, &out->calls[cid].phase)
        ||  !parse_i64_bigint(v_open, v_close, "\"item\"", &out->calls[cid].item)
        ||  !parse_i64_bigint(v_open, v_close, "\"pos\"", &out->calls[cid].pos)) {
            return false;
        }
        cp = pair_close + 1;
    }
    return true;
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

    itf_len = 0;
    const char *p = arr_open + 1;
    while (p < arr_close) {
        const char *st_open = find_substr(p, arr_close, "{");
        if (st_open == NULL) {
            break;
        }
        const char *st_close = find_matching(st_open, arr_close, '{', '}');
        if (st_close == NULL || itf_len >= ITF_MAX_STATES) {
            printf("FAIL itf %s: state parse overflow or unterminated object\n", path);
            free(buf);
            return false;
        }
        if (!parse_itf_state(st_open, st_close, &itf_states[itf_len])) {
            printf("FAIL itf %s state=%zu: parse error\n", path, itf_len);
            free(buf);
            return false;
        }
        ++itf_len;
        p = st_close + 1;
    }
    free(buf);

    if (itf_len == 0) {
        printf("FAIL itf %s: empty trace\n", path);
        return false;
    }

    const char *err = init_fifo_env(ITF_CAP, sizeof(uint32_t), itf_states[0].high_push, 0, true);
    if (err != NULL) {
        printf("FAIL itf %s init: %s\n", path, err);
        return false;
    }
    itf_mode = true;
    itf_idx = 0;
    itf_done = false;
    hook_error = check_itf_match(&itf_states[0]);

    size_t top_calls = 0;
    while (hook_error == NULL && !itf_done && itf_idx + 1 < itf_len) {
        const itf_state_t *nxt = &itf_states[itf_idx + 1];
        if (nxt->calls[0].phase == PHASE_COPY) {
            ++top_calls;
            run_ctx_call(0, !cfg_high_push, false, false, NULL, NULL);
        } else if (nxt->calls[1].phase == PHASE_COPY) {
            ++top_calls;
            run_ctx_call(1, cfg_high_push, false, false, NULL, NULL);
        } else if (strcmp(nxt->last_reject, "full") == 0) {
            ++top_calls;
            bool ok = run_ctx_call(cfg_high_push ? 1 : 0, true, false, false, NULL, NULL);
            if (ok) {
                hook_error = "itf mismatch: expected full reject, got push accept";
            } else {
                ++itf_idx;
                hook_error = check_itf_match(&itf_states[itf_idx]);
            }
        } else if (strcmp(nxt->last_reject, "empty") == 0) {
            ++top_calls;
            bool ok = run_ctx_call(cfg_high_push ? 0 : 1, false, false, false, NULL, NULL);
            if (ok) {
                hook_error = "itf mismatch: expected empty reject, got pop accept";
            } else {
                ++itf_idx;
                hook_error = check_itf_match(&itf_states[itf_idx]);
            }
        } else {
            hook_error = "itf mismatch: unrecognized top-level transition";
        }
    }

    itf_mode = false;
    if (hook_error != NULL) {
        printf("FAIL itf %s state=%zu: %s\n", path, itf_idx, hook_error);
        return false;
    }
    printf("PASS itf %s highPush=%u states=%zu/%zu calls=%zu\n",
           path, (unsigned)cfg_high_push, itf_idx + 1, itf_len, top_calls);
    return true;
}

int main(int argc, char **argv)
{
    static const struct {
        uint32_t seed;
        unsigned depth;
        unsigned item_size;
        bool high_push;
        size_t steps;
    } suites[] = {
        { UINT32_C(0x51a7c0de), 2,   4,  true,  25000 },
        { UINT32_C(0x9e3779b9), 2,   4,  false, 25000 },
        { UINT32_C(0xc001d00d), 7,   12, true,  25000 },
        { UINT32_C(0x243f6a88), 16,  32, false, 25000 },
        { UINT32_C(0x13579bdf), 255, 1,  true,  20000 },
#ifdef FIFO_DIFF_WIDE_INDEX
        { UINT32_C(0x31415926), 256, 2,  false, 20000 },
#endif
        { UINT32_C(0x2468ace1), 1,   8,  false, 10000 },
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
            if (!run_random_suite(suites[i].seed, suites[i].depth, suites[i].item_size,
                                  suites[i].high_push, suites[i].steps)) {
                passed = false;
            }
        }
    }

    if (!passed) {
        return 1;
    }
    printf("PASS total_ops=%" PRIu64 " phase_checks=%" PRIu64 " preempts=%" PRIu64
           " witness_preemption=%" PRIu64 "\n",
           stat_steps, stat_phase_checks, stat_preempts, stat_witness_preemption);
    printf("push=%" PRIu64 " pop=%" PRIu64 " peek_push_null=%" PRIu64 " peek_pop_null=%" PRIu64
           " discard=%" PRIu64 " batch_push=%" PRIu64 " batch_pop=%" PRIu64 " peek_check=%" PRIu64
           " full_rejects=%" PRIu64 " empty_rejects=%" PRIu64 "\n",
           stat_ops[OP_PUSH], stat_ops[OP_POP], stat_ops[OP_PEEK_HEAD_PUSH_NULL],
           stat_ops[OP_PEEK_TAIL_POP_NULL], stat_ops[OP_POP_DISCARD], stat_ops[OP_BATCH_PUSH],
           stat_ops[OP_BATCH_POP], stat_ops[OP_PEEK_CHECK], stat_full_rejects, stat_empty_rejects);
    return 0;
}
