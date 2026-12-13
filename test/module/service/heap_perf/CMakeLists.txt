cmake_minimum_required(VERSION 3.16)
project(vsf_heap_perf_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_heap_perf_host
    TEST_NAME heap_perf
    CFG_PROFILE heap_host
    MAIN "${CMAKE_CURRENT_LIST_DIR}/heap_perf_host_main.c"
    SOURCES
        vsf_test_heap_perf.c
        "${VSF_ROOT}/source/service/heap/vsf_heap.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS module service heap perf
)
