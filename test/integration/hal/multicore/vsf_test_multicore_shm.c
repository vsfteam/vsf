/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "vsf_test_multicore_shm.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define __VSF_TEST_MULTICORE_RING_MASK (VSF_TEST_MULTICORE_RING_CAPACITY - 1u)
#define __VSF_TEST_MULTICORE_FRAME_LEN 32u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_multicore_frame_hdr_t {
    uint32_t epoch;
    uint32_t seq;
    uint16_t flags;
    uint16_t payload_len;
} vsf_test_multicore_frame_hdr_t;

typedef struct vsf_test_multicore_ring_view_t {
    vsf_test_multicore_ring_idx_t *head;
    vsf_test_multicore_ring_idx_t *tail;
    vsf_test_multicore_slot_t *slots;
} vsf_test_multicore_ring_view_t;

/*============================ PROTOTYPES ====================================*/

static bool __vsf_test_multicore_setup(vsf_test_ctx_t *runner, const void *inst);
static void __vsf_test_multicore_teardown(vsf_test_ctx_t *runner, const void *inst);
static void __vsf_test_multicore_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ==============================*/

static const vsf_test_multicore_ops_t *__vsf_test_multicore_ops = NULL;

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_integ_multicore_shm = {
    .name = "hal_integ_multicore_shm",
    .tags = "integration,hal,multicore",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .timeout_ms = 15000u,
    .setup = __vsf_test_multicore_setup,
    .run_fn = __vsf_test_multicore_run,
    .teardown = __vsf_test_multicore_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_integ_multicore_shm);

/*============================ IMPLEMENTATION ================================*/

_Static_assert(sizeof(vsf_test_multicore_shm_hdr_t) == VSF_TEST_MULTICORE_CACHE_LINE_SIZE,
               "shm header must occupy one cache line");
_Static_assert(sizeof(vsf_test_multicore_peer_hdr_t) == VSF_TEST_MULTICORE_CACHE_LINE_SIZE,
               "peer header must occupy one cache line");
_Static_assert(sizeof(vsf_test_multicore_ring_idx_t) == VSF_TEST_MULTICORE_CACHE_LINE_SIZE,
               "ring index must occupy one cache line");
_Static_assert(offsetof(vsf_test_multicore_slot_t, payload) == VSF_TEST_MULTICORE_CACHE_LINE_SIZE,
               "slot payload must start on cache line boundary");
_Static_assert(sizeof(vsf_test_multicore_slot_t) == (2u * VSF_TEST_MULTICORE_CACHE_LINE_SIZE),
               "slot must span two cache lines");
_Static_assert((VSF_TEST_MULTICORE_RING_CAPACITY & (VSF_TEST_MULTICORE_RING_CAPACITY - 1u)) == 0u,
               "ring capacity must be power of 2");

static uint32_t __vsf_test_multicore_cache_line(const vsf_test_multicore_ops_t *ops)
{
    if ((ops != NULL) && (ops->cache_line_size > 0u)) {
        return ops->cache_line_size;
    }
    return VSF_TEST_MULTICORE_CACHE_LINE_SIZE;
}

static void __vsf_test_multicore_dcache_clean(const vsf_test_multicore_ops_t *ops, const void *addr, size_t size)
{
    if ((ops != NULL) && (ops->dcache_clean != NULL)) {
        ops->dcache_clean(ops->user_data, addr, size);
    }
}

static void __vsf_test_multicore_dcache_invalidate(const vsf_test_multicore_ops_t *ops, void *addr, size_t size)
{
    if ((ops != NULL) && (ops->dcache_invalidate != NULL)) {
        ops->dcache_invalidate(ops->user_data, addr, size);
    }
}

static void __vsf_test_multicore_barrier(const vsf_test_multicore_ops_t *ops)
{
    if ((ops != NULL) && (ops->mem_barrier != NULL)) {
        ops->mem_barrier(ops->user_data);
    } else {
        __atomic_thread_fence(__ATOMIC_SEQ_CST);
    }
}

static vsf_test_multicore_shm_layout_t *__vsf_test_multicore_layout(const vsf_test_multicore_ops_t *ops)
{
    return (vsf_test_multicore_shm_layout_t *)ops->shm_base;
}

static uint32_t __vsf_test_multicore_frame_crc(uint32_t epoch, uint32_t seq, uint16_t flags, uint16_t payload_len,
                                               const uint8_t *payload)
{
    uint8_t buf[sizeof(vsf_test_multicore_frame_hdr_t) + VSF_TEST_MULTICORE_PAYLOAD_MAX];
    vsf_test_multicore_frame_hdr_t hdr = {
        .epoch = epoch,
        .seq = seq,
        .flags = flags,
        .payload_len = payload_len,
    };
    memcpy(buf, &hdr, sizeof(hdr));
    if (payload_len > 0u) {
        memcpy(buf + sizeof(hdr), payload, payload_len);
    }
    return vsf_test_multicore_crc32(buf, sizeof(hdr) + payload_len);
}

static void __vsf_test_multicore_fill_pattern(uint8_t *buf, uint16_t len, uint32_t epoch, uint32_t seq)
{
    uint32_t x = (epoch * 0x9E3779B9u) ^ (seq * 0x85EBCA6Bu) ^ 0xA55AA55Au;
    for (uint16_t i = 0u; i < len; i++) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        buf[i] = (uint8_t)((x ^ (uint32_t)i ^ seq) & 0xFFu);
    }
}

static void __vsf_test_multicore_transform_echo(uint8_t *dst, const uint8_t *src, uint16_t len, uint32_t seq)
{
    uint8_t mask = (uint8_t)(seq & 0xFFu);
    for (uint16_t i = 0u; i < len; i++) {
        dst[i] = (uint8_t)((~src[i]) ^ mask ^ (uint8_t)i);
    }
}

static vsf_test_multicore_ring_view_t __vsf_test_multicore_ring_c0_to_c1(vsf_test_multicore_shm_layout_t *shm)
{
    vsf_test_multicore_ring_view_t view = {
        .head = &shm->c0_to_c1_head,
        .tail = &shm->c0_to_c1_tail,
        .slots = shm->c0_to_c1_slots,
    };
    return view;
}

static vsf_test_multicore_ring_view_t __vsf_test_multicore_ring_c1_to_c0(vsf_test_multicore_shm_layout_t *shm)
{
    vsf_test_multicore_ring_view_t view = {
        .head = &shm->c1_to_c0_head,
        .tail = &shm->c1_to_c0_tail,
        .slots = shm->c1_to_c0_slots,
    };
    return view;
}

static vsf_err_t __vsf_test_multicore_ring_push(const vsf_test_multicore_ops_t *ops,
                                                vsf_test_multicore_ring_view_t ring, uint32_t epoch, uint32_t seq,
                                                uint16_t flags, const uint8_t *payload, uint16_t payload_len)
{
    if (payload_len > VSF_TEST_MULTICORE_PAYLOAD_MAX) {
        return VSF_TEST_MULTICORE_ERR_INVALID;
    }

    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    __vsf_test_multicore_dcache_invalidate(ops, ring.tail, cl);
    uint32_t tail = __atomic_load_n(&ring.tail->value, __ATOMIC_ACQUIRE);
    uint32_t head = __atomic_load_n(&ring.head->value, __ATOMIC_RELAXED);
    if ((head - tail) >= VSF_TEST_MULTICORE_RING_CAPACITY) {
        return VSF_TEST_MULTICORE_ERR_FULL;
    }

    vsf_test_multicore_slot_t *slot = &ring.slots[head & __VSF_TEST_MULTICORE_RING_MASK];
    __vsf_test_multicore_dcache_invalidate(ops, slot, cl);
    if (__atomic_load_n(&slot->owner, __ATOMIC_ACQUIRE) != VSF_TEST_MULTICORE_OWNER_PRODUCER) {
        return VSF_TEST_MULTICORE_ERR_FULL;
    }

    if (payload_len > 0u) {
        memcpy(slot->payload, payload, payload_len);
    }
    if (payload_len < VSF_TEST_MULTICORE_PAYLOAD_MAX) {
        memset(slot->payload + payload_len, 0, VSF_TEST_MULTICORE_PAYLOAD_MAX - payload_len);
    }
    __vsf_test_multicore_dcache_clean(ops, slot->payload, sizeof(slot->payload));

    slot->epoch = epoch;
    slot->seq = seq;
    slot->flags = flags;
    slot->payload_len = payload_len;
    slot->crc32 = __vsf_test_multicore_frame_crc(epoch, seq, flags, payload_len, slot->payload);
    __vsf_test_multicore_barrier(ops);

    __atomic_store_n(&slot->owner, VSF_TEST_MULTICORE_OWNER_CONSUMER, __ATOMIC_RELEASE);
    __vsf_test_multicore_dcache_clean(ops, slot, cl);

    __atomic_store_n(&ring.head->value, head + 1u, __ATOMIC_RELEASE);
    __vsf_test_multicore_dcache_clean(ops, ring.head, cl);
    return VSF_TEST_MULTICORE_ERR_NONE;
}

static vsf_err_t __vsf_test_multicore_ring_pop(const vsf_test_multicore_ops_t *ops, vsf_test_multicore_ring_view_t ring,
                                               uint32_t *epoch_out, uint32_t *seq_out, uint16_t *flags_out,
                                               uint8_t *payload_out, uint16_t *len_out, uint32_t *crc_out,
                                               bool *crc_ok_out)
{
    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    __vsf_test_multicore_dcache_invalidate(ops, ring.head, cl);
    uint32_t head = __atomic_load_n(&ring.head->value, __ATOMIC_ACQUIRE);
    uint32_t tail = __atomic_load_n(&ring.tail->value, __ATOMIC_RELAXED);
    if (head == tail) {
        return VSF_TEST_MULTICORE_ERR_EMPTY;
    }

    vsf_test_multicore_slot_t *slot = &ring.slots[tail & __VSF_TEST_MULTICORE_RING_MASK];
    __vsf_test_multicore_dcache_invalidate(ops, slot, cl);
    if (__atomic_load_n(&slot->owner, __ATOMIC_ACQUIRE) != VSF_TEST_MULTICORE_OWNER_CONSUMER) {
        return VSF_TEST_MULTICORE_ERR_EMPTY;
    }

    __vsf_test_multicore_dcache_invalidate(ops, slot->payload, sizeof(slot->payload));
    uint32_t epoch = slot->epoch;
    uint32_t seq = slot->seq;
    uint16_t flags = slot->flags;
    uint16_t len = slot->payload_len;
    uint32_t crc = slot->crc32;
    bool crc_ok = false;

    if (len <= VSF_TEST_MULTICORE_PAYLOAD_MAX) {
        if ((payload_out != NULL) && (len > 0u)) {
            memcpy(payload_out, slot->payload, len);
        }
        uint32_t calc = __vsf_test_multicore_frame_crc(epoch, seq, flags, len, slot->payload);
        crc_ok = (calc == crc);
    }

    __vsf_test_multicore_barrier(ops);
    __atomic_store_n(&slot->owner, VSF_TEST_MULTICORE_OWNER_PRODUCER, __ATOMIC_RELEASE);
    __vsf_test_multicore_dcache_clean(ops, slot, cl);

    __atomic_store_n(&ring.tail->value, tail + 1u, __ATOMIC_RELEASE);
    __vsf_test_multicore_dcache_clean(ops, ring.tail, cl);

    if (epoch_out != NULL) {
        *epoch_out = epoch;
    }
    if (seq_out != NULL) {
        *seq_out = seq;
    }
    if (flags_out != NULL) {
        *flags_out = flags;
    }
    if (len_out != NULL) {
        *len_out = len;
    }
    if (crc_out != NULL) {
        *crc_out = crc;
    }
    if (crc_ok_out != NULL) {
        *crc_ok_out = crc_ok;
    }
    return VSF_TEST_MULTICORE_ERR_NONE;
}

static void __vsf_test_multicore_init_shm(const vsf_test_multicore_ops_t *ops, uint32_t epoch, bool preserve_boot)
{
    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    uint32_t prev_boot = preserve_boot ? shm->peer_hdr.core1_boot_count : 0u;
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    memset(shm, 0, sizeof(*shm));
    shm->hdr.magic = VSF_TEST_MULTICORE_SHM_MAGIC;
    shm->hdr.version = VSF_TEST_MULTICORE_SHM_VERSION;
    shm->hdr.cache_line_size = (uint16_t)cl;
    shm->hdr.ring_capacity = VSF_TEST_MULTICORE_RING_CAPACITY;
    shm->hdr.slot_size = (uint32_t)sizeof(vsf_test_multicore_slot_t);
    shm->hdr.layout_size = (uint32_t)sizeof(vsf_test_multicore_shm_layout_t);
    shm->hdr.epoch = epoch;
    shm->hdr.core0_state = VSF_TEST_MULTICORE_STATE_INIT;
    shm->hdr.core0_ack_epoch = epoch;
    shm->hdr.core0_stall_req = 0u;
    shm->peer_hdr.core1_boot_count = prev_boot;

    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, shm, sizeof(*shm));
}

static void __vsf_test_multicore_wait_peer_handshake(const vsf_test_multicore_ops_t *ops, uint32_t expected_epoch)
{
    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    shm->hdr.epoch = expected_epoch;
    shm->hdr.core0_ack_epoch = expected_epoch;
    shm->hdr.core0_state = VSF_TEST_MULTICORE_STATE_HANDSHAKE;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->hdr, cl);

    VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_HANDSHAKE,
                                            expected_epoch, VSF_TEST_MULTICORE_TIMEOUT_MS));

    uint64_t start_us = vsf_test_uptime_us();
    bool got_ack = false;
    while (!got_ack) {
        uint32_t tag = 0u;
        uint32_t val = 0u;
        vsf_err_t err = ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, 50u);
        if (err == VSF_TEST_MULTICORE_ERR_NONE) {
            if ((tag == VSF_TEST_MULTICORE_TAG_HANDSHAKE_ACK) && (val == expected_epoch)) {
                got_ack = true;
                break;
            }
        }
        if (vsf_test_has_uptime()) {
            if ((vsf_test_uptime_us() - start_us) >= ((uint64_t)VSF_TEST_MULTICORE_TIMEOUT_MS * 1000ULL)) {
                break;
            }
        }
    }
    VSF_TEST_ASSERT(got_ack);

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_state, VSF_TEST_MULTICORE_STATE_READY);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_ack_epoch, expected_epoch);

    shm->hdr.core0_state = VSF_TEST_MULTICORE_STATE_READY;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->hdr, cl);
}

static void __vsf_test_multicore_prepare_session(const vsf_test_multicore_ops_t *ops, uint32_t epoch)
{
    if (ops->peer_stop != NULL) {
        (void)ops->peer_stop(ops->user_data);
    }
    __vsf_test_multicore_init_shm(ops, epoch, false);
    if (ops->peer_start != NULL) {
        VSF_TEST_ASSERT_ERR_NONE(ops->peer_start(ops->user_data, epoch));
    }
    __vsf_test_multicore_wait_peer_handshake(ops, epoch);
}

static void __vsf_test_multicore_stop_session(const vsf_test_multicore_ops_t *ops)
{
    if (ops == NULL) {
        return;
    }
    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    if (shm != NULL) {
        shm->hdr.core0_stall_req = 0u;
        __vsf_test_multicore_barrier(ops);
        __vsf_test_multicore_dcache_clean(ops, &shm->hdr, __vsf_test_multicore_cache_line(ops));
    }
    if (ops->peer_stall != NULL) {
        (void)ops->peer_stall(ops->user_data, false);
    }
    if (ops->mbox_try_send != NULL) {
        (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_STOP, 0u);
    }
    if (ops->peer_stop != NULL) {
        (void)ops->peer_stop(ops->user_data);
    }
}

static void __vsf_test_multicore_peer_handle_rx_frame(const vsf_test_multicore_ops_t *ops,
                                                      vsf_test_multicore_shm_layout_t *shm, uint32_t active_epoch,
                                                      uint32_t *expected_rx_seq, bool echo_back,
                                                      volatile uint32_t *abort_flag)
{
    vsf_test_multicore_ring_view_t rx_ring = __vsf_test_multicore_ring_c0_to_c1(shm);
    vsf_test_multicore_ring_view_t tx_ring = __vsf_test_multicore_ring_c1_to_c0(shm);
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    while ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u)) {
        uint32_t f_epoch = 0u;
        uint32_t f_seq = 0u;
        uint16_t f_flags = 0u;
        uint16_t f_len = 0u;
        uint32_t f_crc = 0u;
        bool crc_ok = false;
        uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];

        vsf_err_t pop_err = __vsf_test_multicore_ring_pop(ops, rx_ring, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len,
                                                          &f_crc, &crc_ok);
        if (pop_err == VSF_TEST_MULTICORE_ERR_EMPTY) {
            break;
        }
        VSF_UNUSED_PARAM(f_crc);

        if (f_epoch != active_epoch) {
            shm->peer_hdr.core1_stale_epoch_drops++;
            __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
            continue;
        }

        uint8_t expect_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        __vsf_test_multicore_fill_pattern(expect_buf, f_len, f_epoch, f_seq);
        if (!crc_ok || (f_len != __VSF_TEST_MULTICORE_FRAME_LEN) || (memcmp(rx_buf, expect_buf, f_len) != 0) ||
            (f_seq != *expected_rx_seq)) {
            shm->peer_hdr.core1_err_count++;
            __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
        }

        if (f_seq >= *expected_rx_seq) {
            *expected_rx_seq = f_seq + 1u;
        }
        shm->peer_hdr.core1_rx_frames++;
        __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);

        if (echo_back) {
            uint8_t echo_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_transform_echo(echo_buf, rx_buf, f_len, f_seq);
            while ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u)) {
                vsf_err_t push_err = __vsf_test_multicore_ring_push(ops, tx_ring, active_epoch, f_seq,
                                                                    (uint16_t)(f_flags | VSF_TEST_MULTICORE_FLAG_ECHO),
                                                                    echo_buf, f_len);
                if (push_err == VSF_TEST_MULTICORE_ERR_NONE) {
                    shm->peer_hdr.core1_tx_frames++;
                    __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
                    (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0, VSF_TEST_MULTICORE_TAG_ACK,
                                             f_seq);
                    break;
                }
                vsf_test_delay_ms(0u);
            }
        }
    }
}

static void __vsf_test_multicore_peer_run_bidir(const vsf_test_multicore_ops_t *ops,
                                                vsf_test_multicore_shm_layout_t *shm, uint32_t active_epoch,
                                                uint32_t total_frames, uint32_t *expected_rx_seq,
                                                volatile uint32_t *abort_flag)
{
    vsf_test_multicore_ring_view_t tx_ring = __vsf_test_multicore_ring_c1_to_c0(shm);
    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    uint32_t tx_sent = 0u;
    uint32_t target_rx = *expected_rx_seq + total_frames - 1u;

    while (((*expected_rx_seq <= target_rx) || (tx_sent < total_frames)) &&
           ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u))) {
        bool progressed = false;

        uint32_t tag = 0u;
        uint32_t val = 0u;
        while (ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_1, &tag, &val, 0u) ==
               VSF_TEST_MULTICORE_ERR_NONE) {
            if (tag == VSF_TEST_MULTICORE_TAG_STOP) {
                return;
            }
            progressed = true;
        }

        uint32_t before_rx = *expected_rx_seq;
        __vsf_test_multicore_peer_handle_rx_frame(ops, shm, active_epoch, expected_rx_seq, false, abort_flag);
        if (*expected_rx_seq != before_rx) {
            progressed = true;
        }

        while ((tx_sent < total_frames) &&
               ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u))) {
            uint32_t next_seq = tx_sent + 1u;
            uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, active_epoch ^ 0x5555u, next_seq);
            vsf_err_t push_err = __vsf_test_multicore_ring_push(ops, tx_ring, active_epoch, next_seq,
                                                                VSF_TEST_MULTICORE_FLAG_STREAM, tx_buf,
                                                                __VSF_TEST_MULTICORE_FRAME_LEN);
            if (push_err != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            tx_sent++;
            shm->peer_hdr.core1_tx_frames++;
            __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
            (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0, VSF_TEST_MULTICORE_TAG_DATA, next_seq);
            progressed = true;
        }

        if (!progressed) {
            vsf_test_delay_ms(0u);
        }
    }

    (void)ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0, VSF_TEST_MULTICORE_TAG_BIDIR_DONE, tx_sent,
                         VSF_TEST_MULTICORE_TIMEOUT_MS);
}

static void __vsf_test_multicore_case0_layout_and_handshake(const vsf_test_multicore_ops_t *ops)
{
    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    VSF_TEST_STEP("layout_align_and_handshake", "cache_line=%u", (unsigned)cl);

    VSF_TEST_ASSERT(cl >= 32u);
    VSF_TEST_ASSERT_EQ(cl & (cl - 1u), 0u);
    VSF_TEST_ASSERT(((uintptr_t)ops->shm_base & (uintptr_t)(cl - 1u)) == 0u);
    VSF_TEST_ASSERT(ops->shm_size >= sizeof(vsf_test_multicore_shm_layout_t));

    VSF_TEST_ASSERT_EQ(sizeof(vsf_test_multicore_shm_hdr_t) % cl, 0u);
    VSF_TEST_ASSERT_EQ(sizeof(vsf_test_multicore_peer_hdr_t) % cl, 0u);
    VSF_TEST_ASSERT_EQ(sizeof(vsf_test_multicore_slot_t) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_slot_t, payload) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, peer_hdr) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c0_to_c1_head) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c0_to_c1_tail) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c1_to_c0_head) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c1_to_c0_tail) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c0_to_c1_slots) % cl, 0u);
    VSF_TEST_ASSERT_EQ(offsetof(vsf_test_multicore_shm_layout_t, c1_to_c0_slots) % cl, 0u);

    __vsf_test_multicore_prepare_session(ops, 1u);

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    __vsf_test_multicore_dcache_invalidate(ops, &shm->hdr, cl);
    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);

    VSF_TEST_ASSERT_HEX_EQ(shm->hdr.magic, VSF_TEST_MULTICORE_SHM_MAGIC);
    VSF_TEST_ASSERT_EQ(shm->hdr.version, VSF_TEST_MULTICORE_SHM_VERSION);
    VSF_TEST_ASSERT_EQ(shm->hdr.epoch, 1u);
    VSF_TEST_ASSERT_EQ(shm->hdr.core0_state, VSF_TEST_MULTICORE_STATE_READY);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_state, VSF_TEST_MULTICORE_STATE_READY);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_ack_epoch, 1u);

    VSF_TEST_METRIC("shm_bytes", "%u", (unsigned)sizeof(vsf_test_multicore_shm_layout_t));
    VSF_TEST_METRIC("cache_line_bytes", "%u", (unsigned)cl);
    VSF_TEST_METRIC("handshake_epoch", "%u", (unsigned)shm->peer_hdr.core1_ack_epoch);

    __vsf_test_multicore_stop_session(ops);
}

static void __vsf_test_multicore_case1_ordering_and_ownership(const vsf_test_multicore_ops_t *ops)
{
    uint32_t epoch = 1u;
    uint32_t rounds = VSF_TEST_MULTICORE_CASE1_ROUNDS;
    uint32_t stale_reads = 0u;
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    VSF_TEST_STEP("ordering_and_ownership", "rounds=%u", (unsigned)rounds);
    __vsf_test_multicore_prepare_session(ops, epoch);

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    vsf_test_multicore_ring_view_t tx_ring = __vsf_test_multicore_ring_c0_to_c1(shm);
    vsf_test_multicore_ring_view_t rx_ring = __vsf_test_multicore_ring_c1_to_c0(shm);

    for (uint32_t r = 1u; r <= rounds; r++) {
        uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        uint8_t expected_echo[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, r);
        __vsf_test_multicore_transform_echo(expected_echo, tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, r);

        uint32_t slot_idx = __atomic_load_n(&tx_ring.head->value, __ATOMIC_RELAXED) & __VSF_TEST_MULTICORE_RING_MASK;
        vsf_test_multicore_slot_t *tx_slot = &tx_ring.slots[slot_idx];
        __vsf_test_multicore_dcache_invalidate(ops, tx_slot, cl);
        VSF_TEST_ASSERT_EQ(__atomic_load_n(&tx_slot->owner, __ATOMIC_ACQUIRE), VSF_TEST_MULTICORE_OWNER_PRODUCER);

        VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(
            ops, tx_ring, epoch, r, VSF_TEST_MULTICORE_FLAG_ORDERING, tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN));
        VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA,
                                                r, VSF_TEST_MULTICORE_TIMEOUT_MS));

        uint32_t tag = 0u;
        uint32_t val = 0u;
        VSF_TEST_ASSERT_ERR_NONE(
            ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, VSF_TEST_MULTICORE_TIMEOUT_MS));
        VSF_TEST_ASSERT_EQ(tag, VSF_TEST_MULTICORE_TAG_ACK);
        VSF_TEST_ASSERT_EQ(val, r);

        __vsf_test_multicore_dcache_invalidate(ops, tx_slot, cl);
        if (__atomic_load_n(&tx_slot->owner, __ATOMIC_ACQUIRE) != VSF_TEST_MULTICORE_OWNER_PRODUCER) {
            stale_reads++;
        }

        uint32_t rx_epoch = 0u;
        uint32_t rx_seq = 0u;
        uint16_t rx_flags = 0u;
        uint16_t rx_len = 0u;
        uint32_t rx_crc = 0u;
        bool crc_ok = false;
        uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_pop(ops, rx_ring, &rx_epoch, &rx_seq, &rx_flags, rx_buf,
                                                               &rx_len, &rx_crc, &crc_ok));
        VSF_UNUSED_PARAM(rx_crc);

        if ((rx_epoch != epoch) || (rx_seq != r) || !crc_ok || (rx_len != __VSF_TEST_MULTICORE_FRAME_LEN) ||
            ((rx_flags & VSF_TEST_MULTICORE_FLAG_ECHO) == 0u) ||
            (memcmp(rx_buf, expected_echo, __VSF_TEST_MULTICORE_FRAME_LEN) != 0)) {
            stale_reads++;
        }
    }

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    VSF_TEST_ASSERT_EQ(stale_reads, 0u);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_err_count, 0u);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_rx_frames, rounds);

    VSF_TEST_METRIC("rounds", "%u", (unsigned)rounds);
    VSF_TEST_METRIC("stale_reads", "%u", (unsigned)stale_reads);

    __vsf_test_multicore_stop_session(ops);
}

static void __vsf_test_multicore_case2_bidir_seq_crc_stream(const vsf_test_multicore_ops_t *ops)
{
    uint32_t epoch = 1u;
    uint32_t frames = VSF_TEST_MULTICORE_CASE2_FRAMES;
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    VSF_TEST_STEP("bidir_seq_crc_stream", "frames=%u", (unsigned)frames);
    __vsf_test_multicore_prepare_session(ops, epoch);

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    vsf_test_multicore_ring_view_t tx_ring = __vsf_test_multicore_ring_c0_to_c1(shm);
    vsf_test_multicore_ring_view_t rx_ring = __vsf_test_multicore_ring_c1_to_c0(shm);

    VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1,
                                            VSF_TEST_MULTICORE_TAG_BIDIR_START, frames, VSF_TEST_MULTICORE_TIMEOUT_MS));

    uint32_t tx_sent = 0u;
    uint32_t rx_done = 0u;
    uint32_t rx_expected = 1u;
    uint32_t c0_drops = 0u;
    uint32_t c0_reorders = 0u;
    uint32_t c0_crc_errs = 0u;
    bool peer_bidir_done = false;
    uint64_t start_us = vsf_test_uptime_us();

    while ((tx_sent < frames) || (rx_done < frames) || !peer_bidir_done) {
        bool progressed = false;

        uint32_t tag = 0u;
        uint32_t val = 0u;
        while (ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, 0u) ==
               VSF_TEST_MULTICORE_ERR_NONE) {
            if (tag == VSF_TEST_MULTICORE_TAG_BIDIR_DONE) {
                VSF_TEST_ASSERT_EQ(val, frames);
                peer_bidir_done = true;
            }
            progressed = true;
        }

        while (rx_done < frames) {
            uint32_t f_epoch = 0u;
            uint32_t f_seq = 0u;
            uint16_t f_flags = 0u;
            uint16_t f_len = 0u;
            uint32_t f_crc = 0u;
            bool crc_ok = false;
            uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            vsf_err_t pop_err = __vsf_test_multicore_ring_pop(ops, rx_ring, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len,
                                                              &f_crc, &crc_ok);
            if (pop_err == VSF_TEST_MULTICORE_ERR_EMPTY) {
                break;
            }
            VSF_UNUSED_PARAM(f_flags);
            VSF_UNUSED_PARAM(f_crc);
            progressed = true;

            if (!crc_ok || (f_epoch != epoch) || (f_len != __VSF_TEST_MULTICORE_FRAME_LEN)) {
                c0_crc_errs++;
            } else {
                uint8_t expect_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
                __vsf_test_multicore_fill_pattern(expect_buf, f_len, epoch ^ 0x5555u, f_seq);
                if (memcmp(rx_buf, expect_buf, f_len) != 0) {
                    c0_crc_errs++;
                }
            }

            if (f_seq < rx_expected) {
                c0_reorders++;
            } else if (f_seq > rx_expected) {
                c0_drops += (f_seq - rx_expected);
                rx_expected = f_seq + 1u;
            } else {
                rx_expected++;
            }
            rx_done++;
        }

        while (tx_sent < frames) {
            uint32_t next_seq = tx_sent + 1u;
            uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, next_seq);
            vsf_err_t push_err = __vsf_test_multicore_ring_push(
                ops, tx_ring, epoch, next_seq, VSF_TEST_MULTICORE_FLAG_STREAM, tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN);
            if (push_err != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            tx_sent++;
            (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA, next_seq);
            progressed = true;
        }

        if (!progressed) {
            if (vsf_test_has_uptime() &&
                ((vsf_test_uptime_us() - start_us) >= ((uint64_t)VSF_TEST_MULTICORE_TIMEOUT_MS * 2000ULL))) {
                break;
            }
            vsf_test_delay_ms(0u);
        }
    }

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    VSF_TEST_ASSERT(peer_bidir_done);
    VSF_TEST_ASSERT_EQ(tx_sent, frames);
    VSF_TEST_ASSERT_EQ(rx_done, frames);
    VSF_TEST_ASSERT_EQ(c0_drops, 0u);
    VSF_TEST_ASSERT_EQ(c0_reorders, 0u);
    VSF_TEST_ASSERT_EQ(c0_crc_errs, 0u);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_rx_frames, frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_tx_frames, frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_err_count, 0u);

    VSF_TEST_METRIC("c0_to_c1_frames", "%u", (unsigned)shm->peer_hdr.core1_rx_frames);
    VSF_TEST_METRIC("c1_to_c0_frames", "%u", (unsigned)rx_done);
    VSF_TEST_METRIC("drops", "%u", (unsigned)c0_drops);
    VSF_TEST_METRIC("reorders", "%u", (unsigned)c0_reorders);
    VSF_TEST_METRIC("crc_errors", "%u", (unsigned)(c0_crc_errs + shm->peer_hdr.core1_err_count));

    __vsf_test_multicore_stop_session(ops);
}

static void __vsf_test_multicore_case3_mailbox_full_and_stall_recovery(const vsf_test_multicore_ops_t *ops)
{
    uint32_t epoch = 1u;
    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    uint32_t post_frames = VSF_TEST_MULTICORE_CASE3_POST_FRAMES;

    VSF_TEST_STEP("mailbox_full_and_stall_recovery", "ring_cap=%u", (unsigned)VSF_TEST_MULTICORE_RING_CAPACITY);
    __vsf_test_multicore_prepare_session(ops, epoch);

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    vsf_test_multicore_ring_view_t tx_ring = __vsf_test_multicore_ring_c0_to_c1(shm);
    vsf_test_multicore_ring_view_t rx_ring = __vsf_test_multicore_ring_c1_to_c0(shm);

    shm->hdr.core0_stall_req = 1u;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->hdr, cl);

    if (ops->peer_stall != NULL) {
        VSF_TEST_ASSERT_ERR_NONE(ops->peer_stall(ops->user_data, true));
    } else {
        VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_STALL,
                                                1u, VSF_TEST_MULTICORE_TIMEOUT_MS));
        uint32_t tag = 0u;
        uint32_t val = 0u;
        VSF_TEST_ASSERT_ERR_NONE(
            ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, VSF_TEST_MULTICORE_TIMEOUT_MS));
        VSF_TEST_ASSERT_EQ(tag, VSF_TEST_MULTICORE_TAG_STALL_ACK);
    }

    uint32_t mbox_full_hits = 0u;
    uint32_t ring_full_hits = 0u;

    for (uint32_t seq = 1u; seq <= VSF_TEST_MULTICORE_RING_CAPACITY; seq++) {
        uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, seq);
        VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(
            ops, tx_ring, epoch, seq, VSF_TEST_MULTICORE_FLAG_STREAM, tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN));
        vsf_err_t mbox_err = ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA,
                                                seq);
        if (mbox_err == VSF_TEST_MULTICORE_ERR_FULL) {
            mbox_full_hits++;
        } else {
            VSF_TEST_ASSERT_ERR_NONE(mbox_err);
        }
    }

    uint8_t overflow_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
    __vsf_test_multicore_fill_pattern(overflow_buf, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, 0x9999u);
    uint32_t head_before_full = __atomic_load_n(&tx_ring.head->value, __ATOMIC_RELAXED);
    vsf_err_t full_err = __vsf_test_multicore_ring_push(ops, tx_ring, epoch, 9999u, VSF_TEST_MULTICORE_FLAG_STREAM,
                                                        overflow_buf, __VSF_TEST_MULTICORE_FRAME_LEN);
    VSF_TEST_ASSERT_ERR(full_err, VSF_TEST_MULTICORE_ERR_FULL);
    VSF_TEST_ASSERT_EQ(__atomic_load_n(&tx_ring.head->value, __ATOMIC_RELAXED), head_before_full);
    ring_full_hits++;

    uint32_t extra_limit = (ops->mailbox_depth > 0u) ? (ops->mailbox_depth + 4u) : 32u;
    for (uint32_t i = 0u; i < extra_limit; i++) {
        vsf_err_t mbox_err = ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_PING,
                                                i);
        if (mbox_err == VSF_TEST_MULTICORE_ERR_FULL) {
            mbox_full_hits++;
            break;
        }
        VSF_TEST_ASSERT_ERR_NONE(mbox_err);
    }
    VSF_TEST_ASSERT(mbox_full_hits >= 1u);
    VSF_TEST_ASSERT_ERR(
        ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_PING, 0xDEADu),
        VSF_TEST_MULTICORE_ERR_FULL);
    mbox_full_hits++;

    shm->hdr.core0_stall_req = 0u;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->hdr, cl);
    if (ops->peer_stall != NULL) {
        VSF_TEST_ASSERT_ERR_NONE(ops->peer_stall(ops->user_data, false));
    }

    VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DRAIN_REQ,
                                            epoch, VSF_TEST_MULTICORE_TIMEOUT_MS));

    uint32_t expected_seq = 1u;
    uint32_t drained_echoes = 0u;
    bool got_drain_ack = false;
    uint64_t start_us = vsf_test_uptime_us();

    while ((drained_echoes < VSF_TEST_MULTICORE_RING_CAPACITY) || !got_drain_ack) {
        uint32_t tag = 0u;
        uint32_t val = 0u;
        while (ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, 0u) ==
               VSF_TEST_MULTICORE_ERR_NONE) {
            if (tag == VSF_TEST_MULTICORE_TAG_DRAIN_ACK) {
                got_drain_ack = true;
            }
        }

        uint32_t f_epoch = 0u;
        uint32_t f_seq = 0u;
        uint16_t f_flags = 0u;
        uint16_t f_len = 0u;
        uint32_t f_crc = 0u;
        bool crc_ok = false;
        uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        if (__vsf_test_multicore_ring_pop(ops, rx_ring, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len, &f_crc, &crc_ok) ==
            VSF_TEST_MULTICORE_ERR_NONE) {
            VSF_UNUSED_PARAM(f_flags);
            VSF_UNUSED_PARAM(f_crc);
            VSF_TEST_ASSERT(crc_ok);
            VSF_TEST_ASSERT_EQ(f_epoch, epoch);
            VSF_TEST_ASSERT_EQ(f_seq, expected_seq);
            VSF_TEST_ASSERT_EQ(f_len, __VSF_TEST_MULTICORE_FRAME_LEN);
            uint8_t tx_orig[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            uint8_t expect_echo[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, f_seq);
            __vsf_test_multicore_transform_echo(expect_echo, tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, f_seq);
            VSF_TEST_ASSERT_MEM_EQ(rx_buf, expect_echo, __VSF_TEST_MULTICORE_FRAME_LEN);
            expected_seq++;
            drained_echoes++;
        } else {
            if (vsf_test_has_uptime() &&
                ((vsf_test_uptime_us() - start_us) >= ((uint64_t)VSF_TEST_MULTICORE_TIMEOUT_MS * 1000ULL))) {
                break;
            }
            vsf_test_delay_ms(0u);
        }
    }

    VSF_TEST_ASSERT_EQ(drained_echoes, VSF_TEST_MULTICORE_RING_CAPACITY);
    VSF_TEST_ASSERT(got_drain_ack);

    uint32_t total_expected_end = VSF_TEST_MULTICORE_RING_CAPACITY + post_frames;
    uint32_t tx_next = VSF_TEST_MULTICORE_RING_CAPACITY + 1u;
    uint32_t post_ok = 0u;
    start_us = vsf_test_uptime_us();

    while ((tx_next <= total_expected_end) || (expected_seq <= total_expected_end)) {
        bool progressed = false;

        uint32_t tag = 0u;
        uint32_t val = 0u;
        while (ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, 0u) ==
               VSF_TEST_MULTICORE_ERR_NONE) {
            progressed = true;
        }

        while (expected_seq <= total_expected_end) {
            uint32_t f_epoch = 0u;
            uint32_t f_seq = 0u;
            uint16_t f_flags = 0u;
            uint16_t f_len = 0u;
            uint32_t f_crc = 0u;
            bool crc_ok = false;
            uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            if (__vsf_test_multicore_ring_pop(ops, rx_ring, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len, &f_crc,
                                              &crc_ok) != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            VSF_UNUSED_PARAM(f_flags);
            VSF_UNUSED_PARAM(f_crc);
            VSF_TEST_ASSERT(crc_ok);
            VSF_TEST_ASSERT_EQ(f_epoch, epoch);
            VSF_TEST_ASSERT_EQ(f_seq, expected_seq);
            uint8_t tx_orig[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            uint8_t expect_echo[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, f_seq);
            __vsf_test_multicore_transform_echo(expect_echo, tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, f_seq);
            VSF_TEST_ASSERT_MEM_EQ(rx_buf, expect_echo, __VSF_TEST_MULTICORE_FRAME_LEN);
            expected_seq++;
            post_ok++;
            progressed = true;
        }

        while (tx_next <= total_expected_end) {
            uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, epoch, tx_next);
            if (__vsf_test_multicore_ring_push(ops, tx_ring, epoch, tx_next, VSF_TEST_MULTICORE_FLAG_STREAM, tx_buf,
                                               __VSF_TEST_MULTICORE_FRAME_LEN) != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA, tx_next);
            tx_next++;
            progressed = true;
        }

        if (!progressed) {
            if (vsf_test_has_uptime() &&
                ((vsf_test_uptime_us() - start_us) >= ((uint64_t)VSF_TEST_MULTICORE_TIMEOUT_MS * 1000ULL))) {
                break;
            }
            vsf_test_delay_ms(0u);
        }
    }

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    VSF_TEST_ASSERT_EQ(post_ok, post_frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_rx_frames, VSF_TEST_MULTICORE_RING_CAPACITY + post_frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_err_count, 0u);

    VSF_TEST_METRIC("ring_full_hits", "%u", (unsigned)ring_full_hits);
    VSF_TEST_METRIC("mbox_full_hits", "%u", (unsigned)mbox_full_hits);
    VSF_TEST_METRIC("drained_frames", "%u", (unsigned)drained_echoes);
    VSF_TEST_METRIC("resumed_frames", "%u", (unsigned)post_ok);
    VSF_TEST_METRIC("lost_frames", "%u", (unsigned)(total_expected_end - (drained_echoes + post_ok)));

    __vsf_test_multicore_stop_session(ops);
}

static void __vsf_test_multicore_case4_peer_reset_rehandshake_isolation(const vsf_test_multicore_ops_t *ops)
{
    uint32_t old_epoch = 10u;
    uint32_t new_epoch = old_epoch + 1u;
    uint32_t pre_frames = 10u;
    uint32_t post_frames = VSF_TEST_MULTICORE_CASE4_POST_FRAMES;
    uint32_t cl = __vsf_test_multicore_cache_line(ops);

    VSF_TEST_STEP("peer_reset_rehandshake_isolation", "post_frames=%u", (unsigned)post_frames);
    __vsf_test_multicore_prepare_session(ops, old_epoch);

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    vsf_test_multicore_ring_view_t c0_to_c1 = __vsf_test_multicore_ring_c0_to_c1(shm);
    vsf_test_multicore_ring_view_t c1_to_c0 = __vsf_test_multicore_ring_c1_to_c0(shm);

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    uint32_t boot_before = shm->peer_hdr.core1_boot_count;

    for (uint32_t seq = 1u; seq <= pre_frames; seq++) {
        uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, old_epoch, seq);
        VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(
            ops, c0_to_c1, old_epoch, seq, VSF_TEST_MULTICORE_FLAG_STREAM, tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN));
        VSF_TEST_ASSERT_ERR_NONE(ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA,
                                                seq, VSF_TEST_MULTICORE_TIMEOUT_MS));

        uint32_t tag = 0u;
        uint32_t val = 0u;
        VSF_TEST_ASSERT_ERR_NONE(
            ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, VSF_TEST_MULTICORE_TIMEOUT_MS));
        uint32_t f_epoch = 0u;
        uint32_t f_seq = 0u;
        uint16_t f_flags = 0u;
        uint16_t f_len = 0u;
        uint32_t f_crc = 0u;
        bool crc_ok = false;
        uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        VSF_TEST_ASSERT_ERR_NONE(
            __vsf_test_multicore_ring_pop(ops, c1_to_c0, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len, &f_crc, &crc_ok));
        VSF_UNUSED_PARAM(f_flags);
        VSF_UNUSED_PARAM(f_crc);
        VSF_TEST_ASSERT(crc_ok);
        VSF_TEST_ASSERT_EQ(f_epoch, old_epoch);
        VSF_TEST_ASSERT_EQ(f_seq, seq);
    }

    shm->hdr.core0_stall_req = 1u;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->hdr, cl);
    if (ops->peer_stall != NULL) {
        VSF_TEST_ASSERT_ERR_NONE(ops->peer_stall(ops->user_data, true));
    }

    for (uint32_t seq = pre_frames + 1u; seq <= pre_frames + 4u; seq++) {
        uint8_t stale_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        __vsf_test_multicore_fill_pattern(stale_buf, __VSF_TEST_MULTICORE_FRAME_LEN, old_epoch, seq);
        VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(ops, c0_to_c1, old_epoch, seq,
                                                                VSF_TEST_MULTICORE_FLAG_STALE_PROBE, stale_buf,
                                                                __VSF_TEST_MULTICORE_FRAME_LEN));
        (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA, seq);
    }

    uint8_t stale_c1_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
    __vsf_test_multicore_fill_pattern(stale_c1_buf, __VSF_TEST_MULTICORE_FRAME_LEN, old_epoch, 777u);
    VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(ops, c1_to_c0, old_epoch, 777u,
                                                            VSF_TEST_MULTICORE_FLAG_STALE_PROBE, stale_c1_buf,
                                                            __VSF_TEST_MULTICORE_FRAME_LEN));

    VSF_TEST_ASSERT(ops->peer_reset != NULL);
    VSF_TEST_ASSERT_ERR_NONE(ops->peer_reset(ops->user_data, new_epoch));

    shm->hdr.core0_stall_req = 0u;
    __vsf_test_multicore_wait_peer_handshake(ops, new_epoch);

    uint32_t c0_stale_drops = 0u;
    while (true) {
        uint32_t f_epoch = 0u;
        uint32_t f_seq = 0u;
        uint16_t f_flags = 0u;
        uint16_t f_len = 0u;
        uint32_t f_crc = 0u;
        bool crc_ok = false;
        uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
        if (__vsf_test_multicore_ring_pop(ops, c1_to_c0, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len, &f_crc, &crc_ok) !=
            VSF_TEST_MULTICORE_ERR_NONE) {
            break;
        }
        VSF_UNUSED_PARAM(f_seq);
        VSF_UNUSED_PARAM(f_flags);
        VSF_UNUSED_PARAM(f_len);
        VSF_UNUSED_PARAM(f_crc);
        VSF_UNUSED_PARAM(crc_ok);
        VSF_TEST_ASSERT(f_epoch != new_epoch);
        c0_stale_drops++;
    }
    VSF_TEST_ASSERT(c0_stale_drops >= 1u);

    uint8_t probe_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
    __vsf_test_multicore_fill_pattern(probe_buf, __VSF_TEST_MULTICORE_FRAME_LEN, old_epoch, 999u);
    VSF_TEST_ASSERT_ERR_NONE(__vsf_test_multicore_ring_push(ops, c0_to_c1, old_epoch, 999u,
                                                            VSF_TEST_MULTICORE_FLAG_STALE_PROBE, probe_buf,
                                                            __VSF_TEST_MULTICORE_FRAME_LEN));
    (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA, 999u);

    uint32_t tx_next = 1u;
    uint32_t rx_expected = 1u;
    uint32_t post_ok = 0u;
    uint64_t start_us = vsf_test_uptime_us();

    while ((tx_next <= post_frames) || (rx_expected <= post_frames)) {
        bool progressed = false;

        uint32_t tag = 0u;
        uint32_t val = 0u;
        while (ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_0, &tag, &val, 0u) ==
               VSF_TEST_MULTICORE_ERR_NONE) {
            progressed = true;
        }

        while (rx_expected <= post_frames) {
            uint32_t f_epoch = 0u;
            uint32_t f_seq = 0u;
            uint16_t f_flags = 0u;
            uint16_t f_len = 0u;
            uint32_t f_crc = 0u;
            bool crc_ok = false;
            uint8_t rx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            if (__vsf_test_multicore_ring_pop(ops, c1_to_c0, &f_epoch, &f_seq, &f_flags, rx_buf, &f_len, &f_crc,
                                              &crc_ok) != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            VSF_UNUSED_PARAM(f_flags);
            VSF_UNUSED_PARAM(f_crc);
            progressed = true;

            if (f_epoch != new_epoch) {
                c0_stale_drops++;
                continue;
            }

            VSF_TEST_ASSERT(crc_ok);
            VSF_TEST_ASSERT_EQ(f_seq, rx_expected);
            VSF_TEST_ASSERT_EQ(f_len, __VSF_TEST_MULTICORE_FRAME_LEN);
            uint8_t tx_orig[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            uint8_t expect_echo[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, new_epoch, f_seq);
            __vsf_test_multicore_transform_echo(expect_echo, tx_orig, __VSF_TEST_MULTICORE_FRAME_LEN, f_seq);
            VSF_TEST_ASSERT_MEM_EQ(rx_buf, expect_echo, __VSF_TEST_MULTICORE_FRAME_LEN);
            rx_expected++;
            post_ok++;
        }

        while (tx_next <= post_frames) {
            uint8_t tx_buf[VSF_TEST_MULTICORE_PAYLOAD_MAX];
            __vsf_test_multicore_fill_pattern(tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN, new_epoch, tx_next);
            if (__vsf_test_multicore_ring_push(ops, c0_to_c1, new_epoch, tx_next, VSF_TEST_MULTICORE_FLAG_STREAM,
                                               tx_buf, __VSF_TEST_MULTICORE_FRAME_LEN) != VSF_TEST_MULTICORE_ERR_NONE) {
                break;
            }
            (void)ops->mbox_try_send(ops->user_data, VSF_TEST_MULTICORE_CORE_1, VSF_TEST_MULTICORE_TAG_DATA, tx_next);
            tx_next++;
            progressed = true;
        }

        if (!progressed) {
            if (vsf_test_has_uptime() &&
                ((vsf_test_uptime_us() - start_us) >= ((uint64_t)VSF_TEST_MULTICORE_TIMEOUT_MS * 1000ULL))) {
                break;
            }
            vsf_test_delay_ms(0u);
        }
    }

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    uint32_t total_stale_drops = c0_stale_drops + shm->peer_hdr.core1_stale_epoch_drops;

    VSF_TEST_ASSERT(shm->peer_hdr.core1_boot_count > boot_before);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_ack_epoch, new_epoch);
    VSF_TEST_ASSERT(shm->peer_hdr.core1_stale_epoch_drops >= 1u);
    VSF_TEST_ASSERT_EQ(post_ok, post_frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_rx_frames, post_frames);
    VSF_TEST_ASSERT_EQ(shm->peer_hdr.core1_err_count, 0u);

    VSF_TEST_METRIC("old_epoch", "%u", (unsigned)old_epoch);
    VSF_TEST_METRIC("new_epoch", "%u", (unsigned)new_epoch);
    VSF_TEST_METRIC("boot_count", "%u", (unsigned)shm->peer_hdr.core1_boot_count);
    VSF_TEST_METRIC("stale_drops", "%u", (unsigned)total_stale_drops);
    VSF_TEST_METRIC("post_reset_frames", "%u", (unsigned)post_ok);
    VSF_TEST_METRIC("errors", "%u", (unsigned)shm->peer_hdr.core1_err_count);

    __vsf_test_multicore_stop_session(ops);
}

static bool __vsf_test_multicore_setup(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    const vsf_test_multicore_ops_t *ops = __vsf_test_multicore_ops;
    if ((ops == NULL) || (ops->shm_base == NULL) || (ops->shm_size < sizeof(vsf_test_multicore_shm_layout_t)) ||
        (ops->mbox_try_send == NULL) || (ops->mbox_send == NULL) || (ops->mbox_recv == NULL)) {
        return false;
    }
    return true;
}

static void __vsf_test_multicore_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    __vsf_test_multicore_stop_session(__vsf_test_multicore_ops);
}

static void __vsf_test_multicore_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    const vsf_test_multicore_ops_t *ops = __vsf_test_multicore_ops;
    if (ops == NULL) {
        VSF_TEST_SKIP("no_multicore_ops");
        return;
    }

    switch (case_idx) {
    case 0u:
        __vsf_test_multicore_case0_layout_and_handshake(ops);
        break;
    case 1u:
        __vsf_test_multicore_case1_ordering_and_ownership(ops);
        break;
    case 2u:
        __vsf_test_multicore_case2_bidir_seq_crc_stream(ops);
        break;
    case 3u:
        __vsf_test_multicore_case3_mailbox_full_and_stall_recovery(ops);
        break;
    case 4u:
        __vsf_test_multicore_case4_peer_reset_rehandshake_isolation(ops);
        break;
    default:
        VSF_TEST_ASSERT(case_idx < 5u);
        break;
    }
}

void vsf_test_multicore_shm_register_ops(const vsf_test_multicore_ops_t *ops)
{
    __vsf_test_multicore_ops = ops;
}

const vsf_test_multicore_ops_t *vsf_test_multicore_shm_get_ops(void)
{
    return __vsf_test_multicore_ops;
}

uint32_t vsf_test_multicore_crc32(const void *data, size_t len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= (uint32_t)bytes[i];
        for (uint32_t b = 0u; b < 8u; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

int vsf_test_multicore_peer_run(const vsf_test_multicore_ops_t *ops, uint32_t initial_epoch,
                                volatile uint32_t *abort_flag)
{
    if ((ops == NULL) || (ops->shm_base == NULL) || (ops->mbox_recv == NULL) || (ops->mbox_send == NULL)) {
        return VSF_TEST_MULTICORE_ERR_INVALID;
    }

    vsf_test_multicore_shm_layout_t *shm = __vsf_test_multicore_layout(ops);
    uint32_t cl = __vsf_test_multicore_cache_line(ops);
    uint32_t active_epoch = initial_epoch;
    uint32_t expected_rx_seq = 1u;
    bool handshaken = false;

    __vsf_test_multicore_dcache_invalidate(ops, &shm->peer_hdr, cl);
    shm->peer_hdr.core1_boot_count++;
    shm->peer_hdr.core1_state = VSF_TEST_MULTICORE_STATE_HANDSHAKE;
    shm->peer_hdr.core1_ack_epoch = 0u;
    shm->peer_hdr.core1_rx_frames = 0u;
    shm->peer_hdr.core1_tx_frames = 0u;
    shm->peer_hdr.core1_err_count = 0u;
    shm->peer_hdr.core1_stale_epoch_drops = 0u;
    __vsf_test_multicore_barrier(ops);
    __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);

    while ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u)) {
        __vsf_test_multicore_dcache_invalidate(ops, &shm->hdr, cl);
        if (__atomic_load_n(&shm->hdr.core0_stall_req, __ATOMIC_ACQUIRE) != 0u) {
            shm->peer_hdr.core1_state = VSF_TEST_MULTICORE_STATE_STALLED;
            __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
            while ((__atomic_load_n(&shm->hdr.core0_stall_req, __ATOMIC_ACQUIRE) != 0u) &&
                   ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u))) {
                vsf_test_delay_ms(1u);
                __vsf_test_multicore_dcache_invalidate(ops, &shm->hdr, cl);
            }
            if ((abort_flag != NULL) && (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) != 0u)) {
                break;
            }
            shm->peer_hdr.core1_state = handshaken ? VSF_TEST_MULTICORE_STATE_READY
                                                   : VSF_TEST_MULTICORE_STATE_HANDSHAKE;
            __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
        }

        uint32_t tag = 0u;
        uint32_t val = 0u;
        vsf_err_t recv_err = ops->mbox_recv(ops->user_data, VSF_TEST_MULTICORE_CORE_1, &tag, &val, 20u);
        if (recv_err == VSF_TEST_MULTICORE_ERR_RESET) {
            break;
        }

        if (recv_err == VSF_TEST_MULTICORE_ERR_NONE) {
            if (tag == VSF_TEST_MULTICORE_TAG_STOP) {
                break;
            }
            if (tag == VSF_TEST_MULTICORE_TAG_HANDSHAKE) {
                __vsf_test_multicore_dcache_invalidate(ops, &shm->hdr, cl);
                if ((shm->hdr.magic == VSF_TEST_MULTICORE_SHM_MAGIC) &&
                    (shm->hdr.version == VSF_TEST_MULTICORE_SHM_VERSION) && (shm->hdr.epoch == val)) {
                    active_epoch = val;
                    expected_rx_seq = 1u;
                    handshaken = true;
                    shm->peer_hdr.core1_ack_epoch = active_epoch;
                    shm->peer_hdr.core1_state = VSF_TEST_MULTICORE_STATE_READY;
                    __vsf_test_multicore_barrier(ops);
                    __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
                    (void)ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0,
                                         VSF_TEST_MULTICORE_TAG_HANDSHAKE_ACK, active_epoch,
                                         VSF_TEST_MULTICORE_TIMEOUT_MS);
                }
                continue;
            }
            if (!handshaken) {
                continue;
            }
            if (tag == VSF_TEST_MULTICORE_TAG_STALL) {
                if (val != 0u) {
                    shm->peer_hdr.core1_state = VSF_TEST_MULTICORE_STATE_STALLED;
                    __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
                    (void)ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0, VSF_TEST_MULTICORE_TAG_STALL_ACK,
                                         1u, VSF_TEST_MULTICORE_TIMEOUT_MS);
                    while ((__atomic_load_n(&shm->hdr.core0_stall_req, __ATOMIC_ACQUIRE) != 0u) &&
                           ((abort_flag == NULL) || (__atomic_load_n(abort_flag, __ATOMIC_ACQUIRE) == 0u))) {
                        vsf_test_delay_ms(1u);
                        __vsf_test_multicore_dcache_invalidate(ops, &shm->hdr, cl);
                    }
                    shm->peer_hdr.core1_state = VSF_TEST_MULTICORE_STATE_READY;
                    __vsf_test_multicore_dcache_clean(ops, &shm->peer_hdr, cl);
                }
                continue;
            }
            if (tag == VSF_TEST_MULTICORE_TAG_BIDIR_START) {
                __vsf_test_multicore_peer_run_bidir(ops, shm, active_epoch, val, &expected_rx_seq, abort_flag);
                continue;
            }
            if (tag == VSF_TEST_MULTICORE_TAG_DRAIN_REQ) {
                __vsf_test_multicore_peer_handle_rx_frame(ops, shm, active_epoch, &expected_rx_seq, true, abort_flag);
                (void)ops->mbox_send(ops->user_data, VSF_TEST_MULTICORE_CORE_0, VSF_TEST_MULTICORE_TAG_DRAIN_ACK,
                                     shm->peer_hdr.core1_rx_frames, VSF_TEST_MULTICORE_TIMEOUT_MS);
                continue;
            }
        }

        if (handshaken) {
            __vsf_test_multicore_peer_handle_rx_frame(ops, shm, active_epoch, &expected_rx_seq, true, abort_flag);
        }
    }

    return VSF_TEST_MULTICORE_ERR_NONE;
}
