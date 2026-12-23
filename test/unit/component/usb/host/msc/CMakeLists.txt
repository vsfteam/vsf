cmake_minimum_required(VERSION 3.16)
project(vsf_usbh_msc_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../" ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_usbh_msc
    "${CMAKE_CURRENT_LIST_DIR}/test_usbh_msc.c"
    "${CMAKE_CURRENT_LIST_DIR}/usbh_msc_host.c"
    ${VSF_TEST_ENGINE_SOURCES}
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/component/scsi/vsf_scsi.c"
    "${VSF_ROOT}/source/component/usb/host/vsf_usbh.c"
    "${VSF_ROOT}/source/component/usb/host/class/MSC/vsf_usbh_msc.c"
)
vsf_configure_host_test(test_usbh_msc
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "usbh_msc_driver.h"
)
add_test(NAME vsf_usbh_msc_unit COMMAND test_usbh_msc --run "*")
set_tests_properties(vsf_usbh_msc_unit PROPERTIES TIMEOUT 30 LABELS "unit;usb")
