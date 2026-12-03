cmake_minimum_required(VERSION 3.16)
project(vsf_heap_diff C)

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
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
set(VSF_HEAP_BEFORE_SOURCE "" CACHE FILEPATH "Heap implementation extracted from 6ceaa9ff4")

function(add_heap_diff target heap_source trace_leakage)
    add_executable(${target}
        heap_diff.c
        "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    )
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/service/heap"
    )
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE
        VSF_DRIVER_HEADER="heap_diff_driver.h"
        HEAP_SOURCE="${heap_source}"
    )
    if(trace_leakage)
        target_compile_definitions(${target} PRIVATE VSF_HEAP_DIFF_TRACE_LEAKAGE=1)
    endif()
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(${target} PRIVATE __CPU_X64__)
    else()
        target_compile_definitions(${target} PRIVATE __CPU_X86__)
    endif()
    if(WIN32)
        target_compile_definitions(${target} PRIVATE __WIN__)
    else()
        target_compile_definitions(${target} PRIVATE __LINUX__)
    endif()
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
    else()
        target_compile_options(${target} PRIVATE /O2 /UNDEBUG)
    endif()
endfunction()

add_heap_diff(vsf_heap_diff "${VSF_ROOT}/source/service/heap/vsf_heap.c" OFF)
add_test(NAME vsf_heap_diff COMMAND vsf_heap_diff)
set_tests_properties(vsf_heap_diff PROPERTIES LABELS "module;service" TIMEOUT 60)

add_heap_diff(vsf_heap_diff_trace "${VSF_ROOT}/source/service/heap/vsf_heap.c" ON)
add_test(NAME vsf_heap_diff_trace COMMAND vsf_heap_diff_trace --directed)
set_tests_properties(vsf_heap_diff_trace PROPERTIES LABELS "module;service" TIMEOUT 60)

if(VSF_HEAP_BEFORE_SOURCE)
    add_heap_diff(vsf_heap_diff_before "${VSF_HEAP_BEFORE_SOURCE}" OFF)
    add_heap_diff(vsf_heap_diff_trace_before "${VSF_HEAP_BEFORE_SOURCE}" ON)
endif()
