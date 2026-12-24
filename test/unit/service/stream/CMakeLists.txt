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

vsf_add_host_suite_exe(test_pbuf_stream
    TEST_NAME vsf_pbuf_stream_unit
    SOURCES
        test_pbuf_stream.c
        "${VSF_ROOT}/source/service/stream/vsf_stream_base.c"
        "${VSF_ROOT}/source/service/stream/vsf_stream_reader.c"
        "${VSF_ROOT}/source/service/stream/vsf_stream_writer.c"
        "${VSF_ROOT}/source/service/stream/pbuf_queue/vsf_pbuf_queue.c"
        "${VSF_ROOT}/source/service/pbuf/vsf_pbuf.c"
        "${VSF_ROOT}/source/service/pbuf/vsf_pbuf_pool.c"
        "${VSF_ROOT}/source/service/pool/vsf_pool.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/service"
        "${VSF_ROOT}/source/service/stream"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit service
)
if(MSVC AND NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    set_source_files_properties("${VSF_ROOT}/source/service/stream/pbuf_queue/vsf_pbuf_queue.c"
        PROPERTIES COMPILE_OPTIONS "/FIhal/arch/vsf_arch.h")
else()
    set_source_files_properties("${VSF_ROOT}/source/service/stream/pbuf_queue/vsf_pbuf_queue.c"
        PROPERTIES COMPILE_OPTIONS "-include;hal/arch/vsf_arch.h")
endif()
