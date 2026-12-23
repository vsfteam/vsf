cmake_minimum_required(VERSION 3.16)
project(vsf_usbh_uac_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_usbh_uac
    test_usbh_uac.c
    "${VSF_ROOT}/source/component/usb/host/class/UAC/vsf_usbh_uac.c"
    "${VSF_ROOT}/source/component/usb/host/vsf_usbh.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
)

vsf_configure_host_test(test_usbh_uac
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbh_uac_unit_driver.h"
)

add_test(NAME vsf_usbh_uac_unit COMMAND test_usbh_uac)
set_tests_properties(vsf_usbh_uac_unit PROPERTIES TIMEOUT 30 LABELS "unit;usb;usbh")
