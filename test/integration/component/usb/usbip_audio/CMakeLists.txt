cmake_minimum_required(VERSION 3.16)
project(vsf_usbip_audio C)

if(NOT WIN32)
    message(FATAL_ERROR "The USB/IP audio integration test requires Windows")
endif()

get_filename_component(VSF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../.." ABSOLUTE)
set(VSF_CONFIG_PATH "${CMAKE_CURRENT_SOURCE_DIR}")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(VSF_TARGET x64/win)
else()
    set(VSF_TARGET x86/win)
endif()
if(DEFINED VSF_USBIP_AUDIO_VARIANT)
    if(VSF_USBIP_AUDIO_VARIANT STREQUAL "fiber")
        set(_usbip_audio_fiber ON)
    else()
        set(_usbip_audio_fiber OFF)
    endif()
    set(VSF_LIB_NAME "vsf_ua_${VSF_USBIP_AUDIO_VARIANT}")
    set(VSF_TARGET_NAME "vsf_usbip_audio_${VSF_USBIP_AUDIO_VARIANT}")
    set(_usbip_test_prefix "usbip_audio_${VSF_USBIP_AUDIO_VARIANT}")
else()
    option(VSF_USBIP_AUDIO_FIBER "Run the USB/IP audio tests with Fiber scheduling" OFF)
    set(_usbip_audio_fiber ${VSF_USBIP_AUDIO_FIBER})
    set(VSF_TARGET_NAME vsf_usbip_audio)
    set(_usbip_test_prefix "usbip_audio")
endif()
if(_usbip_audio_fiber)
    add_compile_definitions(VSF_ARCH_CFG_FIBER_CPU=ENABLED)
else()
    add_compile_definitions(VSF_ARCH_CFG_FIBER_CPU=DISABLED)
endif()

include("${VSF_PATH}/script/cmake/vsf.cmake")
set(WIN_ARCH "${VSF_PATH}/source/hal/arch/x86/win/win_generic.c")
set(WIN_USBIP "${VSF_PATH}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_win.c")
set(USBIP_DCD "${VSF_PATH}/source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c")
if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(USBIP_AUDIO_FORCE_INCLUDE "/FI${CMAKE_CURRENT_SOURCE_DIR}/heap_probe.h")
else()
    set(USBIP_AUDIO_FORCE_INCLUDE -include "${CMAKE_CURRENT_SOURCE_DIR}/heap_probe.h")
endif()
set_property(SOURCE "${WIN_ARCH}" "${WIN_USBIP}" "${USBIP_DCD}" APPEND PROPERTY
    COMPILE_OPTIONS ${USBIP_AUDIO_FORCE_INCLUDE})
set_property(SOURCE "${WIN_ARCH}" APPEND PROPERTY COMPILE_DEFINITIONS VSF_USBIP_AUDIO_WRAP_HEAP)
set_property(SOURCE "${USBIP_DCD}" APPEND PROPERTY COMPILE_DEFINITIONS VSF_USBIP_AUDIO_WRAP_URB_ALLOC)
target_sources(${VSF_TARGET_NAME} PRIVATE audio_device.c)
target_link_libraries(${VSF_TARGET_NAME} PRIVATE ws2_32)

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME ${_usbip_test_prefix}_downlink
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/downlink.py" "$<TARGET_FILE:${VSF_TARGET_NAME}>"
)
add_test(NAME ${_usbip_test_prefix}_heap_preemption
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/downlink.py"
        "$<TARGET_FILE:${VSF_TARGET_NAME}>" --heap-preemption completes
)
set_tests_properties(
    ${_usbip_test_prefix}_downlink
    ${_usbip_test_prefix}_heap_preemption
    PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE LABELS "integration;usb"
)
