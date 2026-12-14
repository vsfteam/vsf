cmake_minimum_required(VERSION 3.16)
project(vsf_hal_sthal_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_STHAL_DIR "${VSF_ROOT}/source/shell/hal/sthal")

set(VSF_HAL_COMMON_DIR "${VSF_ROOT}/source/hal/driver/common")

set(VSF_STHAL_TEST_SOURCES
    test_sthal_main.c
    "${VSF_ROOT}/test/unit/hal/hal_unit_arch.c"
    "${VSF_HAL_COMMON_DIR}/adc/adc_common.c"
    "${VSF_HAL_COMMON_DIR}/dma/dma_common.c"
    "${VSF_HAL_COMMON_DIR}/exti/exti_common.c"
    "${VSF_HAL_COMMON_DIR}/flash/flash_common.c"
    "${VSF_HAL_COMMON_DIR}/gpio/gpio_common.c"
    "${VSF_HAL_COMMON_DIR}/i2c/i2c_common.c"
    "${VSF_HAL_COMMON_DIR}/rtc/rtc_common.c"
    "${VSF_HAL_COMMON_DIR}/spi/spi_common.c"
    "${VSF_HAL_COMMON_DIR}/timer/timer_common.c"
    "${VSF_HAL_COMMON_DIR}/usart/usart_common.c"
    "${VSF_HAL_COMMON_DIR}/wdt/wdt_common.c"
    "${VSF_STHAL_DIR}/sthal.c"
    "${VSF_STHAL_DIR}/sthal_adc.c"
    "${VSF_STHAL_DIR}/sthal_dma.c"
    "${VSF_STHAL_DIR}/sthal_exti.c"
    "${VSF_STHAL_DIR}/sthal_flash.c"
    "${VSF_STHAL_DIR}/sthal_gpio.c"
    "${VSF_STHAL_DIR}/sthal_i2c.c"
    "${VSF_STHAL_DIR}/sthal_irda.c"
    "${VSF_STHAL_DIR}/sthal_qspi.c"
    "${VSF_STHAL_DIR}/sthal_rtc.c"
    "${VSF_STHAL_DIR}/sthal_smartcard.c"
    "${VSF_STHAL_DIR}/sthal_spi.c"
    "${VSF_STHAL_DIR}/sthal_system.c"
    "${VSF_STHAL_DIR}/sthal_tim.c"
    "${VSF_STHAL_DIR}/sthal_uart.c"
    "${VSF_STHAL_DIR}/sthal_uart_internal.c"
    "${VSF_STHAL_DIR}/sthal_usart.c"
    "${VSF_STHAL_DIR}/sthal_wwdg.c"
)

add_executable(test_hal_sthal ${VSF_STHAL_TEST_SOURCES})
vsf_configure_host_test(test_hal_sthal
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_STHAL_DIR}"
    DRIVER_HEADER "sthal_test_driver.h"
)

add_test(NAME hal_sthal_smoke COMMAND test_hal_sthal)
set_tests_properties(hal_sthal_smoke PROPERTIES TIMEOUT 30 LABELS "unit;hal")
