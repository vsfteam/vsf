cmake_minimum_required(VERSION 3.16)
project(vsf_hal_vendor_unit_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VENDOR_ARCH_SOURCE
    "${CMAKE_CURRENT_LIST_DIR}/common/vendor_test_arch.c"
)

# 1. Nuvoton M480 (usart.c)
add_executable(test_m480_usart
    "${CMAKE_CURRENT_LIST_DIR}/m480/test_m480_usart.c"
    "${VSF_ROOT}/source/hal/driver/Nuvoton/M480/common/usart/usart.c"
    ${VENDOR_ARCH_SOURCE}
)
vsf_configure_host_test(test_m480_usart
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/m480/include"
    DRIVER_HEADER "m480_mock_driver.h"
    DEFINITIONS VSF_REAL_USART_TEMPLATE_H="${VSF_ROOT}/source/hal/driver/common/usart/usart_template.h"
)
add_test(NAME m480_usart_disable_is_enabled COMMAND test_m480_usart disable_is_enabled)

# 2. RaspberryPi RP2040 (rtc.c)
add_executable(test_rp2040_rtc
    "${CMAKE_CURRENT_LIST_DIR}/rp2040/test_rp2040_rtc.c"
    "${VSF_ROOT}/source/hal/driver/RaspberryPi/RP2040/rtc/rtc.c"
    ${VENDOR_ARCH_SOURCE}
)
vsf_configure_host_test(test_rp2040_rtc
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/rp2040/include"
    DRIVER_HEADER "rp2040_mock_driver.h"
)
add_test(NAME rp2040_rtc_dotw_get COMMAND test_rp2040_rtc dotw_get)
add_test(NAME rp2040_rtc_dotw_roundtrip COMMAND test_rp2040_rtc dotw_roundtrip)
add_test(NAME rp2040_rtc_epoch_and_alarm COMMAND test_rp2040_rtc epoch_and_alarm)

set_tests_properties(
    m480_usart_disable_is_enabled
    rp2040_rtc_dotw_get
    rp2040_rtc_dotw_roundtrip
    rp2040_rtc_epoch_and_alarm
    PROPERTIES TIMEOUT 30 LABELS "unit;hal;vendor"
)
