cmake_minimum_required(VERSION 3.16)
project(vsf_win_uart C)
enable_testing()

if(NOT WIN32)
    message(FATAL_ERROR "The Windows UART driver test requires Windows")
endif()

if(NOT VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../.." ABSOLUTE)
endif()
set(VSF_SRC "${VSF_ROOT}/source")

add_executable(win_uart_locate
    test_win_uart.c
    "${VSF_SRC}/hal/driver/x86/win/driver.c"
    "${VSF_SRC}/hal/driver/common/usart/fifo2req_usart.c"
    "${VSF_SRC}/hal/driver/common/usart/usart_common.c"
    "${VSF_SRC}/service/simple_stream/vsf_simple_stream.c"
    "${VSF_SRC}/service/simple_stream/mem_stream/vsf_mem_stream.c"
    "${VSF_SRC}/service/trace/vsf_trace.c"
    "${VSF_SRC}/hal/arch/x86/win/win_generic.c"
    "${VSF_SRC}/hal/arch/vsf_arch_abstraction.c"
    "${VSF_SRC}/utilities/template/vsf_list.c"
)
target_include_directories(win_uart_locate PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${VSF_SRC}")
target_compile_definitions(win_uart_locate PRIVATE __WIN__)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(win_uart_locate PRIVATE __CPU_X64__)
else()
    target_compile_definitions(win_uart_locate PRIVATE __CPU_X86__)
endif()
target_compile_features(win_uart_locate PRIVATE c_std_11)
if(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    target_compile_options(win_uart_locate PRIVATE /Gy /Gw)
    target_link_options(win_uart_locate PRIVATE /OPT:REF /INCREMENTAL:NO /SUBSYSTEM:CONSOLE)
else()
    target_compile_options(win_uart_locate PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
endif()
target_link_libraries(win_uart_locate PRIVATE setupapi advapi32 cfgmgr32 shell32 winmm)

add_test(NAME win_uart_locate COMMAND win_uart_locate)
set_tests_properties(win_uart_locate PROPERTIES TIMEOUT 20 LABELS "module;hal")
