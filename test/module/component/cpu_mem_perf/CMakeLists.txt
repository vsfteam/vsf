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

set(_perf_engine_sources ${VSF_TEST_ENGINE_SOURCES})

add_executable(test_cpu_mem_perf_host
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_cpu_mem_host_main.c"
    ${_cpu_mem_perf_suite_sources}
    ${_perf_engine_sources}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_cpu_mem_perf_host
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/host" "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1 VSF_TEST_CFG_NO_SECTION_SCAN=1
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

if(NOT WIN32)
    target_link_libraries(test_cpu_mem_perf_host PRIVATE m)
endif()

add_test(NAME cpu_mem_perf COMMAND test_cpu_mem_perf_host --run "*")
set_tests_properties(cpu_mem_perf PROPERTIES TIMEOUT 60 LABELS "module;component;cpu;mem;perf")
