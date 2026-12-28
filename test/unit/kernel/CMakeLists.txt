cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_unit_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_evtq_list_no_timer
    "${CMAKE_CURRENT_LIST_DIR}/evtq_list_no_timer/test_evtq_list_no_timer.c"
    "${CMAKE_CURRENT_LIST_DIR}/common/kernel_unit_stub.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
vsf_configure_host_test(test_evtq_list_no_timer
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/evtq_list_no_timer"
        "${CMAKE_CURRENT_LIST_DIR}/common"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "kernel_unit_driver.h"
)
add_test(NAME kernel_evtq_list_no_timer COMMAND test_evtq_list_no_timer)
set_tests_properties(kernel_evtq_list_no_timer PROPERTIES TIMEOUT 30 LABELS "unit;kernel")

add_executable(test_bmpevt
    "${CMAKE_CURRENT_LIST_DIR}/bmpevt/test_bmpevt.c"
    "${CMAKE_CURRENT_LIST_DIR}/common/kernel_unit_stub.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
vsf_configure_host_test(test_bmpevt
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/bmpevt"
        "${CMAKE_CURRENT_LIST_DIR}/common"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "kernel_unit_driver.h"
)
add_test(NAME kernel_bmpevt_unit COMMAND test_bmpevt)
set_tests_properties(kernel_bmpevt_unit PROPERTIES TIMEOUT 30 LABELS "unit;kernel")
