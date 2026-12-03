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
add_subdirectory(unit/component/crypto/hash/crc)
add_subdirectory(unit/component/test/vsf_test)
add_subdirectory(unit/hal)
add_subdirectory(unit/service/trace)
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
add_subdirectory(integration/hal)
add_subdirectory(integration/kernel/irq_eda_deadline)
add_subdirectory(spec/diff/hal)
add_subdirectory(module/component/av/audio/audio_diff)
add_subdirectory(module/component/crypto/hash/crc/crc_diff)
add_subdirectory(module/component/input/input_gamepad_diff)
add_subdirectory(module/component/input/input_hid_diff)
add_subdirectory(module/component/tcpip/netdrv/tcpip_diff)
add_subdirectory(module/component/ui/disp/disp_fb_diff)
add_subdirectory(module/component/ui/menusys/menusys_diff)
add_subdirectory(module/component/ui/tgui/tgui_diff)
add_subdirectory(module/component/usb/device/class/CDC/usbd_cdcacm_diff)
add_subdirectory(module/component/usb/device/class/DFU/usbd_dfu_diff)
add_subdirectory(module/component/usb/device/class/HID/usbd_hid_diff)
add_subdirectory(module/component/usb/device/class/MSC/usbd_msc_diff)
add_subdirectory(module/component/usb/device/class/UAC/usbd_uac_diff)
add_subdirectory(module/component/usb/device/class/UVC/usbd_uvc_diff)
add_subdirectory(module/component/usb/device/usbd_diff)
add_subdirectory(module/component/usb/driver/dcd/usbip_dcd/usbip_dcd_diff)
add_subdirectory(module/component/usb/driver/otg/musb/fdrc/musb_dcd_diff)
add_subdirectory(module/component/usb/host/class/BTHCI/usbh_bthci_diff)
add_subdirectory(module/component/usb/host/class/HID/usbh_ds4_diff)
add_subdirectory(module/component/usb/host/class/HID/usbh_gamepad_diff)
add_subdirectory(module/component/usb/host/class/HID/usbh_hid_diff)
add_subdirectory(module/component/usb/host/class/HUB/usbh_hub_diff)
add_subdirectory(module/component/usb/host/class/MSC/usbh_msc_diff)
add_subdirectory(module/component/usb/host/class/UAC/usbh_uac_diff)
add_subdirectory(module/component/usb/host/class/XB1/usbh_xb1_diff)
add_subdirectory(module/component/usb/host/class/libusb/usbh_libusb_diff)
add_subdirectory(module/component/usb/host/usbh_diff)
add_subdirectory(module/component/usb/host/usbh_enum_diff)
add_subdirectory(module/component/wifi/wifi_diff)
add_subdirectory(module/kernel/bmpevt_diff)
add_subdirectory(module/kernel/eda_queue_diff)
add_subdirectory(module/kernel/eda_regression)
add_subdirectory(module/kernel/evtq_array_diff)
add_subdirectory(module/kernel/shell/simple/simple_shell_diff)
add_subdirectory(module/kernel/task/task_fsm_pt_diff)
add_subdirectory(module/kernel/task/thread_signal_diff)
add_subdirectory(module/service/distbus/distbus_diff)
add_subdirectory(module/service/dynarr/dynarr_dynstack_diff)
add_subdirectory(module/service/fifo/fifo_diff)
add_subdirectory(module/service/heap/heap_diff)
add_subdirectory(module/service/heap/heap_fit)
add_subdirectory(module/service/heap/heap_regression)
add_subdirectory(module/service/loader/elf/elf_diff)
add_subdirectory(module/service/pbuf/pbuf_diff)
add_subdirectory(module/service/pool/pool_diff)
add_subdirectory(module/service/pool/pool_regression)
add_subdirectory(module/service/stream/pbuf_stream_diff)
add_subdirectory(module/service/trace/trace_diff)
add_subdirectory(module/shell/sys/linux/kernel/core/linux_core_devs_diff)
add_subdirectory(module/utilities/language_extension/simple_sprintf_diff)
add_subdirectory(module/utilities/template/bitmap_diff)
add_subdirectory(module/utilities/template/list_regression)
add_subdirectory(module/utilities/template/slist_alias)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_subdirectory(module/component/fs/fs_diff)
    add_subdirectory(module/component/mal/mal_diff)
    add_subdirectory(module/component/scsi/scsi_diff)
    add_subdirectory(module/component/usb/driver/otg/dwcotg/dwcotg_diff)
    add_subdirectory(module/service/json/json_diff)
    add_subdirectory(module/shell/sys/linux/kernel/core/crypto/linux_crypto_diff)
    add_subdirectory(module/shell/sys/linux/kernel/fs/linux_fs_diff)
    add_subdirectory(module/shell/sys/linux/kernel/socket/linux_socket_diff)
    add_subdirectory(module/shell/sys/linux/lib/glibc/linux_pthread_diff)
    add_subdirectory(module/shell/sys/linux/lib/glibc/linux_stdlib_diff)
    add_subdirectory(module/shell/sys/linux/linux_proc_sig_diff)
    add_subdirectory(module/utilities/language_extension/simple_sscanf_diff)
endif()

if(WIN32 AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    add_subdirectory(module/hal/arch/x86/win)
    add_subdirectory(module/hal/driver/x86/win/uart)

    set(VSF_USBIP_AUDIO_VARIANT thread)
    add_subdirectory(integration/component/usb/usbip_audio usbip_thread)

    set(VSF_USBIP_AUDIO_VARIANT fiber)
    add_subdirectory(integration/component/usb/usbip_audio usbip_fiber)
    unset(VSF_USBIP_AUDIO_VARIANT)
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
    \"$<TARGET_FILE:test_trace_assert>\"
)
set(VSF_COV_SOURCES_service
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
"
    )

    set(_vsf_cov_deps
        test_audio
        test_crc
        test_trace_assert
        test_vsf_test
        test_hal_unit_all
        test_hal_spec_all
        test_spec_runner_unit
        test_kernel_spec_all
        stream_mech_host_test
        test_hal_integ_all
        ${VSF_HAL_COMMON_REG_TARGETS}
        ${VSF_HAL_DRIVER_DIFF_TARGETS}
    )
    foreach(_opt_target IN ITEMS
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
