cmake_minimum_required(VERSION 3.16)
project(vsf_crc_regression C)

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)

add_executable(test_crc
    test_crc.c
    "${VSF_ROOT}/source/component/crypto/hash/crc/vsf_crc.c"
)
target_include_directories(test_crc PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_crc PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_crc PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_crc PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_crc PRIVATE __WIN__)
else()
    target_compile_definitions(test_crc PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_crc PRIVATE -fms-extensions)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_crc PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_crc PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_crc PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_crc PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_crc_python
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/test_crc.py" "$<TARGET_FILE:test_crc>"
)
set_tests_properties(vsf_crc_python PROPERTIES TIMEOUT 30 LABELS "unit;crypto")
