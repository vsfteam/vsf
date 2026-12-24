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

#define __VSF_PBUF_QUEUE_CLASS_INHERIT__
#include "service/vsf_service.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define STREAM_TEST_POOL_CNT    8u
#define STREAM_TEST_PAYLOAD_SZ  8u

typedef struct test_pbuf_slot_t {
    vsf_pbuf_t  hdr;
    uint8_t     payload[STREAM_TEST_PAYLOAD_SZ];
} test_pbuf_slot_t;

static vsf_protect_t __dummy_enter(void) { return 0; }
static void __dummy_leave(vsf_protect_t orig) { (void)orig; }

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __dummy_enter,
    .leave = __dummy_leave,
};

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { (void)state; return 0; }

typedef struct stream_fixture_t {
    vsf_pbuf_pool_t     pool;
    test_pbuf_slot_t    slots[STREAM_TEST_POOL_CNT];
    vsf_stream_fifo_t   fifo;
    vsf_stream_writer_t writer;
    vsf_stream_reader_t reader;
    uint32_t            alloc_calls;
} stream_fixture_t;

static bool __g_adapter_registered = false;

static vsf_pbuf_t *__test_req_pbuf(void *target, int_fast32_t no_less_than,
                                   int_fast32_t best_size, uint_fast16_t reserve)
{
    (void)no_less_than;
    (void)best_size;
    (void)reserve;
    stream_fixture_t *f = (stream_fixture_t *)target;
    f->alloc_calls++;
    return vsf_pbuf_pool_alloc(&f->pool);
}

static void __setup_stream_fixture(vsf_test_ctx_t *runner, stream_fixture_t *f)
{
    memset(f, 0, sizeof(*f));

    static vsf_pbuf_adapter_t adapter_storage;
    adapter_storage.target_ptr = &f->pool;
    adapter_storage.ID = 0u;
    adapter_storage.methods_ptr = &VSF_PBUF_ADAPTER_METHODS_STREAM_SRC;
    if (!__g_adapter_registered) {
        vsf_adapter_register(&adapter_storage, 1u);
        __g_adapter_registered = true;
    }

    vsf_pool_cfg_t pcfg = {
        .target_ptr = (uintptr_t)&adapter_storage,
        .region_ptr = NULL,
        .pool_name_str = (const uint8_t *)"stream_unit",
        .item_init_fn = vsf_pbuf_pool_item_init_event_handler,
    };
    vsf_pbuf_pool_init(&f->pool, sizeof(test_pbuf_slot_t), _Alignof(test_pbuf_slot_t), &pcfg);
    VSF_TEST_ASSERT_CTX(runner, vsf_pbuf_pool_add_buffer(&f->pool, f->slots,
                                                         sizeof(f->slots), sizeof(test_pbuf_slot_t)));

    vsf_stream_fifo_cfg_t fcfg = { 0 };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vsf_stream_fifo_init(&f->fifo, &fcfg));

    vsf_stream_src_cfg_t wcfg = {
        .ptTX = &f->fifo.TX,
        .tRequestPBUFEvent = {
            .handler_fn = __test_req_pbuf,
            .target_ptr = f,
        },
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, VSF_STREAM_WRITER.Init(&f->writer, &wcfg));

    vsf_stream_reader_cfg_t rcfg = {
        .ptRX = &f->fifo.RX,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, VSF_STREAM_READER.Init(&f->reader, &rcfg));
    VSF_STREAM_READER.Open(&f->reader);
}

static void __case_reader_writer_roundtrip(vsf_test_ctx_t *runner)
{
    stream_fixture_t f;
    __setup_stream_fixture(runner, &f);

    uint8_t dummy = 0xAAu;
    VSF_TEST_ASSERT_CTX(runner, !VSF_STREAM_READER.ReadByte(&f.reader, &dummy));
    VSF_TEST_ASSERT_EQ_CTX(runner, dummy, 0xAAu);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, &dummy, 1u), -1);

    const uint8_t msg[5] = { 0x11u, 0x22u, 0x33u, 0x44u, 0x55u };
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Write(&f.writer, (uint8_t *)msg, 5u), 5);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Flush(&f.writer), fsm_rt_on_going);

    uint8_t out[STREAM_TEST_PAYLOAD_SZ] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, out, sizeof(out)), 5);
    VSF_TEST_ASSERT_CTX(runner, memcmp(out, msg, 5u) == 0);
    VSF_TEST_ASSERT_CTX(runner, !VSF_STREAM_READER.ReadByte(&f.reader, &dummy));

    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_WRITER.WriteByte(&f.writer, 0x7Eu));
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Flush(&f.writer), fsm_rt_on_going);
    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_READER.ReadByte(&f.reader, &dummy));
    VSF_TEST_ASSERT_EQ_CTX(runner, dummy, 0x7Eu);
    VSF_TEST_ASSERT_CTX(runner, !VSF_STREAM_READER.ReadByte(&f.reader, &dummy));
}

static void __case_writer_vtable_and_null_guard(vsf_test_ctx_t *runner)
{
    stream_fixture_t f;
    __setup_stream_fixture(runner, &f);

    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_WRITER.GetTX(&f.writer) == &f.fifo.TX);

    /* NULL buffer or 0-size write must return -1 without allocating a pbuf */
    uint8_t dummy = 0x55u;
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Write(&f.writer, NULL, 4u), -1);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.alloc_calls, 0u);

    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Write(&f.writer, &dummy, 0u), -1);
    VSF_TEST_ASSERT_EQ_CTX(runner, f.alloc_calls, 0u);

    /* Open/Close wrappers and Block.New wrapper */
    vsf_pbuf_t *pb = VSF_STREAM_WRITER.Block.New(&f.writer, -1, -1);
    VSF_TEST_ASSERT_CTX(runner, pb != NULL);
    vsf_pbuf_free(pb);

    VSF_STREAM_READER.Close(&f.reader);
    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_WRITER.Block.New(&f.writer, -1, -1) == NULL);
    VSF_TEST_ASSERT_CTX(runner, !VSF_STREAM_WRITER.WriteByte(&f.writer, 0xA5u));

    VSF_STREAM_READER.Open(&f.reader);
    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_WRITER.WriteByte(&f.writer, (uint_fast8_t)0xA5u));
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Flush(&f.writer), fsm_rt_on_going);
    uint8_t got = 0u;
    VSF_TEST_ASSERT_CTX(runner, VSF_STREAM_READER.ReadByte(&f.reader, &got));
    VSF_TEST_ASSERT_EQ_CTX(runner, got, 0xA5u);
}

static void __case_reader_fetch_clamp_and_exhaust(vsf_test_ctx_t *runner)
{
    stream_fixture_t f;
    __setup_stream_fixture(runner, &f);

    const uint8_t first[2] = { 0xA1u, 0xA2u };
    const uint8_t second[3] = { 0xB1u, 0xB2u, 0xB3u };
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Write(&f.writer, (uint8_t *)first, 2u), 2);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Flush(&f.writer), fsm_rt_on_going);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Write(&f.writer, (uint8_t *)second, 3u), 3);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITER.Flush(&f.writer), fsm_rt_on_going);

    /* Fetch returns first pbuf and loads second pbuf into reader.current_ptr with hwBufferSize = 3 */
    vsf_pbuf_t *fetched = VSF_STREAM_READER.Block.Fetch(&f.reader);
    VSF_TEST_ASSERT_CTX(runner, fetched != NULL);
    VSF_TEST_ASSERT_EQ_CTX(runner, vsf_pbuf_size_get(fetched), 2);
    vsf_pbuf_free(fetched);

    uint8_t chunk[STREAM_TEST_PAYLOAD_SZ] = { 0 };
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, chunk, 2u), 2);
    VSF_TEST_ASSERT_EQ_CTX(runner, chunk[0], 0xB1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, chunk[1], 0xB2u);

    /* Remaining length is clamped to 1 even when caller asks for 8 bytes */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, chunk, sizeof(chunk)), 1);
    VSF_TEST_ASSERT_EQ_CTX(runner, chunk[0], 0xB3u);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, chunk, 1u), -1);

    /* Zero-sized pbuf is freed cleanly on Read and returns -1 */
    vsf_pbuf_t *empty_pb = VSF_STREAM_WRITER.Block.New(&f.writer, -1, -1);
    VSF_TEST_ASSERT_CTX(runner, empty_pb != NULL);
    vsf_pbuf_size_set(empty_pb, 0);
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, VSF_STREAM_WRITER.Block.Send(&f.writer, empty_pb));
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_READER.Read(&f.reader, chunk, 1u), -1);
    VSF_TEST_ASSERT_CTX(runner, !VSF_STREAM_READER.ReadByte(&f.reader, &chunk[0]));
}

static void __vsf_test_pbuf_stream_run(vsf_test_ctx_t *runner, uint16_t case_idx,
                                       const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_reader_writer_roundtrip(runner);
    } else if (case_idx == 1u) {
        __case_writer_vtable_and_null_guard(runner);
    } else if (case_idx == 2u) {
        __case_reader_fetch_clamp_and_exhaust(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_pbuf_stream_unit = {
    .name       = "pbuf_stream_unit",
    .tags       = "unit,service,stream",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_pbuf_stream_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_pbuf_stream_unit);
