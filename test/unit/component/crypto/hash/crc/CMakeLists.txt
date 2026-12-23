cmake_minimum_required(VERSION 3.16)
project(vsf_crc_regression C)

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_crc
    TEST_NAME vsf_crc_unit
    SOURCES
        test_crc.c
        "${VSF_ROOT}/source/component/crypto/hash/crc/vsf_crc.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit crypto
)

add_test(NAME vsf_crc_python
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/test_crc.py" "$<TARGET_FILE:test_crc>"
)
set_tests_properties(vsf_crc_python PROPERTIES TIMEOUT 30 LABELS "unit;crypto")
