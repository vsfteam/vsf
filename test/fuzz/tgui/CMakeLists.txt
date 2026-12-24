cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(vsf_tgui_fuzz_tests C)
    enable_testing()
endif()

option(VSF_FUZZ_LIBFUZZER "Build with LLVM libFuzzer entrypoint" OFF)

if(NOT DEFINED VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
endif()

include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_tgui_fuzz_defs
    VSF_TEST_CFG_STANDALONE=1
    VSF_USE_TEST=1
)
set(_tgui_fuzz_extra_compile -Wno-cpp)
set(_tgui_fuzz_extra_link "")
set(_tgui_fuzz_test_args TEST_NAME vsf_tgui_fuzz_replay TIMEOUT 30 LABELS integration ui tgui fuzz)
if(VSF_FUZZ_LIBFUZZER AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    list(APPEND _tgui_fuzz_defs VSF_FUZZ_LIBFUZZER=1)
    list(APPEND _tgui_fuzz_extra_compile -O2 -fsanitize=fuzzer)
    list(APPEND _tgui_fuzz_extra_link -fsanitize=fuzzer)
    set(_tgui_fuzz_test_args "")
endif()

vsf_add_host_suite_exe(test_tgui_fuzz_replay
    ${_tgui_fuzz_test_args}
    NO_DEFAULT_O2
    SOURCES
        fuzz_tgui_input.c
        "${VSF_ROOT}/source/component/input/vsf_input.c"
        "${VSF_ROOT}/source/component/ui/disp/vsf_disp.c"
        "${VSF_ROOT}/source/component/ui/disp/driver/fb/vsf_disp_fb.c"
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui.c"
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui_common.c"
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui_input.c"
        "${VSF_ROOT}/source/component/ui/tgui/port/vsf_tgui_port.c"
        "${VSF_ROOT}/source/component/ui/tgui/port/view/vsf_tgui_sv_port.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_control.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_controls_common.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_panel.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_label.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_button.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_list.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/vsf_tgui_text_list.c"
        "${VSF_ROOT}/source/component/ui/tgui/controls/__vk_tgui_slider.c"
        "${VSF_ROOT}/source/component/ui/tgui/utilities/vsf_tgui_text.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/vsf_tgui_v.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_button.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_color.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_container.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_draw.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_label.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_list.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_panel.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_style.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/simple_view/vsf_tgui_sv_text_list.c"
        "${VSF_ROOT}/source/osa_service/msg_tree/vsf_msg_tree.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/kernel/task/vsf_task.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_queue.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/source/component/ui/tgui/view"
    DRIVER_HEADER "tgui_fuzz_driver.h"
    DEFINITIONS ${_tgui_fuzz_defs}
    EXTRA_COMPILE_OPTIONS ${_tgui_fuzz_extra_compile}
    EXTRA_LINK_OPTIONS ${_tgui_fuzz_extra_link}
)
