cmake_minimum_required(VERSION 3.16)
project(vsf_linux_core_integ C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    set(_linux_integ_arch_sources
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic_simple.c"
    )
    set(_linux_integ_arch_defs
        WIN32
        _CRT_SECURE_NO_WARNINGS
    )
    set(_linux_integ_arch_libs winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_linux_integ_arch_sources
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(_linux_integ_arch_defs "")
    set(_linux_integ_arch_libs pthread rt m)
endif()

add_library(linux_core_integ_linux OBJECT
    test_linux_core_integ.c
    "${VSF_ROOT}/source/shell/sys/linux/vsf_linux.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/vsf_linux_core.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/crypto/vsf_linux_core_crypto.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/input/vsf_linux_core_input.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_string.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_time.c"
)

set_source_files_properties(
    "${VSF_ROOT}/source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
    PROPERTIES COMPILE_OPTIONS
        "-include;${VSF_ROOT}/source/shell/sys/linux/include/simple_libc/time.h"
)
if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    set_source_files_properties(
        "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
        PROPERTIES COMPILE_OPTIONS "-fno-sanitize=shift-base"
    )
endif()

vsf_configure_host_test(linux_core_integ_linux
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/unit/shell/linux/core/mock"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DEFINITIONS
        __VSF__
        ${_linux_integ_arch_defs}
        strtol=__wrap_strtol
        strtoll=__wrap_strtoll
        strtoul=__wrap_strtoul
        strtoull=__wrap_strtoull
        strtod=__wrap_strtod
    DRIVER_HEADER "linux_core_integ_driver.h"
)

add_executable(test_linux_core_integ
    linux_core_integ_main.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_core_integ_linux>
    ${_linux_integ_arch_sources}
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/hal/vsf_hal.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
    "${VSF_ROOT}/source/kernel/vsf_os.c"
    "${VSF_ROOT}/source/kernel/task/vsf_thread.c"
    "${VSF_ROOT}/source/kernel/task/vsf_task.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_bmpevt.c"
    "${VSF_ROOT}/source/service/vsf_service.c"
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/fifo_stream/vsf_fifo_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/queue_stream/vsf_queue_stream.c"
    "${VSF_ROOT}/source/component/mal/vsf_mal.c"
    "${VSF_ROOT}/source/component/fs/vsf_fs.c"
    "${VSF_ROOT}/source/component/fs/driver/memfs/vsf_memfs.c"
    "${VSF_ROOT}/source/component/input/vsf_input.c"
    "${VSF_ROOT}/source/component/input/protocol/vsf_input_gamepad.c"
    "${VSF_ROOT}/source/component/input/protocol/vsf_input_keyboard.c"
    "${VSF_ROOT}/source/component/input/protocol/vsf_input_mouse.c"
    "${VSF_ROOT}/source/component/input/protocol/vsf_input_touchscreen.c"
    "${VSF_ROOT}/source/component/usb/host/vsf_usbh.c"
    "${VSF_ROOT}/source/utilities/compiler/x86/x86_compiler.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

vsf_configure_host_test(test_linux_core_integ
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS
        __VSF__
        ${_linux_integ_arch_defs}
    DRIVER_HEADER "linux_core_integ_driver.h"
)

target_link_libraries(test_linux_core_integ PRIVATE ${_linux_integ_arch_libs})

add_test(NAME vsf_linux_core_integ COMMAND test_linux_core_integ --run "*")
set_tests_properties(vsf_linux_core_integ PROPERTIES TIMEOUT 30 LABELS "integration;shell;linux")
