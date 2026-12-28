cmake_minimum_required(VERSION 3.16)
project(vsf_pool_perf_tests C)

enable_testing()

option(VSF_HAL_TEST_TSAN "Enable ThreadSanitizer (TSan) for multi-threaded tests" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_pool_perf_extra_flags "")
if(VSF_HAL_TEST_TSAN AND NOT MSVC)
    list(APPEND _pool_perf_extra_flags NO_SANITIZERS)
endif()

set(_pool_perf_libs "")
if(NOT WIN32)
    list(APPEND _pool_perf_libs pthread)
endif()

vsf_add_host_suite_exe(test_pool_perf_host
    TEST_NAME pool_perf
    ${_pool_perf_extra_flags}
    MAIN "${CMAKE_CURRENT_LIST_DIR}/pool_perf_host_main.c"
    SOURCES
        vsf_test_pool_perf.c
        vsf_test_pool_mt.c
        "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    LIBRARIES ${_pool_perf_libs}
    TIMEOUT 60
    LABELS module service pool perf
)

if(VSF_HAL_TEST_TSAN AND NOT MSVC)
    target_compile_options(test_pool_perf_host PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(test_pool_perf_host PRIVATE -fsanitize=thread)
endif()
