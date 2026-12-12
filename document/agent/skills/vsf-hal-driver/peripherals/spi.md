# SPI (Master & Slave)

Template: `template/__series_name_a__/common/spi/`, `common/template/vsf_template_spi.h`, `common/spi/spi_template.inc`, `common/spi/spi_interface.c`, `common/spi/spi_common.c`.
Real references: `Artery/AT32F402_405/common/spi/spi.{h,c}`, `Artery/AT32F43X/common/spi/spi.{h,c}`, `Espressif/common/spi/spi.c`, `board/win/vsf_spi_ft232h.c`.

## Mode & IRQ Contract

- **Direction**: `VSF_SPI_MASTER` / `VSF_SPI_SLAVE`
- **Clock polarity/phase**: `VSF_SPI_MODE_0..3` (and optional `VSF_SPI_CPOL_*` / `VSF_SPI_CPHA_*`)
- **Bit order & data size**: `VSF_SPI_MSB_FIRST` / `VSF_SPI_LSB_FIRST`, `VSF_SPI_DATASIZE_8` / `16` / `32` (buffer element size: 4–8 bits = 1 B, 9–16 bits = 2 B, 17–32 bits = 4 B)
- **CS mode**: `VSF_SPI_CS_SOFTWARE_MODE` / `VSF_SPI_CS_HARDWARE_MODE`
- **IRQ masks**: `VSF_SPI_IRQ_MASK_TX`, `VSF_SPI_IRQ_MASK_RX`, `VSF_SPI_IRQ_MASK_TX_CPL`, `VSF_SPI_IRQ_MASK_RX_CPL` (`VSF_SPI_IRQ_MASK_CPL` alias), `VSF_SPI_IRQ_MASK_RX_OVERFLOW_ERR`, optional `CRC_ERR` / `FRAME_ERR`.

## Capability Honesty Rule (`vsf_spi_capability()`)

Never advertise unsupported hardware capabilities:
- `support_hardware_cs` / `support_software_cs` / `cs_count`: e.g., if hardware CS only works in single-NSS mode or is unsupported in Master, declare exact `cs_count` and flags honestly.
- `max_clock_hz` / `min_clock_hz`: compute from actual bus clock and divider limits (e.g., `PCLK / 2` to `PCLK / 1024`).
- `irq_mask`: include only interrupt masks actually wired and emitted by the driver.
- If `VSF_SPI_SLAVE` or 16/32-bit frames are not supported by the underlying track/controller, reject at `init()` with `VSF_ERR_NOT_SUPPORT` (with `VSF_HAL_ASSERT(0)`) instead of silently falling back or succeeding.

## Slave Mode Specification (`VSF_SPI_SLAVE`)

SPI Slave does not generate SCK — timing, pre-loading, and NSS framing are critical for cross-chip links (e.g. T2/T3/T4/T5 `ESP32 ↔ AT32F435`):

1. **Frame-Start TX Pre-Load Timing**:
   - The slave **must** load the first TX word into the TX FIFO / DMA channel **before** the master asserts NSS and toggles the first SCK edge.
   - In `request_transfer()`, arm **RX DMA before TX DMA** (or enable SPI only after both DMA channels are started), then assert the optional out-of-band `IRQ` / `READY` GPIO line to notify the master that the slave buffer is armed.
   - If the master clocks before the slave writes TX, hardware shifts out stale/0x00/0xFF data (**slave TX underrun**).
2. **NSS / CS Frame Synchronization**:
   - In `VSF_SPI_SLAVE`, `VSF_SPI_CS_HARDWARE_MODE` routes the physical NSS pin to gate the shift register (`swcsen = 0`). Software CS (`VSF_SPI_CS_SOFTWARE_MODE` with internal NSS low `swcsen = 1, swcsil = 0`) is only valid for dedicated point-to-point links without frame boundary reset.
   - **Never** leave slave RX/TX FIFO dirty across frames: reset/drain residual FIFO or re-sync on NSS rising edge (`EXTI` / hardware NSS pulse) when a short frame or master abort occurs.
3. **DMA Alignment & TX-Only / RX-Only Dummy Buffers**:
   - Full-duplex SPI hardware clocks TX and RX simultaneously:
     - RX-only (`out_buffer_ptr == NULL`): feed a constant dummy word (e.g., `0xFF` or `0x00` in `dummy_tx_buffer[4]`) with `VSF_DMA_SRC_ADDR_NO_CHANGE` so clock/RX keeps advancing.
     - TX-only (`in_buffer_ptr == NULL`): drain RX into a scratch `dummy_rx_buffer[4]` with `VSF_DMA_DST_ADDR_NO_CHANGE` to prevent `RX_OVERFLOW_ERR` (`ROERR`).
   - Verify buffer address & length alignment for 16-bit / 32-bit `DATASIZE` (`VSF_HAL_ASSERT` on unaligned buffers) and ESP32 4-byte DMA word alignment (`MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL`).
4. **Master/Slave `cancel_transfer()` & `get_transferred_count()`**:
   - `cancel_transfer()` is synchronous: disable peripheral/DMA requests, stop DMA channels, release acquired DMA channels, record transferred count before clearing state, and return `VSF_ERR_NONE` **without** firing a completion callback.

## Three-Track Notes

| Track | Key SPI Constraints |
|---|---|
| `baremetal` | Direct `SPI_CTRL1/2` + `DMAMUX` (`VSF_HW_SPI<N>_TX/RX_DMA_REQUEST`); caller owns D-Cache coherence on DMA buffers; initialize `tx_dma_ch = -1, rx_dma_ch = -1` in `IMP_LV0` and guard `dma != NULL && ch >= 0` |
| `rtos_hosted` | ESP-IDF `spi_master` / `spi_slave`: DMA buffers must be in internal DRAM (`MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`), 4-byte aligned; keep async worker at `BASE_PRIORITY` (higher priority preempts `request_transfer()` before `EXPECT_BUSY(1)`); `spi_slave_transmit()` / queued transactions complete in task/ISR callback via `xPortInIsrContext`; return `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT` on negative checks without `VSF_HAL_ASSERT(false)` |
| `host_sim` | Virtual wire (`vsf_sim_spi`): enforce line-rate pacing from `clock_hz`, detect/inject **slave TX underrun** when master clocks before slave calls `request_transfer`, zero `REIMPLEMENT_TYPE_*`. For cross-process async SPI, toggle `READY` phase on slave reload (on hot restart, read current level first then invert) and **never** use a windowed `cancel_transfer()` inside `send()` to clear an already-armed MISO slot |

## Verification

```bash
python scripts/check/structure.py --periph spi --side header <path>/spi.h
python scripts/check/structure.py --periph spi --side source <path>/spi.c
python scripts/check/quality.py <path>/spi.c
```
