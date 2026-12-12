cmake_minimum_required(VERSION 3.16)
project(vsf_linux_proc_sig_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)

add_library(linux_proc_sig_host_os_obj OBJECT host_os.c)
target_compile_features(linux_proc_sig_host_os_obj PRIVATE c_std_11)
if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    target_compile_options(linux_proc_sig_host_os_obj PRIVATE -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
endif()

function(add_diff_target tgt)
    add_executable(${tgt}
        "linux_proc_sig_diff.c"
        "linux_proc_sig_diff_stub.c"
        "${VSF_ROOT}/source/shell/sys/linux/vsf_linux.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/core/vsf_linux_core.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        $<TARGET_OBJECTS:linux_proc_sig_host_os_obj>
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/kernel"
    )
    target_compile_features(${tgt} PRIVATE c_std_11)
    target_compile_definitions(${tgt} PRIVATE
        VSF_DRIVER_HEADER="linux_proc_sig_diff_driver.h"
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
        target_compile_options(${tgt} PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O1 -g -UNDEBUG -ffunction-sections -fdata-sections)
        if(NOT APPLE AND NOT WIN32)
            target_link_options(${tgt} PRIVATE -Wl,--gc-sections)
        endif()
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

add_diff_target(vsf_linux_proc_sig_diff)
add_test(NAME vsf_linux_proc_sig_diff COMMAND vsf_linux_proc_sig_diff)
set_tests_properties(vsf_linux_proc_sig_diff PROPERTIES LABELS "module;shell" TIMEOUT 30)
