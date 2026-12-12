# USART

API & bitfield definitions: `source/hal/driver/common/template/vsf_template_usart.h`.
In-tree references: `Artery/AT32F43X/common/usart/usart.{h,c}`, `Espressif/common/usart/usart.c`, `vsf/simbus/vsf_sim_usart.c`, `IPCore/ARM/PL011/vsf_pl011_uart.{h,c}`.

## Critical Driver Rules

1. **Dynamic DMA acquisition (never static `set_dma`):**
   - `request_tx` / `request_rx` acquire channels via `vsf_hw_dma_channel_acquire_from_all(&hint)` (requires `VSF_HW_DMA_MASK` in `device.h`).
   - Initialize `.tx_dma_ch = -1, .rx_dma_ch = -1` in `IMP_LV0` (avoids C99 zero-init `cancel(NULL, 0)` in `init()`/`fini()`).
   - DMA completion ISR: disable peripheral DMA request bit -> read transferred count -> release DMA channel -> clear `dma_ch = -1, dma = NULL` -> dispatch `VSF_USART_IRQ_MASK_TX_CPL` / `RX_CPL`.
   - `cancel_tx` / `cancel_rx`: snapshot `ch` and `dma` to locals **before** calling `cancel` + `release` (prevents race with completion ISR).

2. **Break control (`ctrl`):**
   - Implement only what HW natively supports (`VSF_USART_CTRL_SET_BREAK` / `CLEAR_BREAK` vs auto-timed `SEND_BREAK`); never emulate `SEND_BREAK` with software delays/timers — return `VSF_ERR_NOT_SUPPORT`.

3. **Template & IPCore pitfalls:**
   - Place `VSF_USART_CFG_REIMPLEMENT_MODE_TO_DATA_BITS` and `VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION` **before** `#include ".../usart_template.inc"`.
   - If IPCore aliases IRQ bits (e.g. PL011 `RX_IDLE == RX_TIMEOUT`), set `VSF_USART_CFG_IRQ_MASK_CHECK_UNIQUE = VSF_HAL_CHECK_MODE_LOOSE` and `#undef` the alias around `usart_template.inc`.

## Three-Track Traps

- **`baremetal` (AT32):** `USART_STS.IDLEF` resets to `0` — compute `is_rx_busy` from `rx_dma.is_busy || !!(sts & RDBF)`, never `!(sts & IDLEF)`. Wait for `USART->sts_bit.tdc` before changing system/APB clock dividers.
- **`rtos_hosted` (ESP32):** `uart_set_pin()` / loopback switches latch a `0x00` glitch in RX FIFO — call `uart_flush_input()` + `xQueueReset(evt_queue)` right after switching.
- **`host_sim` (`vsf/simbus`):** stop pulling wire bytes when RX FIFO is full under flow control, and call `signal_peer` when `rxfifo_read()` frees space.
