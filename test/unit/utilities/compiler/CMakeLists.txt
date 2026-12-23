cmake_minimum_required(VERSION 3.16)
project(vsf_compiler_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    add_executable(test_x86_type_mingw32_guard test_x86_type_guard.c)
    vsf_configure_host_test(test_x86_type_mingw32_guard
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DEFINITIONS TEST_MINGW32_GUARD=1
    )
    add_test(NAME x86_type_mingw32_guard COMMAND test_x86_type_mingw32_guard)
    set_tests_properties(x86_type_mingw32_guard PROPERTIES TIMEOUT 20 LABELS "unit;utilities")

    add_executable(test_x86_type_mingw64_guard test_x86_type_guard.c)
    vsf_configure_host_test(test_x86_type_mingw64_guard
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DEFINITIONS TEST_MINGW64_GUARD=1
    )
    add_test(NAME x86_type_mingw64_guard COMMAND test_x86_type_mingw64_guard)
    set_tests_properties(x86_type_mingw64_guard PROPERTIES TIMEOUT 20 LABELS "unit;utilities")
endif()
