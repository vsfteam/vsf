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

#include "service/vsf_service.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

static uint8_t s_pbuf_data[2];
static vsf_pbuf_t s_pbuf;
static bool s_pbuf_available = false;
static bool s_tx_open = true;
static int s_tx_send_count = 0;
static uint8_t s_tx_sent_bytes[2];
static int_fast32_t s_tx_sent_len = 0;

static vsf_err_t mock_tx_send(vsf_stream_tx_t *obj_ptr, vsf_pbuf_t *pblock)
{
    (void)obj_ptr;
    s_tx_send_count++;
    s_tx_sent_len = vsf_pbuf_size_get(pblock);
    if (s_tx_sent_len > 0 && s_tx_sent_len <= (int_fast32_t)sizeof(s_tx_sent_bytes)) {
        memcpy(s_tx_sent_bytes, vsf_pbuf_buffer_get(pblock), (size_t)s_tx_sent_len);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_tx_register_drain(vsf_stream_tx_t *obj_ptr, vsf_stream_dat_drn_evt_t evt)
{
    (void)obj_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

static vsf_stream_status_t mock_tx_get_status(vsf_stream_tx_t *obj_ptr)
{
    (void)obj_ptr;
    vsf_stream_status_t st = { 0 };
    st.IsOpen = s_tx_open ? 1u : 0u;
    st.IsDataFull = s_pbuf_available ? 0u : 1u;
    st.IsDataDrain = 1u;
    return st;
}

static const i_stream_pbuf_tx_t s_mock_tx_methods = {
    .Send = mock_tx_send,
    .DataDrainEvent = {
        .Register = mock_tx_register_drain,
    },
    .GetStatus = mock_tx_get_status,
};

static vsf_stream_tx_t s_mock_tx = {
    .piMethod = &s_mock_tx_methods,
};

static vsf_pbuf_t *mock_req_pbuf(void *target_ptr, int_fast32_t no_less_than,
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
        .u24_block_size = sizeof(s_pbuf_data),
        .is_no_write    = false,
        .is_no_read     = false,
        .adapter_id     = VSF_PBUF_NO_FREE,
    };
    return vsf_pbuf_init(&s_pbuf, &cfg);
}

int main(void)
{
    vsf_stream_writer_t writer;
    vsf_stream_src_cfg_t cfg = {
        .ptTX = &s_mock_tx,
        .tRequestPBUFEvent = {
            .handler_fn = mock_req_pbuf,
            .target_ptr = NULL,
        },
    };
    if (vsf_stream_writer_init(&writer, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_stream_writer_init failed\n");
        return 1;
    }

    /* Writable stream: write_byte must return true */
    s_pbuf_available = true;
    s_tx_open = true;
    s_tx_send_count = 0;

    if (!vsf_stream_writer_write_byte(&writer, 0xA5u)) {
        fprintf(stderr, "FAIL: first write_byte on writable stream returned false\n");
        return 1;
    }
    if (!vsf_stream_writer_write_byte(&writer, 0x5Au)) {
        fprintf(stderr, "FAIL: second write_byte on writable stream returned false\n");
        return 1;
    }
    if (s_tx_send_count != 1 || s_tx_sent_len != 2 ||
        s_tx_sent_bytes[0] != 0xA5u || s_tx_sent_bytes[1] != 0x5Au) {
        fprintf(stderr, "FAIL: flushed pbuf mismatch (count=%d len=%ld)\n",
                s_tx_send_count, (long)s_tx_sent_len);
        return 1;
    }

    /* Full stream (no pbuf available): write_byte MUST return false (not -1 -> true) */
    bool full_ok = vsf_stream_writer_write_byte(&writer, 0x99u);
    if (full_ok) {
        fprintf(stderr, "FAIL: write_byte on full stream returned true\n");
        return 1;
    }

    /* Closed stream: write_byte MUST return false */
    s_pbuf_available = true;
    s_tx_open = false;
    bool closed_ok = vsf_stream_writer_write_byte(&writer, 0x11u);
    if (closed_ok) {
        fprintf(stderr, "FAIL: write_byte on closed stream returned true\n");
        return 1;
    }

    printf("PASS: vsf_stream_writer_write_byte\n");
    return 0;
}
