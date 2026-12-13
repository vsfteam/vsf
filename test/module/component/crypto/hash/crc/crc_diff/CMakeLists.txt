cmake_minimum_required(VERSION 3.16)
project(vsf_crc_diff C)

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
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../../.." ABSOLUTE)

set(VSF_CRC_SOURCE "${VSF_ROOT}/source/component/crypto/hash/crc/vsf_crc.c" CACHE FILEPATH "vsf_crc.c path")

add_executable(vsf_crc_diff
    crc_diff.c
)
target_include_directories(vsf_crc_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/component/crypto/hash/crc"
)
target_compile_features(vsf_crc_diff PRIVATE c_std_11)
target_compile_definitions(vsf_crc_diff PRIVATE
    VSF_DRIVER_HEADER="vsf_usr_cfg.h"
    CRC_SOURCE="${VSF_CRC_SOURCE}"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_crc_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_crc_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_crc_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_crc_diff PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_crc_diff PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_crc_diff PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_crc_diff COMMAND vsf_crc_diff)
