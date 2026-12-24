cmake_minimum_required(VERSION 3.16)
project(vsf_tgui_system_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    set(TGUI_SYS_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
    )
    set(TGUI_SYS_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
        VSF_ARCH_CFG_FIBER_CPU=ENABLED
    )
    set(TGUI_SYS_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(TGUI_SYS_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(TGUI_SYS_PLATFORM_DEFS "")
    set(TGUI_SYS_PLATFORM_LIBS pthread rt)
else()
    message(STATUS "Skipping vsf_tgui_system on unsupported host OS: ${CMAKE_SYSTEM_NAME}")
    return()
endif()

vsf_add_host_suite_exe(test_tgui_system
    TEST_NAME vsf_tgui_system
    MAIN "${CMAKE_CURRENT_LIST_DIR}/tgui_system_main.c"
    SOURCES
        test_tgui_system.c
        test_tgui_system_ext.c
        ${TGUI_SYS_PLATFORM_SOURCES}
        "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
        "${VSF_ROOT}/source/hal/vsf_hal.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
        "${VSF_ROOT}/source/kernel/vsf_os.c"
        "${VSF_ROOT}/source/kernel/task/vsf_task.c"
        "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
        "${VSF_ROOT}/source/service/vsf_service.c"
        "${VSF_ROOT}/source/service/pool/vsf_pool.c"
        "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_queue.c"
        "${VSF_ROOT}/source/osa_service/msg_tree/vsf_msg_tree.c"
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
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/source/component/ui/tgui/view"
    DRIVER_HEADER "tgui_system_driver.h"
    DEFINITIONS
        __VSF__
        VSF_TEST_CFG_STANDALONE=1
        ${TGUI_SYS_PLATFORM_DEFS}
    LIBRARIES
        ${TGUI_SYS_PLATFORM_LIBS}
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    TIMEOUT 60
    LABELS integration ui tgui
)
