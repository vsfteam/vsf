cmake_minimum_required(VERSION 3.16)
project(vsf_test_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

add_executable(test_vsf_test
    test_vsf_test.c
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_proto.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_persist.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_shell.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_cli.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_perf.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_port_stdio.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_runner.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_validate.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_seq.c"
)
target_include_directories(test_vsf_test PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
)
target_compile_features(test_vsf_test PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_vsf_test PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_vsf_test PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_vsf_test PRIVATE __WIN__)
else()
    target_compile_definitions(test_vsf_test PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_vsf_test PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_vsf_test PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_vsf_test PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_vsf_test PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_vsf_test PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_test_unit COMMAND test_vsf_test)
set_tests_properties(vsf_test_unit PROPERTIES TIMEOUT 30 LABELS "unit;test")
