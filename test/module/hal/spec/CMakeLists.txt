cmake_minimum_required(VERSION 3.16)
project(vsf_hal_spec_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_HAL_SPEC_COMMON_SOURCES
    ${VSF_TEST_ENGINE_SPEC_SOURCES}
    "${VSF_ROOT}/test/unit/hal/hal_unit_arch.c"
    "${VSF_ROOT}/source/hal/driver/common/adc/adc_common.c"
    "${VSF_ROOT}/source/hal/driver/common/dac/dac_common.c"
    "${VSF_ROOT}/source/hal/driver/common/dma/dma_common.c"
    "${VSF_ROOT}/source/hal/driver/common/eth/eth_common.c"
    "${VSF_ROOT}/source/hal/driver/common/exti/exti_common.c"
    "${VSF_ROOT}/source/hal/driver/common/flash/flash_common.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2s/i2s_common.c"
    "${VSF_ROOT}/source/hal/driver/common/pwm/pwm_common.c"
    "${VSF_ROOT}/source/hal/driver/common/rng/rng_common.c"
    "${VSF_ROOT}/source/hal/driver/common/rtc/rtc_common.c"
    "${VSF_ROOT}/source/hal/driver/common/sdio/sdio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
    "${VSF_ROOT}/source/hal/driver/common/timer/timer_common.c"
    "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
    "${VSF_ROOT}/source/hal/driver/common/wdt/wdt_common.c"
)

set(VSF_HAL_SPEC_SUITE_SOURCES
    vsf_test_hal_spec_adc.c
    vsf_test_hal_spec_dac.c
    vsf_test_hal_spec_dma.c
    vsf_test_hal_spec_eth.c
    vsf_test_hal_spec_exti.c
    vsf_test_hal_spec_flash.c
    vsf_test_hal_spec_gpio.c
    vsf_test_hal_spec_sync.c
    vsf_test_hal_spec_i2c.c
    vsf_test_hal_spec_i2s.c
    vsf_test_hal_spec_pm.c
    vsf_test_hal_spec_pwm.c
    vsf_test_hal_spec_rng.c
    vsf_test_hal_spec_rtc.c
    vsf_test_hal_spec_sdio.c
    vsf_test_hal_spec_spi.c
    vsf_test_hal_spec_timer.c
    vsf_test_hal_spec_usart.c
    vsf_test_hal_spec_wdt.c
    "${VSF_ROOT}/test/module/hal/arch/spec/vsf_test_arch_spec.c"
)

function(configure_hal_spec_target target)
    vsf_configure_host_test(${target}
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}/mock"
            "${CMAKE_CURRENT_LIST_DIR}"
            "${VSF_ROOT}/test/module/hal/arch/spec"
            "${VSF_ROOT}/test/unit/hal"
        DRIVER_HEADER "hal_unit_driver.h"
        DEFINITIONS
            VSF_TEST_CFG_SPEC_RUNNER=ENABLED
            VSF_TEST_CFG_SPEC_SEQ=ENABLED
            VSF_TEST_CFG_ASSERT_TRAP=ENABLED
    )
endfunction()

add_executable(test_hal_spec_all
    mock/vsf_test_hal_spec_main.c
    mock/hal_spec_mock_driver.c
    ${VSF_HAL_SPEC_SUITE_SOURCES}
    ${VSF_HAL_SPEC_COMMON_SOURCES}
)
configure_hal_spec_target(test_hal_spec_all)
target_compile_definitions(test_hal_spec_all PRIVATE VSF_SPEC_BUF_SIZE=4096u)
add_test(NAME hal_spec_all COMMAND test_hal_spec_all --run "*")
set_tests_properties(hal_spec_all PROPERTIES TIMEOUT 30 LABELS "module;hal;hal_spec")

add_executable(test_spec_runner_unit
    test_spec_runner_unit.c
    mock/hal_spec_mock_driver.c
    vsf_test_hal_spec_flash.c
    vsf_test_hal_spec_sync.c
    ${VSF_TEST_ENGINE_SPEC_SOURCES}
    "${VSF_ROOT}/source/hal/driver/common/flash/flash_common.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/exti/exti_common.c"
    "${VSF_ROOT}/test/module/hal/arch/spec/vsf_test_arch_spec.c"
    "${VSF_ROOT}/test/unit/hal/hal_unit_arch.c"
)
configure_hal_spec_target(test_spec_runner_unit)
add_test(NAME spec_runner_unit COMMAND test_spec_runner_unit)
set_tests_properties(spec_runner_unit PROPERTIES TIMEOUT 30 LABELS "module;hal;hal_spec;unit")

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_FOUND)
    add_test(NAME hal_spec_param_fuzzer
        COMMAND ${Python3_EXECUTABLE}
            "${VSF_ROOT}/test/spec/scripts/vsf_param_fuzzer.py"
            --self-test
            --bin $<TARGET_FILE:test_hal_spec_all>
    )
    set_tests_properties(hal_spec_param_fuzzer PROPERTIES TIMEOUT 30 LABELS "module;hal;hal_spec;fuzz")

    add_test(NAME hal_spec_quint_itf_replay
        COMMAND ${Python3_EXECUTABLE}
            "${VSF_ROOT}/test/spec/scripts/quint_itf_to_vt_seq.py"
            --self-test
            --bin $<TARGET_FILE:test_hal_spec_all>
    )
    set_tests_properties(hal_spec_quint_itf_replay PROPERTIES TIMEOUT 120 LABELS "module;hal;hal_spec;itf")
endif()
