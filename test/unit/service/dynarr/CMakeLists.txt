cmake_minimum_required(VERSION 3.16)
project(vsf_dynarr_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(test_dynarr
    test_dynarr.c
    "${VSF_ROOT}/source/service/dynarr/vsf_dynarr.c"
)
target_include_directories(test_dynarr PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_dynarr PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_dynarr PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_dynarr PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_dynarr PRIVATE __WIN__)
else()
    target_compile_definitions(test_dynarr PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_dynarr PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_dynarr PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_dynarr PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_dynarr PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_dynarr PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_dynarr_unit COMMAND test_dynarr)
set_tests_properties(vsf_dynarr_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")
