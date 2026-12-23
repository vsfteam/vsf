cmake_minimum_required(VERSION 3.16)
project(vsf_usb_spec_diff C)

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_SRC "${VSF_ROOT}/source")

if(WIN32)
    set(VSF_USBH_DIFF_PLATFORM_SOURCES
        "${VSF_SRC}/hal/arch/x86/win/win_generic.c"
    )
    set(VSF_USBH_DIFF_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
        VSF_ARCH_CFG_FIBER_CPU=ENABLED
    )
    set(VSF_USBH_DIFF_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(VSF_USBH_DIFF_PLATFORM_SOURCES
        "${VSF_SRC}/hal/arch/generic/linux/linux_generic.c"
    )
    set(VSF_USBH_DIFF_PLATFORM_DEFS "")
    set(VSF_USBH_DIFF_PLATFORM_LIBS pthread rt)
endif()

add_executable(vsf_usbh_usbip_replay
    "${CMAKE_CURRENT_LIST_DIR}/usbh_usbip_replay.c"
    "${CMAKE_CURRENT_LIST_DIR}/usbh_usbip_hcd.c"
    "${CMAKE_CURRENT_LIST_DIR}/usbh_usbip_wire.c"
    "${VSF_SRC}/component/usb/host/vsf_usbh.c"
    "${VSF_SRC}/component/usb/host/class/HUB/vsf_usbh_HUB.c"
    "${VSF_SRC}/component/usb/host/class/MSC/vsf_usbh_msc.c"
    "${VSF_SRC}/component/usb/host/class/HID/vsf_usbh_HID.c"
    "${VSF_SRC}/component/scsi/vsf_scsi.c"
    ${VSF_USBH_DIFF_PLATFORM_SOURCES}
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

vsf_configure_host_test(vsf_usbh_usbip_replay
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/config"
    DEFINITIONS
        __VSF__
        ${VSF_USBH_DIFF_PLATFORM_DEFS}
)
target_link_libraries(vsf_usbh_usbip_replay PRIVATE ${VSF_USBH_DIFF_PLATFORM_LIBS})
if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set_property(TARGET vsf_usbh_usbip_replay PROPERTY MSVC_RUNTIME_LIBRARY MultiThreadedDebug)
endif()

add_test(NAME usbh_usbip_itf_replay_self_test
    COMMAND ${Python3_EXECUTABLE}
        "${VSF_ROOT}/test/spec/scripts/usbh_usbip_oracle.py"
        --self-test
        --bin $<TARGET_FILE:vsf_usbh_usbip_replay>
)
set_tests_properties(usbh_usbip_itf_replay_self_test PROPERTIES TIMEOUT 60 LABELS "spec;usb;itf")
