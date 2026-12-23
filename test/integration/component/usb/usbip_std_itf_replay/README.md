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
