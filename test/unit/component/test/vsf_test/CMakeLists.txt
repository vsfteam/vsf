cmake_minimum_required(VERSION 3.16)
project(vsf_test_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_vsf_test
    test_vsf_test.c
    ${VSF_TEST_ENGINE_SPEC_SOURCES}
)
vsf_configure_host_test(test_vsf_test
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
)

add_test(NAME vsf_test_unit COMMAND test_vsf_test)
set_tests_properties(vsf_test_unit PROPERTIES TIMEOUT 30 LABELS "unit;test")
