cmake_minimum_required(VERSION 3.16)
project(vsf_list_regression C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

function(add_list_reg target)
    add_executable(${target} ${ARGN})
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
    )
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE
        VSF_DRIVER_HEADER="list_reg_driver.h"
    )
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
        target_compile_options(${target} PRIVATE -fms-extensions -O2 -UNDEBUG)
    else()
        target_compile_options(${target} PRIVATE /O2 /UNDEBUG)
    endif()
    add_test(NAME ${target} COMMAND ${target})
    set_tests_properties(${target} PROPERTIES LABELS "module;utilities" TIMEOUT 15)
endfunction()

add_list_reg(vsf_list_reg_slist_foreach
    list_reg_slist_foreach.c
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
add_list_reg(vsf_list_reg_slist_stack_init
    list_reg_slist_stack_init.c
)
add_list_reg(vsf_list_reg_dlist_remove_adj
    list_reg_dlist_remove_adj.c
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
