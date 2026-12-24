cmake_minimum_required(VERSION 3.16)
project(vsf_linux_fs_integ C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    set(LINUX_FS_INTEG_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic_simple.c"
        "${VSF_ROOT}/source/utilities/compiler/x86/x86_compiler.c"
    )
    set(LINUX_FS_INTEG_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
    )
    set(LINUX_FS_INTEG_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(LINUX_FS_INTEG_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(LINUX_FS_INTEG_PLATFORM_DEFS "")
    set(LINUX_FS_INTEG_PLATFORM_LIBS pthread rt m)
else()
    message(STATUS "Skipping vsf_linux_fs_integ on unsupported host OS: ${CMAKE_SYSTEM_NAME}")
    return()
endif()

add_library(linux_fs_integ_kernel OBJECT
    linux_fs_integ_host.c
    linux_fs_integ_ramfs.c
    ${LINUX_FS_INTEG_PLATFORM_SOURCES}
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/hal/vsf_hal.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
    "${VSF_ROOT}/source/kernel/vsf_os.c"
    "${VSF_ROOT}/source/kernel/task/vsf_task.c"
    "${VSF_ROOT}/source/kernel/task/vsf_thread.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/service/vsf_service.c"
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/queue_stream/vsf_queue_stream.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_queue.c"
    "${VSF_ROOT}/source/component/fs/vsf_fs.c"
    "${VSF_ROOT}/source/component/mal/vsf_mal.c"
)

vsf_configure_host_test(linux_fs_integ_kernel
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "linux_fs_integ_driver.h"
    DEFINITIONS
        __VSF__
        VSF_TEST_CFG_STANDALONE=1
        ${LINUX_FS_INTEG_PLATFORM_DEFS}
    EXTRA_COMPILE_OPTIONS -Wno-cpp
)

add_library(linux_fs_integ_shell OBJECT
    test_linux_fs_integ.c
    "${VSF_ROOT}/source/shell/sys/linux/vsf_linux.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/devfs/vsf_linux_devfs.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_string.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_time.c"
    "${VSF_ROOT}/source/utilities/language_extension/simple_sprintf.c"
    "${VSF_ROOT}/source/utilities/language_extension/simple_sscanf.c"
)

vsf_configure_host_test(linux_fs_integ_shell
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DRIVER_HEADER "linux_fs_integ_driver.h"
    DEFINITIONS
        __VSF__
        VSF_TEST_CFG_STANDALONE=1
        sprintf=__wrap_sprintf
        vsprintf=__wrap_vsprintf
        sscanf=__wrap_sscanf
        vsscanf=__wrap_vsscanf
        abort=__wrap_abort
        ${LINUX_FS_INTEG_PLATFORM_DEFS}
    EXTRA_COMPILE_OPTIONS -Wno-cpp
)

add_executable(test_linux_fs_integ
    linux_fs_integ_main.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_fs_integ_kernel>
    $<TARGET_OBJECTS:linux_fs_integ_shell>
)

vsf_configure_host_test(test_linux_fs_integ
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "linux_fs_integ_driver.h"
    DEFINITIONS
        __VSF__
        VSF_TEST_CFG_STANDALONE=1
        ${LINUX_FS_INTEG_PLATFORM_DEFS}
    EXTRA_COMPILE_OPTIONS -Wno-cpp
)
target_link_libraries(test_linux_fs_integ PRIVATE ${LINUX_FS_INTEG_PLATFORM_LIBS})

add_test(NAME vsf_linux_fs_integ COMMAND test_linux_fs_integ --run "*")
set_tests_properties(vsf_linux_fs_integ PROPERTIES TIMEOUT 60 LABELS "integration;shell;linux")
