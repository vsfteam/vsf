cmake_minimum_required(VERSION 3.16)
project(vsf_pool_diff C)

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

add_executable(vsf_pool_diff
    pool_diff.c
    pool_diff_hooks.c
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
)
target_include_directories(vsf_pool_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service/pool"
    "${VSF_ROOT}/source/service/heap"
)
target_compile_features(vsf_pool_diff PRIVATE c_std_11)
target_compile_definitions(vsf_pool_diff PRIVATE
    VSF_DRIVER_HEADER="pool_diff_driver.h"
    POOL_SOURCE="${VSF_ROOT}/source/service/pool/vsf_pool.c"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_pool_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_pool_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_pool_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_pool_diff PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_pool_diff PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_pool_diff PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_pool_diff COMMAND vsf_pool_diff)
set_tests_properties(vsf_pool_diff PROPERTIES LABELS "module;service" TIMEOUT 60)

add_executable(vsf_pool_diff_no_user_obj
    pool_diff.c
    pool_diff_hooks.c
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
)
target_include_directories(vsf_pool_diff_no_user_obj PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service/pool"
    "${VSF_ROOT}/source/service/heap"
)
target_compile_features(vsf_pool_diff_no_user_obj PRIVATE c_std_11)
target_compile_definitions(vsf_pool_diff_no_user_obj PRIVATE
    VSF_DRIVER_HEADER="pool_diff_driver.h"
    POOL_SOURCE="${VSF_ROOT}/source/service/pool/vsf_pool.c"
    VSF_POOL_CFG_SUPPORT_USER_OBJECT=DISABLED
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_pool_diff_no_user_obj PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_pool_diff_no_user_obj PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_pool_diff_no_user_obj PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_pool_diff_no_user_obj PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_pool_diff_no_user_obj PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_pool_diff_no_user_obj PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_pool_diff_no_user_obj COMMAND vsf_pool_diff_no_user_obj --directed)
set_tests_properties(vsf_pool_diff_no_user_obj PROPERTIES LABELS "module;service" TIMEOUT 60)
