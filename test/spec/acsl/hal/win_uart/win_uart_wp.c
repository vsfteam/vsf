/* @acsl-json {"unit": "hal_win_uart", "description": "Windows UART DCB defaults, COMMTIMEOUTS, fini handle guard, disable cancel/wait, and evthandler/irq teardown guards WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Wno-unknown-pragmas", "-DVSF_ACSL_WIN_UART=1", "-Itest/spec/acsl/hal/win_uart", "-Itest/spec/acsl/hal/win_uart/win_stub"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/hal/win_uart/win_uart_contracts.acsl", "-wp-no-volatile", "-wp-rte", "-wp-model", "Typed+ref+cast"], "functions": ["__vsf_hostos_usart_fill_dcb", "vsf_hostos_usart_init", "vsf_hostos_usart_fini", "vsf_hostos_usart_disable", "__vsf_hostos_usart_evthandler", "vsf_hostos_usart_irq_enable", "vsf_hostos_usart_irq_disable"], "provers": "qed,z3,alt-ergo", "timeout": 15, "mutants": [{"name": "fini_close_invalid_handle", "file": "source/hal/driver/x86/win/uart/uart.c", "old": "void vsf_hostos_usart_fini(vsf_hostos_usart_t *hostos_usart)\n{\n    VSF_HAL_ASSERT(hostos_usart != NULL);\n\n    if (hostos_usart->handle != INVALID_HANDLE_VALUE) {\n        CloseHandle(hostos_usart->handle);\n        hostos_usart->handle = INVALID_HANDLE_VALUE;\n    }", "new": "void vsf_hostos_usart_fini(vsf_hostos_usart_t *hostos_usart)\n{\n    VSF_HAL_ASSERT(hostos_usart != NULL);\n\n    CloseHandle(hostos_usart->handle);\n    hostos_usart->handle = INVALID_HANDLE_VALUE;"}, {"name": "dcb_no_parity_fparity_true", "file": "source/hal/driver/x86/win/uart/uart.c", "old": "    case VSF_USART_NO_PARITY:\n        dcb->Parity = NOPARITY;\n        dcb->fParity = FALSE;\n        break;", "new": "    case VSF_USART_NO_PARITY:\n        dcb->Parity = NOPARITY;\n        dcb->fParity = TRUE;\n        break;"}, {"name": "init_zero_read_timeout", "file": "source/hal/driver/x86/win/uart/uart.c", "old": "        .ReadIntervalTimeout = MAXDWORD,", "new": "        .ReadIntervalTimeout = 0,"}, {"name": "disable_skip_cancel_io", "file": "source/hal/driver/x86/win/uart/uart.c", "old": "    if (hostos_usart->handle != INVALID_HANDLE_VALUE) {\n        CancelIoEx(hostos_usart->handle, NULL);\n    }", "new": ""}, {"name": "evthandler_skip_exit_guard", "file": "source/hal/driver/x86/win/uart/uart.c", "old": "    if (!hostos_usart->irq_started || hostos_usart->is_to_exit) {\n        return;\n    }", "new": ""}]} */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#include "hal/vsf_hal.h"
#include <Windows.h>
#include <SetupAPI.h>
#include <cfgmgr32.h>

/* Observable verification model state (in WP harness, never in source/) */
unsigned int acsl_close_handle_calls;
unsigned int acsl_cancel_io_calls;
unsigned int acsl_set_timeouts_calls;
DWORD        acsl_last_read_interval_timeout;
unsigned int acsl_set_comm_mask_calls;
DWORD        acsl_last_comm_mask;
unsigned int acsl_req_send_calls;
vsf_arch_irq_request_t *acsl_last_req_sent;
unsigned int acsl_req_fini_calls;
unsigned int acsl_stream_fini_calls;
unsigned int acsl_switch_to_thread_calls;

HANDLE acsl_create_file_ret;
BOOL   acsl_get_comm_state_ret;
BOOL   acsl_set_comm_state_ret;

extern int __acsl_snprintf4(char *buf, size_t sz, const char *fmt, int arg);
#undef snprintf
#define snprintf(buf, sz, fmt, arg) __acsl_snprintf4((buf), (sz), (fmt), (int)(arg))

/* Include REAL production source unmodified (ZERO inline ACSL in source/) */
#include "hal/driver/x86/win/uart/uart.c"
