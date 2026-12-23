cmake_minimum_required(VERSION 3.16)
project(vsf_usbh_msc_probe_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_usbh_msc_probe_unit
    TEST_NAME vsf_usbh_msc_probe_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_usbh_msc_probe.c"
        "${VSF_ROOT}/source/component/usb/host/vsf_usbh.c"
        "${VSF_ROOT}/source/component/usb/host/class/MSC/vsf_usbh_msc.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbh_msc_probe_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit usb usbh
)
