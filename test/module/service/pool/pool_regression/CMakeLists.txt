cmake_minimum_required(VERSION 3.16)
project(vsf_pool_regression C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

function(add_pool_reg target src)
    add_executable(${target}
        ${src}
        "${VSF_ROOT}/source/service/heap/vsf_heap.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    )
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
        "${VSF_ROOT}/source/service/pool"
        "${VSF_ROOT}/source/service/heap"
    )
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE
        VSF_DRIVER_HEADER="pool_reg_driver.h"
        POOL_SOURCE="${VSF_ROOT}/source/service/pool/vsf_pool.c"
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
    set_tests_properties(${target} PROPERTIES LABELS "module;service" TIMEOUT 15)
endfunction()

add_pool_reg(vsf_pool_reg_default pool_reg_default.c)
target_compile_definitions(vsf_pool_reg_default PRIVATE VSF_POOL_REG_CATCH_ASSERT=1)

add_pool_reg(vsf_pool_reg_no_stat pool_reg_no_stat.c)
target_compile_definitions(vsf_pool_reg_no_stat PRIVATE VSF_POOL_CFG_STATISTIC_MODE=DISABLED)

add_pool_reg(vsf_pool_reg_no_user_obj pool_reg_no_user_obj.c)
target_compile_definitions(vsf_pool_reg_no_user_obj PRIVATE VSF_POOL_CFG_SUPPORT_USER_OBJECT=DISABLED)
