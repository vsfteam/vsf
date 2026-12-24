cmake_minimum_required(VERSION 3.16)
project(vsf_utilities_bitmap_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_utilities_bitmap
    TEST_NAME utilities_bitmap
    CFG_PROFILE standalone
    SOURCES
        test_utilities_bitmap.c
        "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/utilities"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit utilities
)
