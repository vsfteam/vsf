# Reference Implementations (In-Tree Examples)

Inspect the live in-tree drivers below rather than duplicating snippets in docs:

| Track / Layer | Reference Path | What It Demonstrates |
|---|---|---|
| **Track A (`baremetal`)** | `source/hal/driver/Artery/AT32F43X/common/spi/spi.c` | Pure LV0 SPI + `vsf_hw_spi_dma_t` dynamic DMA acquire/release, grouped `irq`/`xfer` sub-structs, zero `vsf_gpio_*` calls |
| **Track A (`baremetal`)** | `source/hal/driver/Artery/AT32F43X/common/i2c/i2c.c` | Master/Slave I2C state machine, DMA + Sr handover ordering, grouped sub-structs |
| **Track A (`baremetal`)** | `source/hal/driver/Artery/AT32F43X/common/dma/dma.c` | `VSF_MREPEAT` `IMP_LV0`, DMAMUX `tblsel`, named bit-shift `#define`s |
| **Track B (`rtos_hosted`)** | `source/hal/driver/Espressif/common/{driver.c,driver.h,device.h}` + `<Chip>/device.h` | Shared family drivers/headers + per-chip config macros (`ESP32`/`ESP32C3`/`ESP32S3`/`ESP32S31`), `xPortInIsrContext()`, `MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`, honest `capability()` |
| **Track C (`host_sim`)** | `source/hal/driver/vsf/simbus/` (`vsf_sim_{spi,i2c,usart,gpio,exti}.c`, `vsf_sim_bus_ipc.c`) | Zero `REIMPLEMENT_TYPE_*`, zero mutable globals, line-rate pacing, slave underrun & fault injection |
| **Common LV1 Wrapper** | `source/hal/driver/common/spi/gpio_cs_spi.{h,c}` (consumer: `board/at_start_f435/vsf_board_test.c`) | Multi-class software GPIO CS (`cs_count`, zero-glitch inactive preload, auto-deassert on `disable`/`cancel`/`fini`, `on_mode_change_fn` pinmux hook) |

For mode bit-mapping to registers (`VSF_*_CFG_REIMPLEMENT_TYPE_MODE = ENABLED`), see `AT32F43X/common/spi/spi.h` and `AT32F43X/common/gpio/gpio.h`.
