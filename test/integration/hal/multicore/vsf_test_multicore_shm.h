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

#ifndef __VSF_TEST_MULTICORE_SHM_H__
#define __VSF_TEST_MULTICORE_SHM_H__

/*============================ INCLUDES ======================================*/

#if defined(__has_include)
#if __has_include("component/test/vsf_test/vsf_test.h")
#include "component/test/vsf_test/vsf_test.h"
#else
#include "vsf_test.h"
#endif
#else
#include "component/test/vsf_test/vsf_test.h"
#endif

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_MULTICORE_CACHE_LINE_SIZE
#define VSF_TEST_MULTICORE_CACHE_LINE_SIZE 64u
#endif

#ifndef VSF_TEST_MULTICORE_RING_CAPACITY
#define VSF_TEST_MULTICORE_RING_CAPACITY 16u
#endif

#define VSF_TEST_MULTICORE_SHM_MAGIC         0x564D4331u
#define VSF_TEST_MULTICORE_SHM_VERSION       1u
#define VSF_TEST_MULTICORE_PAYLOAD_MAX       64u

#define VSF_TEST_MULTICORE_CASE1_ROUNDS      500u
#define VSF_TEST_MULTICORE_CASE2_FRAMES      1000u
#define VSF_TEST_MULTICORE_CASE3_POST_FRAMES 100u
#define VSF_TEST_MULTICORE_CASE4_POST_FRAMES 200u
#define VSF_TEST_MULTICORE_TIMEOUT_MS        2000u

#define VSF_TEST_MULTICORE_ERR_NONE          0
#define VSF_TEST_MULTICORE_ERR_EMPTY         1
#define VSF_TEST_MULTICORE_ERR_RESET         (-4)
#define VSF_TEST_MULTICORE_ERR_FULL          (-6)
#define VSF_TEST_MULTICORE_ERR_INVALID       (-8)
#define VSF_TEST_MULTICORE_ERR_TIMEOUT       (-19)

#define VSF_TEST_MULTICORE_CORE_0            0u
#define VSF_TEST_MULTICORE_CORE_1            1u

#define VSF_TEST_MULTICORE_OWNER_PRODUCER    0u
#define VSF_TEST_MULTICORE_OWNER_CONSUMER    1u

#define VSF_TEST_MULTICORE_STATE_RESET       0u
#define VSF_TEST_MULTICORE_STATE_INIT        1u
#define VSF_TEST_MULTICORE_STATE_HANDSHAKE   2u
#define VSF_TEST_MULTICORE_STATE_READY       3u
#define VSF_TEST_MULTICORE_STATE_STALLED     4u
#define VSF_TEST_MULTICORE_STATE_ERROR       5u

#define VSF_TEST_MULTICORE_FLAG_ORDERING     0x0001u
#define VSF_TEST_MULTICORE_FLAG_STREAM       0x0002u
#define VSF_TEST_MULTICORE_FLAG_ECHO         0x0004u
#define VSF_TEST_MULTICORE_FLAG_STALE_PROBE  0x0008u

#define VSF_TEST_MULTICORE_TAG_HANDSHAKE     0x01u
#define VSF_TEST_MULTICORE_TAG_HANDSHAKE_ACK 0x02u
#define VSF_TEST_MULTICORE_TAG_DATA          0x03u
#define VSF_TEST_MULTICORE_TAG_ACK           0x04u
#define VSF_TEST_MULTICORE_TAG_PING          0x05u
#define VSF_TEST_MULTICORE_TAG_BIDIR_START   0x06u
#define VSF_TEST_MULTICORE_TAG_BIDIR_DONE    0x07u
#define VSF_TEST_MULTICORE_TAG_STALL         0x08u
#define VSF_TEST_MULTICORE_TAG_STALL_ACK     0x09u
#define VSF_TEST_MULTICORE_TAG_DRAIN_REQ     0x0Au
#define VSF_TEST_MULTICORE_TAG_DRAIN_ACK     0x0Bu
#define VSF_TEST_MULTICORE_TAG_STOP          0x0Fu

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_CAL_ALIGN(VSF_TEST_MULTICORE_CACHE_LINE_SIZE) vsf_test_multicore_shm_hdr_t {
    uint32_t magic;
    uint16_t version;
    uint16_t cache_line_size;
    uint32_t ring_capacity;
    uint32_t slot_size;
    uint32_t layout_size;
    volatile uint32_t epoch;
    volatile uint32_t core0_state;
    volatile uint32_t core0_ack_epoch;
    volatile uint32_t core0_stall_req;
    uint8_t reserved0[VSF_TEST_MULTICORE_CACHE_LINE_SIZE - 36u];
} vsf_test_multicore_shm_hdr_t;

typedef struct VSF_CAL_ALIGN(VSF_TEST_MULTICORE_CACHE_LINE_SIZE) vsf_test_multicore_peer_hdr_t {
    volatile uint32_t core1_state;
    volatile uint32_t core1_ack_epoch;
    volatile uint32_t core1_boot_count;
    volatile uint32_t core1_rx_frames;
    volatile uint32_t core1_tx_frames;
    volatile uint32_t core1_err_count;
    volatile uint32_t core1_stale_epoch_drops;
    uint8_t reserved1[VSF_TEST_MULTICORE_CACHE_LINE_SIZE - 28u];
} vsf_test_multicore_peer_hdr_t;

typedef struct VSF_CAL_ALIGN(VSF_TEST_MULTICORE_CACHE_LINE_SIZE) vsf_test_multicore_ring_idx_t {
    volatile uint32_t value;
    uint8_t pad[VSF_TEST_MULTICORE_CACHE_LINE_SIZE - 4u];
} vsf_test_multicore_ring_idx_t;

typedef struct VSF_CAL_ALIGN(VSF_TEST_MULTICORE_CACHE_LINE_SIZE) vsf_test_multicore_slot_t {
    volatile uint32_t owner;
    volatile uint32_t epoch;
    volatile uint32_t seq;
    volatile uint16_t flags;
    volatile uint16_t payload_len;
    uint32_t crc32;
    uint8_t ctrl_pad[VSF_TEST_MULTICORE_CACHE_LINE_SIZE - 20u];
    uint8_t payload[VSF_TEST_MULTICORE_PAYLOAD_MAX];
} vsf_test_multicore_slot_t;

typedef struct VSF_CAL_ALIGN(VSF_TEST_MULTICORE_CACHE_LINE_SIZE) vsf_test_multicore_shm_layout_t {
    vsf_test_multicore_shm_hdr_t hdr;
    vsf_test_multicore_peer_hdr_t peer_hdr;
    vsf_test_multicore_ring_idx_t c0_to_c1_head;
    vsf_test_multicore_ring_idx_t c0_to_c1_tail;
    vsf_test_multicore_ring_idx_t c1_to_c0_head;
    vsf_test_multicore_ring_idx_t c1_to_c0_tail;
    vsf_test_multicore_slot_t c0_to_c1_slots[VSF_TEST_MULTICORE_RING_CAPACITY];
    vsf_test_multicore_slot_t c1_to_c0_slots[VSF_TEST_MULTICORE_RING_CAPACITY];
} vsf_test_multicore_shm_layout_t;

typedef struct vsf_test_multicore_ops_t {
    void *user_data;
    void *shm_base;
    size_t shm_size;
    uint32_t cache_line_size;
    uint32_t mailbox_depth;
    void (*dcache_clean)(void *user_data, const void *addr, size_t size);
    void (*dcache_invalidate)(void *user_data, void *addr, size_t size);
    void (*mem_barrier)(void *user_data);
    vsf_err_t (*mbox_try_send)(void *user_data, uint32_t target_core, uint32_t tag, uint32_t val);
    vsf_err_t (*mbox_send)(void *user_data, uint32_t target_core, uint32_t tag, uint32_t val, uint32_t timeout_ms);
    vsf_err_t (*mbox_recv)(void *user_data, uint32_t local_core, uint32_t *tag_out, uint32_t *val_out,
                           uint32_t timeout_ms);
    vsf_err_t (*peer_start)(void *user_data, uint32_t epoch);
    vsf_err_t (*peer_stop)(void *user_data);
    vsf_err_t (*peer_reset)(void *user_data, uint32_t new_epoch);
    vsf_err_t (*peer_stall)(void *user_data, bool stall);
} vsf_test_multicore_ops_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_hal_integ_multicore_shm;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_multicore_shm_register_ops(const vsf_test_multicore_ops_t *ops);
extern const vsf_test_multicore_ops_t *vsf_test_multicore_shm_get_ops(void);
extern uint32_t vsf_test_multicore_crc32(const void *data, size_t len);
extern int vsf_test_multicore_peer_run(const vsf_test_multicore_ops_t *ops, uint32_t initial_epoch,
                                       volatile uint32_t *abort_flag);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_MULTICORE_SHM_H__ */
