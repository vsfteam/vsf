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

set(_btstack_unit_sources
    "${CMAKE_CURRENT_LIST_DIR}/test_btstack_run_loop.c"
    "${VSF_ROOT}/source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c"
)
set(_btstack_unit_inc
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source/component/3rd-party/btstack/port"
    "${VSF_BTSTACK_INC_DIR}"
)

vsf_add_host_suite_exe(test_btstack_run_loop
    TEST_NAME vsf_btstack_run_loop_unit
    SOURCES ${_btstack_unit_sources}
    INCLUDE_DIRS ${_btstack_unit_inc}
    DRIVER_HEADER "btstack_unit_driver.h"
    TIMEOUT 30
    LABELS unit component btstack
)

vsf_add_host_suite_exe(test_btstack_run_loop_unprotected
    TEST_NAME vsf_btstack_run_loop_unprotected_unit
    SOURCES ${_btstack_unit_sources}
    INCLUDE_DIRS ${_btstack_unit_inc}
    DEFINITIONS VSF_BTSTACK_CFG_TIMER_PROTECT=DISABLED
    DRIVER_HEADER "btstack_unit_driver.h"
    TIMEOUT 30
    LABELS unit component btstack
)
