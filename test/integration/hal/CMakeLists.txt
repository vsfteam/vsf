cmake_minimum_required(VERSION 3.16)
project(vsf_hal_integ_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(VSF_HAL_INTEG_COMMON_SOURCES
    ${VSF_TEST_ENGINE_SPEC_SOURCES}
    "${VSF_ROOT}/test/module/hal/spec/vsf_test_hal_spec_flash.c"
    "${VSF_ROOT}/test/module/hal/spec/vsf_test_hal_spec_sync.c"
    "${VSF_ROOT}/test/unit/hal/hal_unit_arch.c"
    "${VSF_ROOT}/test/module/hal/spec/mock/hal_spec_mock_driver.c"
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

set(VSF_HAL_INTEG_SUITE_SOURCES
    vsf_test_hal_integ_spi_master_slave.c
    vsf_test_hal_integ_i2c_master_slave.c
    vsf_test_hal_integ_usart_duplex.c
    vsf_test_hal_integ_dma_xfer.c
    vsf_test_hal_integ_gpio_exti.c
    vsf_test_hal_integ_timer_pwm.c
    vsf_test_hal_integ_adc_dac_loop.c
    vsf_test_hal_integ_flash_rw.c
    vsf_test_hal_integ_wdt_reset.c
    vsf_test_hal_integ_rtc_alarm.c
    vsf_test_hal_integ_rng_sample.c
    vsf_test_hal_integ_i2s_stream.c
    vsf_test_hal_integ_eth_frame.c
    vsf_test_hal_integ_sdio_cmd.c
    vsf_test_hal_integ_pm_mode.c
    systimer_drift/vsf_test_systimer_drift.c
    irq_storm_liveness/vsf_test_irq_storm_liveness.c
    dma_cyclic_coherency/vsf_test_dma_cyclic_coherency.c
    multicore_wakeup/vsf_test_multicore_wakeup.c
)

add_executable(test_hal_integ_all
    vsf_test_hal_integ_main.c
    ${VSF_HAL_INTEG_SUITE_SOURCES}
    ${VSF_HAL_INTEG_COMMON_SOURCES}
)
vsf_configure_host_test(test_hal_integ_all
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${CMAKE_CURRENT_LIST_DIR}/systimer_drift"
        "${CMAKE_CURRENT_LIST_DIR}/irq_storm_liveness"
        "${CMAKE_CURRENT_LIST_DIR}/dma_cyclic_coherency"
        "${CMAKE_CURRENT_LIST_DIR}/multicore_wakeup"
        "${VSF_ROOT}/test/integration/common"
        "${VSF_ROOT}/test/module/hal/spec"
        "${VSF_ROOT}/test/module/hal/spec/mock"
        "${VSF_ROOT}/test/unit/hal"
    DRIVER_HEADER "hal_unit_driver.h"
    DEFINITIONS
        VSF_TEST_CFG_SPEC_RUNNER=ENABLED
        VSF_TEST_CFG_SPEC_SEQ=ENABLED
)

add_test(NAME hal_integ_all COMMAND test_hal_integ_all --run "*")
set_tests_properties(hal_integ_all PROPERTIES TIMEOUT 60 LABELS "integration;hal;hal_integ;realtime")

if(EXISTS "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_bus_ipc.c")
    add_executable(test_hal_simbus_dual
        simbus_dual/vsf_test_hal_simbus_dual.c
        simbus_dual/vsf_test_simbus_dual_spi.c
        simbus_dual/vsf_test_simbus_dual_i2c.c
        simbus_dual/vsf_test_simbus_dual_usart.c
        simbus_dual/vsf_test_simbus_dual_gpio.c
        "${VSF_ROOT}/test/unit/hal/hal_unit_arch.c"
        ${VSF_TEST_ENGINE_SOURCES}
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_bus_ipc.c"
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_spi.c"
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_i2c.c"
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_usart.c"
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_gpio.c"
        "${VSF_ROOT}/source/hal/driver/vsf/simbus/vsf_sim_exti.c"
        "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
        "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
        "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
        "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
        "${VSF_ROOT}/source/hal/driver/common/exti/exti_common.c"
    )
    vsf_configure_host_test(test_hal_simbus_dual
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}"
            "${CMAKE_CURRENT_LIST_DIR}/simbus_dual"
            "${VSF_ROOT}/test/unit/hal"
        DRIVER_HEADER "hal_unit_driver.h"
        DEFINITIONS VSF_HAL_USE_SIMBUS=1
    )
    if(NOT WIN32)
        target_link_libraries(test_hal_simbus_dual PRIVATE pthread rt)
    endif()

    add_test(NAME hal_simbus_dual COMMAND test_hal_simbus_dual --run "*")
    set_tests_properties(hal_simbus_dual PROPERTIES TIMEOUT 30 LABELS "integration;hal;hal_integ;simbus")
endif()

add_subdirectory(multicore)
target_sources(test_hal_integ_all PRIVATE $<TARGET_OBJECTS:vsf_test_multicore_shm>)
target_include_directories(test_hal_integ_all PRIVATE "${CMAKE_CURRENT_LIST_DIR}/multicore")

add_subdirectory(mixed_load)
target_sources(test_hal_integ_all PRIVATE $<TARGET_OBJECTS:vsf_test_mixed_load>)
target_include_directories(test_hal_integ_all PRIVATE "${CMAKE_CURRENT_LIST_DIR}/mixed_load")

add_subdirectory(soak)
target_sources(test_hal_integ_all PRIVATE $<TARGET_OBJECTS:vsf_test_resource_soak>)
target_include_directories(test_hal_integ_all PRIVATE "${CMAKE_CURRENT_LIST_DIR}/soak")

find_package(Python3 COMPONENTS Interpreter)
find_program(VSF_QEMU_SYSTEM_ARM qemu-system-arm)
find_program(VSF_ARM_NONE_EABI_GCC arm-none-eabi-gcc)
if(Python3_FOUND AND VSF_QEMU_SYSTEM_ARM AND VSF_ARM_NONE_EABI_GCC
   AND NOT VSF_HAL_TEST_SANITIZERS AND NOT VSF_HAL_TEST_TSAN AND NOT VSF_HAL_TEST_COVERAGE)
    add_test(
        NAME hal_integ_arm_versatilepb_sdio
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_LIST_DIR}/arm_versatilepb_sdio/run_qemu_sdio.py"
            --qemu "${VSF_QEMU_SYSTEM_ARM}"
    )
    set_tests_properties(hal_integ_arm_versatilepb_sdio PROPERTIES
        TIMEOUT 90
        LABELS "integration;hal;hal_integ;qemu;sdio"
    )
else()
    message(STATUS "Skipping hal_integ_arm_versatilepb_sdio (requires Python3, qemu-system-arm, arm-none-eabi-gcc)")
endif()
