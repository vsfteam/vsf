/* @cbmc cfg=hal unwind=2 lower_plooc=true extra_args=-DVSF_USART_CFG_PREFIX=mock,-DVSF_USART_CFG_MULTI_CLASS=0,-DVSF_FIFO2REQ_USART_CFG_MULTI_CLASS=0,-std=gnu11 sources=source/hal/driver/common/usart/fifo2req_usart.c */
/* Direct-link CBMC proof for real VSF HAL USART FIFO-to-Request forwarding layer:
 *   - hal/driver/common/usart/usart_common.c
 *   - hal/driver/common/usart/fifo2req_usart.c
 *
 * Compiled with -DVSF_USART_CFG_PREFIX=mock so fifo2req_usart.c calls
 * mock_usart_* directly while the harness invokes real vsf_usart_* multi-class
 * dispatch through usart_common.c.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USART_CFG_FUNCTION_RENAME                DISABLED
#define __VSF_HAL_USE_FIFO2REQ_USART_CLASS_IMPLEMENT ENABLED
#include "hal/vsf_hal.h"
#include "hal/driver/common/usart/fifo2req_usart.h"

typedef struct mock_fifo_usart_t {
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t enabled_irqs;
    vsf_usart_irq_mask_t cap_irq_mask;
    vsf_err_t init_ret;
    uint_fast32_t tx_chunk;
    uint_fast32_t rx_chunk;
    uint32_t fini_calls;
} mock_fifo_usart_t;

typedef struct usart_cb_log_t {
    uint32_t call_count;
    vsf_usart_irq_mask_t seen_mask;
    vsf_usart_t *last_usart;
} usart_cb_log_t;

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

vsf_err_t mock_usart_init(mock_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    if (u->init_ret != VSF_ERR_NONE) {
        return u->init_ret;
    }
    u->cfg = *cfg_ptr;
    return VSF_ERR_NONE;
}

void mock_usart_fini(mock_usart_t *usart_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    u->fini_calls++;
}

vsf_err_t mock_usart_get_configuration(mock_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    *cfg_ptr = u->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t mock_usart_enable(mock_usart_t *usart_ptr)
{
    (void)usart_ptr;
    return fsm_rt_cpl;
}

fsm_rt_t mock_usart_disable(mock_usart_t *usart_ptr)
{
    (void)usart_ptr;
    return fsm_rt_cpl;
}

void mock_usart_irq_enable(mock_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    u->enabled_irqs |= irq_mask;
}

void mock_usart_irq_disable(mock_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    u->enabled_irqs &= ~irq_mask;
}

vsf_usart_irq_mask_t mock_usart_irq_clear(mock_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    (void)usart_ptr;
    return irq_mask;
}

vsf_usart_status_t mock_usart_status(mock_usart_t *usart_ptr)
{
    (void)usart_ptr;
    vsf_usart_status_t st = { 0 };
    return st;
}

vsf_usart_capability_t mock_usart_capability(mock_usart_t *usart_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    vsf_usart_capability_t cap = { 0 };
    cap.irq_mask = u->cap_irq_mask;
    return cap;
}

uint_fast32_t mock_usart_rxfifo_get_data_count(mock_usart_t *usart_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    return u->rx_chunk;
}

uint_fast32_t mock_usart_rxfifo_read(mock_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    uint_fast32_t n = (count < u->rx_chunk) ? count : u->rx_chunk;
    uint8_t *dst = (uint8_t *)buffer_ptr;
    if (n >= 1u) {
        dst[0] = 0x30u;
    }
    if (n >= 2u) {
        dst[1] = 0x31u;
    }
    return n;
}

uint_fast32_t mock_usart_txfifo_get_free_count(mock_usart_t *usart_ptr)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    return u->tx_chunk;
}

uint_fast32_t mock_usart_txfifo_write(mock_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    mock_fifo_usart_t *u = (mock_fifo_usart_t *)usart_ptr;
    uint_fast32_t n = (count < u->tx_chunk) ? count : u->tx_chunk;
    const uint8_t *src = (const uint8_t *)buffer_ptr;
    if (n >= 1u) {
        uint8_t sink0 = src[0];
        (void)sink0;
    }
    if (n >= 2u) {
        uint8_t sink1 = src[1];
        (void)sink1;
    }
    return n;
}

vsf_err_t mock_usart_ctrl(mock_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param)
{
    (void)usart_ptr;
    (void)ctrl;
    (void)param;
    return VSF_ERR_NONE;
}

uint_fast32_t vsf_usart_rxfifo_read(vsf_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    return mock_usart_rxfifo_read((mock_usart_t *)usart_ptr, buffer_ptr, count);
}

uint_fast32_t vsf_usart_txfifo_write(vsf_usart_t *usart_ptr, void *buffer_ptr, uint_fast32_t count)
{
    return mock_usart_txfifo_write((mock_usart_t *)usart_ptr, buffer_ptr, count);
}

static void __usart_user_cb(void *target_ptr, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    usart_cb_log_t *log = (usart_cb_log_t *)target_ptr;
    log->call_count++;
    log->seen_mask |= irq_mask;
    log->last_usart = usart_ptr;
}

int main(void)
{
    mock_fifo_usart_t hw = {
        .cap_irq_mask = VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX,
        .init_ret = VSF_ERR_NONE,
        .tx_chunk = 2u,
        .rx_chunk = 2u,
    };
    vsf_fifo2req_usart_t f2r = {
        .usart = (vsf_usart_t *)&hw,
    };
    usart_cb_log_t cb_log = { 0 };

    uint8_t init_case = __nondet_u8();
    __CPROVER_assume(init_case < 3u);
    uint8_t len = __nondet_u8();
    __CPROVER_assume(len >= 1u && len <= 3u);
    bool do_cancel = __nondet_bool();
    if (init_case == 1u) {
        hw.init_ret = VSF_ERR_FAIL;
    } else if (init_case == 2u) {
        hw.cap_irq_mask = VSF_USART_IRQ_MASK_RX;
    }

    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT | VSF_USART_NO_PARITY,
        .baudrate = 115200u,
        .isr = { .handler_fn = __usart_user_cb, .target_ptr = &cb_log },
    };
    vsf_err_t err = vsf_fifo2req_usart_init(&f2r, &cfg);
    if (init_case == 1u) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "underlying init failure propagates");
        __CPROVER_assert(f2r.isr.handler_fn == NULL, "isr rolled back on init failure");
    } else if (init_case == 2u) {
        __CPROVER_assert(err == VSF_ERR_NOT_SUPPORT, "missing TX irq cap returns VSF_ERR_NOT_SUPPORT");
        __CPROVER_assert(hw.fini_calls == 1u, "underlying fini called when cap check fails");
        __CPROVER_assert(f2r.isr.handler_fn == NULL, "isr rolled back on cap failure");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "init succeeds");
        vsf_usart_capability_t cap = vsf_fifo2req_usart_capability(&f2r);
        __CPROVER_assert((cap.irq_mask & (VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL)) ==
                             (VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL),
                         "capability adds RX_CPL and TX_CPL");

        vsf_usart_cfg_t rb = { 0 };
        __CPROVER_assert(vsf_fifo2req_usart_get_configuration(&f2r, &rb) == VSF_ERR_NONE, "get_configuration succeeds");
        __CPROVER_assert(rb.isr.handler_fn == __usart_user_cb, "get_configuration restores user isr");

        vsf_fifo2req_usart_irq_enable(&f2r, VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL);
        __CPROVER_assert((hw.enabled_irqs & (VSF_USART_IRQ_MASK_RX_CPL | VSF_USART_IRQ_MASK_TX_CPL)) == 0u,
                         "CPL masks not forwarded to hw");

        uint8_t tx_buf[4] = { 'A', 'B', 'C', 'D' };
        uint8_t rx_buf[4] = { 0 };

        __CPROVER_assert(vsf_fifo2req_usart_request_tx(&f2r, tx_buf, len) == VSF_ERR_NONE, "request_tx succeeds");
        __CPROVER_assert(vsf_fifo2req_usart_request_rx(&f2r, rx_buf, len) == VSF_ERR_NONE, "request_rx succeeds");

        if (do_cancel) {
            vsf_fifo2req_usart_irq_disable(&f2r, VSF_USART_IRQ_MASK_RX_CPL);
            __CPROVER_assert((hw.enabled_irqs & VSF_USART_IRQ_MASK_RX) != 0u,
                             "hw RX irq stays enabled while rx_active");
            __CPROVER_assert(vsf_fifo2req_usart_cancel_rx(&f2r) == VSF_ERR_NONE, "cancel_rx succeeds");
            __CPROVER_assert(!f2r.rx_active && (hw.enabled_irqs & VSF_USART_IRQ_MASK_RX) == 0u,
                             "cancel_rx clears rx_active and disables hw RX irq");
            __CPROVER_assert(vsf_fifo2req_usart_cancel_tx(&f2r) == VSF_ERR_NONE, "cancel_tx succeeds");
            __CPROVER_assert(!f2r.tx_active && (hw.enabled_irqs & VSF_USART_IRQ_MASK_TX) == 0u,
                             "cancel_tx clears tx_active and disables hw TX irq");
        } else {
            vsf_usart_irq_mask_t fire = (len > 2u) ? (VSF_USART_IRQ_MASK_TX | VSF_USART_IRQ_MASK_RX)
                                                   : VSF_USART_IRQ_MASK_RX;
            if (len > 2u) {
                __CPROVER_assert(f2r.tx_active, "tx_active true for len > chunk");
                hw.rx_chunk = 4u;
            }
            hw.cfg.isr.handler_fn(hw.cfg.isr.target_ptr, (vsf_usart_t *)&hw, fire);
            __CPROVER_assert(!f2r.tx_active, "tx_active cleared on TX completion");
            __CPROVER_assert((cb_log.seen_mask & VSF_USART_IRQ_MASK_TX_CPL) != 0u, "TX_CPL delivered");
            __CPROVER_assert(vsf_fifo2req_usart_get_tx_count(&f2r) == (int_fast32_t)len, "tx_count matches len");
            __CPROVER_assert(!f2r.rx_active, "rx_active cleared on RX completion");
            __CPROVER_assert((cb_log.seen_mask & VSF_USART_IRQ_MASK_RX_CPL) != 0u, "RX_CPL delivered");
            __CPROVER_assert(vsf_fifo2req_usart_get_rx_count(&f2r) == (int_fast32_t)len, "rx_count matches len");
            __CPROVER_assert(cb_log.last_usart == (vsf_usart_t *)&f2r, "callback receives wrapped vsf_usart_t");
        }

        vsf_fifo2req_usart_fini(&f2r);
        __CPROVER_assert(hw.fini_calls == 1u, "fini forwards to underlying usart");
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(init_case == 1u);
    __CPROVER_cover(init_case == 2u);
    __CPROVER_cover(init_case == 0u && !do_cancel && len == 1u);
    __CPROVER_cover(init_case == 0u && !do_cancel && len == 2u);
    __CPROVER_cover(init_case == 0u && !do_cancel && len == 3u);
    __CPROVER_cover(init_case == 0u && do_cancel);
#endif
    return 0;
}
