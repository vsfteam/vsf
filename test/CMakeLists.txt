cmake_minimum_required(VERSION 3.16)
project(vsf_host_tests C)

enable_testing()
find_package(Python3 REQUIRED COMPONENTS Interpreter)

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_TSAN "Enable ThreadSanitizer (TSan) for multi-threaded tests" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

set(VSF_TEST_MODULE "all" CACHE STRING "Optional module label filter (all, hal, crypto, usb)")
set(VSF_TEST_JOBS "4" CACHE STRING "Parallel jobs for coverage and mutation targets")
set(VSF_COVERAGE_BADGE_JSON "" CACHE FILEPATH "Optional Shields.io coverage badge JSON path")
set(VSF_MUTATE_BADGE_JSON "" CACHE FILEPATH "Optional Shields.io mutation badge JSON path")
set(VSF_MUTATE_MAX_PER_FILE "20" CACHE STRING "Max mutants per C source file (0 = all)")

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/vsf_test_helpers.cmake")

add_subdirectory(unit/component/av/audio)
add_subdirectory(unit/component/btstack)
add_subdirectory(unit/component/crypto/hash/crc)
add_subdirectory(unit/component/input/touchscreen)
add_subdirectory(unit/component/test/vsf_test)
add_subdirectory(unit/component/ui/tgui)
add_subdirectory(unit/component/ui/tgui_sv_no_corner)
add_subdirectory(unit/component/usb/device)
add_subdirectory(unit/component/usb/driver/dcd/usbip_dcd)
add_subdirectory(unit/hal)
add_subdirectory(unit/hal/sthal)
add_subdirectory(unit/kernel)
add_subdirectory(unit/service/dynarr)
add_subdirectory(unit/service/json)
add_subdirectory(unit/service/json_bounds)
add_subdirectory(unit/service/mem_stream)
add_subdirectory(unit/service/pbuf)
add_subdirectory(unit/service/pool)
add_subdirectory(unit/service/stream)
add_subdirectory(unit/service/trace)
add_subdirectory(unit/service/trace_fini)
add_subdirectory(unit/utilities/compiler)
add_subdirectory(unit/utilities/slist)
add_subdirectory(utilities/sim_clock)
if(EXISTS "${VSF_ROOT}/source/component/3rd-party/coremark/raw/core_main.c")
    add_subdirectory(module/component/coremark)
endif()
add_subdirectory(module/component/audio_codec_perf)
add_subdirectory(module/component/audio_dsp_perf)
add_subdirectory(module/component/cpu_mem_perf)
add_subdirectory(module/component/crypto_perf)
add_subdirectory(module/component/fuzz_replay)
add_subdirectory(module/component/storage_perf)
add_subdirectory(module/hal/common_regression)
add_subdirectory(module/hal/driver/common)
add_subdirectory(module/hal/fault_recovery)
add_subdirectory(module/hal/spec)
add_subdirectory(module/kernel/perf)
add_subdirectory(module/kernel/spec)
add_subdirectory(module/service/heap_perf)
add_subdirectory(module/service/simple_stream/stream_mech)
add_subdirectory(module/utilities/sim_clock)
add_subdirectory(integration/component/ui/tgui_system)
add_subdirectory(fuzz/tgui)
add_subdirectory(integration/hal)
add_subdirectory(integration/kernel/irq_eda_deadline)
add_subdirectory(spec/diff/hal)

if(WIN32 AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    add_subdirectory(module/hal/arch/x86/win)
    add_subdirectory(module/hal/driver/x86/win/rtc)
    add_subdirectory(module/hal/driver/x86/win/uart)

    set(VSF_USBIP_AUDIO_VARIANT thread)
    add_subdirectory(integration/component/usb/usbip_audio usbip_thread)

    set(VSF_USBIP_AUDIO_VARIANT fiber)
    add_subdirectory(integration/component/usb/usbip_audio usbip_fiber)
    unset(VSF_USBIP_AUDIO_VARIANT)
endif()

if((WIN32 OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND EXISTS "${VSF_ROOT}/source/component/usb/driver/dcd/usbip_dcd/backend/vsf_usbip_dcd_posix.c"))
   AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    add_subdirectory(integration/component/usb/usbip_class_e2e)
    add_subdirectory(integration/component/usb/usbip_std_itf_replay)
    add_subdirectory(integration/component/usb/usbd_dfu_usbip)
endif()

if((WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux") AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    add_subdirectory(spec/diff/usb)
endif()

set(VSF_HAL_CORE_SOURCES
    source/hal/driver/common/i2c/mrequest_i2c.c
    source/hal/driver/common/i2c/multiplex_i2c.c
    source/hal/driver/common/spi/fifo2req_spi.c
    source/hal/driver/common/spi/multiplex_spi.c
    source/hal/driver/common/usart/fifo2req_usart.c
    source/hal/driver/common/gpio/exti_gpio.c
)

if(VSF_HAL_TEST_COVERAGE)
    set(_cov_hal_items "")
    foreach(_t IN LISTS VSF_HAL_COMMON_REG_TARGETS VSF_HAL_DRIVER_DIFF_TARGETS)
        list(APPEND _cov_hal_items "\"$<TARGET_FILE:${_t}>\"")
    endforeach()
    string(JOIN "\n    " _cov_hal_joined ${_cov_hal_items})

    file(GENERATE
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/coverage_config.cmake"
        CONTENT
"set(VSF_COV_OBJECTS_hal
    ${_cov_hal_joined}
)
set(VSF_COV_SOURCES_hal
    \"source/hal/driver/common/\"
)
set(VSF_COV_OBJECTS_crypto
    \"$<TARGET_FILE:test_crc>\"
)
set(VSF_COV_SOURCES_crypto
    \"source/component/crypto/hash/crc/vsf_crc.c\"
)
set(VSF_COV_OBJECTS_service
    \"$<TARGET_FILE:test_dynarr>\"
    \"$<TARGET_FILE:test_json>\"
    \"$<TARGET_FILE:test_json_unit>\"
    \"$<TARGET_FILE:test_mem_stream_unit>\"
    \"$<TARGET_FILE:test_pbuf_unit>\"
    \"$<TARGET_FILE:test_pool>\"
    \"$<TARGET_FILE:test_stream_writer>\"
    \"$<TARGET_FILE:test_trace_assert>\"
    \"$<TARGET_FILE:test_trace_fini_unit>\"
)
set(VSF_COV_SOURCES_service
    \"source/service/dynarr/vsf_dynarr.c\"
    \"source/service/json/vsf_json.c\"
    \"source/service/simple_stream/mem_stream/vsf_mem_stream.c\"
    \"source/service/pbuf/vsf_pbuf.c\"
    \"source/service/pool/vsf_pool.c\"
    \"source/service/stream/vsf_stream_writer.c\"
    \"source/service/trace/vsf_trace.c\"
)
set(VSF_COV_OBJECTS_test
    \"$<TARGET_FILE:test_vsf_test>\"
)
set(VSF_COV_SOURCES_test
    \"source/component/test/vsf_test/\"
)
set(VSF_COV_OBJECTS_audio
    \"$<TARGET_FILE:test_audio>\"
)
set(VSF_COV_SOURCES_audio
    \"source/component/av/audio/\"
)
set(VSF_COV_OBJECTS_usb
    \"$<TARGET_FILE:test_usbd_hid_qa_unit>\"
    \"$<TARGET_FILE:test_usbd_dfu_unit>\"
    \"$<TARGET_FILE:test_usbd_uac_unit>\"
    \"$<TARGET_FILE:test_usbd_midi_unit>\"
    \"$<TARGET_FILE:test_usbd_ifs_oob_unit>\"
    \"$<TARGET_FILE:test_usbip_dcd_unit>\"
)
set(VSF_COV_SOURCES_usb
    \"source/component/usb/device/\"
    \"source/component/usb/driver/dcd/usbip_dcd/\"
)
set(VSF_COV_OBJECTS_btstack
    \"$<TARGET_FILE:test_btstack_run_loop>\"
    \"$<TARGET_FILE:test_btstack_run_loop_unprotected>\"
)
set(VSF_COV_SOURCES_btstack
    \"source/component/3rd-party/btstack/port/btstack_run_loop_vsf.c\"
)
"
    )

    set(_vsf_cov_deps
        test_audio
        test_btstack_run_loop
        test_btstack_run_loop_unprotected
        test_crc
        test_dynarr
        test_evtq_list_no_timer
        test_input_touchscreen
        test_json
        test_json_unit
        test_mem_stream_unit
        test_pbuf_unit
        test_pool
        test_sim_clock_worst_case
        test_stream_writer
        test_tgui_fuzz_replay
        test_tgui_sv_no_corner
        test_tgui_unit
        test_trace_assert
        test_trace_fini_unit
        test_vsf_test
        test_usbd_hid_qa_unit
        test_usbd_dfu_unit
        test_usbd_uac_unit
        test_usbd_midi_unit
        test_usbd_ifs_oob_unit
        test_usbip_dcd_unit
        test_utilities_slist
        test_hal_unit_all
        test_hal_sthal
        test_hal_spec_all
        test_spec_runner_unit
        test_kernel_spec_all
        stream_mech_host_test
        test_hal_integ_all
        ${VSF_HAL_COMMON_REG_TARGETS}
        ${VSF_HAL_DRIVER_DIFF_TARGETS}
    )
    foreach(_opt_target IN ITEMS
        test_x86_type_mingw32_guard
        test_x86_type_mingw64_guard
        test_hal_simbus_dual
        test_coremark_host
        test_audio_codec_perf_host
        test_audio_dsp_perf_host
        test_cpu_mem_perf_host
        test_crypto_perf_host
        test_fuzz_replay_host
        test_storage_perf_host
        test_hal_fault_recovery_host
        test_kernel_perf_host
        test_heap_perf_host
        test_irq_eda_deadline_host
        test_tgui_system
    )
        if(TARGET ${_opt_target})
            list(APPEND _vsf_cov_deps ${_opt_target})
        endif()
    endforeach()

    add_custom_target(coverage
        COMMAND "${CMAKE_COMMAND}"
            "-DREPO_ROOT=${VSF_ROOT}"
            "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
            "-DCTEST_CMD=${CMAKE_CTEST_COMMAND}"
            "-DMODULE=${VSF_TEST_MODULE}"
            "-DJOBS=${VSF_TEST_JOBS}"
            "-DBADGE_JSON=${VSF_COVERAGE_BADGE_JSON}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/coverage_report.cmake"
        DEPENDS ${_vsf_cov_deps}
        USES_TERMINAL
    )
endif()

add_custom_target(static-analysis
    COMMAND "${CMAKE_COMMAND}"
        "-DREPO_ROOT=${VSF_ROOT}"
        "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}"
        "-DMODULE=${VSF_TEST_MODULE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/static_analysis.cmake"
    USES_TERMINAL
)

add_custom_target(mutate
    COMMAND "${Python3_EXECUTABLE}" "${VSF_ROOT}/test/spec/scripts/c_mutate.py"
        --build-dir "${CMAKE_CURRENT_BINARY_DIR}"
        --test-label hal
        --test-exclude-label tsan
        --max-per-file "${VSF_MUTATE_MAX_PER_FILE}"
        --jobs "${VSF_TEST_JOBS}"
        --badge-json "${VSF_MUTATE_BADGE_JSON}"
        --files ${VSF_HAL_CORE_SOURCES}
    DEPENDS ${VSF_HAL_COMMON_REG_TARGETS} ${VSF_HAL_DRIVER_DIFF_TARGETS}
    WORKING_DIRECTORY "${VSF_ROOT}"
    USES_TERMINAL
)
