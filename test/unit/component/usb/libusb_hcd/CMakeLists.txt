cmake_minimum_required(VERSION 3.16)
project(vsf_libusb_hcd_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_libusb_hcd_unit
    TEST_NAME vsf_libusb_hcd_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_libusb_hcd.c"
        "${VSF_ROOT}/source/component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "libusb_hcd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)
