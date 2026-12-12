# I2C (Master & Slave)

Template: `template/__series_name_a__/common/i2c/`, `common/template/vsf_template_i2c.h`, `common/i2c/i2c_template.inc`, `common/i2c/i2c_interface.c`, `common/i2c/i2c_common.c`.
Real references: `Artery/AT32F402_405/common/i2c/i2c.{h,c}`, `board/win/vsf_i2c_ft232h.c`.

## Mode & IRQ Contract

- **Role**: `VSF_I2C_MODE_MASTER` / `VSF_I2C_MODE_SLAVE`
- **Speed**: `VSF_I2C_SPEED_STANDARD_MODE` (100 kHz), `VSF_I2C_SPEED_FAST_MODE` (400 kHz), `VSF_I2C_SPEED_FAST_MODE_PLUS` (1 MHz), `VSF_I2C_SPEED_HIGH_SPEED_MODE` (3.4 MHz)
- **Addressing**: `VSF_I2C_ADDR_7_BITS` / `VSF_I2C_ADDR_10_BITS` (`slave_addr` excludes R/W bit)
- **Master IRQ masks**: `MASTER_TX`, `MASTER_RX`, `MASTER_TRANSFER_COMPLETE`, `MASTER_ARBITRATION_LOST`, `MASTER_ADDRESS_NACK`, `MASTER_TX_NACK_DETECT`, `MASTER_START_OR_RESTART_DETECT`, `MASTER_STOP_DETECT`
- **Slave IRQ masks**: `SLAVE_START_OR_RESTART_DETECT`, `SLAVE_STOP_DETECT`, `SLAVE_TX`, `SLAVE_RX`, `SLAVE_TRANSFER_COMPLETE`

## Capability Honesty Rule (`vsf_i2c_capability()`)

Declare only features actually supported by the hardware and implemented by the driver:
- `support_no_start`, `support_no_stop`, `support_restart`: if hardware/SDK always frames transactions with START+STOP (e.g., transaction-based SDK wrappers that cannot keep the bus open between calls), set `support_no_start = 0` / `support_no_stop = 0` and return `VSF_ERR_NOT_SUPPORT` if caller passes a bare continuation command.
- `max_transfer_size` / `min_transfer_size`: report actual hardware limits (e.g. `255` if reload is unimplemented, `0xFFFF` if reload is implemented).
- `irq_mask`: include only masks actually generated (do not claim `MASTER_START_OR_RESTART_DETECT` or `SLAVE_*` if unimplemented).

## Master Open-Transaction Contract

A START / RESTART / STOP condition is generated **only** when the matching bit (`VSF_I2C_CMD_START`, `VSF_I2C_CMD_RESTART`, `VSF_I2C_CMD_STOP`) is set in `cmd`. If neither `STOP` nor `RESTART` is set, leave the bus open for the next request.

## Slave Mode Specification (`VSF_I2C_MODE_SLAVE`)

API surface: `slave_request(i2c_ptr, transmit_or_receive, count, buffer_ptr)`, `slave_fifo_transfer(...)`, `slave_get_transferred_count(...)`.

1. **Address Match & Direction**:
   - In `init()`, program own address (`OADDR1`, 7-bit or 10-bit) from `cfg_ptr->slave_addr` (without shifting in R/W bit unless the vendor register expects bits `[7:1]`).
   - On address match (`ADDRF` / `SLAVE_ADDRESS_ACK`), inspect hardware direction bit (`DIR` / `TRA`):
     - Master writes to slave -> slave receives (`VSF_I2C_IRQ_MASK_SLAVE_RX` / `slave_request(..., false, ...)`).
     - Master reads from slave -> slave transmits (`VSF_I2C_IRQ_MASK_SLAVE_TX` / `slave_request(..., true, ...)`).
   - Clear `ADDRF` only after configuring direction/FIFO so clock stretching holds SCL low safely until software is ready.
2. **Clock Stretching (`STRETCH`)**:
   - Keep clock stretching **enabled** by default (`ctrl1_bit.stretch = 0` on AT32) so the slave can safely service `ADDRF`, `TX` buffer refill, and `RX` drain without byte overrun or underrun.
   - If the peer master or host adapter does not support clock stretching, document the max ISR latency budget or pre-arm `slave_request()` before the master starts polling.
3. **NACK, STOP & Timeout Recovery**:
   - **Slave TX end**: Master sends NACK on the final byte followed by STOP (`STOPF`). Do not treat the expected master NACK at end-of-read as a fatal error — clear `ACKFAILF`, wait/process `STOPF`, report `VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE` + `SLAVE_STOP_DETECT`, and update `slave_get_transferred_count()`.
   - **Bus hang / SCL stuck low**: Hardware timeout (e.g. SMBus/I2C timeout) or software recovery in `fini()`/`disable()` must release SDA/SCL and reset internal state (`cmd = 0`, buffers cleared).
   - **Repeated START**: When master switches Write -> Repeated-START -> Read without STOP, handle the second `ADDRF` cleanly and report `SLAVE_START_OR_RESTART_DETECT`.

## Pin Wiring Verification (Pre-Driver)

Before debugging an I2C driver, verify pull-ups (external `2.2–4.7 kΩ` to 3.3 V; internal ~40 kΩ pull-ups are too weak for 400 kHz) and SCL/SDA order with `i2c_bus_scan` (`vsf_gpio_i2c` bit-bang):
```bash
vsf-bench --pipeline <focused-pipeline> --board <board>   # suite: i2c_bus_scan
```
`i2c_bus_scan` reports `Devices found: N`, automatically retries with swapped SCL/SDA, and restores pins via `vsf_gpio_port_config_pins()`.

## Three-Track Notes

| Track | Key I2C Constraints |
|---|---|
| `baremetal` | Direct `I2C_CTRL1/2` + `EVENT_IRQN` / `ERROR_IRQN`; keep `STRETCH` enabled for slave |
| `rtos_hosted` | ESP-IDF v5.x `i2c_master` / `i2c_slave`: Master API is transaction-oriented (`support_no_stop = 0` unless raw link used); Slave uses ring/FIFO callbacks + `xPortInIsrContext`; negative pin/parameter checks return `VSF_ERR_INVALID_PARAMETER` / `VSF_ERR_NOT_SUPPORT` without preceding `VSF_HAL_ASSERT(false)` |
| `host_sim` | Virtual I2C bus (`vsf_sim_i2c`): simulate ACK/NACK, clock stretching delay, and bus arbitration without `REIMPLEMENT_TYPE_*`; yield via `wait_self` in `VSF_ERR_BUSY` polling loops, atomically reject TX if frame exceeds free stream space, and deduct `last_sent_credit` on RX enqueue |

## Verification

```bash
python scripts/check/structure.py --periph i2c --side header <path>/i2c.h
python scripts/check/structure.py --periph i2c --side source <path>/i2c.c
python scripts/check/quality.py <path>/i2c.c
```
