/* @cbmc-json {"name": "vsf_stream_writer", "group": "service", "sources": ["source/service/stream/vsf_stream_writer.c", "source/service/stream/vsf_stream_base.c", "source/service/pbuf/vsf_pbuf.c"], "flags": ["-Isource/service", "-Isource/service/stream", "-std=gnu11"], "unwind": 4, "cfg_dir": "test/spec/cbmc/service/stream", "lower_plooc": true} */
/* Direct-link CBMC proof for VSF service/stream/vsf_stream_writer.c:
 * proves vsf_stream_writer_write_byte returns true iff 1 byte is written,
 * and returns false on closed stream, unavailable pbuf, read-only pbuf,
 * or full stream after flushing.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_STREAM_WRITER_CLASS_INHERIT__
#include "service/stream/vsf_stream.h"

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static bool __nondet_bool(void)
{
    return (__nondet_u8() & 1u) != 0u;
}

static uint8_t s_pbuf_data[2];
static vsf_pbuf_t s_pbuf;
static bool s_pbuf_available;
static bool s_pbuf_no_write;
static uint16_t s_pbuf_cap;
static bool s_tx_open;
static uint32_t s_tx_send_count;
static uint8_t s_tx_sent_bytes[2];
static int_fast32_t s_tx_sent_len;

static vsf_err_t __mock_tx_send(vsf_stream_tx_t *obj_ptr, vsf_pbuf_t *pblock)
{
    (void)obj_ptr;
    s_tx_send_count++;
    s_tx_sent_len = vsf_pbuf_size_get(pblock);
    if (s_tx_sent_len > 0 && s_tx_sent_len <= (int_fast32_t)sizeof(s_tx_sent_bytes)) {
        memcpy(s_tx_sent_bytes, vsf_pbuf_buffer_get(pblock), (size_t)s_tx_sent_len);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_tx_register_drain(vsf_stream_tx_t *obj_ptr, vsf_stream_dat_drn_evt_t evt)
{
    (void)obj_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

static vsf_stream_status_t __mock_tx_get_status(vsf_stream_tx_t *obj_ptr)
{
    (void)obj_ptr;
    vsf_stream_status_t st = { 0 };
    st.IsOpen = s_tx_open ? 1u : 0u;
    st.IsDataFull = s_pbuf_available ? 0u : 1u;
    st.IsDataDrain = 1u;
    return st;
}

static const i_stream_pbuf_tx_t s_mock_tx_methods = {
    .Send = __mock_tx_send,
    .DataDrainEvent = {
        .Register = __mock_tx_register_drain,
    },
    .GetStatus = __mock_tx_get_status,
};

static vsf_stream_tx_t s_mock_tx = {
    .piMethod = &s_mock_tx_methods,
};

static vsf_pbuf_t *__mock_req_pbuf(void *target_ptr, int_fast32_t no_less_than,
                                   int_fast32_t best_size, uint_fast16_t reserve)
{
    (void)target_ptr;
    (void)no_less_than;
    (void)best_size;
    (void)reserve;
    if (!s_pbuf_available) {
        return NULL;
    }
    s_pbuf_available = false;
    vsf_pbuf_cfg_t cfg = {
        .buffer_ptr     = s_pbuf_data,
        .u24_block_size = s_pbuf_cap,
        .is_no_write    = s_pbuf_no_write,
        .is_no_read     = false,
        .adapter_id     = VSF_PBUF_NO_FREE,
    };
    return vsf_pbuf_init(&s_pbuf, &cfg);
}

static void __reset_mocks(bool tx_open, bool pbuf_avail, bool no_write, uint16_t cap)
{
    memset(s_pbuf_data, 0, sizeof(s_pbuf_data));
    memset(&s_pbuf, 0, sizeof(s_pbuf));
    s_pbuf_available = pbuf_avail;
    s_pbuf_no_write = no_write;
    s_pbuf_cap = cap;
    s_tx_open = tx_open;
    s_tx_send_count = 0u;
    s_tx_sent_len = 0;
    s_tx_sent_bytes[0] = 0u;
    s_tx_sent_bytes[1] = 0u;
}

static void __check_single_write_iff(void)
{
    bool tx_open = __nondet_bool();
    bool pbuf_avail = __nondet_bool();
    bool no_write = __nondet_bool();
    uint16_t cap = __nondet_bool() ? 1u : 2u;
    uint8_t byte_val = __nondet_u8();

    __reset_mocks(tx_open, pbuf_avail, no_write, cap);

    vsf_stream_writer_t writer;
    vsf_stream_src_cfg_t cfg = {
        .ptTX = &s_mock_tx,
        .tRequestPBUFEvent = {
            .handler_fn = __mock_req_pbuf,
            .target_ptr = NULL,
        },
    };
    vsf_err_t err = vsf_stream_writer_init(&writer, &cfg);
    __CPROVER_assert(err == VSF_ERR_NONE, "writer init succeeds");

    bool expect_ok = tx_open && pbuf_avail && !no_write;
    bool ok = vsf_stream_writer_write_byte(&writer, byte_val);
    __CPROVER_assert(ok == expect_ok,
                     "write_byte returns true iff 1 byte was written");

    if (ok) {
        if (cap == 1u) {
            __CPROVER_assert(s_tx_send_count == 1u && s_tx_sent_len == 1 &&
                             s_tx_sent_bytes[0] == byte_val,
                             "1-byte pbuf flushes written byte");
        } else {
            __CPROVER_assert(s_tx_send_count == 0u && s_pbuf_data[0] == byte_val,
                             "2-byte pbuf buffers first byte");
        }
    } else {
        __CPROVER_assert(s_tx_send_count == 0u, "failed write_byte sends nothing");
    }
}

static void __check_two_byte_flush_then_full_fail(void)
{
    uint8_t b0 = __nondet_u8();
    uint8_t b1 = __nondet_u8();
    uint8_t b2 = __nondet_u8();

    __reset_mocks(true, true, false, 2u);

    vsf_stream_writer_t writer;
    vsf_stream_src_cfg_t cfg = {
        .ptTX = &s_mock_tx,
        .tRequestPBUFEvent = {
            .handler_fn = __mock_req_pbuf,
            .target_ptr = NULL,
        },
    };
    vsf_stream_writer_init(&writer, &cfg);

    __CPROVER_assert(vsf_stream_writer_write_byte(&writer, b0), "first byte succeeds");
    __CPROVER_assert(vsf_stream_writer_write_byte(&writer, b1), "second byte succeeds and flushes");
    __CPROVER_assert(s_tx_send_count == 1u && s_tx_sent_len == 2 &&
                     s_tx_sent_bytes[0] == b0 && s_tx_sent_bytes[1] == b1,
                     "flushed pbuf contains both written bytes");

    bool ok_full = vsf_stream_writer_write_byte(&writer, b2);
    __CPROVER_assert(!ok_full, "write_byte on full stream returns false, not true");
    __CPROVER_assert(s_tx_send_count == 1u, "full stream write_byte does not send");
}

int main(void)
{
    __check_single_write_iff();
    __check_two_byte_flush_then_full_fail();
    return 0;
}
