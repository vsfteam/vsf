# USB (DWCOTG USBD / USBH IP Wrapper)

Template: `common/template/vsf_template_usb.h` (note: USB uses `i_usb_dc_ip_t` / `i_usb_hc_ip_t` IP interfaces rather than `*_template.inc`).
Real reference: `Artery/AT32F43X/common/usb/` (`usb.h`, `usb.c`, `usb_lv0.c`, `usb_common.c`, `dc/usbd.{h,c}`, `hc/usbh.{h,c}`).

## Architecture: IP-Block Wrapper (`USB_OTG` + `vk_dwcotg_*`)

VSF USB splits controller glue from the shared DWCOTG core (`component/usb/driver/otg/dwcotg/`):
1. **`device.h`**: Defines `VSF_HW_USB_OTG_COUNT` / `VSF_HW_USB_OTG_MASK`, `USB_DWCOTG_MAX_EP_NUM`, and `VSF_HW_USB_OTG<N>_CONFIG`:
   - `reg`, `irq`, `en` (clock gate), `phyclk`, `phyclk_freq_required`
   - `dc_ep_num` (e.g., `8 << 1`), `hc_ep_num`
   - `vk_dwcotg_hw_info_t` fields: `buffer_word_size` (FIFO RAM in 32-bit words, e.g., `320` for OTGFS1, `1008` for OTGHS), `speed` (`USB_SPEED_FULL` / `USB_SPEED_HIGH`), `dma_en`, `ulpi_en`, `utmi_en`, `vbus_en`.
2. **`usb.h`**: Declares `vsf_hw_usb_const_t` (embedding `implement(vk_dwcotg_hw_info_t)`), `vsf_hw_usb_t`, and `VSF_MREPEAT(VSF_HW_USB_OTG_COUNT, USB_OTG_DEF, NULL)` exporting `USB_OTG<N>_IP`, `VSF_USB_DC<N>_IP`, `VSF_USB_HC<N>_IP`.
3. **`usb_lv0.c`**: Expands `USB_OTG_IMPLEMENT` via `VSF_MREPEAT` to instantiate `vsf_hw_usb_t USB_OTG<N>_IP` and `VSF_CAL_ISR(VSF_HW_USB_OTG<N>_IRQHandler)` forwarding to `usb->callback.irqhandler(usb->callback.param)`.
4. **`usb.c`**: Expands `__USB_OTG_HC_IP_BODY` and `__USB_OTG_DC_IP_BODY` plus `i_usb_hc_ip_t` / `i_usb_dc_ip_t` vtables.
5. **`usb_common.c`**: Shared `__vsf_hw_usb_init()` — enables USB PHY/controller clock, verifies `48 MHz` (FS) or `12/24 MHz` (HS) PHY clock lock, sets `usb->callback`, configures `NVIC_SetPriority` / `NVIC_ClearPendingIRQ` / `NVIC_EnableIRQ`.
6. **`dc/usbd.c` & `hc/usbh.c`**: Implement `vsf_hw_usbd_{init,fini,get_info,connect,disconnect,irq}` and `vsf_hw_usbh_{init,get_info,irq}`, populating `vk_dwcotg_dc_ip_info_t` / `vk_dwcotg_hc_ip_info_t`.

## Common Pitfalls

- **Guard macros**: USB IP drivers are gated by `VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_DWCOTG == ENABLED` and/or `VSF_USE_USB_HOST == ENABLED && VSF_USBH_USE_HCD_DWCOTG == ENABLED`, not `VSF_HAL_USE_USB`.
- **PHY clock accuracy**: OTGFS requires exact 48 MHz (`phyclk_freq_required`). Wrong PLL/USB divider causes silent failure to enumerate on host.
- **Internal DMA & D-Cache**: When `dma_en == true` (e.g., OTGHS), DWCOTG DMA accesses endpoint buffers directly — ensure `vsf_arch_dcache_*` or non-cached RAM alignment matches `vsf_dwcotg` requirements.
- **ISO / UAC + HID concurrency**: Audio isochronous endpoints + HID interrupt endpoints require sufficient `buffer_word_size` TX/RX FIFO allocation; verify FIFO sum never exceeds controller hardware FIFO RAM.

## Three-Track Notes

| Track | USB Implementation Model |
|---|---|
| `baremetal` | DWCOTG / vendor IP wrapper (`usb_lv0.c` + `dc/usbd.c` + `hc/usbh.c`) + `NVIC` + PHY clock |
| `rtos_hosted` | Vendor USB-OTG/TinyUSB/ESP-IDF PHY init (if MCU has USB-OTG); ESP32 classic lacks USB-OTG hardware (ESP32-S2/S3 have DWCOTG) |
| `host_sim` | Virtual USB or WinUSB/libusb/distbus proxy (`vsf_hal_distbus_usbd`/`usbh`); no DWCOTG MMIO registers |

## Verification

```bash
python scripts/check/structure.py --periph usb --side header <path>/usb.h
python scripts/check/structure.py --periph usb --side source <path>/usb.c
python scripts/check/quality.py <path>/usb_common.c <path>/dc/usbd.c <path>/hc/usbh.c
```
