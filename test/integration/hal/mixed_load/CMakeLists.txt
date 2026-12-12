cmake_minimum_required(VERSION 3.16)

if(COMMAND vsf_add_include_directories)
    vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
endif()

if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    if(VSF_USE_TEST)
        vsf_add_sources(
            "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load.c"
            "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load_periph.c"
            "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load_flash.c"
        )
    endif()
    return()
endif()

get_filename_component(_VSF_MIXED_LOAD_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${_VSF_MIXED_LOAD_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(NOT TARGET vsf_test_mixed_load)
    add_library(vsf_test_mixed_load OBJECT
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load.c"
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load_periph.c"
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_mixed_load_flash.c"
    )
    target_include_directories(vsf_test_mixed_load PUBLIC
        "${CMAKE_CURRENT_LIST_DIR}"
        "${_VSF_MIXED_LOAD_ROOT}/test/module/hal/spec"
        "${_VSF_MIXED_LOAD_ROOT}/test/unit/hal"
        "${_VSF_MIXED_LOAD_ROOT}/source/component/test/vsf_test"
        "${_VSF_MIXED_LOAD_ROOT}/source"
    )
    vsf_configure_host_test(vsf_test_mixed_load DRIVER_HEADER "hal_unit_driver.h")
endif()
