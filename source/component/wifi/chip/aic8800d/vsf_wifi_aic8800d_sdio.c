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
 ****************************************************************************/

#define __VSF_EDA_CLASS_INHERIT__
#include "./vsf_wifi_aic8800d.h"

#if VSF_USE_WIFI == ENABLED && VSF_WIFI_USE_AIC8800D == ENABLED \
    && VSF_WIFI_AIC8800D_USE_SDIO == ENABLED

#include "./vsf_wifi_aic8800d_priv.h"
#include "hal/driver/ArtInChip/D126/common/driver.h"

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
#   define AIC8800D_SDIO_REG_INTR_EN          0x04
#   define AIC8800D_SDIO_REG_INTR_PENDING     0x05
#   define AIC8800D_SDIO_REG_FLOW_CTRL_Q1     0x0A
#   define AIC8800D_SDIO_REG_MISC_INT_STATUS  0x12
#   define AIC8800D_SDIO_REG_BYTEMODE_LEN     0x02
#   define AIC8800D_SDIO_REG_BYTEMODE_EN      0x11
#   define AIC8800D_SDIO_REG_RD_FIFO          0x08
#   define AIC8800D_SDIO_REG_WR_FIFO          0x07
#   define AIC8800D_SDIO_REG_REGISTER_BLOCK   0x0B
#   define AIC8800D_SDIO_REG_VAL_BLOCK        0x01
#   define AIC8800D_SDIO_REG_VAL_BYTEMODE     0x01
#else
#   define AIC8800D_SDIO_REG_INTR_EN          0x00
#   define AIC8800D_SDIO_REG_INTR_PENDING     0x01
#   define AIC8800D_SDIO_REG_FLOW_CTRL_Q1     0x03
#   define AIC8800D_SDIO_REG_MISC_INT_STATUS  0x04
#   define AIC8800D_SDIO_REG_BYTEMODE_LEN     0x05
#   define AIC8800D_SDIO_REG_BYTEMODE_EN      0x07
#   define AIC8800D_SDIO_REG_RD_FIFO          0x0F
#   define AIC8800D_SDIO_REG_WR_FIFO          0x10
#   define AIC8800D_SDIO_REG_VAL_BYTEMODE     0x00
#endif

#define AIC8800D_SDIO_OTHER_INTERRUPT         (1UL << 7)
#define AIC8800D_SDIO_BLOCK_SIZE              512
#define AIC8800D_SDIO_FC_THRESH               2
#define AIC8800D_SDIO_RETRY_MAX               100
#define AIC8800D_SDIO_INTSTATUS_BYTEMODE_F1   120
#define AIC8800D_SDIO_CARD_CLK_HZ             49500000UL
// default-speed cap: the die may only run >25MHz after CCCR 0x13 EHS
#define AIC8800D_SDIO_CARD_CLK_DS_HZ          25000000UL

#define AIC8800D_CCCR_IO_ENABLE               0x02
#define AIC8800D_CCCR_IO_READY                0x03
#define AIC8800D_CCCR_INT_ENABLE              0x04
#define AIC8800D_CCCR_INT_PENDING             0x05
#define AIC8800D_CCCR_INT_PEND_FUNC2          0x04   /* bit2 = func2 pending */
#define AIC8800D_CCCR_BUS_IFACE               0x07
#define AIC8800D_CCCR_BUS_SPEED               0x13
#define AIC8800D_CCCR_SPEED_SHS               0x01
#define AIC8800D_CCCR_SPEED_EHS               0x02
#define AIC8800D_FBR1_BLOCK_SIZE              0x110
#define AIC8800D_FBR2_BLOCK_SIZE              0x210

#define AIC8800D_SDIO_EVT_RX                  (VSF_EVT_USER + 0x42)
#define AIC8800D_SDIO_EVT_TX_DONE             (VSF_EVT_USER + 0x43)
#define AIC8800D_SDIO_EVT_HOST                (VSF_EVT_USER + 0x44)
#define AIC8800D_SDIO_EVT_TX                  (VSF_EVT_USER + 0x45)
#define AIC8800D_SDIO_EVT_RETRY               (VSF_EVT_USER + 0x46)

typedef enum aic8800d_sdio_state_t {
    AIC8800D_SDIO_STATE_IDLE = 0,
    AIC8800D_SDIO_STATE_INIT,
    AIC8800D_SDIO_STATE_ENUM_CMD0,
    AIC8800D_SDIO_STATE_ENUM_CMD5_INQUIRY,
    AIC8800D_SDIO_STATE_ENUM_CMD5_OCR,
    AIC8800D_SDIO_STATE_ENUM_CMD5_POWER,
    AIC8800D_SDIO_STATE_ENUM_CMD3,
    AIC8800D_SDIO_STATE_ENUM_CMD7,
    AIC8800D_SDIO_STATE_ENUM_CFG,
    AIC8800D_SDIO_STATE_ENUM_READY,
    AIC8800D_SDIO_STATE_IRQ_CFG,
    AIC8800D_SDIO_STATE_RX_INT_PEND,
    AIC8800D_SDIO_STATE_RX_STATUS,
    AIC8800D_SDIO_STATE_RX_ACK_READ,
    AIC8800D_SDIO_STATE_RX_ACK_WRITE,
    AIC8800D_SDIO_STATE_RX_LENGTH,
    AIC8800D_SDIO_STATE_RX_FIFO,
    AIC8800D_SDIO_STATE_TX_FLOW,
    AIC8800D_SDIO_STATE_TX_FIFO,
} aic8800d_sdio_state_t;

typedef struct vsf_wifi_aic8800d_sdio_t {
    vsf_sdio_t *sdio;
    vsf_wifi_t *wifi;
    vsf_wifi_done_t attach_done;
    vsf_eda_t eda;
    vsf_callback_timer_t timer;

    aic8800d_sdio_state_t state;
    uint8_t enum_step;
    uint8_t enum_func;
    uint8_t enum_retries;
    uint8_t io_enable;
    uint8_t cccr_speed;
    uint32_t ocr;
    uint32_t rca;
    bool hs_ok;
    bool enum_done;
    bool enum_failed;
    uint32_t enum_clock_hz;
    uint8_t enum_clock_step;

    vsf_sdio_req_t req;
    uint32_t resp[4];
    vsf_sdio_irq_mask_t irq_mask;
    vsf_sdio_reqsts_t req_status;
    bool req_has_data;

    uint8_t reg_value;
    uint8_t rx_status;
    uint8_t rx_func;
    uint32_t data_len;
    uint16_t blocks;
    /* Whole-cache-line alignment permits zero-copy IDMA. The 4KB RX buffer
     * also holds A-MSDU aggregates that exceed a 2KB frame. */
    uint8_t rx_buf[4096] __attribute__((aligned(32)));
    bool rx_pending;

    uint8_t tx_buf[AIC8800D_SDIO_BLOCK_SIZE * 4] __attribute__((aligned(32)));
    uint16_t tx_len;
    vsf_wifi_done_t tx_done;
    bool tx_pending;
    bool flow_ok;
    uint8_t tx_retries;
    /* fw-up service flag(both breeds): the die's flow-control credits are
     * served by the RUNNING firmware - during enumeration / fw / bt-patch
     * download there is no credit service(luban/Linux download with plain
     * CMD53, no handshake), so tx skips the FLOW_CTRL handshake until the
     * fw chain reports success */
    bool fw_running;

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    bool func_flag_tx;
    bool func_flag_rx;
#endif
    /* RX scheduling during enumeration, firmware download and runtime. */
    bool poll_mode;
    uint8_t poll_retries;
    vsf_wifi_done_t irq_cfg_done;
    /* dedicated timer for the post-link RX anti-starvation hop: the shared
     * sdio->timer serves the tx flow-ctrl/enum retries, and a rx hop armed
     * on it made every tx retry add_ms() fail(already-added) - the tx chains
     * starved and the whole post-connect state machine wedged(2026-11-21) */
    vsf_callback_timer_t rx_timer;
} vsf_wifi_aic8800d_sdio_t;

static vsf_wifi_aic8800d_sdio_t __aic8800d_sdio;

static void __aic8800d_sdio_rx_hop_timer(vsf_callback_timer_t *timer)
{
    vsf_wifi_aic8800d_sdio_t *sdio = vsf_container_of(timer,
            vsf_wifi_aic8800d_sdio_t, rx_timer);
    /* fix(2026-11-21 wedge root cause): post EVT_RETRY, not EVT_RX. run_next
     * documents the hop target as the EVT_RETRY branch (the only place that
     * actually calls rx_start); posting EVT_RX re-entered run_next, which
     * just re-armed the timer - rx_pending was never consumed, the die CFM
     * queued at download step 0 was never fetched, the DC chain stalled at
     * step 0->1 and the kernel idled in this ~2ms repost storm forever
     * (boot 20261121_145627: rxh=0, th=209/256tick, pRx=1) */
    (void)vsf_eda_post_evt(&sdio->eda, AIC8800D_SDIO_EVT_RETRY);
}

static void __aic8800d_sdio_run_next(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_enum_kick(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_rx_start(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_tx_start(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_tx_fifo(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_irq_cfg_kick(vsf_wifi_aic8800d_sdio_t *sdio);
static void __aic8800d_sdio_enum_armed(vsf_wifi_t *wifi, vsf_err_t err);

static uint8_t __aic8800d_sdio_crc8(const uint8_t *p, uint16_t len)
{
    uint8_t crc = 0;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (uint8_t b = 0; b < 8; b++) {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

static vsf_err_t __aic8800d_sdio_submit(vsf_wifi_aic8800d_sdio_t *sdio)
{
    sdio->req_has_data = (sdio->req.buffer != NULL) && (sdio->req.count > 0)
                      && (sdio->req.cmd != 52);
    return vsf_sdio_host_request(sdio->sdio, &sdio->req);
}

/* Set when the init script starts; from then on CARD interrupts drive RX
 * directly instead of using the download-time timer hop. */
volatile uint8_t __aic8800d_sdio_event_rx = 0;

static void __aic8800d_sdio_isr(void *target, vsf_sdio_t *sdio_ptr,
        vsf_sdio_irq_mask_t irq_mask, vsf_sdio_reqsts_t status, uint32_t resp[4])
{
    vsf_wifi_aic8800d_sdio_t *sdio = target;
    (void)sdio_ptr;
    if (irq_mask & SDIO_IRQ_MASK_CARD) {
        sdio->rx_pending = true;
        if (__aic8800d_sdio_event_rx) {
            (void)vsf_eda_post_evt(&sdio->eda, AIC8800D_SDIO_EVT_RX);
        }
        /* CARD and host completion can share one interrupt; process both. */
    }

    if (sdio->req_has_data && !(irq_mask & SDIO_IRQ_MASK_HOST_DATA_DONE)
            && !(status & SDIO_REQSTS_ERR_MASK)) {
        return;
    }

    sdio->irq_mask = irq_mask;
    sdio->req_status = status;
    if (resp != NULL) {
        memcpy(sdio->resp, resp, sizeof(sdio->resp));
    } else {
        memset(sdio->resp, 0, sizeof(sdio->resp));
    }
    (void)vsf_eda_post_evt(&sdio->eda, AIC8800D_SDIO_EVT_HOST);
}

static void __aic8800d_sdio_on_timer(vsf_callback_timer_t *timer)
{
    vsf_wifi_aic8800d_sdio_t *sdio = vsf_container_of(timer,
            vsf_wifi_aic8800d_sdio_t, timer);
    (void)vsf_eda_post_evt(&sdio->eda, AIC8800D_SDIO_EVT_RETRY);
}

/* reg is the full SDIO address field(bits 25:9, up to 0x1FFFF): FBR block
 * size registers live at 0x110/0x210 (func0 window, absolute) and a uint8_t
 * here silently truncated them to 0x10 - the die's FBR1/FBR2 block size was
 * never programmed while the official stack writes 0x00/0x02 (=512B) there
 * (aic_sdio_set_block_size); multi-block CMD53 block size is defined by the
 * FBR register on the card side */
static vsf_err_t __aic8800d_sdio_cmd52(vsf_wifi_aic8800d_sdio_t *sdio,
        bool write, uint8_t func, uint16_t reg, uint8_t data)
{
    sdio->reg_value = data;
    sdio->req = (vsf_sdio_req_t){
        .cmd = 52,
        .op = SDIO_RESP_R5,
        .arg = ((uint32_t)(write ? 1 : 0) << 31)
            | ((uint32_t)func << 28)
            | ((uint32_t)reg << 9)
            | (write ? data : 0),
        .buffer = write ? NULL : &sdio->reg_value,
        .count = write ? 0 : 1,
    };
    return __aic8800d_sdio_submit(sdio);
}

/* A single transfer of at most 512 bytes uses SDIO byte mode; larger
 * messages are padded to 512-byte blocks and use block mode. A byte-mode
 * count of zero encodes 512 bytes. */
static vsf_err_t __aic8800d_sdio_cmd53(vsf_wifi_aic8800d_sdio_t *sdio,
        bool write, uint8_t func, uint8_t fifo_reg, uint8_t *buf, uint16_t len)
{
    uint32_t blocks = ((uint32_t)len + AIC8800D_SDIO_BLOCK_SIZE - 1)
                    / AIC8800D_SDIO_BLOCK_SIZE;

    sdio->blocks = (uint16_t)blocks;
    sdio->req = (vsf_sdio_req_t){
        .cmd = 53,
        .op = SDIO_RESP_R5
            | (blocks == 1 ? SDIO_CMDOP_BYTE : SDIO_CMDOP_MULTI_BLOCK)
            | (write ? SDIO_CMDOP_WRITE : SDIO_CMDOP_READ),
        .arg = ((uint32_t)(write ? 1 : 0) << 31)
            | ((uint32_t)func << 28)
            | (blocks == 1 ? 0 : (1UL << 27))   /* block-mode flag */
            | ((uint32_t)fifo_reg << 9)
            | (blocks == 1
                ? (len == AIC8800D_SDIO_BLOCK_SIZE ? 0 : len)
                : blocks),
        .block_size_bits = 9,
        .buffer = buf,
        .count = (blocks == 1) ? len : blocks * AIC8800D_SDIO_BLOCK_SIZE,
    };
    return __aic8800d_sdio_submit(sdio);
}

static vsf_err_t __aic8800d_sdio_retry(vsf_wifi_aic8800d_sdio_t *sdio)
{
    return vsf_callback_timer_add_ms(&sdio->timer, 1);
}

/* download-time CFM poll: 2ms callback-timer rounds while the die interrupt
 * sources are disabled(official msgcfm_poll_en semantics, realized as
 * events - no busy wait). Bounded: on exhaustion the chain stops with an
 * explicit error line instead of hanging silently */
static void __aic8800d_sdio_poll_arm(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if (++sdio->poll_retries > AIC8800D_SDIO_RETRY_MAX) {
        vsf_wifi_aic8800d_trace_error("aic8800d-sdio: cfm poll timeout state=%u"
                VSF_TRACE_CFG_LINEEND, sdio->state);
        vsf_wifi_aic8800d_dl_fail(sdio->wifi);
        return;
    }
    (void)vsf_callback_timer_add_ms(&sdio->timer, 10);
}

static void __aic8800d_sdio_attach_result(vsf_wifi_aic8800d_sdio_t *sdio,
        vsf_err_t err)
{
    vsf_wifi_done_t done = sdio->attach_done;
    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d-sdio: enum err=%d state=%u"
                " status=0x%X resp=0x%08X" VSF_TRACE_CFG_LINEEND,
                (int)err, sdio->state, sdio->req_status, sdio->resp[0]);
    }
    sdio->attach_done = NULL;
    sdio->state = AIC8800D_SDIO_STATE_IDLE;
    if (err != VSF_ERR_NONE) {
        sdio->enum_failed = true;
    }
    if (done != NULL) {
        done(sdio->wifi, err);
    }
}

static void __aic8800d_sdio_tx_complete(vsf_wifi_aic8800d_sdio_t *sdio,
        vsf_err_t err)
{
    vsf_wifi_done_t done = sdio->tx_done;
    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d-sdio: tx err=%d state=%u"
                " status=0x%X resp=0x%08X arg=0x%08X len=%u"
                VSF_TRACE_CFG_LINEEND,
                (int)err, sdio->state, sdio->req_status, sdio->resp[0],
                sdio->req.arg, sdio->tx_len);
        sdio->tx_done = NULL;
        sdio->tx_pending = false;
        sdio->state = AIC8800D_SDIO_STATE_IDLE;
        vsf_wifi_aic8800d_dl_fail(sdio->wifi);
        return;
    }
    sdio->tx_done = NULL;
    sdio->tx_pending = false;
    sdio->state = AIC8800D_SDIO_STATE_IDLE;
    sdio->poll_retries = 0;
    if (!__aic8800d_sdio_event_rx && (0 == sdio->timer.due)) {
        (void)vsf_callback_timer_add_ms(&sdio->timer, 10);
    }
    if (done != NULL) {
        done(sdio->wifi, err);
    }
    __aic8800d_sdio_run_next(sdio);
}

static void __aic8800d_sdio_rx_finish(vsf_wifi_aic8800d_sdio_t *sdio)
{
    sdio->state = AIC8800D_SDIO_STATE_IDLE;
    __aic8800d_sdio_run_next(sdio);
}

static void __aic8800d_sdio_enum_finish(vsf_wifi_aic8800d_sdio_t *sdio)
{
    /* the clock raise + 4-bit moved into ENUM_CFG (official probe order:
     * EHS -> 50MHz raise -> 4-bit, all before the function config; the
     * 25MHz clamp of burn11 was falsified) */
    vsf_wifi_aic8800d_trace_flow("aic8800d-sdio: enum done cccr_speed=0x%02X"
            " hs=%u" VSF_TRACE_CFG_LINEEND,
            sdio->cccr_speed, sdio->hs_ok);

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    sdio->func_flag_tx = true;
    sdio->func_flag_rx = true;
    sdio->poll_mode = true;      /* until the arm pass completes */
    sdio->poll_retries = 0;
    /* Complete the die and host interrupt handover before firmware download. */
    sdio->enum_done = false;
    sdio->state = AIC8800D_SDIO_STATE_IDLE;
    vsf_wifi_aic8800d_sdio_use_card_irq(__aic8800d_sdio_enum_armed);
#else
    /* mirror the DC handover(2026-12-02, was: host DAT1 mask only - the die
     * never asserted it and post-enum CFMs stalled): run the IRQ_CFG pass so
     * the die's INTR_EN and the CCCR INT_ENABLE get written before the fw
     * chain starts(寄存器地址由 AIC8800D_SDIO_REG_* 宏按族切换) */
    sdio->poll_mode = true;      /* until the interrupt handover completes */
    sdio->poll_retries = 0;
    sdio->enum_done = false;
    sdio->state = AIC8800D_SDIO_STATE_IDLE;
    vsf_wifi_aic8800d_sdio_use_card_irq(__aic8800d_sdio_enum_armed);
#endif
}

static void __aic8800d_sdio_enum_armed(vsf_wifi_t *wifi, vsf_err_t err)
{
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;
    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_attach_result(sdio, err);
        return;
    }
    sdio->enum_done = true;
    __aic8800d_sdio_attach_result(sdio, VSF_ERR_NONE);
    __aic8800d_sdio_run_next(sdio);
}

static void __aic8800d_sdio_enum_kick(vsf_wifi_aic8800d_sdio_t *sdio)
{
    vsf_err_t err = VSF_ERR_NONE;

    switch (sdio->state) {
    case AIC8800D_SDIO_STATE_ENUM_CMD0:
        sdio->req = (vsf_sdio_req_t){
            .cmd = MMC_GO_IDLE_STATE,
            .op = MMC_GO_IDLE_STATE_OP,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_INQUIRY:
        sdio->req = (vsf_sdio_req_t){
            .cmd = 5,
            .op = SDIO_RESP_R4,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_OCR:
        sdio->req = (vsf_sdio_req_t){
            .cmd = 5,
            .op = SDIO_RESP_R4,
            .arg = 0x00300000,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_POWER:
        sdio->req = (vsf_sdio_req_t){
            .cmd = 5,
            .op = SDIO_RESP_R4,
            .arg = sdio->ocr,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD3:
        sdio->req = (vsf_sdio_req_t){
            .cmd = 3,
            .op = SDIO_RESP_R6,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD7:
        sdio->req = (vsf_sdio_req_t){
            .cmd = MMC_SELECT_CARD,
            .op = MMC_SELECT_CARD_OP,
            .arg = sdio->rca,
        };
        err = __aic8800d_sdio_submit(sdio);
        break;
    case AIC8800D_SDIO_STATE_ENUM_CFG:
        /* official probe order(rt_mmcsd_sdio_probe): CCCR read/EHS while
         * still at the init clock, THEN the 50MHz raise, THEN 4-bit, and
         * the function config(FBR/IOE/vendor regs) only afterwards - in the
         * driver probe, at full speed. Stage 3B reordered to match: the die
         * saw our function config at 400kHz/1-bit while official's sees it
         * at 49.5MHz/4-bit */
        switch (sdio->enum_step) {
        case 0:
            /* official sdio_set_highspeed(): read CCCR bus-speed-select, the
             * EHS write below must land BEFORE the clock raise */
            err = __aic8800d_sdio_cmd52(sdio, false, 0,
                    AIC8800D_CCCR_BUS_SPEED, 0);
            break;
        case 1:
            err = __aic8800d_sdio_cmd52(sdio, true, 0, AIC8800D_CCCR_BUS_SPEED,
                    sdio->cccr_speed | AIC8800D_CCCR_SPEED_EHS);
            break;
        case 2:
            err = __aic8800d_sdio_cmd52(sdio, true, 0,
                    AIC8800D_CCCR_BUS_IFACE, 0x02);
            break;
        case 3: {
            uint16_t fbr = sdio->enum_func == 1 ? AIC8800D_FBR1_BLOCK_SIZE
                                                : AIC8800D_FBR2_BLOCK_SIZE;
            err = __aic8800d_sdio_cmd52(sdio, true, 0, fbr, 0);
            break;
        }
        case 4: {
            uint16_t fbr = sdio->enum_func == 1 ? AIC8800D_FBR1_BLOCK_SIZE
                                                : AIC8800D_FBR2_BLOCK_SIZE;
            err = __aic8800d_sdio_cmd52(sdio, true, 0, fbr + 1, 0x02);
            break;
        }
        case 5:
            sdio->io_enable |= (uint8_t)(1U << sdio->enum_func);
            err = __aic8800d_sdio_cmd52(sdio, true, 0,
                    AIC8800D_CCCR_IO_ENABLE, sdio->io_enable);
            break;
        case 6:
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
            err = __aic8800d_sdio_cmd52(sdio, true, sdio->enum_func,
                    AIC8800D_SDIO_REG_REGISTER_BLOCK, AIC8800D_SDIO_REG_VAL_BLOCK);
#else
            sdio->enum_step = 7;
            __aic8800d_sdio_enum_kick(sdio);
            return;
#endif
            break;
        case 7:
            err = __aic8800d_sdio_cmd52(sdio, true, sdio->enum_func,
                    AIC8800D_SDIO_REG_BYTEMODE_EN, AIC8800D_SDIO_REG_VAL_BYTEMODE);
            break;
        default:
            err = VSF_ERR_FAIL;
            break;
        }
        break;
    case AIC8800D_SDIO_STATE_ENUM_READY:
        err = __aic8800d_sdio_cmd52(sdio, false, 0, AIC8800D_CCCR_IO_READY, 0);
        break;
    default:
        err = VSF_ERR_FAIL;
        break;
    }

    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_attach_result(sdio, err);
    }
}

static void __aic8800d_sdio_clock_done(vsf_sdio_t *sdio_ptr, vsf_err_t err,
            void *param)
{
    vsf_wifi_aic8800d_sdio_t *sdio = param;
    (void)sdio_ptr;
    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_attach_result(sdio, err);
        return;
    }

    if (0 == sdio->enum_clock_step) {
        sdio->enum_clock_step = 1;
        err = vsf_hw_sdio_set_clock_async(sdio->sdio, sdio->enum_clock_hz, false,
                __aic8800d_sdio_clock_done, sdio);
        if (err != VSF_ERR_NONE) {
            __aic8800d_sdio_attach_result(sdio, err);
        }
        return;
    }

    vsf_wifi_aic8800d_trace_flow("aic8800d-sdio: hs=%u clk=%uHz"
            VSF_TRACE_CFG_LINEEND, sdio->hs_ok, sdio->enum_clock_hz);
    sdio->enum_step = 2;
    __aic8800d_sdio_enum_kick(sdio);
}

static void __aic8800d_sdio_enum_host_done(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if (sdio->req_status & SDIO_REQSTS_ERR_MASK) {
        __aic8800d_sdio_attach_result(sdio, VSF_ERR_FAIL);
        return;
    }

    switch (sdio->state) {
    case AIC8800D_SDIO_STATE_ENUM_CMD0:
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD5_INQUIRY;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_INQUIRY:
        if (0 == sdio->resp[0]) {
            __aic8800d_sdio_attach_result(sdio, VSF_ERR_FAIL);
            return;
        }
        vsf_wifi_aic8800d_trace_flow("aic8800d-sdio: inquiry resp=0x%08X"
                VSF_TRACE_CFG_LINEEND, sdio->resp[0]);
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD5_OCR;
        sdio->enum_retries = 0;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_OCR:
        if (!(sdio->resp[0] & 0x80000000)) {
            if (++sdio->enum_retries >= AIC8800D_SDIO_RETRY_MAX) {
                __aic8800d_sdio_attach_result(sdio, VSF_ERR_TIMEOUT);
                return;
            }
            if (VSF_ERR_NONE != __aic8800d_sdio_retry(sdio)) {
                __aic8800d_sdio_attach_result(sdio, VSF_ERR_NOT_ENOUGH_RESOURCES);
            }
            return;
        }
        sdio->ocr = sdio->resp[0] & 0x00FFFFFF;
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD5_POWER;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD5_POWER:
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD3;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD3:
        sdio->rca = sdio->resp[0] & 0xFFFF0000;
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD7;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CMD7:
        sdio->enum_func = 1;
        sdio->enum_step = 0;
        sdio->io_enable = 0;
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CFG;
        break;
    case AIC8800D_SDIO_STATE_ENUM_CFG:
        /* official probe order: the 50MHz raise lands right after the EHS
         * write completes; the host-side 4-bit follows the CCCR wide write;
         * the function config only starts afterwards */
        if (0 == sdio->enum_step) {
            sdio->cccr_speed = sdio->reg_value;
            sdio->hs_ok = (sdio->reg_value & AIC8800D_CCCR_SPEED_SHS) != 0;
            sdio->enum_step = 1;
        } else if (1 == sdio->enum_step) {
            sdio->enum_clock_hz = sdio->hs_ok ? AIC8800D_SDIO_CARD_CLK_HZ
                                              : AIC8800D_SDIO_CARD_CLK_DS_HZ;
            sdio->enum_clock_step = 0;
            vsf_err_t cerr = vsf_hw_sdio_set_clock_async(sdio->sdio,
                    sdio->enum_clock_hz / 2, false,
                    __aic8800d_sdio_clock_done, sdio);
            if (cerr != VSF_ERR_NONE) {
                __aic8800d_sdio_attach_result(sdio, cerr);
            }
            return;
        } else if (2 == sdio->enum_step) {
            /* CCCR wide write landed: the host side follows (official
             * sdio_set_bus_wide: CCCR first, then the host controller) */
            vsf_err_t werr = vsf_sdio_set_bus_width(sdio->sdio, 4);
            if (werr != VSF_ERR_NONE) {
                __aic8800d_sdio_attach_result(sdio, werr);
                return;
            }
            sdio->enum_func = 1;
            sdio->io_enable = 0;
            sdio->enum_step = 3;
        } else if (5 == sdio->enum_step) {
            sdio->enum_retries = 0;
            sdio->state = AIC8800D_SDIO_STATE_ENUM_READY;
        } else if (7 == sdio->enum_step) {
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
            if (1 == sdio->enum_func) {
                sdio->enum_func = 2;
                sdio->enum_step = 3;
                break;
            }
#endif
            __aic8800d_sdio_enum_finish(sdio);
            return;
        } else {
            sdio->enum_step++;
        }
        break;
    case AIC8800D_SDIO_STATE_ENUM_READY:
        if (!(sdio->reg_value & (1U << sdio->enum_func))) {
            if (++sdio->enum_retries >= AIC8800D_SDIO_RETRY_MAX) {
                __aic8800d_sdio_attach_result(sdio, VSF_ERR_TIMEOUT);
                return;
            }
            if (VSF_ERR_NONE != __aic8800d_sdio_retry(sdio)) {
                __aic8800d_sdio_attach_result(sdio, VSF_ERR_NOT_ENOUGH_RESOURCES);
            }
            return;
        }
        sdio->state = AIC8800D_SDIO_STATE_ENUM_CFG;
        sdio->enum_step = 6;
        break;
    default:
        __aic8800d_sdio_attach_result(sdio, VSF_ERR_FAIL);
        return;
    }

    __aic8800d_sdio_enum_kick(sdio);
}

static void __aic8800d_sdio_rx_after_status(vsf_wifi_aic8800d_sdio_t *sdio)
{
    uint8_t status = sdio->rx_status;
    vsf_err_t err;

    if (0 == status) {
        if (sdio->poll_mode) {
            /* no CFM queued yet: re-arm the poll round(bounded) */
            sdio->state = AIC8800D_SDIO_STATE_IDLE;
            __aic8800d_sdio_poll_arm(sdio);
            return;
        }
        __aic8800d_sdio_rx_finish(sdio);
        return;
    }

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    if (status < 64) {
        sdio->data_len = (uint32_t)status * AIC8800D_SDIO_BLOCK_SIZE;
    } else {
        sdio->state = AIC8800D_SDIO_STATE_RX_LENGTH;
        err = __aic8800d_sdio_cmd52(sdio, false, sdio->rx_func,
                AIC8800D_SDIO_REG_BYTEMODE_LEN, 0);
        if (err != VSF_ERR_NONE) {
            __aic8800d_sdio_rx_finish(sdio);
        }
        return;
    }
#else
    if (status == AIC8800D_SDIO_INTSTATUS_BYTEMODE_F1) {
        sdio->state = AIC8800D_SDIO_STATE_RX_LENGTH;
        err = __aic8800d_sdio_cmd52(sdio, false, 1,
                AIC8800D_SDIO_REG_BYTEMODE_LEN, 0);
        if (err != VSF_ERR_NONE) {
            __aic8800d_sdio_rx_finish(sdio);
        }
        return;
    }
    sdio->data_len = (uint32_t)(status & 0x7F) * AIC8800D_SDIO_BLOCK_SIZE;
#endif

    if (sdio->data_len > sizeof(sdio->rx_buf)) {
        /* clamp: when >4 blocks sit queued(0x12 reports the full count),
         * dropping the round left the die FIFO non-empty forever, DAT1
         * stayed asserted and the rx poll loop stormed(2026-11-21 dhcp
         * wedge). Read up to the buffer capacity per round; the remainder
         * drains on the following rounds. */
        sdio->data_len = sizeof(sdio->rx_buf);
    }
    if (sdio->data_len == 0) {
        __aic8800d_sdio_rx_finish(sdio);
        return;
    }
    sdio->state = AIC8800D_SDIO_STATE_RX_FIFO;
    err = __aic8800d_sdio_cmd53(sdio, false, sdio->rx_func,
            AIC8800D_SDIO_REG_RD_FIFO, sdio->rx_buf, (uint16_t)sdio->data_len);
    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_rx_finish(sdio);
    }
}

static void __aic8800d_sdio_rx_host_done(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if (sdio->req_status & SDIO_REQSTS_ERR_MASK) {
        __aic8800d_sdio_rx_finish(sdio);
        return;
    }

    switch (sdio->state) {
    case AIC8800D_SDIO_STATE_RX_INT_PEND:
        /* the official download poll reads INT_PEND after every wr but does
         * NOT gate on it(func-switch included: its post-switch reads show
         * the func2 bit while draining func1) - the real readiness signal
         * is the rx queue count in the next read(sdio_co.c msgcfm poll:
         * block_cnt_reg rounds, 8 x 20ms) */
        sdio->state = AIC8800D_SDIO_STATE_RX_STATUS;
        if (VSF_ERR_NONE != __aic8800d_sdio_cmd52(sdio, false, sdio->rx_func,
                AIC8800D_SDIO_REG_MISC_INT_STATUS, 0)) {
            __aic8800d_sdio_rx_finish(sdio);
        }
        break;
    case AIC8800D_SDIO_STATE_RX_STATUS:
        sdio->rx_status = sdio->reg_value;
#if VSF_WIFI_AIC8800D_PROTO_DC != ENABLED
        if (sdio->reg_value & AIC8800D_SDIO_OTHER_INTERRUPT) {
            sdio->state = AIC8800D_SDIO_STATE_RX_ACK_READ;
            if (VSF_ERR_NONE != __aic8800d_sdio_cmd52(sdio, false, 1,
                    AIC8800D_SDIO_REG_INTR_PENDING, 0)) {
                __aic8800d_sdio_rx_finish(sdio);
            }
            return;
        }
#endif
        __aic8800d_sdio_rx_after_status(sdio);
        break;
    case AIC8800D_SDIO_STATE_RX_ACK_READ:
        sdio->state = AIC8800D_SDIO_STATE_RX_ACK_WRITE;
        if (VSF_ERR_NONE != __aic8800d_sdio_cmd52(sdio, true, 1,
                AIC8800D_SDIO_REG_INTR_PENDING, sdio->reg_value & ~0x01)) {
            __aic8800d_sdio_rx_finish(sdio);
        }
        break;
    case AIC8800D_SDIO_STATE_RX_ACK_WRITE:
        __aic8800d_sdio_rx_after_status(sdio);
        break;
    case AIC8800D_SDIO_STATE_RX_LENGTH:
        sdio->data_len = (uint32_t)sdio->reg_value * 4;
        if ((sdio->data_len == 0) || (sdio->data_len > sizeof(sdio->rx_buf))) {
            __aic8800d_sdio_rx_finish(sdio);
            return;
        }
        sdio->state = AIC8800D_SDIO_STATE_RX_FIFO;
        if (VSF_ERR_NONE != __aic8800d_sdio_cmd53(sdio, false, sdio->rx_func,
                AIC8800D_SDIO_REG_RD_FIFO, sdio->rx_buf, (uint16_t)sdio->data_len)) {
            __aic8800d_sdio_rx_finish(sdio);
        }
        break;
    case AIC8800D_SDIO_STATE_RX_FIFO:
        vsf_wifi_aic8800d_on_rx(sdio->wifi, sdio->rx_buf, (uint16_t)sdio->data_len);
        __aic8800d_sdio_rx_finish(sdio);
        break;
    default:
        __aic8800d_sdio_rx_finish(sdio);
        break;
    }
}

static void __aic8800d_sdio_rx_start(vsf_wifi_aic8800d_sdio_t *sdio)
{
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    sdio->rx_func = sdio->func_flag_rx ? 2 : 1;
#else
    sdio->rx_func = 1;
#endif
    sdio->rx_pending = false;
    /* official download poll reads CCCR INT_PEND first (every wr is followed
     * by rd func0 0x05 in the official wire stream), then the rx queue count;
     * gate the queue read on the func2 pending bit the same way */
    sdio->state = AIC8800D_SDIO_STATE_RX_INT_PEND;
    vsf_err_t err = __aic8800d_sdio_cmd52(sdio, false, 0,
            AIC8800D_CCCR_INT_PENDING, 0);
    if (VSF_ERR_NONE != err) {
        if (VSF_ERR_BUSY == err) {
            /* fix(2026-11-21, silent-wedge root cause): the HAL may still be
             * in the previous request's idle-wait window when this poll
             * round fires - the old assert there halted the whole engine
             * (HAL now returns BUSY). Re-arm the bounded poll round; the
             * next round re-probes INT_PEND once the request drains */
            sdio->state = AIC8800D_SDIO_STATE_IDLE;
            __aic8800d_sdio_poll_arm(sdio);
            return;
        }
        __aic8800d_sdio_rx_finish(sdio);
    }
}

static void __aic8800d_sdio_tx_fifo(vsf_wifi_aic8800d_sdio_t *sdio)
{
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    uint8_t tx_func = sdio->func_flag_tx ? 2 : 1;
#else
    uint8_t tx_func = 1;
#endif
    sdio->state = AIC8800D_SDIO_STATE_TX_FIFO;
    vsf_err_t err = __aic8800d_sdio_cmd53(sdio, true, tx_func,
            AIC8800D_SDIO_REG_WR_FIFO, sdio->tx_buf, sdio->tx_len);
    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_tx_complete(sdio, err);
    }
}

/* Retry flow-control submission after the outstanding HAL request drains. */
static void __aic8800d_sdio_tx_busy_retry(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if (++sdio->tx_retries >= AIC8800D_SDIO_RETRY_MAX) {
        __aic8800d_sdio_tx_complete(sdio, VSF_ERR_BUSY);
        return;
    }
    /* fix(2026-11-22): the direct EVT_RETRY re-post kept this whole retry
     * loop running INSIDE one MSI/EDA drain - MIE stays 0, so the pended
     * SDMC interrupt (the lost-edge CMD_DONE, already forced at CLIC IP,
     * live: irqn=39 ip=01 ie=01 attr=c1 level) can NEVER preempt and the
     * retries exhaust against a stuck engine. Yield to the timer instead:
     * its EVT_RETRY re-drives us after the MSI has exited and the pended
     * interrupt has been taken (HAL back to IDLE). If the shared timer is
     * already armed, its own EVT_RETRY does the same job */
    if (VSF_ERR_NONE != vsf_callback_timer_add_ms(&sdio->timer, 1)) {
        return;
    }
}

static void __aic8800d_sdio_tx_start(vsf_wifi_aic8800d_sdio_t *sdio)
{
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    if (sdio->func_flag_tx) {
        __aic8800d_sdio_tx_fifo(sdio);
        return;
    }
#endif
    if (!sdio->fw_running) {
        /* no fw = no flow-control credit service: write directly(luban /
         * Linux download with plain CMD53, no handshake) - the handshake
         * here burned 100 retries and killed the download with BUSY
         * (measured 2026-12-02, first 512B fw block) */
        __aic8800d_sdio_tx_fifo(sdio);
        return;
    }
    sdio->flow_ok = false;
    sdio->tx_retries = 0;
    sdio->state = AIC8800D_SDIO_STATE_TX_FLOW;
    vsf_err_t err = __aic8800d_sdio_cmd52(sdio, false, 1,
            AIC8800D_SDIO_REG_FLOW_CTRL_Q1, 0);
    if (VSF_ERR_NONE != err) {
        if (VSF_ERR_BUSY == err) {
            __aic8800d_sdio_tx_busy_retry(sdio);
            return;
        }
        __aic8800d_sdio_tx_complete(sdio, VSF_ERR_FAIL);
    }
}

static void __aic8800d_sdio_tx_host_done(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if (sdio->req_status & SDIO_REQSTS_ERR_MASK) {
        vsf_wifi_aic8800d_trace_error("aic8800d-sdio: tx status err=0x%X"
                VSF_TRACE_CFG_LINEEND, (unsigned)sdio->req_status);
        __aic8800d_sdio_tx_complete(sdio, VSF_ERR_FAIL);
        return;
    }

    if (AIC8800D_SDIO_STATE_TX_FLOW == sdio->state) {
        if (sdio->reg_value > AIC8800D_SDIO_FC_THRESH) {
            sdio->flow_ok = true;
            __aic8800d_sdio_tx_fifo(sdio);
            return;
        }
        if (++sdio->tx_retries >= AIC8800D_SDIO_RETRY_MAX) {
            __aic8800d_sdio_tx_complete(sdio, VSF_ERR_BUSY);
            return;
        }
        if (VSF_ERR_NONE != __aic8800d_sdio_retry(sdio)) {
            __aic8800d_sdio_tx_complete(sdio, VSF_ERR_NOT_ENOUGH_RESOURCES);
        }
        return;
    }

    if (AIC8800D_SDIO_STATE_TX_FIFO == sdio->state) {
        __aic8800d_sdio_tx_complete(sdio, VSF_ERR_NONE);
    }
}

static void __aic8800d_sdio_run_next(vsf_wifi_aic8800d_sdio_t *sdio)
{
    if ((sdio->state != AIC8800D_SDIO_STATE_IDLE) || !sdio->enum_done
            || sdio->enum_failed) {
        return;
    }
    if (sdio->rx_pending) {
        if (sdio->poll_mode || __aic8800d_sdio_event_rx) {
            __aic8800d_sdio_rx_start(sdio);
        } else {
            (void)vsf_callback_timer_add_ms(&sdio->rx_timer, 2);
        }
    } else if (sdio->tx_pending) {
        __aic8800d_sdio_tx_start(sdio);
    }
}

static void __aic8800d_sdio_evt_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;
    (void)eda;

    switch (evt) {
    case AIC8800D_SDIO_EVT_HOST:
        if (sdio->state == AIC8800D_SDIO_STATE_IDLE) {
            break;
        } else if (sdio->state <= AIC8800D_SDIO_STATE_ENUM_READY) {
            __aic8800d_sdio_enum_host_done(sdio);
        } else if (sdio->state == AIC8800D_SDIO_STATE_IRQ_CFG) {
            if (sdio->req_status & SDIO_REQSTS_ERR_MASK) {
                vsf_wifi_done_t done = sdio->irq_cfg_done;
                sdio->irq_cfg_done = NULL;
                sdio->state = AIC8800D_SDIO_STATE_IDLE;
                if (done != NULL) {
                    done(sdio->wifi, VSF_ERR_FAIL);
                }
            } else if (++sdio->enum_step > 2) {
                sdio->poll_mode = false;
                sdio->poll_retries = 0;
                vsf_sdio_irq_enable(sdio->sdio, SDIO_IRQ_MASK_CARD);
                vsf_wifi_done_t done = sdio->irq_cfg_done;
                sdio->irq_cfg_done = NULL;
                sdio->state = AIC8800D_SDIO_STATE_IDLE;
                __aic8800d_sdio_run_next(sdio);
                if (done != NULL) {
                    done(sdio->wifi, VSF_ERR_NONE);
                }
            } else {
                /* both breeds run the IRQ_CFG pass now(2026-12-02) */
                __aic8800d_sdio_irq_cfg_kick(sdio);
            }
        } else if (sdio->state <= AIC8800D_SDIO_STATE_RX_FIFO) {
            __aic8800d_sdio_rx_host_done(sdio);
        } else if ((sdio->state == AIC8800D_SDIO_STATE_TX_FLOW)
                || (sdio->state == AIC8800D_SDIO_STATE_TX_FIFO)) {
            __aic8800d_sdio_tx_host_done(sdio);
        }
        break;
    case AIC8800D_SDIO_EVT_RX:
    case AIC8800D_SDIO_EVT_TX:
        __aic8800d_sdio_run_next(sdio);
        break;
    case AIC8800D_SDIO_EVT_RETRY:
        if ((sdio->state == AIC8800D_SDIO_STATE_ENUM_CMD5_OCR)
                || (sdio->state == AIC8800D_SDIO_STATE_ENUM_READY)) {
            __aic8800d_sdio_enum_kick(sdio);
        } else if (sdio->state == AIC8800D_SDIO_STATE_TX_FLOW) {
            vsf_err_t err = __aic8800d_sdio_cmd52(sdio, false, 1,
                    AIC8800D_SDIO_REG_FLOW_CTRL_Q1, 0);
            if (VSF_ERR_BUSY == err) {
                __aic8800d_sdio_tx_busy_retry(sdio);
            } else if (VSF_ERR_NONE != err) {
                __aic8800d_sdio_tx_complete(sdio, VSF_ERR_FAIL);
            }
        } else if (sdio->poll_mode && !sdio->enum_done) {
            sdio->enum_done = true;
            __aic8800d_sdio_attach_result(sdio, VSF_ERR_NONE);
        } else if (sdio->poll_mode
                && (sdio->state == AIC8800D_SDIO_STATE_IDLE)) {
            __aic8800d_sdio_rx_start(sdio);
        } else if (!sdio->poll_mode
                && (sdio->state == AIC8800D_SDIO_STATE_IDLE)) {
            /* post-link RX hop target + CFM-poll fallback(2026-11-21): the
             * die may have queued a CFM without ever raising DAT1 - the 10ms
             * cfm-poll timer lands here; rx_start reads INT_PEND first and
             * finishes cleanly when the queue is empty, so an empty probe is
             * one cheap cmd52 round-trip */
            __aic8800d_sdio_rx_start(sdio);
        }
        break;
    case AIC8800D_SDIO_EVT_TX_DONE:
        break;
    case VSF_WIFI_EVT_SCAN_HOP:
        if (sdio->wifi != NULL) {
            vsf_wifi_on_scan_hop_evt(sdio->wifi);
        }
        break;
    case VSF_WIFI_EVT_MLME_RETRY:
        if (sdio->wifi != NULL) {
            vsf_wifi_on_mlme_retry_evt(sdio->wifi);
        }
        break;
    case VSF_EVT_INIT:
        break;
    default:
        VSF_HAL_ASSERT(false);
        break;
    }
}

static vsf_err_t __aic8800d_sdio_bus_send(vsf_wifi_t *wifi,
        const uint8_t *data, uint16_t len, vsf_wifi_done_t done)
{
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;
    (void)wifi;

    /* claim atomically: the DHCP retries submit from the tcpip thread while
     * the rx/scan chains run on the transport EDA - the flag check-then-set
     * raced and double-submitted into the HAL(assert on IDLE, 2026-11-21) */
    vsf_protect_t orig = vsf_protect_sched();
    bool busy = sdio->tx_pending || !sdio->enum_done;
    if (!busy) {
        sdio->tx_pending = true;
    }
    vsf_unprotect_sched(orig);
    if (busy) {
        return VSF_ERR_BUSY;
    }

    /* official wire framing(aicwf_sdio_tx_msg): pad the message up to the
     * 512 block boundary(TX_ALIGNMENT=4 first - our messages are always
     * 4-multiple - then TAIL_LEN=32 and round len to the next 512, which
     * lands on the same boundary as a plain roundup for every length), the
     * block-mode CMD53 then carries the padded length. Falsification note
     * (stage 3B): the byte-tail split shape(sdio_io_rw_extended_block's
     * block+byte split read WITHOUT this padding) kills the transfer -
     * the die releases the bus before the message is complete
     * (wifi_3b_burn2_20261120.log: block segment consumed ~676/1024B). */
    if ((len == 0) || (len > sizeof(sdio->tx_buf))) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memcpy(sdio->tx_buf, data, len);
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    sdio->tx_buf[3] = 0;
#else
    sdio->tx_buf[3] = __aic8800d_sdio_crc8(sdio->tx_buf, 3);
#endif

    uint32_t padded = ((uint32_t)len + AIC8800D_SDIO_BLOCK_SIZE - 1)
                    & ~(uint32_t)(AIC8800D_SDIO_BLOCK_SIZE - 1);
    /* pad content proven irrelevant(burn12 garbage-pad falsified the
     * content theory); official never zeroes their tail either - keep the
     * explicit zero fill for determinism */
    memset(sdio->tx_buf + len, 0, padded - len);
    sdio->tx_len = (uint16_t)padded;
    sdio->tx_done = done;
    sdio->tx_pending = true;
    vsf_err_t err = vsf_eda_post_evt(&sdio->eda, AIC8800D_SDIO_EVT_TX);
    if (err != VSF_ERR_NONE) {
        sdio->tx_done = NULL;
        sdio->tx_pending = false;
    }
    return err;
}

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
void vsf_wifi_aic8800d_sdio_rx_use_func1(void)
{
    __aic8800d_sdio.func_flag_rx = false;
}

void vsf_wifi_aic8800d_sdio_release_func2(void)
{
    __aic8800d_sdio.func_flag_tx = false;
}
#endif

/* interrupt handover, both breeds(2026-12-02, was DC-gated and the !DC enum
 * completion only armed the HOST DAT1 mask - the die never asserted it and
 * every post-enum CFM stalled): writes the die interrupt enables the same
 * way official sdio_interrupt_init does(CCCR INT_ENABLE then the func
 * vendor INTR_EN - register addresses switch per breed via the
 * AIC8800D_SDIO_REG_* macros), then arms the host DAT1 mask and ends poll
 * mode. done fires on the transport EDA when the switch is complete */
static void __aic8800d_sdio_irq_cfg_kick(vsf_wifi_aic8800d_sdio_t *sdio)
{
    vsf_err_t err;

    switch (sdio->enum_step) {
    case 0:
        err = __aic8800d_sdio_cmd52(sdio, true, 0,
                AIC8800D_CCCR_INT_ENABLE, 0x07);
        break;
    case 1:
        err = __aic8800d_sdio_cmd52(sdio, true, 1,
                AIC8800D_SDIO_REG_INTR_EN, 0x07);
        break;
    case 2:
        err = __aic8800d_sdio_cmd52(sdio, true, 2,
                AIC8800D_SDIO_REG_INTR_EN, 0x07);
        break;
    default:
        err = VSF_ERR_FAIL;
        break;
    }
    if (err != VSF_ERR_NONE) {
        vsf_wifi_done_t done = sdio->irq_cfg_done;
        sdio->irq_cfg_done = NULL;
        sdio->state = AIC8800D_SDIO_STATE_IDLE;
        if (done != NULL) {
            done(sdio->wifi, err);
        }
    }
}

void vsf_wifi_aic8800d_sdio_use_card_irq(vsf_wifi_done_t done)
{
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;

    if (!sdio->poll_mode
            || (sdio->state != AIC8800D_SDIO_STATE_IDLE)) {
        if (done != NULL) {
            done(sdio->wifi, VSF_ERR_BUSY);
        }
        return;
    }
    sdio->irq_cfg_done = done;
    sdio->enum_step = 0;
    sdio->state = AIC8800D_SDIO_STATE_IRQ_CFG;
    __aic8800d_sdio_irq_cfg_kick(sdio);
}

static bool __aic8800d_sdio_bus_can_send(vsf_wifi_t *wifi)
{
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;
    (void)wifi;
    if (!sdio->enum_done || sdio->tx_pending) {
        return false;
    }
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    if (sdio->func_flag_tx) {
        return true;
    }
#endif
    return sdio->flow_ok;
}

static const vsf_wifi_aic8800d_bus_ops_t __aic8800d_sdio_bus_ops = {
    .base = { 0 },
    .is_sdio = true,
    .send = __aic8800d_sdio_bus_send,
    .can_send = __aic8800d_sdio_bus_can_send,
    .skip_firmware_load = false,
};

static void __aic8800d_sdio_init_done(vsf_sdio_t *sdio_ptr, vsf_err_t err,
            void *param)
{
    vsf_wifi_aic8800d_sdio_t *sdio = param;
    (void)sdio_ptr;
    if (err != VSF_ERR_NONE) {
        __aic8800d_sdio_attach_result(sdio, err);
        return;
    }

    vsf_sdio_irq_enable(sdio->sdio,
        SDIO_IRQ_MASK_HOST_RESP_DONE | SDIO_IRQ_MASK_HOST_DATA_DONE);
    vsf_wifi_init(sdio->wifi, &vsf_wifi_aic8800d_drv,
            &__aic8800d_sdio_bus_ops.base, &sdio->eda);
    sdio->wifi->bus_ops = &__aic8800d_sdio_bus_ops.base;
    sdio->state = AIC8800D_SDIO_STATE_ENUM_CMD0;
    __aic8800d_sdio_enum_kick(sdio);
}

void vsf_wifi_aic8800d_sdio_set_fw_running(bool running)
{
    __aic8800d_sdio.fw_running = running;
}

vsf_err_t vsf_wifi_aic8800d_sdio_attach(vsf_wifi_t *wifi, vsf_sdio_t *sdio_ptr,
        vsf_wifi_done_t done)
{
    VSF_HAL_ASSERT((wifi != NULL) && (sdio_ptr != NULL));
    vsf_wifi_aic8800d_sdio_t *sdio = &__aic8800d_sdio;
    if (sdio->state != AIC8800D_SDIO_STATE_IDLE || sdio->enum_done) {
        return VSF_ERR_BUSY;
    }

    memset(sdio, 0, sizeof(*sdio));
    sdio->sdio = sdio_ptr;
    sdio->wifi = wifi;
    sdio->attach_done = done;
    sdio->eda.fn.evthandler = __aic8800d_sdio_evt_handler;
    vsf_eda_init(&sdio->eda);
    vsf_callback_timer_init(&sdio->timer);
    sdio->timer.on_timer = __aic8800d_sdio_on_timer;
    vsf_callback_timer_init(&sdio->rx_timer);
    sdio->rx_timer.on_timer = __aic8800d_sdio_rx_hop_timer;

    vsf_sdio_cfg_t cfg = {
        .mode = SDIO_MODE_HOST,      // host-only controller; 0(SLAVE) is rejected
        .isr = {
            .handler_fn = __aic8800d_sdio_isr,
            .target_ptr = sdio,
            .prio = vsf_arch_prio_0,
        },
    };
    sdio->state = AIC8800D_SDIO_STATE_INIT;
    vsf_err_t err = vsf_hw_sdio_init_async(sdio_ptr, &cfg,
            __aic8800d_sdio_init_done, sdio);
    if (err != VSF_ERR_NONE) {
        sdio->state = AIC8800D_SDIO_STATE_IDLE;
        sdio->attach_done = NULL;
    }
    return err;
}

#endif
