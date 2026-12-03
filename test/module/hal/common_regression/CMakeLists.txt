cmake_minimum_required(VERSION 3.16)
project(vsf_hal_common_regression C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(COMMON_SOURCES
    "${VSF_ROOT}/source/hal/driver/common/sdio/sdio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/sdio/sdio_probe.c"
    "${VSF_ROOT}/source/hal/driver/common/rng/rng_common.c"
    "${VSF_ROOT}/source/hal/driver/common/rng/multiplex_rng.c"
    common_reg_arch.c
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_request.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/multiplex_i2c.c"
    "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
    "${VSF_ROOT}/source/hal/driver/common/usart/fifo2req_usart.c"
    "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
    "${VSF_ROOT}/source/hal/driver/common/spi/fifo2req_spi.c"
    "${VSF_ROOT}/source/hal/driver/common/spi/multiplex_spi.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/adc/adc_common.c"
    "${VSF_ROOT}/source/hal/driver/common/dac/dac_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2s/i2s_common.c"
    "${VSF_ROOT}/source/hal/driver/common/flash/flash_common.c"
    "${VSF_ROOT}/source/hal/driver/common/eth/eth_common.c"
    "${VSF_ROOT}/source/hal/driver/common/pwm/pwm_common.c"
    "${VSF_ROOT}/source/hal/driver/common/timer/timer_common.c"
    "${VSF_ROOT}/source/hal/driver/common/wdt/wdt_common.c"
)

function(add_hal_reg_target target)
    add_executable(${target} ${ARGN})
    vsf_configure_host_test(${target}
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
        DRIVER_HEADER "common_reg_driver.h"
    )
endfunction()

add_hal_reg_target(test_trivial test_trivial.c ${COMMON_SOURCES})
add_test(NAME i2c_request_arg_order COMMAND test_trivial i2c_request_arg_order)
add_test(NAME usart_common_fini_assert COMMAND test_trivial usart_common_fini_assert)

add_hal_reg_target(test_i2c_template_cap test_i2c_template_cap.c)
add_test(NAME i2c_template_cap COMMAND test_i2c_template_cap)

add_hal_reg_target(test_fifo2req_spi test_fifo2req_spi.c ${COMMON_SOURCES})
add_test(NAME fifo2req_spi_dup_tx_cpl COMMAND test_fifo2req_spi dup_tx_cpl)
add_test(NAME fifo2req_spi_cancel_resurrect COMMAND test_fifo2req_spi cancel_resurrect)
add_test(NAME fifo2req_spi_count_preserved COMMAND test_fifo2req_spi count_preserved)
add_test(NAME fifo2req_spi_cancel_reuse COMMAND test_fifo2req_spi cancel_reuse)
add_test(NAME fifo2req_spi_capability COMMAND test_fifo2req_spi capability)
add_test(NAME fifo2req_spi_fini_reinit_clean COMMAND test_fifo2req_spi fini_reinit_clean)
add_test(NAME fifo2req_spi_err_irq_passthrough COMMAND test_fifo2req_spi err_irq_passthrough)
add_test(NAME fifo2req_spi_irq_mutual_excl COMMAND test_fifo2req_spi irq_mutual_excl)
add_test(NAME fifo2req_spi_init_rollback COMMAND test_fifo2req_spi init_rollback)
add_test(NAME fifo2req_spi_cancel_idle_idempotent COMMAND test_fifo2req_spi cancel_idle_idempotent)

add_hal_reg_target(test_multiplex_spi test_multiplex_spi.c ${COMMON_SOURCES})
add_test(NAME mspi_irq_disable_shared COMMAND test_multiplex_spi irq_disable_shared)
add_test(NAME mspi_cs_inactive_non_holder COMMAND test_multiplex_spi cs_inactive_non_holder)
add_test(NAME mspi_cancel_queued COMMAND test_multiplex_spi cancel_queued)
add_test(NAME mspi_issue2_no_user_cpl COMMAND test_multiplex_spi issue2_no_user_cpl)
add_test(NAME mspi_auto_cs_repeat COMMAND test_multiplex_spi auto_cs_repeat)
add_test(NAME mspi_cancel_head_advances COMMAND test_multiplex_spi cancel_head_advances)
add_test(NAME mspi_cs_inactive_non_holder_preserves_cs COMMAND test_multiplex_spi cs_inactive_non_holder_preserves_cs)
add_test(NAME mspi_reconf_init_clears_irq COMMAND test_multiplex_spi reconf_init_clears_irq)

if(EXISTS "${VSF_ROOT}/source/hal/driver/common/spi/gpio_cs_spi.c")
    add_hal_reg_target(test_gpio_cs_spi
        test_gpio_cs_spi.c
        "${VSF_ROOT}/source/hal/driver/common/spi/gpio_cs_spi.c"
        ${COMMON_SOURCES}
    )
    add_test(NAME gpio_cs_spi_capability COMMAND test_gpio_cs_spi capability)
    add_test(NAME gpio_cs_spi_preload_no_glitch COMMAND test_gpio_cs_spi preload_no_glitch)
    add_test(NAME gpio_cs_spi_cs_active_inactive COMMAND test_gpio_cs_spi cs_active_inactive)
    add_test(NAME gpio_cs_spi_out_of_range COMMAND test_gpio_cs_spi out_of_range)
    add_test(NAME gpio_cs_spi_auto_deassert COMMAND test_gpio_cs_spi auto_deassert)
    add_test(NAME gpio_cs_spi_isr_and_mode_hook COMMAND test_gpio_cs_spi isr_and_mode_hook)
endif()

add_hal_reg_target(test_multiplex_i2c test_multiplex_i2c.c ${COMMON_SOURCES})
add_test(NAME mi2c_irq_disable_internal COMMAND test_multiplex_i2c irq_disable_internal)
add_test(NAME mi2c_late_stop_detect COMMAND test_multiplex_i2c late_stop_detect)
add_test(NAME mi2c_disable_toctou COMMAND test_multiplex_i2c disable_toctou)
add_test(NAME mi2c_unprotected_req_write COMMAND test_multiplex_i2c unprotected_req_write)
add_test(NAME mi2c_transferred_count COMMAND test_multiplex_i2c transferred_count)
add_test(NAME mi2c_queued_is_busy COMMAND test_multiplex_i2c queued_is_busy)
add_test(NAME mi2c_reinit_leak COMMAND test_multiplex_i2c reinit_leak)
add_test(NAME mi2c_queued_start_and_ret COMMAND test_multiplex_i2c queued_start_and_ret)
add_test(NAME mi2c_config_reuse_and_isr_target COMMAND test_multiplex_i2c config_reuse_and_isr_target)
add_test(NAME mi2c_irq_clear_owner_only COMMAND test_multiplex_i2c irq_clear_owner_only)
add_test(NAME mi2c_fini_queued_client COMMAND test_multiplex_i2c fini_queued_client)
add_test(NAME mi2c_fini_inited_client COMMAND test_multiplex_i2c fini_inited_client)

add_hal_reg_target(test_fifo2req_usart test_fifo2req_usart.c ${COMMON_SOURCES})
add_test(NAME f2r_usart_cancel_resurrect COMMAND test_fifo2req_usart cancel_resurrect)
add_test(NAME f2r_usart_spurious_irq COMMAND test_fifo2req_usart spurious_irq)
add_test(NAME f2r_usart_init_rollback COMMAND test_fifo2req_usart init_rollback)
add_test(NAME f2r_usart_protect_active COMMAND test_fifo2req_usart protect_active)
add_test(NAME f2r_usart_fini_reinit_clean COMMAND test_fifo2req_usart fini_reinit_clean)
add_test(NAME f2r_usart_irq_disable_active COMMAND test_fifo2req_usart irq_disable_active)
add_test(NAME f2r_usart_cancel_idle_idempotent COMMAND test_fifo2req_usart cancel_idle_idempotent)

add_hal_reg_target(test_adc test_adc.c ${COMMON_SOURCES})
add_test(NAME adc_common_fini_assert COMMAND test_adc fini_assert)
add_test(NAME adc_default_stubs COMMAND test_adc default_stubs)

add_hal_reg_target(test_adc_remap test_adc_remap.c ${COMMON_SOURCES})
add_test(NAME adc_remap COMMAND test_adc_remap)

add_hal_reg_target(test_dac test_dac.c ${COMMON_SOURCES})
add_test(NAME dac_common_fini_assert COMMAND test_dac fini_assert)
add_test(NAME dac_default_stubs COMMAND test_dac default_stubs)

add_hal_reg_target(test_dac_remap test_dac_remap.c ${COMMON_SOURCES})
add_test(NAME dac_remap COMMAND test_dac_remap)

add_hal_reg_target(test_i2s test_i2s.c ${COMMON_SOURCES})
add_test(NAME i2s_counts_and_fini COMMAND test_i2s counts_and_fini)
add_test(NAME i2s_default_stubs COMMAND test_i2s default_stubs)

add_hal_reg_target(test_i2s_remap
    test_i2s_remap.c
    "${VSF_ROOT}/source/hal/utilities/remap/i2s/vsf_remapped_i2s.c"
    ${COMMON_SOURCES}
)
if(NOT MSVC)
    target_compile_options(test_i2s_remap PRIVATE -Werror=incompatible-pointer-types)
endif()
add_test(NAME i2s_remap COMMAND test_i2s_remap)

add_hal_reg_target(test_flash test_flash.c ${COMMON_SOURCES})
add_test(NAME flash_one_sector_checks COMMAND test_flash one_sector_checks)
add_test(NAME flash_common_null_asserts COMMAND test_flash common_null_asserts)
add_test(NAME flash_default_stubs COMMAND test_flash default_stubs)

add_hal_reg_target(test_spi_nor_flash
    test_spi_nor_flash.c
    common_reg_arch.c
    "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/flash/flash_common.c"
    "${VSF_ROOT}/source/hal/driver/common/flash/spi_nor_flash.c"
)
target_compile_definitions(test_spi_nor_flash PRIVATE VSF_HAL_USE_SPI_NOR=ENABLED)
foreach(case disable geometry range ready submit callback)
    add_test(NAME spi_nor_flash_${case} COMMAND test_spi_nor_flash ${case})
endforeach()

add_hal_reg_target(test_flash_guard test_flash_guard.c)
add_test(NAME flash_interface_guard COMMAND test_flash_guard)

add_hal_reg_target(test_eth test_eth.c ${COMMON_SOURCES})
add_test(NAME eth_default_stubs COMMAND test_eth default_stubs)
add_test(NAME eth_common_null_asserts COMMAND test_eth common_null_asserts)

add_hal_reg_target(test_eth_remap test_eth_remap.c ${COMMON_SOURCES})
if(NOT MSVC)
    target_compile_options(test_eth_remap PRIVATE -Werror=incompatible-pointer-types)
endif()
add_test(NAME eth_remap COMMAND test_eth_remap)

add_hal_reg_target(test_pwm test_pwm.c ${COMMON_SOURCES})
add_test(NAME pwm_fini_assert COMMAND test_pwm fini_assert)
add_test(NAME pwm_set_unit_conv COMMAND test_pwm unit_conv)
add_test(NAME pwm_set_zero_freq COMMAND test_pwm zero_freq)

add_hal_reg_target(test_timer_to_pwm test_timer_to_pwm.c ${COMMON_SOURCES})
add_test(NAME pwm_timer_to_pwm_isr COMMAND test_timer_to_pwm)

add_hal_reg_target(test_gpio test_gpio.c ${COMMON_SOURCES})
add_test(NAME gpio_oas_oac_assert COMMAND test_gpio)

add_hal_reg_target(test_gpio64 test_gpio64.c common_reg_arch.c)
target_compile_definitions(test_gpio64 PRIVATE VSF_HW_GPIO_PIN_COUNT=64)
add_test(NAME gpio_switch_dir_64bit COMMAND test_gpio64)

add_hal_reg_target(test_wdt test_wdt.c ${COMMON_SOURCES})
add_test(NAME wdt_disable_no_cap COMMAND test_wdt disable_no_cap)
add_test(NAME wdt_template_cap_macros COMMAND test_wdt cap_macros)

add_hal_reg_target(test_timer test_timer.c ${COMMON_SOURCES})
target_compile_definitions(test_timer PRIVATE
    VSF_TEMPLATE_TIMER_H_PATH="${VSF_ROOT}/source/hal/driver/common/template/vsf_template_timer.h"
)
add_test(NAME timer_default_capability COMMAND test_timer default_capability)
add_test(NAME timer_doc_irq_mask COMMAND test_timer doc_irq_mask)

add_hal_reg_target(test_exti_gpio
    test_exti_gpio.c
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/exti_gpio.c"
    ${COMMON_SOURCES}
)
add_test(NAME exti_gpio_prio_partial_commit COMMAND test_exti_gpio prio_partial_commit)
add_test(NAME exti_gpio_torn_pair COMMAND test_exti_gpio torn_pair)
add_test(NAME exti_gpio_config_mode_rmw COMMAND test_exti_gpio config_mode_rmw)

add_hal_reg_target(test_mrequest_i2c
    test_mrequest_i2c.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${COMMON_SOURCES}
)
add_test(NAME mreq_i2c_busy_reject COMMAND test_mrequest_i2c busy_reject)
add_test(NAME mreq_i2c_err_no_continue COMMAND test_mrequest_i2c err_no_continue)
add_test(NAME mreq_i2c_zero_count_first COMMAND test_mrequest_i2c zero_count_first)
add_test(NAME mreq_i2c_req_protect COMMAND test_mrequest_i2c req_protect)
add_test(NAME mreq_i2c_irq_mask_protect COMMAND test_mrequest_i2c irq_mask_protect)
add_test(NAME mreq_i2c_zero_count_second COMMAND test_mrequest_i2c zero_count_second)
add_test(NAME mreq_i2c_write_cpl_tx_no_leak COMMAND test_mrequest_i2c write_cpl_tx_no_leak)
add_test(NAME mreq_i2c_irq_disable_cpl_busy COMMAND test_mrequest_i2c irq_disable_cpl_busy)
add_test(NAME mreq_i2c_fini_reinit_clean COMMAND test_mrequest_i2c fini_reinit_clean)
add_test(NAME mreq_i2c_init_rollback COMMAND test_mrequest_i2c init_rollback)

add_executable(test_sdio test_sdio.c ${COMMON_SOURCES})
target_include_directories(test_sdio PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_sdio PRIVATE c_std_11)
target_compile_definitions(test_sdio PRIVATE VSF_DRIVER_HEADER="common_reg_driver.h" __CPU_X64__)
if(WIN32)
    target_compile_definitions(test_sdio PRIVATE __WIN__)
else()
    target_compile_definitions(test_sdio PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(test_sdio PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
endif()
add_test(NAME sdio_probe_mmc_full COMMAND test_sdio mmc_full)
add_test(NAME sdio_probe_sdv1_cmd8 COMMAND test_sdio sdv1_cmd8)
add_test(NAME sdio_probe_retry_leak COMMAND test_sdio retry_leak)
add_test(NAME sdio_probe_reprobe_clean COMMAND test_sdio reprobe_clean)
add_test(NAME sdio_probe_bounded_retry COMMAND test_sdio bounded_retry)
add_test(NAME sdio_probe_sd_8bit_reject COMMAND test_sdio sd_8bit_reject)
add_test(NAME sdio_probe_spurious_irq COMMAND test_sdio spurious_irq)
add_test(NAME sdio_probe_protect_active COMMAND test_sdio protect_active)

add_executable(test_sdio_remap test_sdio_remap.c ${COMMON_SOURCES})
target_include_directories(test_sdio_remap PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_sdio_remap PRIVATE c_std_11)
target_compile_definitions(test_sdio_remap PRIVATE VSF_DRIVER_HEADER="common_reg_driver.h" __CPU_X64__)
if(WIN32)
    target_compile_definitions(test_sdio_remap PRIVATE __WIN__)
else()
    target_compile_definitions(test_sdio_remap PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(test_sdio_remap PRIVATE -fms-extensions -Wno-inconsistent-dllimport -Werror=incompatible-pointer-types)
endif()
add_test(NAME sdio_remap COMMAND test_sdio_remap)

add_executable(test_swi test_swi.c common_reg_arch.c)
target_include_directories(test_swi PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_swi PRIVATE c_std_11)
target_compile_definitions(test_swi PRIVATE VSF_DRIVER_HEADER="common_reg_driver.h" __CPU_X64__)
if(WIN32)
    target_compile_definitions(test_swi PRIVATE __WIN__)
else()
    target_compile_definitions(test_swi PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(test_swi PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
endif()
add_test(NAME swi_reload_protected COMMAND test_swi reload_protected)
add_test(NAME swi_disable_clears_slot COMMAND test_swi disable_clears_slot)

add_executable(test_multiplex_rng test_multiplex_rng.c ${COMMON_SOURCES})
target_include_directories(test_multiplex_rng PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_multiplex_rng PRIVATE c_std_11)
target_compile_definitions(test_multiplex_rng PRIVATE VSF_DRIVER_HEADER="common_reg_driver.h" __CPU_X64__)
if(WIN32)
    target_compile_definitions(test_multiplex_rng PRIVATE __WIN__)
else()
    target_compile_definitions(test_multiplex_rng PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(test_multiplex_rng PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
endif()
add_test(NAME mrng_reentry_overwrite COMMAND test_multiplex_rng reentry_overwrite)
add_test(NAME mrng_cb_buffer_match COMMAND test_multiplex_rng cb_buffer_match)
add_test(NAME mrng_fini_in_service COMMAND test_multiplex_rng fini_in_service)
add_test(NAME mrng_start_fail_recover COMMAND test_multiplex_rng start_fail_recover)

get_property(_vsf_hal_reg_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${_vsf_hal_reg_tests} PROPERTIES TIMEOUT 30 LABELS "module;hal")
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    get_property(_vsf_hal_reg_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    set(VSF_HAL_COMMON_REG_TARGETS "${_vsf_hal_reg_targets}" PARENT_SCOPE)
endif()
