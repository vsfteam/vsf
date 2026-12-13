cmake_minimum_required(VERSION 3.16)
project(vsf_linux_core_devs_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../../.." ABSOLUTE)

function(add_diff_target tgt)
    add_executable(${tgt}
        "linux_core_devs_diff.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/hid/vsf_linux_core_hid.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/input/vsf_linux_core_input.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/led/vsf_linux_core_led.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source"
    )
    target_compile_features(${tgt} PRIVATE c_std_11)
    target_compile_definitions(${tgt} PRIVATE
        VSF_DRIVER_HEADER="linux_core_devs_diff_driver.h"
        __off_t_defined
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

add_diff_target(vsf_linux_core_devs_diff)
add_test(NAME vsf_linux_core_devs_diff COMMAND vsf_linux_core_devs_diff)
set_tests_properties(vsf_linux_core_devs_diff PROPERTIES LABELS "module;shell" TIMEOUT 30)

add_test(NAME vsf_linux_core_devs_diff_repro_drv_dereg_uaf COMMAND vsf_linux_core_devs_diff --repro-drv-dereg-uaf)
add_test(NAME vsf_linux_core_devs_diff_repro_find_ep_oob COMMAND vsf_linux_core_devs_diff --repro-find-ep-oob)
