cmake_minimum_required(VERSION 3.16)

if(COMMAND vsf_add_include_directories)
    vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
endif()

if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    if(VSF_USE_TEST)
        vsf_add_sources("${CMAKE_CURRENT_LIST_DIR}/vsf_test_multicore_shm.c")
    endif()
    return()
endif()

get_filename_component(_VSF_MULTICORE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${_VSF_MULTICORE_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(NOT TARGET vsf_test_multicore_shm)
    add_library(vsf_test_multicore_shm OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_multicore_shm.c"
    )
    target_include_directories(vsf_test_multicore_shm PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${_VSF_MULTICORE_ROOT}/source/component/test/vsf_test"
        "${_VSF_MULTICORE_ROOT}/source"
    )
    if(TARGET vsf_test_engine OR (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
        target_compile_definitions(vsf_test_multicore_shm PUBLIC VSF_TEST_CFG_STANDALONE=ENABLED)
        vsf_configure_host_test(vsf_test_multicore_shm)
    else()
        vsf_configure_host_test(vsf_test_multicore_shm
            INCLUDE_DIRS "${_VSF_MULTICORE_ROOT}/test/unit/hal"
            DRIVER_HEADER "hal_unit_driver.h"
        )
    endif()
endif()
