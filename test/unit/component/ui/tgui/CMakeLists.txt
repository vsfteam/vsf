cmake_minimum_required(VERSION 3.16)
project(vsf_tgui_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_tgui_unit
    TEST_NAME vsf_tgui_unit
    SOURCES
        test_tgui.c
        kernel_stub.c
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui.c"
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui_common.c"
        "${VSF_ROOT}/source/component/ui/tgui/vsf_tgui_input.c"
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
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_control.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_container.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_panel.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_label.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_button.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_list.c"
        "${VSF_ROOT}/source/component/ui/tgui/view/template/vsf_tgui_v_text_list.c"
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
    DRIVER_HEADER "tgui_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    TIMEOUT 30
    LABELS unit ui tgui
)
