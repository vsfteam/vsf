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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#include "./usbd_unit_host.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

#define STREAM_ZLP_EP_NUM       2u
#define STREAM_ZLP_EP_IN        (STREAM_ZLP_EP_NUM | USB_DIR_IN)
#define STREAM_ZLP_MPS          512u
#define STREAM_ZLP_FIFO_SIZE    2048u

static const uint8_t __stream_zlp_dev_desc[USB_DT_DEVICE_SIZE] = {
    USB_DT_DEVICE_SIZE, USB_DT_DEVICE, 0x00, 0x02,
    0x00, 0x00, 0x00, 64,
    0x09, 0x12, 0x40, 0x48,
    0x00, 0x01, 0x00, 0x00, 0x00, 1,
};

#define STREAM_ZLP_CFG_LEN      (USB_DT_CONFIG_SIZE + USB_DT_INTERFACE_SIZE + USB_DT_ENDPOINT_SIZE)
static const uint8_t __stream_zlp_cfg_desc[STREAM_ZLP_CFG_LEN] = {
    USB_DT_CONFIG_SIZE, USB_DT_CONFIG,
    USB_DESC_WORD(STREAM_ZLP_CFG_LEN),
    1, 1, 0, USB_CONFIG_ATT_ONE, 50,

    USB_DT_INTERFACE_SIZE, USB_DT_INTERFACE,
    0, 0, 1, 0xFF, 0x00, 0x00, 0,

    USB_DT_ENDPOINT_SIZE, USB_DT_ENDPOINT,
    STREAM_ZLP_EP_IN, USB_EP_TYPE_BULK,
    USB_DESC_WORD(STREAM_ZLP_MPS), 0,
};

static vk_usbd_desc_t __stream_zlp_descs[] = {
    VSF_USBD_DESC_DEVICE(__stream_zlp_dev_desc, sizeof(__stream_zlp_dev_desc)),
    VSF_USBD_DESC_CONFIG(0, __stream_zlp_cfg_desc, sizeof(__stream_zlp_cfg_desc)),
};

static vk_usbd_ifs_t            __stream_zlp_ifs[1];
static vk_usbd_cfg_t            __stream_zlp_cfg[1];
static vk_usbd_dev_t            __stream_zlp_dev;
static vk_usbd_ep_stream_t      __stream_zlp_ep;
static uint8_t                  __stream_zlp_fifo_buf[STREAM_ZLP_FIFO_SIZE];
static vsf_fifo_stream_t        __stream_zlp_fifo;

static void __setup_stream_zlp_dev(bool tx_mode, bool zlp)
{
    usbd_unit_mock_reset();
    g_usbd_dcd.ep_tx_mode[STREAM_ZLP_EP_NUM] = tx_mode;

    memset(__stream_zlp_ifs, 0, sizeof(__stream_zlp_ifs));
    memset(__stream_zlp_cfg, 0, sizeof(__stream_zlp_cfg));
    memset(&__stream_zlp_dev, 0, sizeof(__stream_zlp_dev));
    memset(&__stream_zlp_ep, 0, sizeof(__stream_zlp_ep));
    memset(&__stream_zlp_fifo, 0, sizeof(__stream_zlp_fifo));
    memset(__stream_zlp_fifo_buf, 0, sizeof(__stream_zlp_fifo_buf));

    __stream_zlp_cfg[0].configuration_value = 1;
    __stream_zlp_cfg[0].num_of_ifs = 1;
    __stream_zlp_cfg[0].ifs = __stream_zlp_ifs;

    __stream_zlp_dev.speed = USB_DC_SPEED_HIGH;
    __stream_zlp_dev.num_of_config = 1;
    __stream_zlp_dev.num_of_desc = dimof(__stream_zlp_descs);
    __stream_zlp_dev.desc = __stream_zlp_descs;
    __stream_zlp_dev.config = __stream_zlp_cfg;
    __stream_zlp_dev.drv = &usbd_unit_mock_dcd;

    vk_usbd_init(&__stream_zlp_dev);
    vk_usbd_connect(&__stream_zlp_dev);
    usbd_unit_host_pump();
    usbd_unit_send_reset();

    struct usb_ctrlrequest_t set_cfg = {
        .bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_DEVICE,
        .bRequest     = USB_REQ_SET_CONFIGURATION,
        .wValue       = 1,
        .wIndex       = 0,
        .wLength      = 0,
    };
    CHECK(usbd_unit_ctrl_out(&set_cfg, NULL, 0) == VSF_ERR_NONE);

    __stream_zlp_fifo.op = &vsf_fifo_stream_op;
    __stream_zlp_fifo.buffer = __stream_zlp_fifo_buf;
    __stream_zlp_fifo.size = sizeof(__stream_zlp_fifo_buf);
    VSF_STREAM_INIT(&__stream_zlp_fifo);
    VSF_STREAM_CONNECT_TX(&__stream_zlp_fifo);

    __stream_zlp_ep.dev = &__stream_zlp_dev;
    __stream_zlp_ep.stream = &__stream_zlp_fifo.use_as__vsf_stream_t;
    __stream_zlp_ep.use_as__vk_usbd_trans_t.ep = STREAM_ZLP_EP_IN;
    __stream_zlp_ep.use_as__vk_usbd_trans_t.zlp = zlp;
    CHECK(vk_usbd_ep_send_stream(&__stream_zlp_ep, 0) == VSF_ERR_NONE);
}

static void __teardown_stream_zlp_dev(void)
{
    VSF_STREAM_DISCONNECT_RX(&__stream_zlp_fifo);
    VSF_STREAM_DISCONNECT_TX(&__stream_zlp_fifo);
    vk_usbd_fini(&__stream_zlp_dev);
    usbd_unit_host_pump();
}

static void __case_transfer_chained_exact_mps(vsf_test_ctx_t *runner)
{
    uint8_t chunk1[STREAM_ZLP_MPS];
    uint8_t chunk2[STREAM_ZLP_MPS];
    uint8_t chunk3[STREAM_ZLP_MPS];
    uint8_t chunk4[STREAM_ZLP_MPS];
    memset(chunk1, 0x11, sizeof(chunk1));
    memset(chunk2, 0x22, sizeof(chunk2));
    memset(chunk3, 0x33, sizeof(chunk3));
    memset(chunk4, 0x44, sizeof(chunk4));

    __setup_stream_zlp_dev(false, true);

    /* Chunk 1 via evthandler: armed with exact MPS and zlp=true */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk1, sizeof(chunk1)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0x11u);

    /* Queue chunk 2 while chunk 1 is in flight, then complete chunk 1 */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk2, sizeof(chunk2)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 1u);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);

    /* Chunk 2 chained directly by __vk_usbd_stream_rx_on_trans_finish MUST preserve zlp=true */
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0x22u);

    /* Queue chunk 3 while chunk 2 is in flight, then complete chunk 2 */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk3, sizeof(chunk3)), STREAM_ZLP_MPS);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);

    /* Chunk 3 chained MUST also preserve zlp=true */
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 3u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0x33u);

    /* Drain stream, then verify idle restart via evthandler also preserves zlp=true */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, __stream_zlp_ep.transferred_size, 3u * STREAM_ZLP_MPS);

    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk4, sizeof(chunk4)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 4u);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);

    __teardown_stream_zlp_dev();
}

static void __case_transfer_short_then_exact_and_zlp_false(vsf_test_ctx_t *runner)
{
    uint8_t short_chunk[13];
    uint8_t full_chunk[STREAM_ZLP_MPS];
    memset(short_chunk, 0x55, sizeof(short_chunk));
    memset(full_chunk, 0x66, sizeof(full_chunk));

    /* Part A: short chunk followed by chained exact-MPS chunk with zlp=true */
    __setup_stream_zlp_dev(false, true);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, short_chunk, sizeof(short_chunk)), 13u);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, 13u);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);

    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);

    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    __teardown_stream_zlp_dev();

    /* Part B: zlp=false MUST remain false across chained chunks */
    __setup_stream_zlp_dev(false, false);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);

    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);

    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    __teardown_stream_zlp_dev();
}

static void __case_tx_mode_chained_zlp_packets(vsf_test_ctx_t *runner)
{
    uint8_t chunk1[STREAM_ZLP_MPS];
    uint8_t chunk2[STREAM_ZLP_MPS];
    memset(chunk1, 0xA1, sizeof(chunk1));
    memset(chunk2, 0xB2, sizeof(chunk2));

    __setup_stream_zlp_dev(true, true);

    /* Chunk 1 data packet (512B) */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk1, sizeof(chunk1)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 1u);

    /* Queue chunk 2 while chunk 1 is active */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, chunk2, sizeof(chunk2)), STREAM_ZLP_MPS);

    /* Chunk 1 data done -> trailing 0-byte ZLP packet */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);

    /* Chunk 1 ZLP done -> chains chunk 2 data packet (512B) */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 3u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0xB2u);

    /* Chunk 2 data done -> MUST emit trailing 0-byte ZLP packet */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 4u);

    /* Chunk 2 ZLP done -> drained */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, __stream_zlp_ep.transferred_size, 2u * STREAM_ZLP_MPS);

    __teardown_stream_zlp_dev();
}

static void __case_tx_mode_short_then_exact_and_zlp_false(vsf_test_ctx_t *runner)
{
    uint8_t short_chunk[13];
    uint8_t full_chunk[STREAM_ZLP_MPS];
    memset(short_chunk, 0x77, sizeof(short_chunk));
    memset(full_chunk, 0x88, sizeof(full_chunk));

    /* Part A: short packet clears trans->zlp in __vk_usbd_ep_send_imp; chained 512B MUST still emit ZLP */
    __setup_stream_zlp_dev(true, true);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, short_chunk, sizeof(short_chunk)), 13u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, 13u);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);

    /* Short packet done -> no ZLP for 13B, immediately chains 512B chunk */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);

    /* Chained 512B data done -> MUST emit 0-byte ZLP */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 3u);

    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    __teardown_stream_zlp_dev();

    /* Part B: zlp=false in transaction mode emits zero ZLP packets on chained 512B chunks */
    __setup_stream_zlp_dev(true, false);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, full_chunk, sizeof(full_chunk)), STREAM_ZLP_MPS);

    /* Chunk 1 done -> no ZLP, immediately chains chunk 2 */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);

    /* Chunk 2 done -> no ZLP, drained */
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].submit_cnt, 2u);
    __teardown_stream_zlp_dev();
}

static void __case_fifo_wraparound_single_write_zlp(vsf_test_ctx_t *runner)
{
    uint8_t prime[STREAM_ZLP_FIFO_SIZE - STREAM_ZLP_MPS];
    uint8_t burst[2u * STREAM_ZLP_MPS];
    memset(prime, 0xCC, sizeof(prime));
    memset(burst, 0xD1, STREAM_ZLP_MPS);
    memset(burst + STREAM_ZLP_MPS, 0xD2, STREAM_ZLP_MPS);

    /* Transfer mode: prime FIFO so head/tail sit at (FIFO_SIZE - 512), then write 1024B once */
    __setup_stream_zlp_dev(false, true);
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, prime, sizeof(prime)), sizeof(prime));
    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);

    /* Single 1024B write wraps ring buffer: tail segment [1536..2048) then wrapped [0..512) */
    VSF_TEST_ASSERT_EQ_CTX(runner, VSF_STREAM_WRITE(&__stream_zlp_fifo, burst, sizeof(burst)), sizeof(burst));
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0xD1u);

    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].size, STREAM_ZLP_MPS);
    VSF_TEST_ASSERT_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].zlp);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].last_copy[0], 0xD2u);

    usbd_unit_send_ep_in_done(STREAM_ZLP_EP_IN);
    VSF_TEST_ASSERT_CTX(runner, !g_usbd_dcd.in_ep[STREAM_ZLP_EP_NUM].armed);
    __teardown_stream_zlp_dev();
}

static void __vsf_test_usbd_stream_zlp_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u: __case_transfer_chained_exact_mps(runner); break;
    case 1u: __case_transfer_short_then_exact_and_zlp_false(runner); break;
    case 2u: __case_tx_mode_chained_zlp_packets(runner); break;
    case 3u: __case_tx_mode_short_then_exact_and_zlp_false(runner); break;
    case 4u: __case_fifo_wraparound_single_write_zlp(runner); break;
    default: VSF_TEST_SKIP_CTX(runner, "invalid_case"); break;
    }
}

const vsf_test_suite_t vsf_test_usbd_stream_zlp_unit = {
    .name       = "usbd_stream_zlp_unit",
    .tags       = "unit,usb,usbd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .run_fn     = __vsf_test_usbd_stream_zlp_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_usbd_stream_zlp_unit);
