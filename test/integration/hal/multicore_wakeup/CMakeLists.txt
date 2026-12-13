cmake_minimum_required(VERSION 3.16)
project(vsf_multicore_wakeup_test C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

set(_multicore_wakeup_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_multicore_wakeup.c"
)

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/integration/common"
    )
    vsf_add_sources(${_multicore_wakeup_suite_sources})
    return()
endif()

# --- Host standalone test executable ---
enable_testing()
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_multicore_wakeup_host
    "${CMAKE_CURRENT_LIST_DIR}/multicore_wakeup_host_main.c"
    ${_multicore_wakeup_suite_sources}
    ${VSF_TEST_ENGINE_SOURCES}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_multicore_wakeup_host
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/host"
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/integration/common"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
        VSF_TEST_CFG_NO_SECTION_SCAN=1
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME multicore_wakeup COMMAND test_multicore_wakeup_host --run "*")
set_tests_properties(multicore_wakeup PROPERTIES TIMEOUT 60 LABELS "integration;hal;multicore;wakeup;liveness")
