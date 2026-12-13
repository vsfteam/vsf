cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_perf_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_kernel_perf_host
    TEST_NAME kernel_perf
    MAIN "${CMAKE_CURRENT_LIST_DIR}/kernel_perf_host_main.c"
    SOURCES
        kernel_perf_host_stub.c
        vsf_test_kernel_perf.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_TEST_CFG_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "kernel_perf_driver.h"
    TIMEOUT 30
    LABELS module kernel perf
)
