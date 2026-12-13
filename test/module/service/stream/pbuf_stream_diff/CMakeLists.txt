cmake_minimum_required(VERSION 3.16)
project(vsf_pbuf_stream_diff C)

enable_testing()


option(VSF_HAL_TEST_SANITIZERS "Enable ASan + UBSan" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    add_compile_options(-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined -fno-sanitize-recover=all)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        add_compile_options(-fno-sanitize=function)
        add_link_options(-fno-sanitize=function)
    endif()
endif()

if(VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
endif()
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

add_executable(vsf_pbuf_stream_diff
    pbuf_stream_diff.c
    "${VSF_ROOT}/source/service/stream/vsf_stream_base.c"
    "${VSF_ROOT}/source/service/stream/vsf_stream_reader.c"
    "${VSF_ROOT}/source/service/stream/vsf_stream_writer.c"
    "${VSF_ROOT}/source/service/stream/pbuf_queue/vsf_pbuf_queue.c"
    "${VSF_ROOT}/source/service/pbuf/vsf_pbuf.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(vsf_pbuf_stream_diff PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service"
    "${VSF_ROOT}/source/service/stream"
    "${VSF_ROOT}/source/service/pbuf"
    "${VSF_ROOT}/source/service/pool"
)
target_compile_features(vsf_pbuf_stream_diff PRIVATE c_std_11)
target_compile_definitions(vsf_pbuf_stream_diff PRIVATE
    VSF_DRIVER_HEADER="pbuf_stream_diff_driver.h"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_pbuf_stream_diff PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_pbuf_stream_diff PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_pbuf_stream_diff PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_pbuf_stream_diff PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_pbuf_stream_diff PRIVATE -fms-extensions -Wno-inconsistent-dllimport -O2 -UNDEBUG)
else()
    target_compile_options(vsf_pbuf_stream_diff PRIVATE /O2 /UNDEBUG)
endif()

add_test(NAME vsf_pbuf_stream_diff COMMAND vsf_pbuf_stream_diff)
set_tests_properties(vsf_pbuf_stream_diff PROPERTIES LABELS "module;service" TIMEOUT 60)
