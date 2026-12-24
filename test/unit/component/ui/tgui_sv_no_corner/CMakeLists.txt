cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(vsf_tgui_sv_no_corner_tests C)
    enable_testing()
endif()

if(NOT DEFINED VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
endif()

include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_tgui_sv_no_corner
    TEST_NAME vsf_tgui_sv_no_corner
    SOURCES
        test_tgui_sv_no_corner.c
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_color.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/source/component/ui/tgui/view"
    DRIVER_HEADER "tgui_sv_no_corner_driver.h"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
        VSF_USE_TEST=1
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    TIMEOUT 30
    LABELS unit ui tgui
)
