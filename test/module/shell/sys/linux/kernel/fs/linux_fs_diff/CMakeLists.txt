cmake_minimum_required(VERSION 3.16)
project(vsf_linux_fs_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../../.." ABSOLUTE)

function(add_diff_target tgt)
    add_executable(${tgt}
        "linux_fs_diff_main.c"
        "linux_fs_diff_stub.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"
        "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/devfs/vsf_linux_devfs.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/service/simple_stream/queue_stream/vsf_queue_stream.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc/setjmp"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/kernel"
    )
    target_compile_features(${tgt} PRIVATE c_std_11)
    target_compile_definitions(${tgt} PRIVATE
        VSF_DRIVER_HEADER="linux_fs_diff_driver.h"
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
            target_compile_options(${tgt} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-sanitize=shift-base)
            target_link_options(${tgt} PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-sanitize=shift-base)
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

add_diff_target(vsf_linux_fs_diff)
add_test(NAME vsf_linux_fs_diff COMMAND vsf_linux_fs_diff)
set_tests_properties(vsf_linux_fs_diff PROPERTIES LABELS "module;shell" TIMEOUT 30)
