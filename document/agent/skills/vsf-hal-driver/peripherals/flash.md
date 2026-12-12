# Flash

Template: `template/__series_name_a__/common/flash/flash.{h,c}`, `common/template/vsf_template_flash.h`, `common/flash/flash_template.inc`.
Real references: `Artery/AT32F402_405/common/flash/flash.{h,c}`, `board/win/vsf_flash_file.c`.

## API Surface (`VSF_FLASH_APIS`)

- **Lifecycle**: `init`, `fini`, `get_configuration`, `enable`, `disable`, `status`, `capability`, `ctrl`
- **IRQ**: `irq_enable`, `irq_disable`, `irq_clear`
- **Operations**: `erase_one_sector`, `erase_multi_sector`, `erase_all`, `write_one_sector`, `write_multi_sector`, `read_one_sector`, `read_multi_sector`

## Alignment, Bounds & Capability

Declare honest geometry in `vsf_flash_capability_t`:
- `base_address`: base physical/virtual offset exposed by this flash instance
- `max_size`: total addressable size in bytes
- `erase_sector_size` / `write_sector_size`: minimum erase/program granularity (note: AT32 sectors can be 1 KiB or 2 KiB depending on flash density; AT32F435 Bank1/Bank2 may differ — derive from `device.h` or hardware registers)
- `none_sector_aligned_write` / `none_sector_aligned_read`: set `1` only if sub-sector/byte-aligned write or XIP/memory-mapped read is genuinely supported.
- **Parameter checks**: assert `offset` and `size` alignment (`!(offset & (sector_size - 1))`) and bounds (`offset + size <= max_size`), returning `VSF_ERR_INVALID_PARAMETER` on out-of-range offsets.

## Dual-Bank, XIP & Partition Safety

1. **XIP / Read-While-Write & Running-Image Protection:**
   - On single-bank MCU internal flash executing in place (XIP), erase/program stalls the CPU or causes bus faults if ISR vectors or flash-driver code live in the same bank being erased.
   - Dual-bank MCUs (e.g., `AT32F435` 4032 KiB Bank1 + Bank2) allow executing from Bank1 while erasing/writing Bank2 — verify bank boundaries and independent Bank2 registers (`unlock2` / `ctrl2` / `sts2` / `addr2` vs `unlock` / `ctrl` / `sts` / `addr`).
   - Protect the active firmware region via board/partition `addr`/`size` bounds rather than weak GCC linker symbol hacks (`_etext` / `_sidata`), unify completion notification (`__vsf_hw_flash_notify`), and name register bit-shifts in `#define`s.
   - On RTOS-hosted XIP flash (e.g., ESP32 SPI Flash via `esp_partition_*` / `esp_flash_*`), the SDK disables cache / suspends the other core around flash writes: **never** call flash erase/write from ISR context, and keep ISR handlers in IRAM if required. Note: negative alignment/bounds checks returning `VSF_ERR_INVALID_PARAMETER` must not assert `VSF_HAL_ASSERT(false)` first.
2. **Partition / Bootloader Safety**:
   - Expose only the safe writable partition/region when wrapping RTOS partition tables or host backing files, or enforce explicit region bounds in board/flash config so tests never overwrite firmware/bootloader sectors.
3. **Unlock / Lock Discipline**:
   - Always unlock immediately before erase/program and re-lock (`oplk = 1`) on completion, error, or `fini()`/`.disable()`.
   - Return `VSF_ERR_BUSY` if `obf` / `is_busy` is already active.

## Three-Track Notes

| Track | Flash Implementation Model |
|---|---|
| `baremetal` | Direct `FLASH` controller unlock/erase/program + IRQ completion (`VSF_FLASH_IRQ_ERASE_MASK` / `WRITE_MASK`); verify dual-bank unlock/status registers |
| `rtos_hosted` | Wrap `esp_partition_erase_range` / `esp_partition_write` / `esp_partition_read`; report synchronous completion or worker-task async completion honestly; disallow ISR calls |
| `host_sim` | File-backed (`vsf_flash_file` / memory mmap) or simulated NOR flash; enforce erase-before-write (`0xFF` bit-AND semantics) and wear/fault injection without `REIMPLEMENT_TYPE_*` |

## Verification

```bash
python scripts/check/structure.py --periph flash --side header <path>/flash.h
python scripts/check/structure.py --periph flash --side source <path>/flash.c
python scripts/check/quality.py <path>/flash.c
```
