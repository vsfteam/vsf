cmake_minimum_required(VERSION 3.16)
project(vsf_simple_sprintf_diff C)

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

option(VSF_SPRINTF_ENABLE_SANITIZERS "Enable ASan and UBSan" OFF)

add_executable(vsf_simple_sprintf_diff
    simple_sprintf_diff.c
    vsf_simple_sprintf_uut.c
)

target_include_directories(vsf_simple_sprintf_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
)

target_compile_features(vsf_simple_sprintf_diff PRIVATE c_std_11)

target_compile_definitions(vsf_simple_sprintf_diff PRIVATE
    VSF_DRIVER_HEADER="simple_sprintf_driver.h"
)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_simple_sprintf_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_simple_sprintf_diff PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(vsf_simple_sprintf_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_simple_sprintf_diff PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(vsf_simple_sprintf_diff PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -g -UNDEBUG)
    if(VSF_SPRINTF_ENABLE_SANITIZERS)
        target_compile_options(vsf_simple_sprintf_diff PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(vsf_simple_sprintf_diff PRIVATE -fsanitize=address,undefined)
    endif()
    if(NOT WIN32)
        target_link_libraries(vsf_simple_sprintf_diff PRIVATE m)
    endif()
else()
    target_compile_options(vsf_simple_sprintf_diff PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_simple_sprintf_diff COMMAND vsf_simple_sprintf_diff)
set_tests_properties(vsf_simple_sprintf_diff PROPERTIES LABELS "module;utilities" TIMEOUT 30)
