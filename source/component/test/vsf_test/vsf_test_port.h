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

#ifndef __VSF_TEST_PORT_H__
#define __VSF_TEST_PORT_H__

/*============================ INCLUDES ======================================*/

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_TEST_PERSIST_MAGIC   0x56545052u
#define VSF_TEST_PERSIST_VERSION 1u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_test_reset_reason_t {
    VSF_TEST_RESET_COLD = 0,
    VSF_TEST_RESET_WDT,
    VSF_TEST_RESET_FAULT,
    VSF_TEST_RESET_EXTERNAL,
} vsf_test_reset_reason_t;

typedef struct vsf_test_persist_record_t {
    uint32_t magic;
    uint16_t version;
    uint16_t case_idx;
    uint32_t seq;
    uint8_t in_progress;
    uint8_t fault_code;
    uint8_t reserved[2];
    char suite_name[48];
    char detail[64];
    uint32_t crc32;
} vsf_test_persist_record_t;

typedef struct vsf_test_port_t {
    void *target;

    /* [L0 required] Raw character I/O without vsf_stream / vsf_trace */
    int (*write)(void *target, const void *buf, uint32_t len);
    int (*read_byte)(void *target, uint8_t *ch_out);

    /* [L0 optional] Timebase: degrades to sequence/busy-wait if NULL */
    uint64_t (*uptime_us)(void *target);
    void (*delay_ms)(void *target, uint32_t ms);

    /* [L1] Watchdog, reset cause, and persistent recovery slot */
    void (*wdt_init)(void *target, uint32_t timeout_ms);
    void (*wdt_feed)(void *target);
    vsf_test_reset_reason_t (*reset_reason)(void *target);
    void (*reboot)(void *target);

    bool (*persist_load)(void *target, vsf_test_persist_record_t *out);
    bool (*persist_save)(void *target, const vsf_test_persist_record_t *rec);
    void (*persist_clear)(void *target);

    /* [L1/L2 optional] Hardware fixture hook and board cost profile KV string */
    void (*hw_config)(void *target, const char *cap_tag, const void *inst, bool init);
    const char *board_profile;

    /* [L1/L2 optional] Interrupt-safe critical section for spec runner */
    uintptr_t (*irq_lock)(void *target);
    void (*irq_unlock)(void *target, uintptr_t state);
} vsf_test_port_t;

typedef struct vsf_test_port_stdio_t {
    vsf_test_port_t port;
    vsf_test_persist_record_t persist_default;
    vsf_test_persist_record_t *persist_ptr;
    vsf_test_reset_reason_t reset_reason;
    uint64_t t0_us;
    bool t0_set;
} vsf_test_port_stdio_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_port_t vsf_test_port_stdio;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_port_stdio_init(vsf_test_port_stdio_t *stdio_port);
extern void vsf_test_port_stdio_set_persist_buf(vsf_test_port_stdio_t *stdio_port, vsf_test_persist_record_t *buf);
extern void vsf_test_port_stdio_set_reset_reason(vsf_test_port_stdio_t *stdio_port, vsf_test_reset_reason_t reason);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_PORT_H__ */
