cmake_minimum_required(VERSION 3.16)
project(vsf_stream_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_stream_writer
    test_stream_writer.c
    "${VSF_ROOT}/source/service/stream/vsf_stream_writer.c"
    "${VSF_ROOT}/source/service/stream/vsf_stream_base.c"
    "${VSF_ROOT}/source/service/pbuf/vsf_pbuf.c"
)
vsf_configure_host_test(test_stream_writer
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/service"
        "${VSF_ROOT}/source/service/stream"
)

add_test(NAME vsf_stream_writer_unit COMMAND test_stream_writer)
set_tests_properties(vsf_stream_writer_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")
