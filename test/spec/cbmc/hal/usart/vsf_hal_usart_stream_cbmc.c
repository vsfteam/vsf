/* Direct-link CBMC proof for real VSF HAL USART stream adapter:
 *   - hal/utilities/stream/usart/vsf_usart_stream.c
 *
 * Compiled with -DVSF_USART_CFG_PREFIX=mock -DVSF_USART_CFG_MULTI_CLASS=0 so
 * vsf_usart_* calls resolve directly to mock_usart_* without virtual-dispatch
 * fan-out (core multi-class forwarding is already proven by vsf_hal_core_dispatch).
 *
 * Verifies PR #343 fixes in vsf_usart_stream_init and runtime TX/RX/ERR streaming:
 *   1. Caller cfg is preserved (const-like behavior: isr.handler_fn / target_ptr unchanged).
 *   2. Underlying vsf_usart_init failure propagates without enabling IRQs or connecting streams.
 *   3. Multi-step fsm_rt_on_going from vsf_usart_enable is polled until completion.
 *   4. vsf_usart_enable failure disables IRQs, calls vsf_usart_fini rollback, returns VSF_ERR_FAIL,
 *      and leaves streams disconnected.
 *   5. Connected TX/RX streaming and ERR callback forwarding operate safely within bounds.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USART_CFG_FUNCTION_RENAME DISABLED
#include "hal/vsf_hal.h"
#include "hal/utilities/stream/usart/vsf_usart_stream.h"

typedef struct mock_stream_obj_t {
    vsf_stream_t use_as__vsf_stream_t;
    uint8_t buf[4];
    uint32_t data_len;
} mock_stream_obj_t;

typedef struct mock_stream_usart_t {
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t enabled_irqs;
    vsf_err_t init_ret;
    uint8_t enable_ongoing_polls;
    bool enable_fail;
    uint32_t enable_calls;
    uint32_t fini_calls;
    uint32_t irq_enable_calls;
    uint32_t irq_disable_calls;
    uint32_t tx_req_calls;
    uint_fast32_t last_tx_count;
    const uint8_t *last_tx_buf;
    uint8_t rx_byte;
    uint32_t rx_avail;
} mock_stream_usart_t;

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

/* Minimal concrete stream substrate matching service/simple_stream contract
 * without polymorphic op-table fan-out. */
vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    stream->tx.ready = false;
    stream->tx.data_notified = false;
    stream->rx.ready = false;
    stream->rx.data_notified = false;
    m->data_len = 0u;
    return VSF_ERR_NONE;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    if (!stream->rx.ready) {
        if (stream->tx.ready) {
            if (stream->tx.evthandler != NULL) {
                stream->tx.evthandler(stream, stream->tx.param, VSF_STREAM_ON_CONNECT);
            }
            if (stream->rx.evthandler != NULL) {
                stream->rx.evthandler(stream, stream->rx.param, VSF_STREAM_ON_CONNECT);
            }
        }
        stream->rx.ready = true;
    }
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    if (!stream->tx.ready) {
        if (stream->rx.ready) {
            if (stream->rx.evthandler != NULL) {
                stream->rx.evthandler(stream, stream->rx.param, VSF_STREAM_ON_CONNECT);
            }
            if (stream->tx.evthandler != NULL) {
                stream->tx.evthandler(stream, stream->tx.param, VSF_STREAM_ON_CONNECT);
            }
        }
        stream->tx.ready = true;
    }
}

bool vsf_stream_is_rx_connected(vsf_stream_t *stream)
{
    return stream->rx.ready;
}

bool vsf_stream_is_tx_connected(vsf_stream_t *stream)
{
    return stream->tx.ready;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    if (m->data_len >= 4u) {
        *ptr = NULL;
        return 0u;
    }
    *ptr = &m->buf[m->data_len];
    return 4u - m->data_len;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    if (m->data_len == 0u) {
        *ptr = NULL;
        return 0u;
    }
    *ptr = m->buf;
    return m->data_len;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    uint_fast32_t avail = 4u - m->data_len;
    uint_fast32_t n = (size < avail) ? size : avail;
    if (buf != NULL) {
        if (n >= 1u) {
            m->buf[m->data_len] = buf[0];
        }
        if (n >= 2u) {
            m->buf[m->data_len + 1u] = buf[1];
        }
    }
    m->data_len += n;
    stream->tx.data_notified = false;
    if (stream->rx.ready && !stream->rx.data_notified && (stream->rx.evthandler != NULL)) {
        stream->rx.data_notified = true;
        stream->rx.evthandler(stream, stream->rx.param, VSF_STREAM_ON_IN);
    }
    return n;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    uint_fast32_t n = (size < m->data_len) ? size : m->data_len;
    (void)buf;
    m->data_len -= n;
    stream->rx.data_notified = false;
    return n;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    mock_stream_obj_t *m = (mock_stream_obj_t *)stream;
    return m->data_len;
}

vsf_err_t mock_usart_init(mock_usart_t *u, vsf_usart_cfg_t *cfg)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    if (m->init_ret != VSF_ERR_NONE) {
        return m->init_ret;
    }
    m->cfg = *cfg;
    return VSF_ERR_NONE;
}

void mock_usart_fini(mock_usart_t *u)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    m->fini_calls++;
}

vsf_err_t mock_usart_get_configuration(mock_usart_t *u, vsf_usart_cfg_t *cfg)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    *cfg = m->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t mock_usart_enable(mock_usart_t *u)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    m->enable_calls++;
    if (m->enable_ongoing_polls > 0u) {
        m->enable_ongoing_polls--;
        return fsm_rt_on_going;
    }
    return m->enable_fail ? fsm_rt_err : fsm_rt_cpl;
}

fsm_rt_t mock_usart_disable(mock_usart_t *u)
{
    (void)u;
    return fsm_rt_cpl;
}

void mock_usart_irq_enable(mock_usart_t *u, vsf_usart_irq_mask_t irq_mask)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    m->irq_enable_calls++;
    m->enabled_irqs |= irq_mask;
}

void mock_usart_irq_disable(mock_usart_t *u, vsf_usart_irq_mask_t irq_mask)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    m->irq_disable_calls++;
    m->enabled_irqs &= ~irq_mask;
}

vsf_usart_irq_mask_t mock_usart_irq_clear(mock_usart_t *u, vsf_usart_irq_mask_t irq_mask)
{
    (void)u;
    return irq_mask;
}

vsf_usart_status_t mock_usart_status(mock_usart_t *u)
{
    (void)u;
    vsf_usart_status_t st = { 0 };
    return st;
}

vsf_usart_capability_t mock_usart_capability(mock_usart_t *u)
{
    (void)u;
    vsf_usart_capability_t cap = { 0 };
    return cap;
}

uint_fast32_t mock_usart_rxfifo_get_data_count(mock_usart_t *u)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    return m->rx_avail;
}

uint_fast32_t mock_usart_rxfifo_read(mock_usart_t *u, void *buf, uint_fast32_t count)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    uint_fast32_t n = (count < m->rx_avail) ? count : m->rx_avail;
    uint8_t *dst = (uint8_t *)buf;
    if (n > 0u) {
        dst[0] = m->rx_byte;
        m->rx_avail -= 1u;
        return 1u;
    }
    return 0u;
}

uint_fast32_t mock_usart_txfifo_get_free_count(mock_usart_t *u)
{
    (void)u;
    return 0u;
}

uint_fast32_t mock_usart_txfifo_write(mock_usart_t *u, void *buf, uint_fast32_t count)
{
    (void)u;
    (void)buf;
    (void)count;
    return 0u;
}

vsf_err_t mock_usart_request_rx(mock_usart_t *u, void *buf, uint_fast32_t count)
{
    (void)u;
    (void)buf;
    (void)count;
    return VSF_ERR_NONE;
}

vsf_err_t mock_usart_request_tx(mock_usart_t *u, void *buf, uint_fast32_t count)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)u;
    m->tx_req_calls++;
    m->last_tx_buf = (const uint8_t *)buf;
    m->last_tx_count = count;
    return VSF_ERR_NONE;
}

vsf_err_t mock_usart_cancel_rx(mock_usart_t *u)
{
    (void)u;
    return VSF_ERR_NONE;
}

vsf_err_t mock_usart_cancel_tx(mock_usart_t *u)
{
    (void)u;
    return VSF_ERR_NONE;
}

int_fast32_t mock_usart_get_rx_count(mock_usart_t *u)
{
    (void)u;
    return 0;
}

int_fast32_t mock_usart_get_tx_count(mock_usart_t *u)
{
    (void)u;
    return 0;
}

vsf_err_t mock_usart_ctrl(mock_usart_t *u, vsf_usart_ctrl_t ctrl, void *p)
{
    (void)u;
    (void)ctrl;
    (void)p;
    return VSF_ERR_NONE;
}

static uint32_t g_caller_sentinel = 0x1234u;
static uint32_t g_err_cb_calls = 0u;
static vsf_usart_irq_mask_t g_err_seen = 0u;

static void __caller_isr_sentinel(void *target, vsf_usart_t *usart, vsf_usart_irq_mask_t mask)
{
    (void)target;
    (void)usart;
    (void)mask;
}

static void __on_stream_err(void *target, vsf_usart_stream_t *stream, vsf_usart_irq_mask_t mask)
{
    (void)target;
    (void)stream;
    g_err_cb_calls++;
    g_err_seen |= mask;
}

int main(void)
{
    mock_stream_obj_t rx_stream = { 0 };
    mock_stream_obj_t tx_stream = { 0 };
    VSF_STREAM_INIT(&rx_stream);
    VSF_STREAM_INIT(&tx_stream);

    mock_stream_usart_t hw = {
        .init_ret = VSF_ERR_NONE,
        .rx_byte = 0x5Au,
        .rx_avail = 1u,
    };

    uint8_t case_id = __nondet_u8();
    __CPROVER_assume(case_id < 3u);
    bool ongoing_once = __nondet_bool();

    if (case_id == 1u) {
        hw.init_ret = VSF_ERR_FAIL;
    } else if (case_id == 2u) {
        hw.enable_fail = true;
    }
    if (ongoing_once) {
        hw.enable_ongoing_polls = 1u;
    }

    vsf_usart_stream_t us = {
        .usart = (vsf_usart_t *)&hw,
        .stream_rx = &rx_stream.use_as__vsf_stream_t,
        .stream_tx = &tx_stream.use_as__vsf_stream_t,
        .target = &us,
        .on_error = __on_stream_err,
    };

    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY,
        .baudrate = 115200u,
        .isr = {
            .handler_fn = __caller_isr_sentinel,
            .target_ptr = &g_caller_sentinel,
        },
    };

    vsf_err_t err = vsf_usart_stream_init(&us, &cfg);

    /* Caller cfg MUST always be preserved untouched regardless of outcome. */
    __CPROVER_assert(cfg.isr.handler_fn == __caller_isr_sentinel,
                     "caller cfg.isr.handler_fn preserved");
    __CPROVER_assert(cfg.isr.target_ptr == &g_caller_sentinel,
                     "caller cfg.isr.target_ptr preserved");

    if (case_id == 1u) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "init error propagates");
        __CPROVER_assert(hw.irq_enable_calls == 0u, "irq_enable not called when init fails");
        __CPROVER_assert(hw.enable_calls == 0u, "enable not called when init fails");
        __CPROVER_assert(!vsf_stream_is_tx_connected(&rx_stream.use_as__vsf_stream_t),
                         "rx stream stays disconnected on init failure");
        __CPROVER_assert(!vsf_stream_is_rx_connected(&tx_stream.use_as__vsf_stream_t),
                         "tx stream stays disconnected on init failure");
    } else if (case_id == 2u) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "enable failure returns VSF_ERR_FAIL");
        __CPROVER_assert(hw.enable_calls == (ongoing_once ? 2u : 1u),
                         "enable polled through fsm_rt_on_going before failure");
        __CPROVER_assert(hw.enabled_irqs == 0u, "IRQs disabled on enable failure rollback");
        __CPROVER_assert(hw.fini_calls == 1u, "usart_fini called on enable failure rollback");
        __CPROVER_assert(!vsf_stream_is_tx_connected(&rx_stream.use_as__vsf_stream_t),
                         "rx stream stays disconnected on enable failure");
        __CPROVER_assert(!vsf_stream_is_rx_connected(&tx_stream.use_as__vsf_stream_t),
                         "tx stream stays disconnected on enable failure");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "init + enable succeeds");
        __CPROVER_assert(hw.enable_calls == (ongoing_once ? 2u : 1u),
                         "enable polled until fsm_rt_cpl");
        __CPROVER_assert(hw.enabled_irqs == (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_ERR),
                         "expected IRQs enabled");
        __CPROVER_assert(vsf_stream_is_tx_connected(&rx_stream.use_as__vsf_stream_t),
                         "rx stream TX terminal connected");
        __CPROVER_assert(vsf_stream_is_rx_connected(&tx_stream.use_as__vsf_stream_t),
                         "tx stream RX terminal connected");

        uint8_t msg[2] = { 'O', 'K' };
        uint_fast32_t written = VSF_STREAM_WRITE(&tx_stream, msg, 2u);
        __CPROVER_assert(written == 2u, "tx_stream accepted 2 bytes");
        __CPROVER_assert(hw.tx_req_calls == 1u && hw.last_tx_count == 2u,
                         "tx write triggered usart_request_tx");

        hw.cfg.isr.handler_fn(hw.cfg.isr.target_ptr, (vsf_usart_t *)&hw,
                              VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_ERR);
        __CPROVER_assert(VSF_STREAM_GET_DATA_SIZE(&tx_stream) == 0u,
                         "TX_CPL consumed tx_stream bytes");
        __CPROVER_assert(VSF_STREAM_GET_DATA_SIZE(&rx_stream) == 1u,
                         "RX IRQ pushed received byte to rx_stream");
        __CPROVER_assert(rx_stream.buf[0] == 0x5Au, "rx_stream received byte 0x5A");
        __CPROVER_assert(g_err_cb_calls == 1u && (g_err_seen & VSF_USART_IRQ_MASK_ERR) != 0u,
                         "ERR IRQ forwarded to on_error callback");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(case_id == 0u && ongoing_once);
    __CPROVER_cover(case_id == 1u);
    __CPROVER_cover(case_id == 2u);
#endif
    return 0;
}
