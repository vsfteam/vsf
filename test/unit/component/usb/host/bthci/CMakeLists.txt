cmake_minimum_required(VERSION 3.16)
project(vsf_usbh_bthci_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../" ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_usbh_bthci
    "${CMAKE_CURRENT_LIST_DIR}/test_usbh_bthci.c"
    "${CMAKE_CURRENT_LIST_DIR}/usbh_bthci_host.c"
    ${VSF_TEST_ENGINE_SOURCES}
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/component/usb/host/vsf_usbh.c"
    "${VSF_ROOT}/source/component/usb/host/class/BTHCI/vsf_usbh_BTHCI.c"
)
vsf_configure_host_test(test_usbh_bthci
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbh_bthci_driver.h"
)
add_test(NAME vsf_usbh_bthci_unit COMMAND test_usbh_bthci --run "*")
set_tests_properties(vsf_usbh_bthci_unit PROPERTIES TIMEOUT 30 LABELS "unit;usb")
