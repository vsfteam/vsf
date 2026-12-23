cmake_minimum_required(VERSION 3.16)
project(vsf_pbuf_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_pbuf_unit
    TEST_NAME vsf_pbuf_unit
    SOURCES
        test_pbuf.c
        "${VSF_ROOT}/source/service/pbuf/vsf_pbuf.c"
        "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit service
)
