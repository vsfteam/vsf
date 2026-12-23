cmake_minimum_required(VERSION 3.16)
project(vsf_btstack_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(EXISTS "${VSF_ROOT}/source/component/3rd-party/btstack/raw/src/btstack_run_loop.h")
    set(VSF_BTSTACK_INC_DIR "${VSF_ROOT}/source/component/3rd-party/btstack/raw/src")
else()
    set(VSF_BTSTACK_INC_DIR "${CMAKE_CURRENT_LIST_DIR}/stubs")
endif()

add_executable(test_btstack_run_loop
    test_btstack_run_loop.c
    "${VSF_ROOT}/source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"
)

vsf_configure_host_test(test_btstack_run_loop
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/component/3rd-party/btstack/port"
        "${VSF_BTSTACK_INC_DIR}"
    DRIVER_HEADER "btstack_unit_driver.h"
)

add_test(NAME vsf_btstack_run_loop_unit COMMAND test_btstack_run_loop)
set_tests_properties(vsf_btstack_run_loop_unit PROPERTIES TIMEOUT 30 LABELS "unit;btstack")
