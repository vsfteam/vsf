cmake_minimum_required(VERSION 3.16)
project(vsf_cpu_mem_perf C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

set(_cpu_mem_perf_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_cpu_whetstone.c"
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mem_stream.c"
)

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
    vsf_add_sources(${_cpu_mem_perf_suite_sources})
    return()
endif()

# --- Host standalone benchmark executable ---
enable_testing()
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_cpu_mem_libs "")
if(NOT WIN32)
    list(APPEND _cpu_mem_libs m)
endif()

vsf_add_host_suite_exe(test_cpu_mem_perf_host
    TEST_NAME cpu_mem_perf
    CFG_PROFILE standalone
    SOURCES ${_cpu_mem_perf_suite_sources}
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    LIBRARIES ${_cpu_mem_libs}
    LABELS module component cpu mem perf
)
