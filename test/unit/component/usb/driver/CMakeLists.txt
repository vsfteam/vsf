cmake_minimum_required(VERSION 3.16)
project(vsf_usb_driver_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(USB_UNIT_COMMON_DIR "${CMAKE_CURRENT_LIST_DIR}/common")

add_library(vsf_usb_unit_os STATIC
    "${USB_UNIT_COMMON_DIR}/usb_unit_os.c"
)
target_include_directories(vsf_usb_unit_os PRIVATE "${USB_UNIT_COMMON_DIR}")
target_compile_features(vsf_usb_unit_os PRIVATE c_std_11)
if(NOT WIN32)
    target_link_libraries(vsf_usb_unit_os PRIVATE pthread)
endif()
if(NOT MSVC AND VSF_HAL_TEST_SANITIZERS)
    target_compile_options(vsf_usb_unit_os PRIVATE
        -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
    )
    target_link_options(vsf_usb_unit_os PRIVATE
        -fsanitize=address,undefined -fno-sanitize-recover=all
    )
endif()
if(NOT MSVC AND VSF_HAL_TEST_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    target_compile_options(vsf_usb_unit_os PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    target_link_options(vsf_usb_unit_os PRIVATE -fprofile-instr-generate -fcoverage-mapping)
endif()

set(USB_UNIT_SHARED_SOURCES
    "${USB_UNIT_COMMON_DIR}/mock_usb_arch.c"
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

function(vsf_add_usb_driver_unit target test_name)
    cmake_parse_arguments(ARG
        ""
        ""
        "SOURCES;INCLUDE_DIRS;LIBRARIES;EXTRA_COMPILE_OPTIONS"
        ${ARGN}
    )

    add_executable(${target}
        ${ARG_SOURCES}
        ${USB_UNIT_SHARED_SOURCES}
    )

    vsf_configure_host_test(${target}
        INCLUDE_DIRS ${ARG_INCLUDE_DIRS} "${USB_UNIT_COMMON_DIR}"
        DRIVER_HEADER "usb_unit_driver.h"
        DEFINITIONS VSF_ARCH_HEADER="mock_usb_arch.h"
        EXTRA_COMPILE_OPTIONS ${ARG_EXTRA_COMPILE_OPTIONS}
    )

    target_link_libraries(${target} PRIVATE vsf_usb_unit_os ${ARG_LIBRARIES})

    add_test(NAME ${test_name} COMMAND ${target})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 30 LABELS "unit;usb")
endfunction()

vsf_add_usb_driver_unit(test_usbip_dcd vsf_usbip_dcd_unit
    SOURCES
        dcd/usbip_dcd/test_usbip_dcd.c
        "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/dcd/usbip_dcd"
)

vsf_add_usb_driver_unit(test_usbip_dcd_lwip vsf_usbip_dcd_lwip_unit
    SOURCES
        dcd/usbip_dcd/lwip/test_usbip_dcd_lwip.c
        "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_lwip.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/dcd/usbip_dcd/lwip"
        "${CMAKE_CURRENT_LIST_DIR}/dcd/usbip_dcd/lwip_mock"
)

if(WIN32 AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    vsf_add_usb_driver_unit(test_usbip_dcd_win vsf_usbip_dcd_win_unit
        SOURCES
            dcd/usbip_dcd/win/test_usbip_dcd_win.c
            "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
            "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_win.c"
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}/dcd/usbip_dcd/win"
        LIBRARIES
            ws2_32
    )
endif()

vsf_add_usb_driver_unit(test_dwcotg vsf_dwcotg_unit
    SOURCES
        otg/dwcotg/test_dwcotg.c
        "${VSF_ROOT}/source/component/usb/driver/otg/dwcotg/vsf_dwcotg_common.c"
        "${VSF_ROOT}/source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/otg/dwcotg"
)

vsf_add_usb_driver_unit(test_musb_fdrc vsf_musb_fdrc_unit
    SOURCES
        otg/musb_fdrc/test_musb_fdrc.c
        "${VSF_ROOT}/source/component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.c"
        "${VSF_ROOT}/source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_dcd.c"
        "${VSF_ROOT}/source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/otg/musb_fdrc"
)

vsf_add_usb_driver_unit(test_libusb_hcd vsf_libusb_hcd_unit
    SOURCES
        hcd/libusb_hcd/test_libusb_hcd.c
        "${VSF_ROOT}/source/component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/hcd/libusb_hcd"
)

vsf_add_usb_driver_unit(test_winusb_hcd vsf_winusb_hcd_unit
    SOURCES
        hcd/winusb_hcd/test_winusb_hcd.c
        "${VSF_ROOT}/source/component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}/hcd/winusb_hcd/mock_winapi"
        "${CMAKE_CURRENT_LIST_DIR}/hcd/winusb_hcd"
    EXTRA_COMPILE_OPTIONS
        -Wno-unknown-pragmas
)
