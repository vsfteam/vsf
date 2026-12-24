cmake_minimum_required(VERSION 3.16)
project(vsf_hal_unit_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_HAL_UNIT_SOURCES
    vsf_test_hal_unit_main.c
    hal_unit_arch.c
    ${VSF_TEST_ENGINE_SOURCES}
    test_hal_unit_adc.c
    test_hal_unit_dac.c
    test_hal_unit_dma.c
    test_hal_unit_eth.c
    test_hal_unit_exti.c
    test_hal_unit_flash.c
    test_hal_unit_gpio.c
    test_hal_unit_i2c.c
    test_hal_unit_i2s.c
    test_hal_unit_pm.c
    test_hal_unit_pwm.c
    test_hal_unit_rng.c
    test_hal_unit_rtc.c
    test_hal_unit_sdio.c
    test_hal_unit_spi.c
    test_hal_unit_timer.c
    test_hal_unit_usart.c
    test_hal_unit_wdt.c
)

add_executable(test_hal_unit_all ${VSF_HAL_UNIT_SOURCES})
vsf_configure_host_test(test_hal_unit_all
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "hal_unit_driver.h"
)

add_test(NAME hal_unit_all COMMAND test_hal_unit_all --run "*")
set_tests_properties(hal_unit_all PROPERTIES TIMEOUT 30 LABELS "unit;hal")

add_executable(test_hal_adc_oneshot_async
    test_hal_adc_oneshot_async.c
    hal_unit_arch.c
    ${VSF_TEST_ENGINE_SOURCES}
    "${VSF_ROOT}/source/hal/driver/common/adc/adc_common.c"
    "${VSF_ROOT}/test/module/hal/driver/adc/vsf_test_adc_oneshot.c"
)
vsf_configure_host_test(test_hal_adc_oneshot_async
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/module/hal/driver/adc"
    DRIVER_HEADER "hal_unit_driver.h"
    DEFINITIONS
        VSF_TRACE_CFG_LINEEND="\\n"
)

add_test(NAME hal_adc_oneshot_async COMMAND test_hal_adc_oneshot_async)
set_tests_properties(hal_adc_oneshot_async PROPERTIES TIMEOUT 30 LABELS "unit;hal")
