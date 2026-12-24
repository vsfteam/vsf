// @cbmc-json {"name": "vsf_pbuf_stream", "group": "service", "sources": ["source/service/stream/vsf_stream_base.c", "source/service/stream/vsf_stream_reader.c", "source/service/stream/vsf_stream_writer.c", "source/service/stream/pbuf_queue/vsf_pbuf_queue.c", "source/service/pbuf/vsf_pbuf.c"], "flags": ["-Isource/service", "-Isource/service/stream", "-include", "hal/arch/vsf_arch.h", "-std=gnu11"], "unwind": 4, "cfg_dir": "test/spec/cbmc/service/stream", "lower_plooc": true, "mutants": [{"name": "revert_usr_init_ok", "file": "source/service/stream/vsf_stream_base.c", "find": "        this.ptRX = cfg_ptr->ptRX;\n        /*\n        this.ptRX->piMethod->DataReadyEvent.Register(\n                                                this.ptRX,\n                                                cfg_ptr->tDataReadyEventHandling);\n        */\n        result = VSF_ERR_NONE;", "replace": "        this.ptRX = cfg_ptr->ptRX;"}, {"name": "revert_reader_fetch_size", "file": "source/service/stream/vsf_stream_reader.c", "find": "        if (NULL != this.current_ptr) {\n            this.hwOffset = 0;\n            this.hwBufferSize = vsf_pbuf_size_get(this.current_ptr);\n        } ", "replace": "        if (NULL != this.current_ptr) {\n            this.hwOffset = 0;\n            this.hwBufferSize = 0;\n        } "}, {"name": "revert_reader_buf_size", "file": "source/service/stream/vsf_stream_reader.c", "find": "                if (NULL != this.current_ptr) {\n                    this.hwBufferSize = vsf_pbuf_size_get(this.current_ptr);\n                } else {\n                    this.hwBufferSize = 0;\n                }", "replace": "                this.hwBufferSize = 0;"}, {"name": "revert_reader_read_byte", "file": "source/service/stream/vsf_stream_reader.c", "find": "return vsf_stream_reader_read(obj_ptr, byte_ptr, 1) == 1;", "replace": "return vsf_stream_reader_read(obj_ptr, byte_ptr, 1);"}, {"name": "revert_writer_null_guard", "file": "source/service/stream/vsf_stream_writer.c", "find": "        if (NULL == buffer_ptr || 0 == u16_size) {\n            break; \n        }\n\n        __vsf_interrupt_safe(\n            if (NULL == this.current_ptr) {\n                this.current_ptr = vsf_stream_src_new_pbuf(\n                                    &this.use_as__vsf_stream_src_t, -1, -1);\n                if (NULL != this.current_ptr) {\n                    this.hwOffset = 0;\n                    this.hwBufferSize = vsf_pbuf_size_get(this.current_ptr);\n                } \n            }\n        )", "replace": "        __vsf_interrupt_safe(\n            if (NULL == this.current_ptr) {\n                this.current_ptr = vsf_stream_src_new_pbuf(\n                                    &this.use_as__vsf_stream_src_t, -1, -1);\n                if (NULL != this.current_ptr) {\n                    this.hwOffset = 0;\n                    this.hwBufferSize = vsf_pbuf_size_get(this.current_ptr);\n                } \n            }\n        )\n\n        if (NULL == buffer_ptr || 0 == u16_size) {\n            break; \n        }"}]}
/* Direct-link CBMC proof for real VSF service/stream/{vsf_stream_base.c,
 * vsf_stream_reader.c,vsf_stream_writer.c}:
 * 1. vsf_stream_reader_init / vsf_stream_usr_init returns VSF_ERR_NONE.
 * 2. NULL or 0-size vsf_stream_writer_write returns -1 without allocating a pbuf.
 * 3. Vtable wrappers (.GetTX, .Block.New, .Open, .Close) invoke cleanly without UB.
 * 4. Symbolic write -> flush -> read preserves exact byte length and payload,
 *    never reads unwritten capacity past u24_size, and ReadByte returns false on empty.
 * 5. vsf_stream_reader_fetch_pbuf initializes hwBufferSize to pbuf size. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_PBUF_QUEUE_CLASS_INHERIT__
#define __VSF_STREAM_READER_CLASS_INHERIT__
#define __VSF_STREAM_WRITER_CLASS_INHERIT__
#include "service/vsf_service.h"

enum {
    STREAM_CBMC_POOL_CNT    = 3u,
    STREAM_CBMC_PAYLOAD     = 3u,
};

typedef struct cbmc_pbuf_pool_stub_t {
    vsf_pbuf_t  pbufs[STREAM_CBMC_POOL_CNT];
    uint8_t     bufs[STREAM_CBMC_POOL_CNT][STREAM_CBMC_PAYLOAD];
    uint8_t     next;
} cbmc_pbuf_pool_stub_t;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { (void)state; return 0u; }

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static vsf_pbuf_t *__cbmc_req_pbuf(void *target, int_fast32_t no_less_than,
                                   int_fast32_t best_size, uint_fast16_t reserve)
{
    (void)no_less_than;
    (void)best_size;
    (void)reserve;
    cbmc_pbuf_pool_stub_t *pool = (cbmc_pbuf_pool_stub_t *)target;
    if (pool->next >= STREAM_CBMC_POOL_CNT) {
        return NULL;
    }
    vsf_pbuf_t *pb = &pool->pbufs[pool->next];
    vsf_pbuf_cfg_t cfg = {
        .buffer_ptr = pool->bufs[pool->next],
        .u24_block_size = STREAM_CBMC_PAYLOAD,
        .adapter_id = (uint_fast8_t)VSF_PBUF_NO_FREE,
    };
    pool->next++;
    return vsf_pbuf_init(pb, &cfg);
}

static void __verify_stream_rw_and_null_guard(void)
{
    cbmc_pbuf_pool_stub_t pool = { 0 };
    vsf_stream_fifo_t fifo = { 0 };
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    __CPROVER_assert(vsf_stream_fifo_init(&fifo, &fcfg) == VSF_ERR_NONE, "fifo init succeeds");

    vsf_stream_writer_t writer = { 0 };
    vsf_stream_src_cfg_t wcfg = {
        .ptTX = &fifo.TX,
        .tRequestPBUFEvent = { .handler_fn = __cbmc_req_pbuf, .target_ptr = &pool },
    };
    __CPROVER_assert(VSF_STREAM_WRITER.Init(&writer, &wcfg) == VSF_ERR_NONE, "writer init returns VSF_ERR_NONE");
    __CPROVER_assert(VSF_STREAM_WRITER.GetTX(&writer) == &fifo.TX, "GetTX wrapper returns TX");

    vsf_stream_reader_t reader = { 0 };
    vsf_stream_reader_cfg_t rcfg = { .ptRX = &fifo.RX };
    __CPROVER_assert(VSF_STREAM_READER.Init(&reader, &rcfg) == VSF_ERR_NONE, "reader init returns VSF_ERR_NONE");
    VSF_STREAM_READER.Open(&reader);

    /* NULL / zero-size writes must return -1 without allocating a pbuf */
    uint8_t dummy = 0x5Au;
    __CPROVER_assert(VSF_STREAM_WRITER.Write(&writer, NULL, 1u) == -1, "NULL write returns -1");
    __CPROVER_assert(pool.next == 0u && writer.current_ptr == NULL, "NULL write does not allocate pbuf");
    __CPROVER_assert(VSF_STREAM_WRITER.Write(&writer, &dummy, 0u) == -1, "zero-size write returns -1");
    __CPROVER_assert(pool.next == 0u && writer.current_ptr == NULL, "zero-size write does not allocate pbuf");

    /* Closed reader rejects Block.New via Open/Close wrappers */
    VSF_STREAM_READER.Close(&reader);
    __CPROVER_assert(VSF_STREAM_WRITER.Block.New(&writer, -1, -1) == NULL, "closed stream New returns NULL");
    VSF_STREAM_READER.Open(&reader);

    /* Empty ReadByte returns false without clobbering output byte */
    uint8_t byte_out = 0x5Au;
    __CPROVER_assert(!VSF_STREAM_READER.ReadByte(&reader, &byte_out), "empty ReadByte returns false");
    __CPROVER_assert(byte_out == 0x5Au, "empty ReadByte does not clobber out byte");

    /* Symbolic write -> flush -> read preserves exact length & payload */
    uint8_t len = __nondet_u8();
    __CPROVER_assume(len >= 1u && len < STREAM_CBMC_PAYLOAD);
    uint8_t in_buf[STREAM_CBMC_PAYLOAD] = { 0x11u, 0x22u, 0x33u };
    __CPROVER_assert(VSF_STREAM_WRITER.Write(&writer, in_buf, len) == (int_fast32_t)len,
                     "writer accepts symbolic len");
    __CPROVER_assert(VSF_STREAM_WRITER.Flush(&writer) == fsm_rt_on_going, "flush succeeds");
    __CPROVER_assert(writer.current_ptr == NULL, "flush clears current_ptr");

    uint8_t out_buf[STREAM_CBMC_PAYLOAD] = { 0 };
    int_fast32_t rd = VSF_STREAM_READER.Read(&reader, out_buf, STREAM_CBMC_PAYLOAD);
    __CPROVER_assert(rd == (int_fast32_t)len, "reader reads exact flushed byte count");
    for (uint8_t i = 0u; i < len; i++) {
        __CPROVER_assert(out_buf[i] == in_buf[i], "reader payload matches writer payload");
    }
    __CPROVER_assert(!VSF_STREAM_READER.ReadByte(&reader, &byte_out), "drained ReadByte returns false");

    /* WriteByte -> Flush -> ReadByte roundtrip */
    uint8_t wb = __nondet_u8();
    __CPROVER_assert(VSF_STREAM_WRITER.WriteByte(&writer, wb), "WriteByte succeeds");
    __CPROVER_assert(VSF_STREAM_WRITER.Flush(&writer) == fsm_rt_on_going, "byte flush succeeds");
    __CPROVER_assert(VSF_STREAM_READER.ReadByte(&reader, &byte_out), "ReadByte succeeds");
    __CPROVER_assert(byte_out == wb, "ReadByte matches WriteByte");
}

static void __verify_reader_fetch_buf_size(void)
{
    cbmc_pbuf_pool_stub_t pool = { 0 };
    vsf_stream_fifo_t fifo = { 0 };
    vsf_stream_fifo_cfg_t fcfg = { 0 };
    __CPROVER_assert(vsf_stream_fifo_init(&fifo, &fcfg) == VSF_ERR_NONE, "fifo init succeeds");

    vsf_stream_writer_t writer = { 0 };
    vsf_stream_src_cfg_t wcfg = {
        .ptTX = &fifo.TX,
        .tRequestPBUFEvent = { .handler_fn = __cbmc_req_pbuf, .target_ptr = &pool },
    };
    __CPROVER_assert(VSF_STREAM_WRITER.Init(&writer, &wcfg) == VSF_ERR_NONE, "writer init succeeds");

    vsf_stream_reader_t reader = { 0 };
    vsf_stream_reader_cfg_t rcfg = { .ptRX = &fifo.RX };
    __CPROVER_assert(VSF_STREAM_READER.Init(&reader, &rcfg) == VSF_ERR_NONE, "reader init succeeds");
    VSF_STREAM_READER.Open(&reader);

    uint8_t b1 = 0xA1u;
    uint8_t b2 = __nondet_u8();
    __CPROVER_assert(VSF_STREAM_WRITER.WriteByte(&writer, b1), "write first pbuf");
    __CPROVER_assert(VSF_STREAM_WRITER.Flush(&writer) == fsm_rt_on_going, "flush first pbuf");
    __CPROVER_assert(VSF_STREAM_WRITER.WriteByte(&writer, b2), "write second pbuf");
    __CPROVER_assert(VSF_STREAM_WRITER.Flush(&writer) == fsm_rt_on_going, "flush second pbuf");

    vsf_pbuf_t *first = VSF_STREAM_READER.Block.Fetch(&reader);
    __CPROVER_assert(first != NULL && vsf_pbuf_size_get(first) == 1, "fetch returns first pbuf");
    __CPROVER_assert(reader.current_ptr != NULL && reader.hwBufferSize == 1u,
                     "fetch initializes hwBufferSize of queued current_ptr");

    uint8_t got = 0u;
    __CPROVER_assert(VSF_STREAM_READER.ReadByte(&reader, &got), "ReadByte reads from fetched current_ptr");
    __CPROVER_assert(got == b2, "ReadByte matches second pbuf byte");
}

int main(void)
{
    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 1u);
    if (scenario == 0u) {
        __verify_stream_rw_and_null_guard();
    } else {
        __verify_reader_fetch_buf_size();
    }
    return 0;
}
