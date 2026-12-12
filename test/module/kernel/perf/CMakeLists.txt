cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_perf_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_kernel_perf_host
    kernel_perf_host_main.c
    kernel_perf_host_stub.c
    vsf_test_kernel_perf.c
    ${VSF_TEST_ENGINE_SOURCES}
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_kernel_perf_host
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "kernel_perf_driver.h"
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME kernel_perf COMMAND test_kernel_perf_host --run "*")
set_tests_properties(kernel_perf PROPERTIES TIMEOUT 30 LABELS "module;kernel;perf")
