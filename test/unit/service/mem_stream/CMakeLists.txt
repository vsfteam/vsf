cmake_minimum_required(VERSION 3.16)
project(vsf_mem_stream_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(test_mem_stream
    test_mem_stream.c
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
)
target_include_directories(test_mem_stream PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_mem_stream PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_mem_stream PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_mem_stream PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_mem_stream PRIVATE __WIN__)
else()
    target_compile_definitions(test_mem_stream PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_mem_stream PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_mem_stream PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_mem_stream PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_mem_stream PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_mem_stream PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_mem_stream_unit COMMAND test_mem_stream)
set_tests_properties(vsf_mem_stream_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")
