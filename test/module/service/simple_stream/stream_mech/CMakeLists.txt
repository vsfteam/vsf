cmake_minimum_required(VERSION 3.16)
project(vsf_stream_mech C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

add_executable(stream_mech_host_test
    stream_mech_host_main.c
    vsf_test_stream_mech.unit.c
    vsf_test_simple_case_runner.c
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/block_stream/vsf_block_stream.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
)
target_include_directories(stream_mech_host_test PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/shim"
    "${VSF_ROOT}/source"
)
target_compile_features(stream_mech_host_test PRIVATE c_std_11)
target_compile_definitions(stream_mech_host_test PRIVATE VSF_DRIVER_HEADER="stream_mech_driver.h")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(stream_mech_host_test PRIVATE __CPU_X64__)
else()
    target_compile_definitions(stream_mech_host_test PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(stream_mech_host_test PRIVATE __WIN__)
else()
    target_compile_definitions(stream_mech_host_test PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(stream_mech_host_test PRIVATE -fms-extensions)
endif()

add_test(NAME stream_mech COMMAND stream_mech_host_test)
set_tests_properties(stream_mech PROPERTIES LABELS "module;service" TIMEOUT 10)
