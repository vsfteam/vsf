cmake_minimum_required(VERSION 3.16)
project(vsf_trace_fini_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(_trace_force_include "/FI${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.h")
else()
    set(_trace_force_include -include "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.h")
endif()
set_source_files_properties("${VSF_ROOT}/source/service/trace/vsf_trace.c" PROPERTIES
    COMPILE_OPTIONS "${_trace_force_include}"
)

vsf_add_host_suite_exe(test_trace_fini_unit
    TEST_NAME vsf_trace_fini_unit
    SOURCES
        test_trace_fini.c
        "${VSF_ROOT}/source/service/trace/vsf_trace.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit service
)
