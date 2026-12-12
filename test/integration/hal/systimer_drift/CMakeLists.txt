cmake_minimum_required(VERSION 3.16)
project(vsf_systimer_drift_test C)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

set(_systimer_drift_suite_sources
    "${CMAKE_CURRENT_LIST_DIR}/vsf_test_systimer_drift.c"
)

# --- Board / VSF integration mode ---
if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/integration/common"
    )
    vsf_add_sources(${_systimer_drift_suite_sources})
    return()
endif()

# --- Host standalone test executable ---
enable_testing()
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_systimer_drift_host
    "${CMAKE_CURRENT_LIST_DIR}/systimer_drift_host_main.c"
    ${_systimer_drift_suite_sources}
    ${VSF_TEST_ENGINE_SOURCES}
)

set(_host_extra_opts "")
if(NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
    list(APPEND _host_extra_opts -O2)
endif()

vsf_configure_host_test(test_systimer_drift_host
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/host"
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/integration/common"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
        VSF_TEST_CFG_NO_SECTION_SCAN=1
    EXTRA_COMPILE_OPTIONS ${_host_extra_opts}
)

add_test(NAME systimer_drift COMMAND test_systimer_drift_host --run "*")
set_tests_properties(systimer_drift PROPERTIES TIMEOUT 60 LABELS "integration;hal;systimer;drift;realtime")
