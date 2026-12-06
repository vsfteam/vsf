cmake_minimum_required(VERSION 3.16)
project(vsf_trace_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(test_trace_assert
    test_trace_assert.c
    "${VSF_ROOT}/source/service/trace/vsf_trace.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
)
target_include_directories(test_trace_assert PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_trace_assert PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_trace_assert PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_trace_assert PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_trace_assert PRIVATE __WIN__)
else()
    target_compile_definitions(test_trace_assert PRIVATE __LINUX__)
endif()

if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(_trace_force_include "/FI${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.h")
else()
    set(_trace_force_include -include "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.h")
endif()
set_source_files_properties("${VSF_ROOT}/source/service/trace/vsf_trace.c" PROPERTIES
    COMPILE_OPTIONS "${_trace_force_include}"
)

if(NOT MSVC)
    target_compile_options(test_trace_assert PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_trace_assert PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_trace_assert PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_trace_assert PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_trace_assert PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_trace_assert COMMAND test_trace_assert)
set_tests_properties(vsf_trace_assert PROPERTIES TIMEOUT 30 LABELS "unit;service")
