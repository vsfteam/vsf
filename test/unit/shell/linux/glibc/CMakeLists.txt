cmake_minimum_required(VERSION 3.16)
project(vsf_linux_glibc_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_library(linux_glibc_sut OBJECT
    linux_glibc_host_stub.c
    test_linux_glibc.c
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

vsf_configure_host_test(linux_glibc_sut
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DEFINITIONS
        abort=__wrap_abort
        strtol=__wrap_strtol
        strtoll=__wrap_strtoll
        strtoul=__wrap_strtoul
        strtoull=__wrap_strtoull
        strtod=__wrap_strtod
    DRIVER_HEADER "linux_glibc_driver.h"
)

add_executable(test_linux_glibc
    "${VSF_TEST_STANDALONE_MAIN}"
    linux_glibc_host_alloc.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_glibc_sut>
)

vsf_configure_host_test(test_linux_glibc
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "linux_glibc_driver.h"
)

add_test(NAME vsf_linux_glibc_unit COMMAND test_linux_glibc --run "*")
set_tests_properties(vsf_linux_glibc_unit PROPERTIES TIMEOUT 30 LABELS "unit;shell;linux")
