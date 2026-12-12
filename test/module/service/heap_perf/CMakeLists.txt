cmake_minimum_required(VERSION 3.16)
project(vsf_heap_perf_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_heap_perf_host
    heap_perf_host_main.c
    vsf_test_heap_perf.c
    ${VSF_TEST_ENGINE_SOURCES}
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_heap_perf_host
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/host"
        "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME heap_perf COMMAND test_heap_perf_host --run "*")
set_tests_properties(heap_perf PROPERTIES TIMEOUT 30 LABELS "module;service;heap;perf")
