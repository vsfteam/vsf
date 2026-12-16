# CMakeLists head

vsf_add_sources(
    vsf_wifi.c
    vsf_wifi_crypto.c
    vsf_wifi_wpa.c
    vsf_wifi_netdrv.c
    chip/rt28xx/vsf_wifi_rt28xx.c
    chip/rt28xx/vsf_wifi_rt2870_firmware.c
    chip/mt76/vsf_wifi_mt76.c
    chip/mt76/vsf_wifi_mt76_eeprom.c
    chip/mt76/vsf_wifi_mt76_firmware.c
    chip/mt76/vsf_wifi_mt76_mac.c
    chip/mt76/vsf_wifi_mt76_mcu.c
    chip/mt76/vsf_wifi_mt76_phy.c
    chip/mt76/vsf_wifi_mt76_usb.c
    chip/aic8800d/vsf_wifi_aic8800d.c
    chip/aic8800d/vsf_wifi_aic8800d_bt_dc.c
    chip/aic8800d/vsf_wifi_aic8800d_firmware_data.c
    chip/aic8800d/vsf_wifi_aic8800d_firmware_sdio.c
    chip/aic8800d/vsf_wifi_aic8800d_firmware_dc.c
    chip/aic8800d/vsf_wifi_aic8800d_sdio.c
)
