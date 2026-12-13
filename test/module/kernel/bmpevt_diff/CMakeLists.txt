cmake_minimum_required(VERSION 3.16)
project(vsf_bmpevt_diff C)

enable_testing()


option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    add_compile_options(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        add_compile_options(-fno-sanitize=function)
        add_link_options(-fno-sanitize=function)
    endif()
endif()

if(VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
endif()
option(ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

function(add_bmpevt_target target_name evtq_src extra_defs)
    add_executable(${target_name}
        vsf_bmpevt_diff_main.c
        kernel_stub.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/${evtq_src}"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    )
    target_include_directories(${target_name} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/kernel"
    )
    target_compile_features(${target_name} PRIVATE c_std_11)
    target_compile_definitions(${target_name} PRIVATE
        VSF_DRIVER_HEADER="bmpevt_diff_driver.h"
        ${extra_defs}
    )
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(${target_name} PRIVATE __CPU_X64__)
    else()
        target_compile_definitions(${target_name} PRIVATE __CPU_X86__)
    endif()
    if(WIN32)
        target_compile_definitions(${target_name} PRIVATE __WIN__)
    else()
        target_compile_definitions(${target_name} PRIVATE __LINUX__)
    endif()
    if(NOT MSVC)
        target_compile_options(${target_name} PRIVATE -fms-extensions -Wno-inconsistent-dllimport -Wall -Wextra -Wno-unused-parameter)
        if(ENABLE_SANITIZERS)
            target_compile_options(${target_name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
            target_link_options(${target_name} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
    add_test(NAME ${target_name} COMMAND ${target_name})
    set_tests_properties(${target_name} PROPERTIES LABELS "module;kernel" TIMEOUT 30)
endfunction()

add_bmpevt_target(vsf_bmpevt_diff_list "vsf_evtq_list.c" "")
add_bmpevt_target(vsf_bmpevt_diff_array "vsf_evtq_array.c" "VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY=DISABLED")
