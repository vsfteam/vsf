cmake_minimum_required(VERSION 3.16)
project(vsf_evtq_array_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

function(add_diff_target tgt)
    add_executable(${tgt}
        "evtq_array_diff.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_array.c"
    )
    target_include_directories(${tgt} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/kernel"
    )
    target_compile_features(${tgt} PRIVATE c_std_11)
    target_compile_definitions(${tgt} PRIVATE
        VSF_DRIVER_HEADER="evtq_array_diff_driver.h"
        VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE=ENABLED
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

add_diff_target(vsf_evtq_array_diff)
add_test(NAME vsf_evtq_array_diff COMMAND vsf_evtq_array_diff)
set_tests_properties(vsf_evtq_array_diff PROPERTIES LABELS "module;kernel" TIMEOUT 30)
