cmake_minimum_required(VERSION 3.16)
project(vsf_linux_core_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_library(linux_core_sut OBJECT
    linux_core_host_stub.c
    test_linux_core.c
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/vsf_linux_core.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/crypto/vsf_linux_core_crypto.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/input/vsf_linux_core_input.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
)

set_source_files_properties(
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
    PROPERTIES COMPILE_OPTIONS
        "-include;${VSF_ROOT}/source/shell/sys/linux/include/simple_libc/time.h"
)

vsf_configure_host_test(linux_core_sut
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/mock"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DRIVER_HEADER "linux_core_driver.h"
)

add_executable(test_linux_core
    "${VSF_TEST_STANDALONE_MAIN}"
    linux_core_host_alloc.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_core_sut>
)

vsf_configure_host_test(test_linux_core
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "linux_core_driver.h"
)

add_test(NAME vsf_linux_core_unit COMMAND test_linux_core --run "*")
set_tests_properties(vsf_linux_core_unit PROPERTIES TIMEOUT 30 LABELS "unit;shell;linux")
