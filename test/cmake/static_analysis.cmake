if(MODULE AND NOT MODULE STREQUAL "all" AND NOT MODULE STREQUAL "hal")
    message(STATUS "No static analysis sources registered for module=${MODULE}")
    return()
endif()

find_program(CPPCHECK_EXE cppcheck REQUIRED)
find_program(CLANG_TIDY_EXE clang-tidy REQUIRED)

set(_sa_sources
    source/hal/driver/common/i2c/mrequest_i2c.c
    source/hal/driver/common/i2c/multiplex_i2c.c
    source/hal/driver/common/spi/fifo2req_spi.c
    source/hal/driver/common/spi/multiplex_spi.c
    source/hal/driver/common/usart/fifo2req_usart.c
    source/hal/driver/common/gpio/exti_gpio.c
)

execute_process(
    COMMAND "${CPPCHECK_EXE}"
        --enable=warning,performance,portability
        --inline-suppr
        --suppress=missingIncludeSystem
        --suppress=missingInclude
        --suppress=unknownMacro
        --suppress=syntaxError
        --suppress=constParameterPointer
        --suppress=constVariablePointer
        -D__CPU_X64__
        -D__LINUX__
        "-DVSF_DRIVER_HEADER=\"common_reg_driver.h\""
        -I source
        -I test/module/hal/common_regression
        ${_sa_sources}
    WORKING_DIRECTORY "${REPO_ROOT}"
    OUTPUT_VARIABLE _cc_stdout
    ERROR_VARIABLE _cc_stderr
)
string(STRIP "${_cc_stdout}${_cc_stderr}" _cc_out)
if(_cc_out)
    message("${_cc_out}")
endif()

execute_process(
    COMMAND "${CLANG_TIDY_EXE}"
        -p "${BUILD_DIR}"
        "--checks=-*,clang-analyzer-core.*,clang-analyzer-deadcode.*,bugprone-suspicious-*,bugprone-use-after-move"
        ${_sa_sources}
    WORKING_DIRECTORY "${REPO_ROOT}"
    OUTPUT_VARIABLE _ct_stdout
    ERROR_VARIABLE _ct_stderr
)
string(STRIP "${_ct_stdout}${_ct_stderr}" _ct_out)
if(_ct_out)
    message("${_ct_out}")
endif()

if(DEFINED ENV{GITHUB_STEP_SUMMARY} AND NOT "$ENV{GITHUB_STEP_SUMMARY}" STREQUAL "")
    file(APPEND "$ENV{GITHUB_STEP_SUMMARY}"
        "## Static Analysis (hal_driver_common)\n### cppcheck\n```\n${_cc_out}\n```\n### clang-tidy\n```\n${_ct_out}\n```\n")
endif()
