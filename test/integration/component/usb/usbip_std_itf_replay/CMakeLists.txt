cmake_minimum_required(VERSION 3.16)
project(vsf_usbip_std_itf_replay C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

if(NOT WIN32 AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
    EXISTS "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"))
    message(FATAL_ERROR "The USB/IP standard ITF replay suite requires Windows or Linux with vsf_usbip_dcd_posix.c")
endif()

include("${VSF_ROOT}/test/integration/component/usb/common/usbip_e2e_helpers.cmake")

set(VSF_SRC "${VSF_ROOT}/source")
set(STD_MAIN "${CMAKE_CURRENT_LIST_DIR}/usbip_std_main.c")

vsf_add_usbip_e2e_test(usbip_std_dev_ch9
    TEST_NAME usbip_std_itf_ch9_e2e
    MAIN "${STD_MAIN}"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/usbip_std_dev_ch9.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_std_dev_cdcacm
    TEST_NAME usbip_std_itf_cdc_acm_e2e
    MAIN "${STD_MAIN}"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/usbip_std_dev_cdcacm.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDC.c"
        "${VSF_SRC}/component/usb/device/class/CDC/vsf_usbd_CDCACM.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_std_dev_uac
    TEST_NAME usbip_std_itf_uac_e2e
    MAIN "${STD_MAIN}"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/usbip_std_dev_uac.c"
        "${VSF_SRC}/component/usb/device/class/UAC/vsf_usbd_UAC.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/config"
)

vsf_add_usbip_e2e_test(usbip_std_dev_uvc
    TEST_NAME usbip_std_itf_uvc_e2e
    MAIN "${STD_MAIN}"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/usbip_std_dev_uvc.c"
        "${VSF_SRC}/component/usb/device/class/UVC/vsf_usbd_UVC.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/config"
)
