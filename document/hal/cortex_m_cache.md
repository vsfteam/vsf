# Cortex-M cache geometry and range maintenance

VSF reads the geometry of the selected L1 cache from the System Control Block. Writing 0 to CSSELR selects the data cache. Writing 1 selects the instruction cache. The port issues a data synchronization barrier before reading CCSIDR and restores the data-cache selection after probing the instruction cache.

CCSIDR.LineSize (bits 2:0) encodes the base-2 logarithm of the number of **words** per line, minus two. An Arm word occupies four bytes, so the line size in bytes is `16U << LineSize`. On Cortex-M7, a field value of 1 means eight words or 32 bytes. NumSets (bits 27:13) and Associativity (bits 12:3) each store their count minus one. See Arm's [Cortex-M7 Devices Generic User Guide, Cache Size ID Register, Tables 4.42 and 4.43](https://support.arm.com/documentation/dui0646/latest/Cortex-M7-Peripherals/Processor-features/Cache-Size-ID-Register).

For example, a Cortex-M7 L1 data cache reporting CCSIDR = `0xF00FE019` has 128 sets, four ways and 32 bytes per line, giving **16 KiB**. VSF cleans a 4 KiB range by address. A clean or a clean-and-invalidate request of at least 16 KiB selects the whole-cache operation. Invalidate-only requests use per-line maintenance even for large ranges to preserve dirty data outside the requested lines.

Both the data-cache and instruction-cache paths use the decoded line size when stepping through addresses. An implementation configured with only an instruction cache still builds the shared range helper. See the [Cortex-M implementation](../../source/hal/arch/arm/cortex-m/cortex_m_generic.c).
