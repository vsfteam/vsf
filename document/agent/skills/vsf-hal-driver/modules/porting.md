# Porting Across Three Tracks — Step-by-Step Ladders

Pick the ladder that matches your target track (`baremetal`, `rtos_hosted`, or `host_sim`), then converge on L4 dual-board verification when integrating multi-chip topologies.

---

## Track A (`baremetal`) — 6-Rung Hardware Ladder

| Rung | Goal | Verify |
|---|---|---|
| **R0** | Vendor UART echo on wired pins | Host byte echoes within ~100 ms |
| **R1** | VSF skeleton compiles (`scaffold/chip.py`, `macros.py`, `vsf_driver_init()` clock tree) | `cmake --build` passes; `printf` after `vsf_driver_init()` prints |
| **R2** | `vsf-test` shell over serial (`VSF_USE_TEST = ENABLED`) | `vsf-test scene --list` responds with prompt |
| **R2.5** | Physical pin & I2C pull-up check | `gpio_io_check` & `i2c_bus_scan` pass |
| **R3a/b** | First UART & GPIO drivers (`scaffold/peripheral.py` + `IMP_LV0` + pinmux in `vsf_board.c`) | L1 static checks (`--arch-type baremetal`) + focused `usart_baud` / `gpio_toggle` |
| **R4** | System clock & systimer verified end-to-end | Logic analyzer / scope edge interval within ±5% |
| **R5** | Remaining peripherals (`dma` w/ DMAMUX, `exti`, `spi` M/S, `i2c` M/S, `flash`, `usb`) | L1 static checks + focused `vsf-bench` per peripheral -> full `vsf-test` |

For detailed baremetal scaffold usage & board bring-up pitfalls:
1. `scripts/scaffold/chip.py --driver-dir source/hal/driver --config chip.yaml`
2. `scripts/scaffold/macros.py --in-place source/hal/driver/<Vendor>/<Chip>/device.h instances.yaml`
3. `scripts/scaffold/peripheral.py --driver-dir source/hal/driver --chip <Vendor>/<Chip> --periph <name>`
4. Add pinmux in `vsf_board.c` via `vsf_gpio_port_config_pins()` (never inside driver `.c`), and call `VSF_STREAM_INIT` on the debug stream in `vsf_board_init()`.
5. Baremetal OS/board config: single-thread baremetal targets should set `VSF_OS_CFG_MAIN_MODE_IDLE` (an undefined `BAREMETAL` token degrades to `NONE`); keep `compiler.h` out of `vsf_board_cfg.h` to avoid recursive `vsf_hal_cfg.h` inclusion.
6. Flashing & clock-switch safety (e.g., AT-Link-EZ FW 2.3.5): if `pyocd` hangs on reset, use OpenOCD 0.12.0 + Jim Tcl binary `seek`/`tell` size detection and work-area CRC verify; wait `USART->sts_bit.tdc` before changing system/PLL frequencies.
7. Enable `#define VSF_HAL_USE_<PERIPH> ENABLED` via `scripts/util/enable.py`.
8. Run L1 checks (`skeleton.py`, `structure.py`, `quality.py`, `audit.py`, `qgate style autofix`).

---

## Track B (`rtos_hosted`) — SDK Wrapper Ladder (e.g., ESP32 ESP-IDF)

1. **R-B0 — RTOS base, SMP `arch/rtos` & CMake:**
   - Verify vendor SDK hello-world + FreeRTOS tick, `VSF_ARCH_FREERTOS_CFG_IS_IN_ISR = xPortInIsrContext`, and `VSF_ARCH_STACK_ALIGN_BIT` in `device.h`.
   - On Xtensa FreeRTOS (`StackType_t = uint8_t`), `xTaskCreatePinnedToCore` stack depth is in **bytes** (not 32-bit words).
   - `vsf_os.c` calls FreeRTOS APIs inside `vsf_disable_interrupt()` during init — never call SMP `portENTER_CRITICAL` during init (use an init flag + per-core virtual interrupt state); prefer `xSemaphoreCreateBinary` + `FromISR` over `xTimerPendFunctionCallFromISR`, and track IRQ stacks per `core_id` with fallback to plain `*FromISR()` when a native SDK ISR enters with `irq[core].pos < 0`.
   - For ESP-IDF v5.4.5 CMake, add `PRIVATE -Wno-comment` (for VSF upstream line-continuation comments) and expose FreeRTOS headers via `idf_component_get_property(... ORIG_INCLUDE_PATH)`.
2. **R-B1 — Debug stream & `vsf-test` shell:**
   - Wire `uart` debug stream and verify `vsf-test scene --list` over host serial.
   - Respect `DEBUG_STREAM` mutual exclusion, guard `uintalu_t` redefinition, and preserve template macro/include ordering (`debug_stream_tx_blocked.inc`, `REIMPLEMENT_MODE_TO_DATA_BITS`, `REIMPLEMENT_API_GET_CONFIGURATION`).
3. **R-B2 — Pin & pull-up sanity:** Run `gpio_io_check` / `i2c_bus_scan` before wrapping SPI/I2C SDKs.
4. **R-B3 — Peripheral wrapper per module (`gpio`, `exti`, `usart`, `spi`, `i2c`, `flash`):**
   - Wrap vendor SDK (`driver/spi_master.h`, `driver/spi_slave.h`, `driver/i2c_master.h`, `driver/uart.h`, `esp_partition_*`).
   - Do **not** call `NVIC_*` or `RCC->` / `CRM->`.
   - Use `xPortInIsrContext()` + `*FromISR()` inside SDK callbacks.
   - Allocate DMA bounce/descriptors with `heap_caps_malloc(..., MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)`.
   - Report honest `capability()` limits (e.g., `support_no_start = 0` / `support_no_stop = 0` when SDK frames transactions).
   - Negative parameter/pin/alignment guards returning `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT` must **not** call `VSF_HAL_ASSERT(false)` first.
   - ESP32 UART/BTstack: flush RX glitch (`uart_flush_input()` + `xQueueReset(evt_queue)`) after `uart_set_pin()` or loopback toggle; skip full `0x04` Event payload in H4 loopback; wait for `HCI_STATE_OFF` on `hci_close()` and clear `packet_handler` in `close()`.
5. **Verify:** Run L1 static checks with `--arch-type rtos_hosted`, `qgate style autofix`, then L3 focused `vsf-bench` -> `vsf-test`.

---

## Track C (`host_sim`) — PC Virtual Bus HAL Ladder (L2 First)

1. **R-C0 — IPC transport, process isolation & Windows `-O0` build:**
   - Reuse `vsf_private/component/simulation/dcsim/` or named-pipe/socket transport (`docs/adr/0081-dual-process-mcu-simulation.md`).
   - Child-side IPC open must include a short retry loop; `VSF_ERR_BUSY` polling loops must call `wait_self` so the peer process is not starved. On Windows with `-O0`, match `get_unaligned_le16/32` to UCRT `uint_fast*_t` prototypes.
2. **R-C1 — Standard VSF template wrapper (`vsf_sim_<periph>.{h,c}`):**
   - Include `vsf_template_<periph>.h` directly with **zero `REIMPLEMENT_TYPE_*` macros** (`vsf_template.h` does not directly include `vsf_template_exti.h`; keep `#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__)` outside the header include guard in `VSF_DRIVER_HEADER` wrappers).
   - Instantiate either via static `VSF_<PERIPH>_CFG_IMP_LV0` + `VSF_MCONNECT`, or via dynamic multi-instance `vsf_sim_<periph>_t` + `vsf_<periph>_op_t` vtable (`VSF_<PERIPH>_APIS(vsf_sim_<periph>)`).
   - Keep **zero mutable global or function-static variables** — all state resides in `vsf_sim_<periph>_t`.
3. **R-C2 — Line-rate pacing & fault injection:**
   - Compute simulated wire duration from `cfg_ptr->clock_hz` / `baudrate` and frame byte count.
   - Model SPI Slave TX pre-load check (detect/inject underrun if master clocks before slave arms), I2C ACK/NACK & clock stretching, UART baudrate drop/noise.
4. **Verify:** Run L1 static checks with `--arch-type host_sim` + `qgate style autofix`, then L2 `ctest` across T1–T5 dual-process topologies.

---

## Convergence — L4 Dual-Board Cross-Validation

Once Track A (`AT32F435`) and Track B (`ESP32`) pass L3 single-board `vsf-test`, compile the L2-verified topology code with **zero business-logic changes** onto both boards and run L4 `--board A --board B` `vsf-bench` regression (see [verification](verification.md)).

---

## New-Chip Porting P0 Verification Checklist

Complete every applicable P0 gate below before declaring a new chip or architecture port ready:

| # | Gate / Domain | Upstream Suite / Tool | Pass Criterion |
|---|---|---|---|
| 1 | Completeness & `required_instances` | `vt_spec_verify.py` | Required HAL spec suites & chip instances pass; only whitelisted skips |
| 2 | Startup & memory layout | `arch_startup_layout` | Vector table, `.data`/`.bss`/stack/heap placement & alignment clean |
| 3 | Systimer 32-bit wrap & frequency | `arch_spec#8`, `arch_systimer_freq` | 32-bit counter wrap + wall-clock frequency within tolerance |
| 4 | Arch IRQ/SWI & RTOS hosted | `arch_preempt` (baremetal) / `arch_rtos_freertos` (`rtos_hosted`) | Priority preemption order & ISR/RTOS context switching verified |
| 5 | Kernel concurrency & timer stress | `kernel_stress` | Multi-EDA queue, mutex/sem, and callback timer stress leak-free |
| 6 | DMA >65535 segmented increment | `hal_dma_segmented` | Multi-segment DMA advances `paddr`/`maddr` accurately for `PINCM`/`MINCM` |
| 7 | Dual-core shared memory & mailbox | `hal_multicore_shm` (when multicore) | Cache-line-aligned ring/mailbox handshake passes across cores |
| 8 | HAL Quint spec + `vt seq` + dual-board | `test/spec/quint/hal/`, `vt seq`, `test/integration/hal/scenarios/*.yml` | Spec models, interactive sequences, and normal + `--swap-roles` loopback pass |
| 9 | WDT & hard-reset cross-boot recovery | `vt_reset_verify.py` | Reset reason persisted across WDT/hard reset and runner recovers cleanly |
| 10 | Resource baseline & soak | `resource_soak` | Heap, stack high-water mark, and long-run stability show zero drift |
| 11 | Protocol stacks (when applicable) | `test/integration/component/{btstack,usb}/` | BTstack BR/EDR + BLE throughput/latency & USB device/host pass |
