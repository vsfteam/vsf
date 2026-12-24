cmake_minimum_required(VERSION 3.16)
project(vsf_usbd_std_itf_diff C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../../.." ABSOLUTE)

if(NOT WIN32 AND NOT (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND
    EXISTS "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"))
    message(FATAL_ERROR "The USBD USB/IP ITF replay harness requires Windows or Linux with vsf_usbip_dcd_posix.c")
endif()

include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_USBD_ITF_COMMON_DIR "${VSF_ROOT}/test/integration/component/usb/common")
set(_USBD_ITF_CFG_DIR "${CMAKE_CURRENT_LIST_DIR}/config")
set(VSF_SRC "${VSF_ROOT}/source")

if(WIN32)
    set(_USBD_ITF_PLATFORM_SOURCES
        "${VSF_SRC}/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_win.c"
        "${VSF_SRC}/hal/arch/x86/win/win_generic.c"
    )
    set(_USBD_ITF_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
        VSF_ARCH_CFG_FIBER_CPU=ENABLED
    )
    set(_USBD_ITF_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_USBD_ITF_PLATFORM_SOURCES
        "${VSF_SRC}/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"
        "${VSF_SRC}/hal/arch/generic/linux/linux_generic.c"
    )
    set(_USBD_ITF_PLATFORM_DEFS "")
    set(_USBD_ITF_PLATFORM_LIBS pthread rt)
endif()

set(_USBD_ITF_CORE_SOURCES
    "${_USBD_ITF_COMMON_DIR}/usbip_e2e_harness.c"
    "${_USBD_ITF_COMMON_DIR}/usbip_e2e_usbip_proto.c"
    "${VSF_SRC}/component/usb/device/vsf_usbd.c"
    "${VSF_SRC}/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
    ${_USBD_ITF_PLATFORM_SOURCES}
    "${VSF_SRC}/hal/arch/vsf_arch_abstraction.c"
    "${VSF_SRC}/kernel/vsf_eda.c"
    "${VSF_SRC}/kernel/vsf_evtq_list.c"
    "${VSF_SRC}/kernel/vsf_kernel_bsp.c"
    "${VSF_SRC}/kernel/vsf_os.c"
    "${VSF_SRC}/kernel/shell/simple/vsf_simple_task.c"
    "${VSF_SRC}/service/vsf_service.c"
    "${VSF_SRC}/service/fifo/vsf_fifo.c"
    "${VSF_SRC}/service/pool/vsf_pool.c"
    "${VSF_SRC}/service/simple_stream/vsf_simple_stream.c"
    "${VSF_SRC}/service/simple_stream/fifo_stream/vsf_fifo_stream.c"
    "${VSF_SRC}/service/simple_stream/block_stream/vsf_block_stream.c"
    "${VSF_SRC}/hal/vsf_hal.c"
    "${VSF_SRC}/utilities/template/vsf_bitmap.c"
    "${VSF_SRC}/utilities/template/vsf_list.c"
)

function(vsf_add_usbd_usbip_itf_target target test_name main_src)
    cmake_parse_arguments(ARG "" "" "EXTRA_SOURCES" ${ARGN})
    vsf_add_host_suite_exe(${target}
        TEST_NAME "${test_name}"
        MAIN "${main_src}"
        SOURCES
            "${CMAKE_CURRENT_LIST_DIR}/usbd_usbip_itf_common.c"
            ${ARG_EXTRA_SOURCES}
            ${_USBD_ITF_CORE_SOURCES}
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}"
            "${_USBD_ITF_CFG_DIR}"
            "${_USBD_ITF_COMMON_DIR}"
        DEFINITIONS
            __VSF__
            ${_USBD_ITF_PLATFORM_DEFS}
        LIBRARIES
            ${_USBD_ITF_PLATFORM_LIBS}
        TIMEOUT 30
        LABELS spec usb
    )
    if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
        set_property(TARGET ${target} PROPERTY MSVC_RUNTIME_LIBRARY MultiThreadedDebug)
    endif()
endfunction()

vsf_add_usbd_usbip_itf_target(vsf_usbd_dfu_usbip_itf
    spec_diff_usbd_dfu_usbip_smoke
    "${CMAKE_CURRENT_LIST_DIR}/usbd_dfu_usbip_itf.c"
    EXTRA_SOURCES
        "${VSF_SRC}/component/usb/device/class/DFU/vsf_usbd_DFU.c"
)

vsf_add_usbd_usbip_itf_target(vsf_usbd_hid_usbip_itf
    spec_diff_usbd_hid_usbip_smoke
    "${CMAKE_CURRENT_LIST_DIR}/usbd_hid_usbip_itf.c"
    EXTRA_SOURCES
        "${VSF_SRC}/component/usb/device/class/HID/vsf_usbd_HID.c"
)

vsf_add_usbd_usbip_itf_target(vsf_usbd_msc_usbip_itf
    spec_diff_usbd_msc_usbip_smoke
    "${CMAKE_CURRENT_LIST_DIR}/usbd_msc_usbip_itf.c"
    EXTRA_SOURCES
        "${VSF_SRC}/component/usb/device/class/MSC/vsf_usbd_MSC.c"
        "${VSF_SRC}/component/scsi/vsf_scsi.c"
        "${VSF_SRC}/component/scsi/driver/virtual_scsi/vsf_virtual_scsi.c"
)
