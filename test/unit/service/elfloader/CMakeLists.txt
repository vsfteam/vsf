cmake_minimum_required(VERSION 3.16)
project(vsf_elfloader_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_elfloader_unit
    TEST_NAME vsf_elfloader_unit
    SOURCES
        test_elfloader.c
        "${VSF_ROOT}/source/service/loader/vsf_loader.c"
        "${VSF_ROOT}/source/service/loader/elf/vsf_elfloader.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit service
)
