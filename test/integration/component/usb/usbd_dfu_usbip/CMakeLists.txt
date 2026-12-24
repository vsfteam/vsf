cmake_minimum_required(VERSION 3.16)
project(vsf_usbd_dfu_usbip C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

if(NOT WIN32 AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
    EXISTS "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"))
    message(FATAL_ERROR "The USB/IP DFU integration test requires Windows or Linux with vsf_usbip_dcd_posix.c")
endif()

include("${VSF_ROOT}/test/integration/component/usb/common/usbip_e2e_helpers.cmake")

set(VSF_SRC "${VSF_ROOT}/source")

vsf_add_usbip_e2e_test(usbd_dfu_usbip_test
    TEST_NAME usbd_dfu_usbip
    MAIN "${CMAKE_CURRENT_LIST_DIR}/dfu_usbip_main.c"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbd_dfu_usbip.c"
        "${VSF_SRC}/component/usb/device/class/DFU/vsf_usbd_DFU.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/config"
)
