cmake_minimum_required(VERSION 3.16)
project(vsf_usbd_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(USBD_UNIT_KERNEL_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/usbd_unit_host.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
)

function(vsf_add_usbd_unit_test target test_name source_file)
    add_executable(${target}
        "${CMAKE_CURRENT_LIST_DIR}/${source_file}"
        ${USBD_UNIT_KERNEL_SOURCES}
        ${ARGN}
    )
    vsf_configure_host_test(${target}
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DRIVER_HEADER "usbd_unit_driver.h"
    )
    add_test(NAME ${test_name} COMMAND ${target})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 30 LABELS "unit;usb")
endfunction()

vsf_add_usbd_unit_test(test_usbd_core vsf_usbd_core_unit test_usbd_core.c)
vsf_add_usbd_unit_test(test_usbd_dfu  vsf_usbd_dfu_unit  test_usbd_dfu.c
    "${VSF_ROOT}/source/component/usb/device/class/DFU/vsf_usbd_DFU.c"
)
vsf_add_usbd_unit_test(test_usbd_msc  vsf_usbd_msc_unit  test_usbd_msc.c
    "${VSF_ROOT}/source/component/usb/device/class/MSC/vsf_usbd_MSC.c"
    "${VSF_ROOT}/source/component/scsi/vsf_scsi.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
)
vsf_add_usbd_unit_test(test_usbd_hid  vsf_usbd_hid_unit  test_usbd_hid.c
    "${VSF_ROOT}/source/component/usb/device/class/HID/vsf_usbd_HID.c"
)
vsf_add_usbd_unit_test(test_usbd_uac  vsf_usbd_uac_unit  test_usbd_uac.c
    "${VSF_ROOT}/source/component/usb/device/class/UAC/vsf_usbd_UAC.c"
)
