cmake_minimum_required(VERSION 3.16)
project(vsf_compiler_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    vsf_add_host_suite_exe(test_x86_type_mingw32_guard
        TEST_NAME x86_type_mingw32_guard
        CFG_PROFILE standalone
        SOURCES test_x86_type_guard.c
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DEFINITIONS VSF_TEST_CFG_STANDALONE=1 TEST_MINGW32_GUARD=1
        TIMEOUT 20
        LABELS unit utilities
    )

    vsf_add_host_suite_exe(test_x86_type_mingw64_guard
        TEST_NAME x86_type_mingw64_guard
        CFG_PROFILE standalone
        SOURCES test_x86_type_guard.c
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DEFINITIONS VSF_TEST_CFG_STANDALONE=1 TEST_MINGW64_GUARD=1
        TIMEOUT 20
        LABELS unit utilities
    )
endif()
