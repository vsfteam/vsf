cmake_minimum_required(VERSION 3.16)
project(vsf_linux_socket_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_library(linux_socket_sut OBJECT
    linux_socket_host_stub.c
    test_linux_socket.c
    "${VSF_ROOT}/source/shell/sys/linux/vsf_linux.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/vsf_linux_socket.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/unix/vsf_linux_socket_unix.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/queue_stream/vsf_queue_stream.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
)

set_source_files_properties(
    "${VSF_ROOT}/source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"
    PROPERTIES COMPILE_DEFINITIONS
        "getaddrinfo=__wrap_getaddrinfo;freeaddrinfo=__wrap_freeaddrinfo;gethostbyname=__wrap_gethostbyname"
)

vsf_configure_host_test(linux_socket_sut
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/mock"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DEFINITIONS
        strlcpy=__wrap_strlcpy
        strscpy=__wrap_strscpy
        strtoul=__wrap_strtoul
    DRIVER_HEADER "linux_socket_driver.h"
)

add_executable(test_linux_socket
    "${VSF_TEST_STANDALONE_MAIN}"
    linux_socket_host_alloc.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_socket_sut>
)

vsf_configure_host_test(test_linux_socket
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "linux_socket_driver.h"
)

add_test(NAME vsf_linux_socket_unit COMMAND test_linux_socket --run "*")
set_tests_properties(vsf_linux_socket_unit PROPERTIES TIMEOUT 30 LABELS "unit;shell;linux")
