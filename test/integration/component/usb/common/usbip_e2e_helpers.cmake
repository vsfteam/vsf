include_guard(DIRECTORY)

if(NOT DEFINED VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
endif()

include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_USBIP_E2E_COMMON_DIR "${VSF_ROOT}/test/integration/component/usb/common")

if(WIN32)
    set(VSF_USBIP_E2E_PLATFORM_SOURCES
        "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_win.c"
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
    )
    set(VSF_USBIP_E2E_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
        VSF_ARCH_CFG_FIBER_CPU=ENABLED
    )
    set(VSF_USBIP_E2E_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(VSF_USBIP_E2E_PLATFORM_SOURCES
        "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(VSF_USBIP_E2E_PLATFORM_DEFS "")
    set(VSF_USBIP_E2E_PLATFORM_LIBS pthread rt)
endif()

set(VSF_USBIP_E2E_CORE_SOURCES
    "${VSF_USBIP_E2E_COMMON_DIR}/usbip_e2e_harness.c"
    "${VSF_USBIP_E2E_COMMON_DIR}/usbip_e2e_usbip_proto.c"
    "${VSF_ROOT}/source/component/usb/device/vsf_usbd.c"
    "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
    ${VSF_USBIP_E2E_PLATFORM_SOURCES}
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
    "${VSF_ROOT}/source/kernel/vsf_os.c"
    "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_ROOT}/source/service/vsf_service.c"
    "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
    "${VSF_ROOT}/source/service/pool/vsf_pool.c"
    "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/fifo_stream/vsf_fifo_stream.c"
    "${VSF_ROOT}/source/service/simple_stream/block_stream/vsf_block_stream.c"
    "${VSF_ROOT}/source/hal/vsf_hal.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

function(vsf_add_usbip_e2e_test target)
    cmake_parse_arguments(ARG
        ""
        "TEST_NAME;TIMEOUT;MAIN"
        "SOURCES;INCLUDE_DIRS;DEFINITIONS;LIBRARIES;LABELS"
        ${ARGN}
    )

    if(NOT DEFINED ARG_TIMEOUT OR ARG_TIMEOUT STREQUAL "")
        set(ARG_TIMEOUT 20)
    endif()
    if(NOT ARG_LABELS)
        set(ARG_LABELS integration usb)
    endif()

    vsf_add_host_suite_exe(${target}
        TEST_NAME "${ARG_TEST_NAME}"
        MAIN "${ARG_MAIN}"
        SOURCES
            ${ARG_SOURCES}
            ${VSF_USBIP_E2E_CORE_SOURCES}
        INCLUDE_DIRS
            "${VSF_USBIP_E2E_COMMON_DIR}"
            ${ARG_INCLUDE_DIRS}
        DEFINITIONS
            __VSF__
            ${VSF_USBIP_E2E_PLATFORM_DEFS}
            ${ARG_DEFINITIONS}
        LIBRARIES
            ${VSF_USBIP_E2E_PLATFORM_LIBS}
            ${ARG_LIBRARIES}
        TIMEOUT "${ARG_TIMEOUT}"
        LABELS ${ARG_LABELS}
    )

    if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY MultiThreadedDebug)
    endif()
endfunction()
