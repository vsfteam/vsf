cmake_minimum_required(VERSION 3.16)
project(vsf_linux_proc_sig_integ C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_library(linux_proc_sig_integ_linux OBJECT
    linux_proc_sig_integ_scenarios.c
    "${VSF_ROOT}/source/shell/sys/linux/vsf_linux.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vsf_linux_fs.c"
    "${VSF_ROOT}/source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdio.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_stdlib.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_string.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_ctype.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_time.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_pthread.c"
    "${VSF_ROOT}/source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c"
    "${VSF_ROOT}/source/utilities/compiler/x86/x86_compiler.c"
)

vsf_configure_host_test(linux_proc_sig_integ_linux
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/shell/sys/linux/include"
        "${VSF_ROOT}/source/shell/sys/linux/include/simple_libc"
    DEFINITIONS
        __VSF__
        strlcpy=__wrap_strlcpy
        strscpy=__wrap_strscpy
        abort=vsf_linux_libc_abort
    DRIVER_HEADER "linux_proc_sig_driver.h"
)

if(WIN32)
    target_compile_definitions(linux_proc_sig_integ_linux PRIVATE
        SetJumpUser=setjmp
        LongJumpUser=longjmp
    )
    set(_linux_proc_sig_arch_sources
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic_simple.c"
    )
    set(_linux_proc_sig_platform_defs WIN32 _CRT_SECURE_NO_WARNINGS)
    set(_linux_proc_sig_platform_libs winmm shell32)
else()
    set(_linux_proc_sig_arch_sources
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(_linux_proc_sig_platform_defs "")
    set(_linux_proc_sig_platform_libs pthread rt)
endif()

add_executable(test_linux_proc_sig_integ
    "${VSF_TEST_STANDALONE_MAIN}"
    test_linux_proc_sig_integ.c
    ${VSF_TEST_ENGINE_SOURCES}
    $<TARGET_OBJECTS:linux_proc_sig_integ_linux>
    ${_linux_proc_sig_arch_sources}
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/hal/vsf_hal.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
    "${VSF_ROOT}/source/kernel/vsf_os.c"
    "${VSF_ROOT}/source/kernel/task/vsf_thread.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/service/vsf_service.c"
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/queue_stream/vsf_queue_stream.c"
    "${VSF_ROOT}/source/component/fs/vsf_fs.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
)

vsf_configure_host_test(test_linux_proc_sig_integ
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
    DEFINITIONS
        __VSF__
        ${_linux_proc_sig_platform_defs}
    DRIVER_HEADER "linux_proc_sig_driver.h"
)

target_link_libraries(test_linux_proc_sig_integ PRIVATE ${_linux_proc_sig_platform_libs})

add_test(NAME vsf_linux_proc_sig_integ COMMAND test_linux_proc_sig_integ --run "*")
set_tests_properties(vsf_linux_proc_sig_integ PROPERTIES TIMEOUT 30 LABELS "integration;shell;linux")
