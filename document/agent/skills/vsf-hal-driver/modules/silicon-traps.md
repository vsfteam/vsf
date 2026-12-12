# Silicon & SDK Traps (Cross-Peripheral)

- **AT32F435 USART `IDLEF` & clock switch:** `USART_STS.IDLEF` resets to `0`; compute `is_rx_busy = rx_dma.is_busy || !!(sts & RDBF)`. Wait `USART->sts_bit.tdc` before changing PLL/APB dividers.
- **AT32 DMA >65535 segmented transfer:** hardware `DTCNT` is 16-bit (`0xFFFF`); when splitting transfers > 65535 elements across segments in the DMA ISR, `paddr`/`maddr` **must** be advanced by `cur_count << width_shift` whenever `PINCM`/`MINCM` is set (caught by `hal_dma_segmented`).
- **AT32F435 Dual-bank Flash RWW & cleanup rule:** Bank 2 uses independent `unlock2/ctrl2/sts2/addr2` registers. Do **not** use weak GCC linker symbol hacks (`_etext`/`_sidata`); protect firmware regions via board/partition `addr`/`size` config, unify completion notification into one helper (`__vsf_hw_flash_notify`), and wrap register magic shifts in named `#define` macros.
- **AT32F435 I2C Sr & DMA:** drain `RDBF` before `ADDRF` handover; release DMA channels in `fini()`/`init()` with `channel = -1` guard.
- **SPI software CS principle:** LV0 SPI driver exposes **only** hardware capability (`swcsil = 1` in AT32 Master SW-CS to prevent `MMERR`); software GPIO CS belongs exclusively in the upper wrapper `common/spi/gpio_cs_spi.{h,c}` (incl. Slave AF / `fini` pull-up via `on_mode_change_fn`) and must **never** be baked into a chip LV0 driver.
- **ESP-IDF v6.1 SPI worker priority race:** creating the SPI async worker task at `BASE_PRIORITY + 1` synchronously preempts `vsf_spi_request_transfer()` before `EXPECT_BUSY(1)` at 1 MHz; keep the worker at `BASE_PRIORITY` (`tskIDLE_PRIORITY + VSF_ARCH_RTOS_CFG_BASE_PRIORITY`).
- **ESP32 UART glitch:** `uart_set_pin()` / loopback toggles latch a `0x00` byte in RX FIFO — call `uart_flush_input()` + `xQueueReset(evt_queue)` after switching.
- **ESP32 SPI/I2C DMA & framing:** DMA requires `MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL` (no PSRAM/rodata); `i2c_master` frames START+STOP, so declare `support_no_start = 0, support_no_stop = 0`.
- **ESP32 FreeRTOS SMP:** Xtensa `StackType_t` is `uint8_t` (stack sizes are bytes); do not call `portENTER_CRITICAL` during `vsf_disable_interrupt()` at early boot; avoid `xTimerPendFunctionCallFromISR` under IRQ bursts.
- **Cortex-M7 / M33 / Star-MC1 D-Cache:** caller owns `vsf_arch_dcache_*` clean/invalidate or non-cached aliases; LV0 drivers never re-flush caller cache lines in ISR/cancel.
- **ADC / PWM:** follow `common/template/vsf_template_{adc,pwm}.h`; verify channel mask bounds, single-shot vs continuous IRQ masks, and honest `capability()`.
