# USB-IF Standard Quint Models -> Live ITF Trace Replay over Real USB/IP

This suite pairs clean black-box **USB-IF Official Standard Quint Models** with **real VSF USB/IP device binaries** (`usbip_e2e_harness` + real `vsf_usbd.c` + real `vsf_usbd_CDCACM.c` / `vsf_usbd_UAC.c` / `vsf_usbd_UVC.c` + real `vsf_usbip_dcd.c` + real VSF Kernel, zero mock stubs).

## Components

| Suite | Quint Standard Spec | Device Binary | Real VSF Source Under Test |
|---|---|---|---|
| **USB 2.0 Ch9 Core** | `test/spec/quint/component/usb/device/usb_if_ch9.qnt` | `usbip_std_dev_ch9` | `source/component/usb/device/vsf_usbd.c` |
| **CDC-ACM (CDC 1.2 / PSTN 1.2)** | `test/spec/quint/component/usb/device/class/CDC/usb_if_cdc_acm.qnt` | `usbip_std_dev_cdcacm` | `source/component/usb/device/class/CDC/vsf_usbd_CDCACM.c` |
| **UAC 1.0 (Audio)** | `test/spec/quint/component/usb/device/class/UAC/usb_if_uac.qnt` | `usbip_std_dev_uac` | `source/component/usb/device/class/UAC/vsf_usbd_UAC.c` |
| **UVC 1.1 (Video)** | `test/spec/quint/component/usb/device/class/UVC/usb_if_uvc.qnt` | `usbip_std_dev_uvc` | `source/component/usb/device/class/UVC/vsf_usbd_UVC.c` |

Replay script: `test/spec/scripts/usbd_ch9_cdc_uac_uvc_itf_replay.py`

## Running

```bash
# 1. Build & run standalone CTest suites (Windows Clang or Linux Clang ASan+UBSan+LSan)
cmake -S test/integration/component/usb/usbip_std_itf_replay -B build_std -G Ninja -DCMAKE_C_COMPILER=clang -DVSF_HAL_TEST_SANITIZERS=ON
cmake --build build_std -j 8
ctest --test-dir build_std --output-on-failure

# 2. Replay live `quint run --out-itf` traces over real TCP USB/IP (compliant baseline)
python3 test/spec/scripts/usbd_ch9_cdc_uac_uvc_itf_replay.py --build-dir build_std --traces 5 --max-steps 25 --mode compliant

# 3. Full unrestricted USB-IF compliance audit + isolated crash probes
python3 test/spec/scripts/usbd_ch9_cdc_uac_uvc_itf_replay.py --build-dir build_std --traces 3 --max-steps 25 --mode audit
```

## Real USB-IF Compliance Bugs & Crashes Uncovered on `upstream/master`

| Bug ID | Location | Trigger (Wire SETUP / Quint Trace) | Expected (USB-IF) | Actual (`upstream/master`) |
|---|---|---|---|---|
| `BUG-USBIP-DCD-EP0-OUT-DATA-CRASH` | `vsf_usbip_dcd.c:64,92` -> `vsf_usbd.c:931` | Any Host->Device EP0 OUT control transfer with `wLength > 0` (`SET_LINE_CODING`, `UAC SET_CUR`, `UVC VS_PROBE/COMMIT SET_CUR`, e.g. `uac seed=1 step=5`, `uvc seed=1 step=9`, `cdc seed=2 step=17`) | Receive OUT data stage and ACK status stage | `ep_in[0].ep` is `0x80` (`USB_DIR_IN`); `transfer_done` fires `USB_ON_IN` instead of `USB_ON_OUT` -> `ASSERT FAIL vsf_usbd.c:931: trans != NULL` |
| `BUG-CH9-IFS-OOB-READ` | `vsf_usbd.c:495-498` | `GET_INTERFACE` / `SET_INTERFACE` / `GET_STATUS(IFS)` with `wIndex >= num_of_ifs` (e.g. `ch9 seed=1 step=1`: `0x01, 0x0B, wValue=0, wIndex=5`) | STALL EP0 | Dereferences `config->ifs[5].class_op` **before** bounds check `if (ifs_idx >= config->num_of_ifs)` -> ASan `global-buffer-overflow` READ of size 8 |
| `BUG-CH9-CLEAR-HALT-ASSERT-CRASH` | `vsf_usbd.c:575` | `CLEAR_FEATURE(ENDPOINT_HALT)` on unmapped EP `0x89` or before `SET_CONFIGURATION` (`ch9 seed=1 step=4`: `0x02, 0x01, wValue=0, wIndex=0x89`) | STALL EP0 | `VSF_USB_ASSERT(ifs != NULL)` aborts process |
| `BUG-CH9-GET-STATUS-EP-DIR-IN-REJECT` | `vsf_usbd.c:549-551` | Standard `GET_STATUS(ENDPOINT)` (`0x82, 0x00, wValue=0, wIndex=0/0x81/0x02, wLength=2`) | ACK 2 bytes `[halt, 0]` | Rejects all `USB_RECIP_ENDPOINT` with `USB_DIR_IN` -> STALLs valid `GET_STATUS(ENDPOINT)` |
| `BUG-CH9-GET-STATUS-EP-OUT-DIR` | `vsf_usbd.c:549-565` | `GET_STATUS(ENDPOINT)` with wrong `DIR_OUT` (`ch9 seed=3 step=1`: `0x02, 0x00, wIndex=0x81, wLength=2`) | STALL EP0 | Accepted by `vsf_usbd.c`, triggers EP0 OUT `wLength=2` -> `vsf_usbd.c:931` crash |
| `BUG-CH9-SET-HALT-UNIMPL` | `vsf_usbd.c:585-587` | `SET_FEATURE(ENDPOINT_HALT)` (`0x02, 0x03, wValue=0, wIndex=0x81/0x02`) | ACK & halt EP | Unimplemented; falls through to `return VSF_ERR_FAIL` (STALL) |
| `BUG-CH9-GET-CFG-UNCONFIGURED` | `vsf_usbd.c:444-450` | `GET_CONFIGURATION` (`0x80, 0x08`) in Address state before `SET_CONFIGURATION` (`ch9 seed=1 step=7`) | Return 1 byte `0x00` | Returns `config->configuration_value` (`0x01`) |
| `BUG-CH9-SET-CFG-0-STALLS` | `vsf_usbd.c:452` | `SET_CONFIGURATION(0)` (`0x00, 0x09, wValue=0`, e.g. `ch9 seed=2 step=2`) | Deconfigure to Address state & ACK | `__vk_usbd_get_config(dev, 0) < 0` -> STALLs unless dummy config 0 exists |
| `BUG-CH9-IFS-UNCHECKED` | `vsf_usbd.c:530-542` | `GET_INTERFACE`/`SET_INTERFACE` when unconfigured (`ch9 seed=1 step=5,8`) or invalid `wValue` alt (`uvc seed=1 step=8`: `alt=2`) | STALL EP0 | Accepted (`actual_status=0`) and overwrites `ifs->alternate_setting` |
| `BUG-CDC-UNCONFIGURED-DTR-NULL-DEREF` | `vsf_usbd_CDCACM.c:105-110` -> `vsf_usbd.c:1189` | `SET_CONTROL_LINE_STATE(DTR=1)` before `SET_CONFIGURATION` (`cdc seed=2 step=10`: `0x21, 0x22, wValue=1`) | STALL EP0 | Calls `vk_usbd_cdc_data_connect` with `tx.dev == NULL` -> UBSan null-pointer member access / SEGV |
| `BUG-CDC-DIR-UNCHECKED` | `vsf_usbd_CDCACM.c:81-118` | `SET_LINE_CODING` with `0xA1` (`cdc seed=2 step=6`) or `SET_CONTROL_LINE_STATE` with `0xA1` (`cdc seed=2 step=4`) | STALL EP0 | Direction bit (`USB_DIR_MASK`) not checked -> accepted (`actual_status=0`); `GET_LINE_CODING` with `0x21` triggers EP0 OUT crash |
| `BUG-UAC-UNKNOWN-GET-ASSERT-CRASH` | `vsf_usbd_UAC.c:245-246` | Unsupported UAC1 `GET` request (e.g. `GET_MEM` `0xA1, 0x85` or `0x8F`) | STALL EP0 | `VSF_USB_ASSERT(value != NULL)` aborts process |
| `BUG-UVC-UNKNOWN-GET-ACKS-0B` | `vsf_usbd_UVC.c:222-232` | Unknown UVC `GET` request (`uvc seed=2 step=10`: `0xA1, 0x8F, wValue=0x0100, wIndex=1`) | STALL EP0 | `switch` lacks `default:` -> returns `VSF_ERR_NONE` (0-byte ACK) |
| `BUG-UVC-SIZE4-PTR-CRASH` | `vsf_usbd_UVC.c:235,243` | 4-byte UVC control (`uvc seed=1 step=4`: `0xA1, 0x81, wValue=0x0400, wIndex=0x0200, wLength=4`) | Read scalar 4-byte `cur` | `size < 4` is false for `size == 4`; uses `value->buffer` (`0x12345678`) -> ASan `SEGV` |

## USB-IF Specification Clause & Table Traceability

Every rule, request validation, and invariant in the 4 Quint models is annotated directly with its authoritative USB-IF clause and table:

- **USB 2.0 Ch9 (`usb_if_ch9.qnt`)**: USB 2.0 Spec §9.1.1 (Device States), §9.2.7 (Request Error), §9.3.1 / §9.3.5 (`bmRequestType` / `wLength` truncation), §9.4.1–§9.4.10 (`CLEAR_FEATURE`, `GET_CONFIGURATION`, `GET_DESCRIPTOR`, `GET_INTERFACE`, `GET_STATUS`, `SET_CONFIGURATION`, `SET_DESCRIPTOR`, `SET_FEATURE`, `SET_INTERFACE`), Tables 9-4..9-6, 9-8, 9-10, 9-15, 9-16, Figure 9-6.
- **CDC-ACM (`usb_if_cdc_acm.qnt`)**: USB CDC 1.2 §3.6.2 (Bulk data class) & CDC PSTN 1.2 §5.2, §6.3.10–§6.3.13 Tables 16–19 (CDC 1.1 §6.2.12–§6.2.15): `SET_LINE_CODING` (`0x20`), `GET_LINE_CODING` (`0x21`), `SET_CONTROL_LINE_STATE` (`0x22`), `SEND_BREAK` (`0x23`), plus USB 2.0 §9.3.1 direction checks and §9.4.7 `SET_CONFIGURATION(0)` reset.
- **UAC 1.0 (`usb_if_uac.qnt`)**: USB Audio 1.0 §4.3.2.5 (Feature Unit `bUnitID=2`), §4.5.1–§4.5.2 (`AS` Alt 0/1), §4.6 / §5.3 (Isochronous PCM), §5.2.1 Table 5-1, §5.2.2.4.3.1 Table 5-17 (`CS_MUTE`), §5.2.2.4.3.2 Table 5-18 (`CS_VOLUME`), Appendices A.9 & A.10.2.
- **UVC 1.1 (`usb_if_uvc.qnt`)**: USB Video 1.1 §4.2.1 Table 4-1, §4.2.2.3.4 Table A-13 (`PU_GAIN_CONTROL`), §4.3.1.1 Table 4-47 (`VS_PROBE_CONTROL` / `VS_COMMIT_CONTROL`, 26B UVC 1.0 layout used by `usbip_std_dev_uvc.c` vs 34B UVC 1.1), Appendices A.7 & A.8.

## Golden Reference Oracle Cross-Validation (`nas` Linux 6.18.67 + QEMU)

To validate the Quint models themselves independently of VSF, the live Quint ITF traces (5 traces × 25 steps per suite) were replayed inside an unprivileged QEMU x86_64 VM running Gentoo Linux kernel `6.18.67-gentoo-dist-bin` (`dummy_hcd.ko`, `usbip-vudc.ko`, `libcomposite.ko`, `usb_f_acm.ko`) and QEMU `usb-audio` (`46f4:0002`), where host `nas` (`6.12.74-gentoo-dist`) lacked `dummy_hcd`/`libcomposite`/`sudo`:

| Suite | Independent Oracle | Steps Replayed | Exact Matches | Documented Oracle Quirks / Scope Notes |
|---|---|---:|---:|---|
| **USB 2.0 Ch9** | Linux `6.18.67` `usbip-vudc` + `libcomposite` + `usb_f_acm` | 125 | 122 | 3 diffs (`s5.10`, `s5.24`, `s5.25`) from descriptor layout: `usb_f_acm` only exposes `alt=0` on interface 1, whereas `usbip_std_dev_ch9.c` defines `alt=0,1`. All Ch9 protocol rules matched 100%. |
| **CDC-ACM** | Linux `6.18.67` `usbip-vudc` + `usb_f_acm` + `/dev/ttyGS0` loopback | 125 | 119 | 6 diffs from known Linux `f_acm.c` quirks: (1) `SEND_BREAK` (`0x23`) unimplemented -> `-EOPNOTSUPP` STALL (5 steps); (2) `SET_CONTROL_LINE_STATE` `wValue=0x0004` reserved bit D2 ignored/ACKed by `f_acm.c` whereas PSTN 1.2 Table 18 marks D15..D2 reserved=0 (1 step). Direct `dummy_hcd` `usbdevfs` probe also showed `f_acm.c` truncates `GET_LINE_CODING(wLength=4)` per USB 2.0 §9.3.5 while VSF enforces exact `wLength==7` per PSTN 1.2 Table 17. |
| **UAC 1.0** | QEMU `usb-audio` (`46f4:0002`) over UHCI + Linux `usbdevfs` | 118 (ctrl/`SET_INTERFACE`) | 117 | 7 `iso_out` steps skipped under `usbdevfs` control oracle; 1 diff (`s5.3`) because QEMU `hw/usb/dev-audio.c` preserves `mute=1` across `SET_CONFIGURATION(0)`. QEMU `usb-audio` maps Volume on `CN=1..2` (`min=-32767`, `max=2048`, `res=136`, 8-bit internal quantization) vs `CN=0` (`-6400..0`, `res=256`) in `usbip_std_dev_uac.c`. |
| **UVC 1.1** | Spec + Linux 6.18.67 UAPI `linux/usb/video.h` (live gadget N/A on `nas`) | — | — | `nas` kernels (`6.12.74` / `6.18.67`) disable `CONFIG_USB_CONFIGFS_F_UVC` and `CONFIG_USB_CONFIGFS_F_UAC1`, and QEMU lacks a built-in `usb-video` device. Cross-validated against UVC 1.1 §4.2.1/§4.3.1.1/Appendices A.7–A.8 and `include/uapi/linux/usb/video.h`. |

