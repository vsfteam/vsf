cmake_minimum_required(VERSION 3.16)
project(vsf_fifo_diff C)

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

add_executable(vsf_fifo_diff
    fifo_diff.c
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
)
target_include_directories(vsf_fifo_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service/fifo"
)
target_compile_features(vsf_fifo_diff PRIVATE c_std_11)
target_compile_definitions(vsf_fifo_diff PRIVATE
    VSF_DRIVER_HEADER="fifo_diff_driver.h"
    FIFO_SOURCE="${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_fifo_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_fifo_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_fifo_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_fifo_diff PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_fifo_diff PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_fifo_diff PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_fifo_diff COMMAND vsf_fifo_diff)
set_tests_properties(vsf_fifo_diff PROPERTIES LABELS "module;service" TIMEOUT 60)

add_executable(vsf_fifo_diff_u16
    fifo_diff.c
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
)
target_include_directories(vsf_fifo_diff_u16 PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service/fifo"
)
target_compile_features(vsf_fifo_diff_u16 PRIVATE c_std_11)
target_compile_definitions(vsf_fifo_diff_u16 PRIVATE
    VSF_DRIVER_HEADER="fifo_diff_driver.h"
    FIFO_SOURCE="${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    vsf_fifo_index_t=uint16_t
    vsf_fifo_fast_index_t=uint_fast16_t
    FIFO_DIFF_WIDE_INDEX=1
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_fifo_diff_u16 PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_fifo_diff_u16 PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_fifo_diff_u16 PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_fifo_diff_u16 PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_fifo_diff_u16 PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_fifo_diff_u16 PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_fifo_diff_u16 COMMAND vsf_fifo_diff_u16)
set_tests_properties(vsf_fifo_diff_u16 PROPERTIES LABELS "module;service" TIMEOUT 60)
