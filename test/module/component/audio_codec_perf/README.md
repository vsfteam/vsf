# Audio Codec Performance Benchmark Suites

Self-contained `vsf_test` performance suites measuring per-frame encode/decode CPU cycles, microseconds, MCPS, CPU %, RTF, frame size, bitrate, SNR, and codec state footprint across audio codecs.

## Suites

| Suite | File | Guard | Modes |
| --- | --- | --- | --- |
| `audio.perf.adpcm` | `vsf_test_audio_adpcm.c` | always enabled | IMA-ADPCM 48 kHz mono & stereo (10 ms) |
| `audio.perf.sbc` | `vsf_test_audio_sbc.c` | `VSF_TEST_AUDIO_HAS_SBC` | SBC A2DP 48 kHz joint-stereo (16 blk, 8 sb, bp 53) & mSBC 16 kHz mono (15 blk, 8 sb, bp 26) via bluedroid |
| `audio.perf.lc3` | `vsf_test_audio_lc3.c` | `VSF_TEST_AUDIO_HAS_LC3` | LC3 48 kHz mono (10 ms, 7.5 ms, 5 ms, 2.5 ms) via `lc3-google` |
| `audio.perf.opus` | `vsf_test_audio_opus.c` | `VSF_TEST_AUDIO_HAS_OPUS` | Opus CELT 48 kHz mono (2.5/5/10/20 ms) + stereo (10 ms) & SILK 16 kHz mono (20 ms) via `<opus.h>` |
| `audio.perf.minimp3` | `vsf_test_audio_minimp3.c` | `VSF_TEST_AUDIO_HAS_MINIMP3` | MP3 48 kHz mono 64 kbps decode (embedded 576 B 3-frame stream) via `minimp3.h` |
| `audio.perf.dr_flac` | `vsf_test_audio_dr_flac.c` | `VSF_TEST_AUDIO_HAS_DR_FLAC` | FLAC 48 kHz mono S16 decode (embedded 434 B 1-frame stream) via `dr_flac.h` |

### Skipped Codecs

- **`stb_vorbis.c`**: Skipped cleanly because Ogg/Vorbis requires an Ogg container framing plus ~3–5 KB of Vorbis identification/comment/setup codebook headers just to decode a single frame, which cannot be cleanly embedded as a compact `< 1.5 KB` single-frame test bitstream.

## Runtime KV Parameters

Pass KV arguments via `--run "*" frames=100 warmup=5 cpu_mhz=0` (or `cpu_mhz=168` on targets without hardware TSC calibration):

- `frames=<N>`: measured frames per case (default `100`, range `1..10000`).
- `warmup=<W>`: unmeasured warmup frames (default `5`, range `0..1000`).
- `cpu_mhz=<M>`: CPU clock in MHz for `us_avg`, `mcps_x100`, `cpu_pct_x10`, `rtf_x100` (default `0`, auto-calibrated on x86 host).

## Host Standalone Build

```bash
cmake -S test/module/component/audio_codec_perf -B build_audio_perf -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DVSF_AUDIO_BTSTACK_3RD_PARTY_DIR=/path/to/btstack/raw/3rd-party
cmake --build build_audio_perf
./build_audio_perf/test_audio_codec_perf_host --run "*"
```

Optional CMake cache overrides: `VSF_AUDIO_SBC_DIR`, `VSF_AUDIO_LC3_DIR`, `VSF_AUDIO_OPUS_INCLUDE_DIR` + `VSF_AUDIO_OPUS_LIBRARY`, `VSF_AUDIO_MINIMP3_DIR`, `VSF_AUDIO_DR_FLAC_DIR`.
