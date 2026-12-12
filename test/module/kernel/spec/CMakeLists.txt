cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_spec_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_kernel_spec_all
    kernel_spec_host_main.c
    kernel_spec_host_stub.c
    vsf_test_kernel_spec.c
    ${VSF_TEST_ENGINE_SPEC_SOURCES}
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
vsf_configure_host_test(test_kernel_spec_all
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "kernel_spec_driver.h"
)

add_test(NAME kernel_spec_all COMMAND test_kernel_spec_all --run "*")
set_tests_properties(kernel_spec_all PROPERTIES TIMEOUT 30 LABELS "module;kernel;kernel_spec")
