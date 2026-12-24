cmake_minimum_required(VERSION 3.16)
project(vsf_usbip_dcd_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_usbip_dcd_unit
    TEST_NAME vsf_usbip_dcd_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbip_dcd.c"
        "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbip_dcd_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb
)
