cmake_minimum_required(VERSION 3.16)
project(vsf_usbip_class_e2e C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

if(NOT WIN32 AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
    EXISTS "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"))
    message(FATAL_ERROR "The USB/IP class E2E integration test requires Windows or Linux with vsf_usbip_dcd_posix.c")
endif()

include("${VSF_ROOT}/test/integration/component/usb/common/usbip_e2e_helpers.cmake")

set(VSF_SRC "${VSF_ROOT}/source")

vsf_add_usbip_e2e_test(usbip_e2e_hid_test
    TEST_NAME usbip_class_e2e_hid_generic
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_hid.c"
        "${VSF_SRC}/component/usb/device/class/HID/vsf_usbd_HID.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_e2e_cdc_acm_test
    TEST_NAME usbip_class_e2e_cdc_acm
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_cdc_acm.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDC.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDCACM.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_e2e_cdc_ncm_test
    TEST_NAME usbip_class_e2e_cdc_ncm
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_cdc_ncm.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDC.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDCNCM.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_e2e_msc_test
    TEST_NAME usbip_class_e2e_msc
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_msc.c"
        "${VSF_SRC}/component/usb/device/class/MSC/vsf_usbd_MSC.c"
        "${VSF_SRC}/component/scsi/vsf_scsi.c"
        "${VSF_SRC}/component/scsi/driver/virtual_scsi/vsf_virtual_scsi.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_e2e_uac_test
    TEST_NAME usbip_class_e2e_uac
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_uac.c"
        "${VSF_SRC}/component/usb/device/class/UAC/vsf_usbd_UAC.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_e2e_midi_test
    TEST_NAME usbip_class_e2e_midi
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_e2e_midi.c"
        "${VSF_SRC}/component/usb/device/class/MIDI/vsf_usbd_MIDI.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)
