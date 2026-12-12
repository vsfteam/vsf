cmake_minimum_required(VERSION 3.16)
project(vsf_linux_stdlib_diff C)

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
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../../.." ABSOLUTE)

add_library(vsf_glibc_sut OBJECT
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
)
target_include_directories(vsf_glibc_sut PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/stubs"
    "${VSF_ROOT}/source"
)
target_compile_features(vsf_glibc_sut PRIVATE c_std_11)
target_compile_definitions(vsf_glibc_sut PRIVATE
    VSF_DRIVER_HEADER="vsf_usr_cfg.h"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_glibc_sut PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_glibc_sut PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_glibc_sut PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_glibc_sut PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_glibc_sut PRIVATE
        -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG
        -Wall -Wextra -Werror
        -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-implicit-fallthrough
    )
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        set_source_files_properties(
            "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
            PROPERTIES COMPILE_OPTIONS "-Wno-integer-overflow"
        )
    else()
        set_source_files_properties(
            "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
            PROPERTIES COMPILE_OPTIONS "-Wno-overflow"
        )
    endif()
endif()

add_executable(vsf_linux_stdlib_diff
    linux_stdlib_diff.c
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    $<TARGET_OBJECTS:vsf_glibc_sut>
)
target_include_directories(vsf_linux_stdlib_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
)
target_compile_definitions(vsf_linux_stdlib_diff PRIVATE
    VSF_DRIVER_HEADER="vsf_usr_cfg.h"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_linux_stdlib_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_linux_stdlib_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_linux_stdlib_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_linux_stdlib_diff PRIVATE __LINUX__)
endif()
target_compile_features(vsf_linux_stdlib_diff PRIVATE c_std_11)
if(NOT MSVC)
    target_compile_options(vsf_linux_stdlib_diff PRIVATE
        -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG -Wall -Wextra -Werror
    )
endif()
if(UNIX)
    target_link_libraries(vsf_linux_stdlib_diff PRIVATE m)
endif()

add_test(NAME vsf_linux_stdlib_diff COMMAND vsf_linux_stdlib_diff)
