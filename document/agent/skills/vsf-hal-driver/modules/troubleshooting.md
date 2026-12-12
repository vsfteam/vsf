# Troubleshooting (Three Tracks & Dual-Board)

## Script Failures (L1)

| Failure | Cause | Fix |
|---|---|---|
| `quality.py` reports `hardcoded-irq` / `nvic-priority-order` on ESP32 or PC sim | Ran without `--arch-type` or file lacks SDK/sim headers | Pass `--arch-type rtos_hosted` or `--arch-type host_sim` (or ensure SDK/sim header is included) |
| `rtos-isr-blocking-api` | ISR/callback calls `vTaskDelay`, `xSemaphoreTake`, `malloc`, etc. | Switch to `*FromISR()` guarded by `xPortInIsrContext()` or defer work to task/EDA |
| `rtos-dma-heap-cap` | DMA buffer uses `MALLOC_CAP_SPIRAM` or plain `malloc` | Allocate with `heap_caps_malloc(..., MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL)` |
| `host-sim-reimplement-type` | `VSF_*_CFG_REIMPLEMENT_TYPE_* ENABLED` in `host_sim` header | Remove reimplementation; inherit `vsf_template_<periph>.h` types verbatim |
| `host-sim-mutable-global` | File-scope or function-local non-`const` `static` in `host_sim` | Move state into `vsf_sim_<periph>_t` instance struct |
| `structure.py` non-zero | Missing required API, wrong guard, or missing `IMP_LV0` | Add missing API/macro per `scripts/check-specs/<periph>.yml` |
| `audit.py` non-zero | Missing `VSF_HW_<PERIPH>_MASK`/`COUNT`, `driver.h` include order, or gap | Define `MASK`/`COUNT` in `device.h`; include `<periph>/<periph>.h` before template block |
| `qgate style autofix` / `vsf-sections` | Bare `{ ... }` block, unprotected `vsf_class`, or missing section banner | Wrap `vsf_class` in `// clang-format off/on`; run `qgate style autofix --files <files>` |

---

## Runtime Failures by Track

### Track A (`baremetal`)
- **Compiles, no I/O on pin:** check `init()` reset deassert + clock gate (`vsf_hw_peripheral_enable`) + `NVIC_SetPriority` before `NVIC_EnableIRQ` + `vsf_board.c` pinmux.
- **USART `is_rx_busy` stuck true on TX-only instance:** `USART_STS.IDLEF` resets to `0` — do not compute `is_rx_busy` as `!(sts & IDLEF)`; use `rx_dma.is_busy || !!(sts & RDBF)`.
- **Garbled serial output after clock/PLL frequency change:** wait for `USART->sts_bit.tdc` before altering system/APB clocks.
- **DMA `acquire_from_all` fails or never completes:** `acquire_from_all()` does not call `vsf_dma_init()` — `acquire()` must self-enable the DMA clock and set `DMAMUX tblsel = 1`; check `VSF_HW_DMA_MASK` in `device.h`, and only gate off DMA clock in `fini()` when `channel_mask == 0`. Polling DMA requires allowing `isr.handler_fn == NULL && prio == vsf_arch_prio_invalid`.
- **`cancel(NULL, 0)` triggered in `init()`/`fini()`:** C99 zero-init of LV0 structs sets uninitialized `dma.channel` to `0`; initialize `dma.channel = -1` explicitly and guard with `dma != NULL && channel >= 0`.
- **DMA corrupts/stale data:** caller failed to clean TX or invalidate RX via `vsf_arch_dcache_*` (or passed shared cache line instead of non-cached alias).
- **Dual-bank Flash erase faults:** Bank 2 needs `unlock2/ctrl2/sts2/addr2`; protect active code/rodata via board/partition `addr`/`size` config (do not use weak GCC linker symbol hacks `_etext`/`_sidata`).
- **AT-Link-EZ FW 2.3.5 `pyocd` hangs on reset:** switch to OpenOCD 0.12.0 + Jim Tcl binary `seek`/`tell` image-size detection and work-area CRC verification.
- **Baremetal main task not running / `vsf_hal_cfg.h` recursion / dead debug stream:** use `VSF_OS_CFG_MAIN_MODE_IDLE` (not undefined `BAREMETAL`), do not include `compiler.h` in `vsf_board_cfg.h`, and call `VSF_STREAM_INIT` in `vsf_board_init()`.
- **HardFault / silent boot hang:** run `vsf-bench-debug crash-dump` / `assert-catch --reset` / `intc` over SWD.

### Track B (`rtos_hosted`)
- **Stack overflow on ESP32 task creation:** Xtensa FreeRTOS `StackType_t` is `uint8_t` — `xTaskCreatePinnedToCore` takes **bytes**, not 32-bit words.
- **Init-time recursive spinlock deadlock in `vsf_os.c`:** `vsf_disable_interrupt()` is held across FreeRTOS API calls during init; do not enter SMP `portENTER_CRITICAL` during init — track init state and per-core virtual interrupt state.
- **Dropped wakeups / `Tmr Svc` queue full:** replace `xTimerPendFunctionCallFromISR` with `xSemaphoreCreateBinary` + `xSemaphoreGiveFromISR`.
- **Native SDK ISR crash (`irq[core].pos < 0`):** separate IRQ stacks per `core_id` and degrade to plain `*FromISR()` notification when `irq[core].pos < 0`.
- **Guru Meditation / `assert failed: xQueueGenericSend` in ISR:** callback invoked in hard ISR without `xPortInIsrContext()` -> `*FromISR()`.
- **Negative parameter/pin/alignment tests abort in debug builds:** do not put `VSF_HAL_ASSERT(false)` before returning `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT`.
- **ESP32 SPI/UART DMA crashes or shifts garbage:** buffer lives in PSRAM (`SPIRAM`) or Flash `.rodata` instead of `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL` DRAM.
- **Spurious `0x00` byte after `uart_set_pin` / loopback toggle:** call `uart_flush_input()` + `xQueueReset(evt_queue)` after switching.
- **H4 loopback echo storm / BTstack `hci_close()` race:** skip the complete `0x04` Event payload in H4 loopback; wait for `HCI_STATE_OFF` on `hci_close()` and clear `packet_handler` inside `close()`.
- **ESP-IDF 5.4.5 CMake / VSF template macro errors:** add `PRIVATE -Wno-comment`, expose FreeRTOS headers via `idf_component_get_property(... ORIG_INCLUDE_PATH)`, respect `DEBUG_STREAM` mutual exclusion, guard `uintalu_t` redefinition, and check include order for `debug_stream_tx_blocked.inc`, `REIMPLEMENT_MODE_TO_DATA_BITS`, and `REIMPLEMENT_API_GET_CONFIGURATION`.
- **I2C master transaction fails on multi-part read/write:** SDK driver requires framed START+STOP; check `capability().support_no_stop == 0` and combine write-then-read in caller or use supported combined transfer.

### Track C (`host_sim`)
- **Arch-info scan locks out `VSF_DRIVER_HEADER` / missing EXTI template:** `vsf_template.h` does not directly include `vsf_template_exti.h`, and `#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)` must sit **outside** the header guard macro so the first arch-info pass does not latch the guard.
- **Dual-process deadlock or IPC open race:** retry child IPC open briefly; call `wait_self` inside `VSF_ERR_BUSY` wait loops so the peer process can advance; under Windows `-O0`, align `get_unaligned_le16/32` with UCRT `uint_fast*_t` prototypes.
- **SPI Slave reads 0x00/0xFF or loses armed MISO slot:** toggle `READY` phase on slave reload (read current level then invert on hot restart) and never use a windowed `cancel_transfer` in `send()` to clear an armed MISO slot.
- **Stream framing corruption or USART RX stall under flow control:** atomically reject TX when remaining space is smaller than the full frame; deduct `last_sent_credit` when enqueuing RX frames; stop pulling wire bytes when USART RX is full and call `signal_peer` when `rxfifo_read()` drains space.
- **Cross-test state pollution in `ctest`:** hidden mutable `static` variable leaked across test cases — move into `vsf_sim_<periph>_t` and verify `init()` zeroes runtime fields.

### L4 Dual-Board Physical Loopback
- **I2C NACK or stuck SDA:** missing external `2.2–4.7 kΩ` pull-ups (internal pull-ups fail at 400 kHz) or swapped SCL/SDA — run `i2c_bus_scan` first.
- **SPI Slave bit/frame slip:** mismatched `CPOL`/`CPHA` (`VSF_SPI_MODE_0..3`), missing common GND, or missing NSS/EXTI handshake before slave TX pre-load.
- **High-baud USART drops bytes (`>= 2 Mbaud`):** enable hardware RTS/CTS flow control or RX DMA circular/ping-pong buffering and verify ISR latency via `vsf-bench-debug live` / `intc`.

---

## Iteration Loop

```
edit .c/.h → L1 (structure + quality + audit + qgate) → L2 (host_sim ctest) → L3 (vsf-bench + debug) → L4 (dual-board)
```

If the same L1/L3 failure persists across 5+ iterations without clear progress, pause and report the exact tool output and blocker to the user.
