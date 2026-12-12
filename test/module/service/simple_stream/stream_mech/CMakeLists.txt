cmake_minimum_required(VERSION 3.16)
project(vsf_stream_mech C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

add_executable(stream_mech_host_test
    stream_mech_host_main.c
    "${VSF_ROOT}/test/module/service/stream/vsf_test_stream_mech.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_proto.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_persist.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_shell.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_cli.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_port_stdio.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/block_stream/vsf_block_stream.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
)
target_include_directories(stream_mech_host_test PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/test/module/service/stream"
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
    target_compile_options(stream_mech_host_test PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
endif()

add_test(NAME stream_mech COMMAND stream_mech_host_test)
set_tests_properties(stream_mech PROPERTIES LABELS "module;service" TIMEOUT 10)
