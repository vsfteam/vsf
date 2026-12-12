# DMA

Template: `template/__series_name_a__/common/dma/dma.{h,c}`, `common/template/vsf_template_dma.h`, `common/dma/dma_template.inc`.
Real references: `Artery/AT32F402_405/common/dma/dma.{h,c}`, `Artery/AT32F43X/common/dma/dma.c` (DMAMUX + segmented transfer), `RaspberryPi/RP2040/dma/dma.c`.

## API Surface (`VSF_DMA_APIS`)

- **Controller**: `init`, `fini`, `get_configuration`, `capability`, `ctrl`
- **Channel allocation**: `channel_acquire` (plus `vsf_hw_dma_channel_acquire_from_all` via `VSF_HW_DMA_MASK`), `channel_release`
- **Channel transfer**: `channel_config`, `channel_get_configuration`, `channel_start`, `channel_cancel`, `channel_get_transferred_count`, `channel_status`
- **Scatter-gather**: `channel_sg_config_desc`, `channel_sg_start` (`VSF_DMA_CHANNEL_SG_ARRAY` / `VSF_DMA_CHANNEL_SG_ITEM`)

## Device Macros (`device.h`)

Both `COUNT` and `MASK` must be defined (even for 1 controller) so `acquire_from_all` iterates all controllers:
```c
#define VSF_HW_DMA_COUNT                2
#define VSF_HW_DMA_MASK                 0x6     // bit1=DMA1, bit2=DMA2 (or 0x1 for 0-based)
#define VSF_HW_DMA_CHANNEL_NUM          7
```
Per-channel IRQ numbers (`VSF_HW_DMA1_CHANNEL0_IRQN` ...) are expanded via `VSF_MREPEAT` in `IMP_LV0`.

## DMAMUX Request Routing & Clock Lifecycle

Chips with DMAMUX (e.g., Artery AT32F402/405/435, STM32G4/H7) decouple DMA channels from fixed peripheral request lines:
1. **`acquire_from_all()` bypasses `vsf_dma_init()`:** `vsf_dma_channel_acquire_from_all()` allocates directly from `channel_acquire()` without calling `vsf_dma_init()`. Therefore `channel_acquire()` **must** self-enable the DMA controller clock and set DMAMUX table selection (e.g. `dma_ptr->reg->muxsel_bit.tblsel = 1;` on AT32); `fini()` must gate off the DMA clock **only when `channel_mask == 0`**.
2. **Polling mode:** allow `channel_config()` with `isr.handler_fn == NULL && prio == vsf_arch_prio_invalid` (disable NVIC/channel IRQ without asserting).
3. Store peripheral DMAMUX request IDs in `device.h` (e.g. `VSF_HW_SPI1_TX_DMA_REQUEST`), never as hardcoded `DMAMUX_DMAREQ_ID_*` literals inside peripheral `.c` files.
4. Peripheral drivers pass `src_request_idx` / `dst_request_idx` in `vsf_dma_channel_cfg_t`; `dma_channel_config()` writes the DMAMUX channel `CxCTRL.REQSEL` field (plus optional `sync_signal` / `sync_reqcnt`).

## Channel Allocation, Sentinel & Exhaustion Contract

- Use `vsf_protect_int()` around `channel_mask` bitmap check-and-set in `channel_acquire` / `channel_release`.
- **C99 zero-init sentinel (`-1`):** peripheral structs instantiated via `IMP_LV0` undergo C99 zero-initialization; explicitly initialize cached channel indices to `-1` (so unacquired channels do not default to `0`) and guard cancel/release with `dma != NULL && channel >= 0`.
- **Exhaustion rule** (see `docs/coding-standards.md` §DMA 缓冲区的缓存一致性): when a peripheral has selected DMA and `channel_acquire` / `acquire_from_all` finds no free channel, return `VSF_ERR_NOT_ENOUGH_RESOURCES` (or `VSF_ERR_NOT_AVAILABLE`) immediately; if `channel_config` / `channel_start` fails, release only the newly acquired channel and leave existing channels intact. **Never silently fall back to FIFO/polling, auto-retry, or fabricate completion callbacks.**
- In `channel_cancel()`, snapshot channel handle state, disable channel + clear pending IRQ, and preserve transferred count (`total_count - remaining`) for `channel_get_transferred_count()`.

## D-Cache Coherence & Alignment

- **Caller vs HAL boundary**: On cached MCUs (e.g., Cortex-M7/M33/Star-MC1/ESP32), the **buffer owner** maintains D-Cache via `vsf_arch_dcache_*` (clean TX before submit; align RX buffer to full cache line, clean+invalidate before submit and invalidate after completion/cancel) or passes non-cached memory aliases. The DMA HAL handles bus reachability, hardware alignment checks (`capability.addr_alignment`, `VSF_HAL_ASSERT`), channel programming, and stop/cancel — it must not re-touch caller cache lines mid-transfer or in ISR.
- **Max transfer count & segmentation**: Hardware `DTCNT` is often 16-bit (`0xFFFF`); reject/assert transfers exceeding `capability().max_transfer_count` or segment cleanly in the ISR by advancing `paddr`/`maddr` by `cur_count << width_shift` whenever `PINCM`/`MINCM` is set (verified by `hal_dma_segmented`).

## Three-Track Notes

| Track | DMA Implementation Model |
|---|---|
| `baremetal` | Direct `DMA_CxCTRL` / `DMAMUX` registers + `VSF_MREPEAT` IRQ handlers + `VSF_HW_DMA_MASK` |
| `rtos_hosted` | ESP-IDF GDMA / SPI-DMA engines require internal DMA-capable DRAM (`MALLOC_CAP_DMA \| MALLOC_CAP_INTERNAL`); reject or bounce PSRAM pointers if HW cannot DMA to SPIRAM |
| `host_sim` | No physical DMA controller; virtual bus transfers run in-memory/IPC without `REIMPLEMENT_TYPE_*` or D-Cache ops |

## Verification

```bash
python scripts/check/structure.py --periph dma --side header <path>/dma.h
python scripts/check/structure.py --periph dma --side source <path>/dma.c
python scripts/check/quality.py <path>/dma.c
```
