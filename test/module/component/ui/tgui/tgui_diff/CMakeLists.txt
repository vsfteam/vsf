cmake_minimum_required(VERSION 3.16)
project(vsf_tgui_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)

function(add_diff_target tgt)
    add_executable(${tgt}
        "tgui_diff.c"
        "kernel_stub.c"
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
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/source/component/ui/tgui/view"
    )
    target_compile_features(${tgt} PRIVATE c_std_11)
    target_compile_definitions(${tgt} PRIVATE
        VSF_DRIVER_HEADER="tgui_diff_driver.h"
    )
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(${tgt} PRIVATE __CPU_X64__)
    else()
        target_compile_definitions(${tgt} PRIVATE __CPU_X86__)
    endif()
    if(WIN32)
        target_compile_definitions(${tgt} PRIVATE __WIN__)
    else()
        target_compile_definitions(${tgt} PRIVATE __LINUX__)
    endif()
    if(NOT MSVC)
        target_compile_options(${tgt} PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O1 -g -UNDEBUG)
        if(VSF_HAL_TEST_SANITIZERS)
            target_compile_options(${tgt} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
            target_link_options(${tgt} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
            if(CMAKE_C_COMPILER_ID MATCHES "Clang")
                target_compile_options(${tgt} PRIVATE -fno-sanitize=function)
                target_link_options(${tgt} PRIVATE -fno-sanitize=function)
            endif()
        endif()
        if(VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
            target_compile_options(${tgt} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
            target_link_options(${tgt} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        endif()
    else()
        target_compile_options(${tgt} PRIVATE /O2 /UNDEBUG)
    endif()
endfunction()

add_diff_target(vsf_tgui_diff)
add_test(NAME vsf_tgui_diff COMMAND vsf_tgui_diff)
set_tests_properties(vsf_tgui_diff PROPERTIES LABELS "module;component" TIMEOUT 30)
