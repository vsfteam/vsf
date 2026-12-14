cmake_minimum_required(VERSION 3.16)
project(vsf_pool_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(test_pool
    test_pool.c
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
)
target_include_directories(test_pool PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_pool PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_pool PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_pool PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_pool PRIVATE __WIN__)
else()
    target_compile_definitions(test_pool PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_pool PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_pool PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_pool PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_pool PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_pool PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_pool_unit COMMAND test_pool)
set_tests_properties(vsf_pool_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")
