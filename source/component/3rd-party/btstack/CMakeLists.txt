if(NOT VSF_BTSTACK_PATH)
    set(VSF_BTSTACK_PATH ${VSF_SRC_PATH}/component/3rd-party/btstack/raw)
endif()

vsf_add_include_directories(
    ${CMAKE_CURRENT_LIST_DIR}/port
    ${VSF_BTSTACK_PATH}/platform/posix
    ${VSF_BTSTACK_PATH}/src
    ${VSF_BTSTACK_PATH}/chipset
    ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/include
    ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/include
    ${VSF_BTSTACK_PATH}/3rd-party/yxml
)
if(VSF_BTSTACK_CONFIG_PATH)
    message(STATUS "VSF_BTSTACK_CONFIG_PATH: ${VSF_BTSTACK_CONFIG_PATH}")
    vsf_add_include_directories(
        ${VSF_BTSTACK_CONFIG_PATH}
    )
endif()
#vsf_add_compile_definitions(
#)

if(VSF_BTSTACK_USE_BCM20702)
    if(NOT DEFINED VSF_BTSTACK_USE_BCM20702_FW)
        set(VSF_BTSTACK_USE_BCM20702_FW 1)
    endif()
    if(NOT DEFINED VSF_BTSTACK_USE_HCI_H2)
        set(VSF_BTSTACK_USE_HCI_H2 1)
    endif()
    if(NOT DEFINED VSF_BTSTACK_USE_HCI_H4)
        set(VSF_BTSTACK_USE_HCI_H4 1)
    endif()
    if(NOT DEFINED VSF_BTSTACK_USE_BCM)
        set(VSF_BTSTACK_USE_BCM 1)
    endif()
    if(NOT DEFINED VSF_BTSTACK_USE_BCM_DOWNLOAD_FIRMWARE)
        set(VSF_BTSTACK_USE_BCM_DOWNLOAD_FIRMWARE 1)
    endif()
endif()

if(VSF_BTSTACK_USE_BCM20702_FW)
    vsf_add_sources(
        firmware/bcm/bcm20702/bt_firmware_image.c
    )
endif()

if(VSF_BTSTACK_USE_HCI_H2)
    vsf_add_sources(
        port/hci_transport_h2_vsf.c
    )
endif()

if(VSF_BTSTACK_USE_HCI_H4)
    vsf_add_sources(
        port/hci_transport_h4_vsf.c
    )
endif()

if(VSF_BTSTACK_USE_ESP32_VHCI)
    vsf_add_sources(
        port/hci_transport_esp32_vhci.c
    )
endif()

if(VSF_BTSTACK_USE_BCM)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/chipset/bcm/btstack_chipset_bcm.c
    )
endif()

if(VSF_BTSTACK_USE_BCM_DOWNLOAD_FIRMWARE)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/chipset/bcm/btstack_chipset_bcm_download_firmware.c
    )
endif()

if(VSF_BTSTACK_USE_CSR)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/chipset/csr/btstack_chipset_csr.c
    )
endif()

if(VSF_BTSTACK_USE_REALTEK)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/chipset/realtek/btstack_chipset_realtek.c
    )
endif()

if(VSF_BTSTACK_USE_LINKKEY_MEMORY)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/classic/btstack_link_key_db_memory.c
    )
endif()

if(NOT DEFINED VSF_BTSTACK_USE_HID_DEVICE OR VSF_BTSTACK_USE_HID_DEVICE)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/classic/hid_device.c
    )
endif()

if(NOT DEFINED VSF_BTSTACK_USE_HID_PARSER OR VSF_BTSTACK_USE_HID_PARSER)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/btstack_hid_parser.c
    )
endif()

if(VSF_BTSTACK_USE_SDP_CLIENT)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/classic/sdp_client.c
    )
endif()

if(VSF_BTSTACK_USE_CRYPTO)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/btstack_crypto.c
    )
endif()

if(VSF_BTSTACK_USE_HID)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/btstack_hid.c
    )
endif()

if(VSF_BTSTACK_USE_HCI_EVENT)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/hci_event.c
    )
endif()

if(VSF_BTSTACK_USE_HCI_EVENT_BUILDER)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/hci_event_builder.c
    )
endif()

if(VSF_BTSTACK_USE_HCI_TRANSPORT_H4)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/hci_transport_h4.c
    )
endif()

if(VSF_BTSTACK_USE_BLE)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/ble/att_dispatch.c
        ${VSF_BTSTACK_PATH}/src/ble/gatt_client.c
        ${VSF_BTSTACK_PATH}/src/ble/le_device_db_memory.c
        ${VSF_BTSTACK_PATH}/src/ble/sm.c
    )
endif()

if(VSF_BTSTACK_USE_BLE_SERVER)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/ble/att_db.c
        ${VSF_BTSTACK_PATH}/src/ble/att_db_util.c
        ${VSF_BTSTACK_PATH}/src/ble/att_server.c
    )
endif()

if(VSF_BTSTACK_USE_BLUEDROID_SBC)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/alloc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/bitalloc-sbc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/bitalloc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/bitstream-decode.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/decoder-oina.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/decoder-private.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/decoder-sbc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/dequant.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/framing-sbc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/framing.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/oi_codec_version.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/synthesis-8-generated.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/synthesis-dct8.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/decoder/srce/synthesis-sbc.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_analysis.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_dct.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_dct_coeffs.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_enc_bit_alloc_mono.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_enc_bit_alloc_ste.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_enc_coeffs.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_encoder.c
        ${VSF_BTSTACK_PATH}/3rd-party/bluedroid/encoder/srce/sbc_packing.c
    )
endif()

if(VSF_BTSTACK_USE_OO)
    vsf_add_sources(
        extension/btstack_oo/btstack_oo.c
        extension/btstack_oo/host/btstack_host.c
        extension/btstack_oo/host/driver/hid/btstack_host_hid_base.c
    )
endif()

if(VSF_BTSTACK_USE_OO_DEV)
    vsf_add_sources(
        extension/btstack_oo/device/btstack_dev.c
        extension/btstack_oo/device/driver/hid/btstack_dev_hid.c
    )
endif()

if(VSF_BTSTACK_USE_OO_JOYCON)
    vsf_add_sources(
        extension/btstack_oo/host/driver/hid/joycon/btstack_host_joycon.c
    )
endif()

if(NOT DEFINED VSF_BTSTACK_USE_TLV OR VSF_BTSTACK_USE_TLV)
    vsf_add_sources(
        ${VSF_BTSTACK_PATH}/src/btstack_tlv.c
    )
endif()

vsf_add_sources(
    port/btstack_run_loop_vsf.c
    port/hci_dump_vsf.c

    ${VSF_BTSTACK_PATH}/src/classic/rfcomm.c
    ${VSF_BTSTACK_PATH}/src/classic/sdp_server.c
    ${VSF_BTSTACK_PATH}/src/classic/sdp_util.c
    ${VSF_BTSTACK_PATH}/src/classic/spp_server.c

    ${VSF_BTSTACK_PATH}/src/ad_parser.c
    ${VSF_BTSTACK_PATH}/src/btstack_linked_list.c
    ${VSF_BTSTACK_PATH}/src/btstack_memory.c
    ${VSF_BTSTACK_PATH}/src/btstack_memory_pool.c
    ${VSF_BTSTACK_PATH}/src/btstack_run_loop.c
    ${VSF_BTSTACK_PATH}/src/btstack_util.c
    ${VSF_BTSTACK_PATH}/src/hci.c
    ${VSF_BTSTACK_PATH}/src/hci_cmd.c
    ${VSF_BTSTACK_PATH}/src/hci_dump.c
    ${VSF_BTSTACK_PATH}/src/l2cap.c
    ${VSF_BTSTACK_PATH}/src/l2cap_signaling.c
)
