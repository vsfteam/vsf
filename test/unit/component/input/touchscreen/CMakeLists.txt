cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(vsf_input_touchscreen_tests C)
    enable_testing()
endif()

if(NOT DEFINED VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
endif()

include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_input_touchscreen
    TEST_NAME vsf_input_touchscreen_unit
    SOURCES
        test_input_touchscreen.c
        "${VSF_ROOT}/source/component/input/vsf_input.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "input_touchscreen_driver.h"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
        VSF_USE_TEST=1
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    TIMEOUT 30
    LABELS unit input touchscreen
)
