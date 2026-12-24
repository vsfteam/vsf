/* @cbmc-json {"name": "vsf_hal_win_uart", "group": "hal", "cfg_dir": "test/spec/cbmc/hal/win_uart/cfg", "flags": ["-std=gnu11", "-Wno-unknown-pragmas", "-Itest/spec/cbmc/hal/win_uart/win_stub"], "unwind": 18, "lower_plooc": true, "mutants": [{"name": "fini_close_invalid_handle", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "void vsf_hostos_usart_fini(vsf_hostos_usart_t *hostos_usart)\n{\n    VSF_HAL_ASSERT(hostos_usart != NULL);\n\n    if (hostos_usart->handle != INVALID_HANDLE_VALUE) {\n        CloseHandle(hostos_usart->handle);\n        hostos_usart->handle = INVALID_HANDLE_VALUE;\n    }", "replace": "void vsf_hostos_usart_fini(vsf_hostos_usart_t *hostos_usart)\n{\n    VSF_HAL_ASSERT(hostos_usart != NULL);\n\n    CloseHandle(hostos_usart->handle);\n    hostos_usart->handle = INVALID_HANDLE_VALUE;"}, {"name": "dcb_no_parity_fparity_true", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "    case VSF_USART_NO_PARITY:\n        dcb->Parity = NOPARITY;\n        dcb->fParity = FALSE;\n        break;", "replace": "    case VSF_USART_NO_PARITY:\n        dcb->Parity = NOPARITY;\n        dcb->fParity = TRUE;\n        break;"}, {"name": "init_zero_read_timeout", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "        .ReadIntervalTimeout = MAXDWORD,", "replace": "        .ReadIntervalTimeout = 0,"}, {"name": "disable_skip_cancel_io", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "    if (hostos_usart->handle != INVALID_HANDLE_VALUE) {\n        CancelIoEx(hostos_usart->handle, NULL);\n    }", "replace": ""}, {"name": "evthandler_skip_exit_guard", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "    if (!hostos_usart->irq_started || hostos_usart->is_to_exit) {\n        return;\n    }", "replace": ""}, {"name": "rx_send_on_full_fifo", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "            __vsf_arch_irq_request_pend(&hostos_usart->rx.irq_request);", "replace": "            __vsf_arch_irq_request_send(&hostos_usart->rx.irq_request);"}, {"name": "rx_close_null_event", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "exit_rx:\n    if (overlapped.hEvent != NULL) {\n        CloseHandle(overlapped.hEvent);\n    }", "replace": "exit_rx:\n    CloseHandle(overlapped.hEvent);"}, {"name": "disable_clear_irq_started_early", "file": "source/hal/driver/x86/win/uart/uart.c", "find": "    if (!hostos_usart->tx.exited || !hostos_usart->rx.exited) {\n        SwitchToThread();\n        return fsm_rt_on_going;\n    }\n\n    hostos_usart->irq_started = false;", "replace": "    hostos_usart->irq_started = false;\n    if (!hostos_usart->tx.exited || !hostos_usart->rx.exited) {\n        SwitchToThread();\n        return fsm_rt_on_going;\n    }"}]} */

/* Direct-include CBMC harness for real source/hal/driver/x86/win/uart/uart.c.
 * Verifies:
 *  1. __vsf_hostos_usart_fill_dcb: complete DCB defaults, parity fParity accuracy,
 *     and RTS/CTS HW flow control over symbolic valid configurations & dirty DCBs.
 *  2. vsf_hostos_usart_init: port_idx==0, CreateFileA/GetCommState/SetCommState
 *     error cleanup to INVALID_HANDLE_VALUE, COMMTIMEOUTS ReadIntervalTimeout=MAXDWORD,
 *     and EV_RXCHAR mask.
 *  3. vsf_hostos_usart_fini: never closes INVALID_HANDLE_VALUE, idempotent teardown.
 *  4. vsf_hostos_usart_enable / disable / irq_enable / irq_disable / evthandler:
 *     stream TX/RX connection, CancelIoEx + two-thread exit wait, no irq_request_send
 *     when stopped or exiting, clean teardown on both exited.
 *  5. __vsf_hostos_usart_rx_thread / tx_thread: NULL CreateEvent safe exit without
 *     CloseHandle(NULL), and RX full-FIFO backpressure calling pend (not send).
 */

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

/* ---- Observable mock state ---- */
static bool g_create_file_ok = true;
static bool g_get_comm_ok = true;
static bool g_set_comm_ok = true;
static bool g_create_event_ok = true;
static uint_fast32_t g_stream_wbuf_ret = 0;

static unsigned g_close_handle_cnt = 0;
static unsigned g_close_invalid_cnt = 0;
static unsigned g_close_null_cnt = 0;
static unsigned g_cancel_io_cnt = 0;
static unsigned g_set_timeouts_cnt = 0;
static unsigned g_set_comm_mask_cnt = 0;
static unsigned g_stream_connect_tx_cnt = 0;
static unsigned g_stream_connect_rx_cnt = 0;
static unsigned g_stream_fini_cnt = 0;
static unsigned g_req_init_cnt = 0;
static unsigned g_req_fini_cnt = 0;
static unsigned g_req_send_cnt = 0;
static unsigned g_req_pend_cnt = 0;
static unsigned g_req_send_on_uninit_cnt = 0;
static unsigned g_switch_to_thread_cnt = 0;

static DCB g_last_dcb;
static COMMTIMEOUTS g_last_timeouts;
static DWORD g_last_comm_mask = 0;
static int g_dummy_handle_obj = 1;
static int g_dummy_event_obj = 2;

static struct vsf_hostos_usart_t *g_active_usart = NULL;
static bool g_pend_sets_exit = false;

const GUID GUID_DEVINTERFACE_COMPORT = { 1u };
const vsf_stream_op_t vsf_mem_stream_op = { 0 };
const vsf_usart_op_t vsf_fifo2req_usart_op = { 0 };

/* ---- Minimal VSF stream & arch stubs ---- */
vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_stream_fini(vsf_stream_t *stream)
{
    (void)stream;
    g_stream_fini_cnt++;
    return VSF_ERR_NONE;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    (void)stream;
    g_stream_connect_tx_cnt++;
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    (void)stream;
    g_stream_connect_rx_cnt++;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    static uint8_t dummy_buf[4];
    if (ptr != NULL) {
        *ptr = dummy_buf;
    }
    return g_stream_wbuf_ret;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = NULL;
    }
    return 0;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    return size;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    return size;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    (void)stream;
    return 0;
}

uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream)
{
    (void)stream;
    return 0;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    (void)level;
    (void)format;
    return 0;
}

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *request)
{
    request->is_inited = true;
    g_req_init_cnt++;
}

void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *request)
{
    request->is_inited = false;
    g_req_fini_cnt++;
}

void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *request)
{
    g_req_send_cnt++;
    if (!request->is_inited) {
        g_req_send_on_uninit_cnt++;
    }
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
                         vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    (void)name;
    (void)entry;
    irq_thread->priority = priority;
}

void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate)
{
    (void)irq_thread;
    (void)is_terminate;
}

/* ---- Win32 API stubs ---- */
HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                   LPVOID lpSecurityAttributes, DWORD dwCreationDisposition,
                   DWORD dwFlagsAndAttributes, HANDLE hTemplateFile)
{
    (void)lpFileName;
    (void)dwDesiredAccess;
    (void)dwShareMode;
    (void)lpSecurityAttributes;
    (void)dwCreationDisposition;
    (void)dwFlagsAndAttributes;
    (void)hTemplateFile;
    return g_create_file_ok ? (HANDLE)&g_dummy_handle_obj : INVALID_HANDLE_VALUE;
}

BOOL CloseHandle(HANDLE hObject)
{
    g_close_handle_cnt++;
    if (hObject == INVALID_HANDLE_VALUE) {
        g_close_invalid_cnt++;
    }
    if (hObject == NULL) {
        g_close_null_cnt++;
    }
    return TRUE;
}

BOOL GetCommState(HANDLE hFile, LPDCB lpDCB)
{
    (void)hFile;
    if (!g_get_comm_ok) {
        return FALSE;
    }
    __CPROVER_assert(lpDCB->DCBlength == sizeof(DCB), "DCBlength initialized before GetCommState");
    return TRUE;
}

BOOL SetCommState(HANDLE hFile, LPDCB lpDCB)
{
    (void)hFile;
    if (!g_set_comm_ok) {
        return FALSE;
    }
    g_last_dcb = *lpDCB;
    return TRUE;
}

BOOL SetCommTimeouts(HANDLE hFile, LPCOMMTIMEOUTS lpCommTimeouts)
{
    (void)hFile;
    g_set_timeouts_cnt++;
    g_last_timeouts = *lpCommTimeouts;
    return TRUE;
}

BOOL PurgeComm(HANDLE hFile, DWORD dwFlags)
{
    (void)hFile;
    (void)dwFlags;
    return TRUE;
}

BOOL ClearCommError(HANDLE hFile, LPDWORD lpErrors, LPCOMSTAT lpStat)
{
    (void)hFile;
    if (lpErrors != NULL) {
        *lpErrors = 0;
    }
    if (lpStat != NULL) {
        lpStat->cbInQue = 0;
        lpStat->cbOutQue = 0;
    }
    return FALSE;
}

BOOL SetCommMask(HANDLE hFile, DWORD dwEvtMask)
{
    (void)hFile;
    g_set_comm_mask_cnt++;
    g_last_comm_mask = dwEvtMask;
    return TRUE;
}

BOOL WaitCommEvent(HANDLE hFile, LPDWORD lpEvtMask, LPOVERLAPPED lpOverlapped)
{
    (void)hFile;
    (void)lpEvtMask;
    (void)lpOverlapped;
    return FALSE;
}

BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
              LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped)
{
    (void)hFile;
    (void)lpBuffer;
    (void)nNumberOfBytesToRead;
    (void)lpNumberOfBytesRead;
    (void)lpOverlapped;
    return FALSE;
}

BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
               LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped)
{
    (void)hFile;
    (void)lpBuffer;
    (void)nNumberOfBytesToWrite;
    (void)lpNumberOfBytesWritten;
    (void)lpOverlapped;
    return FALSE;
}

BOOL GetOverlappedResultEx(HANDLE hFile, LPOVERLAPPED lpOverlapped,
                           LPDWORD lpNumberOfBytesTransferred,
                           DWORD dwMilliseconds, BOOL bAlertable)
{
    (void)hFile;
    (void)lpOverlapped;
    (void)lpNumberOfBytesTransferred;
    (void)dwMilliseconds;
    (void)bAlertable;
    return FALSE;
}

HANDLE CreateEvent(LPVOID lpEventAttributes, BOOL bManualReset,
                   BOOL bInitialState, LPCSTR lpName)
{
    (void)lpEventAttributes;
    (void)bManualReset;
    (void)bInitialState;
    (void)lpName;
    return g_create_event_ok ? (HANDLE)&g_dummy_event_obj : NULL;
}

BOOL ResetEvent(HANDLE hEvent)
{
    (void)hEvent;
    return TRUE;
}

BOOL CancelIoEx(HANDLE hFile, LPOVERLAPPED lpOverlapped)
{
    (void)hFile;
    (void)lpOverlapped;
    g_cancel_io_cnt++;
    return TRUE;
}

DWORD GetLastError(void)
{
    return 1u;
}

BOOL SwitchToThread(void)
{
    g_switch_to_thread_cnt++;
    return TRUE;
}

int MultiByteToWideChar(unsigned int CodePage, DWORD dwFlags, LPCSTR lpMultiByteStr,
                        int cbMultiByte, wchar_t *lpWideCharStr, int cchWideChar)
{
    (void)CodePage; (void)dwFlags; (void)lpMultiByteStr; (void)cbMultiByte;
    (void)lpWideCharStr; (void)cchWideChar;
    return 1;
}

int WideCharToMultiByte(unsigned int CodePage, DWORD dwFlags, const wchar_t *lpWideCharStr,
                        int cchWideChar, LPSTR lpMultiByteStr, int cbMultiByte,
                        LPCSTR lpDefaultChar, BOOL *lpUsedDefaultChar)
{
    (void)CodePage; (void)dwFlags; (void)lpWideCharStr; (void)cchWideChar;
    (void)lpMultiByteStr; (void)cbMultiByte; (void)lpDefaultChar; (void)lpUsedDefaultChar;
    return 1;
}

LONG RegQueryValueExA(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
                      LPDWORD lpType, PBYTE lpData, LPDWORD lpcbData)
{
    (void)hKey; (void)lpValueName; (void)lpReserved; (void)lpType; (void)lpData; (void)lpcbData;
    return 1L;
}

LONG RegCloseKey(HKEY hKey) { (void)hKey; return ERROR_SUCCESS; }

HDEVINFO SetupDiGetClassDevs(const GUID *ClassGuid, LPCSTR Enumerator, LPVOID hwndParent, DWORD Flags)
{
    (void)ClassGuid; (void)Enumerator; (void)hwndParent; (void)Flags;
    return INVALID_HANDLE_VALUE;
}

BOOL SetupDiEnumDeviceInfo(HDEVINFO DeviceInfoSet, DWORD MemberIndex, PSP_DEVINFO_DATA DeviceInfoData)
{
    (void)DeviceInfoSet; (void)MemberIndex; (void)DeviceInfoData;
    return FALSE;
}

HKEY SetupDiOpenDevRegKey(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData,
                          DWORD Scope, DWORD HwProfile, DWORD KeyType, DWORD samDesired)
{
    (void)DeviceInfoSet; (void)DeviceInfoData; (void)Scope;
    (void)HwProfile; (void)KeyType; (void)samDesired;
    return INVALID_HANDLE_VALUE;
}

BOOL SetupDiGetDeviceRegistryPropertyA(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData,
                                       DWORD Property, LPDWORD PropertyRegDataType,
                                       PBYTE PropertyBuffer, DWORD PropertyBufferSize,
                                       LPDWORD RequiredSize)
{
    (void)DeviceInfoSet; (void)DeviceInfoData; (void)Property;
    (void)PropertyRegDataType; (void)PropertyBuffer; (void)PropertyBufferSize; (void)RequiredSize;
    return FALSE;
}

BOOL SetupDiDestroyDeviceInfoList(HDEVINFO DeviceInfoSet) { (void)DeviceInfoSet; return TRUE; }

DWORD CM_Get_Device_IDA(DEVINST dnDevInst, LPSTR Buffer, DWORD BufferLen, DWORD ulFlags)
{
    (void)dnDevInst; (void)Buffer; (void)BufferLen; (void)ulFlags;
    return 1u;
}

DWORD CM_Get_Parent(DEVINST *pdnDevInst, DEVINST dnDevInst, DWORD ulFlags)
{
    (void)pdnDevInst; (void)dnDevInst; (void)ulFlags;
    return 1u;
}

/* Include REAL production source unmodified */
#include "hal/driver/x86/win/uart/uart.c"

void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *request)
{
    (void)request;
    g_req_pend_cnt++;
    if (g_pend_sets_exit && (g_active_usart != NULL)) {
        g_active_usart->is_to_exit = true;
    }
}

static uint8_t nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void check_fill_dcb(void)
{
    DCB dcb;
    __CPROVER_havoc_object(&dcb);
    dcb.DCBlength = sizeof(DCB);

    uint8_t bits_sel = nondet_u8() & 1u;
    uint8_t parity_sel = nondet_u8();
    __CPROVER_assume(parity_sel <= 2u);
    uint8_t stop_sel = nondet_u8();
    __CPROVER_assume(stop_sel <= 2u);
    bool rts = (nondet_u8() & 1u) != 0u;
    bool cts = (nondet_u8() & 1u) != 0u;

    vsf_usart_mode_t mode = 0;
    mode |= bits_sel ? VSF_USART_9_BIT_LENGTH : VSF_USART_8_BIT_LENGTH;
    if (parity_sel == 0u) {
        mode |= VSF_USART_NO_PARITY;
    } else if (parity_sel == 1u) {
        mode |= VSF_USART_EVEN_PARITY;
    } else {
        mode |= VSF_USART_ODD_PARITY;
    }
    if (stop_sel == 0u) {
        mode |= VSF_USART_1_STOPBIT;
    } else if (stop_sel == 1u) {
        mode |= VSF_USART_1_5_STOPBIT;
    } else {
        mode |= VSF_USART_2_STOPBIT;
    }
    if (rts) {
        mode |= VSF_USART_RTS_HWCONTROL;
    }
    if (cts) {
        mode |= VSF_USART_CTS_HWCONTROL;
    }

    vsf_usart_cfg_t cfg = {
        .mode = mode,
        .baudrate = nondet_u32(),
    };

    __CPROVER_assert(__vsf_hostos_usart_fill_dcb(&dcb, &cfg), "valid config fills DCB");
    __CPROVER_assert(dcb.fBinary == TRUE, "fBinary must be TRUE");
    __CPROVER_assert(dcb.fAbortOnError == FALSE, "fAbortOnError must be FALSE");
    __CPROVER_assert(dcb.fOutX == FALSE && dcb.fInX == FALSE, "XON/XOFF disabled by default");
    __CPROVER_assert(dcb.fDtrControl == DTR_CONTROL_DISABLE, "DTR disabled by default");
    __CPROVER_assert(dcb.fOutxDsrFlow == FALSE && dcb.fDsrSensitivity == FALSE, "DSR defaults cleared");
    __CPROVER_assert(dcb.fErrorChar == FALSE && dcb.fNull == FALSE, "ErrorChar/Null cleared");
    __CPROVER_assert(dcb.BaudRate == cfg.baudrate, "BaudRate applied");
    __CPROVER_assert(dcb.ByteSize == (bits_sel ? 9u : 8u), "ByteSize exact");
    __CPROVER_assert(dcb.fParity == (parity_sel == 0u ? FALSE : TRUE), "fParity matches parity mode");
    __CPROVER_assert(dcb.fRtsControl == (rts ? RTS_CONTROL_HANDSHAKE : RTS_CONTROL_DISABLE), "RTS exact");
    __CPROVER_assert(dcb.fOutxCtsFlow == (cts ? TRUE : FALSE), "CTS exact");
}

static void check_init_fini_lifecycle(void)
{
    vsf_hostos_usart_t u = { .handle = INVALID_HANDLE_VALUE, .port_idx = 0 };
    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT,
        .baudrate = 115200,
    };

    /* port_idx == 0 rejected */
    __CPROVER_assert(vsf_hostos_usart_init(&u, &cfg) == VSF_ERR_NOT_AVAILABLE, "port 0 rejected");

    /* fini on INVALID_HANDLE_VALUE must NOT call CloseHandle */
    vsf_hostos_usart_fini(&u);
    __CPROVER_assert(g_close_invalid_cnt == 0u && g_close_handle_cnt == 0u,
                     "fini guards INVALID_HANDLE_VALUE");

    u.port_idx = 5;
    g_create_file_ok = false;
    __CPROVER_assert(vsf_hostos_usart_init(&u, &cfg) == VSF_ERR_NOT_ACCESSIBLE, "open fail returns NOT_ACCESSIBLE");
    __CPROVER_assert(u.handle == INVALID_HANDLE_VALUE, "handle stays INVALID_HANDLE_VALUE on open fail");

    g_create_file_ok = true;
    g_set_comm_ok = false;
    __CPROVER_assert(vsf_hostos_usart_init(&u, &cfg) == VSF_ERR_FAIL, "SetCommState fail returns FAIL");
    __CPROVER_assert(u.handle == INVALID_HANDLE_VALUE && g_close_handle_cnt == 1u && g_close_invalid_cnt == 0u,
                     "SetCommState fail closes handle and resets INVALID_HANDLE_VALUE");

    g_set_comm_ok = true;
    __CPROVER_assert(vsf_hostos_usart_init(&u, &cfg) == VSF_ERR_NONE, "init succeeds");
    __CPROVER_assert(u.handle != INVALID_HANDLE_VALUE, "valid handle stored");
    __CPROVER_assert(g_set_timeouts_cnt == 1u && g_last_timeouts.ReadIntervalTimeout == MAXDWORD,
                     "ReadIntervalTimeout configured to MAXDWORD");
    __CPROVER_assert(g_set_comm_mask_cnt == 1u && g_last_comm_mask == EV_RXCHAR,
                     "EV_RXCHAR comm mask set");

    /* fini closes valid handle once, second fini is safe no-op */
    vsf_hostos_usart_fini(&u);
    __CPROVER_assert(u.handle == INVALID_HANDLE_VALUE && g_close_handle_cnt == 2u && g_close_invalid_cnt == 0u,
                     "first fini closes valid handle");
    vsf_hostos_usart_fini(&u);
    __CPROVER_assert(g_close_handle_cnt == 2u && g_close_invalid_cnt == 0u,
                     "second fini is no-op");
}

static void check_enable_disable_and_guards(void)
{
    vsf_hostos_usart_t u = {
        .handle = (HANDLE)&g_dummy_handle_obj,
        .port_idx = 3,
    };

    /* evthandler & irq_enable/disable before enable must never send irq_request */
    u.tx.is_pending = true;
    __vsf_hostos_usart_evthandler(&u.tx.stream.use_as__vsf_stream_t, &u, VSF_STREAM_ON_IN);
    __vsf_hostos_usart_evthandler(&u.rx.stream.use_as__vsf_stream_t, &u, VSF_STREAM_ON_OUT);
    vsf_hostos_usart_irq_enable(&u, VSF_USART_IRQ_MASK_TX);
    vsf_hostos_usart_irq_disable(&u, VSF_USART_IRQ_MASK_TX);
    __CPROVER_assert(g_req_send_cnt == 0u && g_req_send_on_uninit_cnt == 0u,
                     "no irq_request_send before enable");

    __CPROVER_assert(vsf_hostos_usart_enable(&u) == fsm_rt_cpl, "enable succeeds");
    __CPROVER_assert(g_stream_connect_tx_cnt == 1u && g_stream_connect_rx_cnt == 1u,
                     "both rx and tx streams connected");
    __CPROVER_assert(u.irq_started && !u.is_to_exit && !u.tx.is_pending && !u.tx.need_tx_irq,
                     "enable resets flags cleanly");

    /* First disable poll while threads still active: must CancelIoEx, keep irq_started=true, return ongoing */
    __CPROVER_assert(vsf_hostos_usart_disable(&u) == fsm_rt_on_going, "disable waits for threads");
    __CPROVER_assert(u.is_to_exit && u.irq_started && (u.irq_mask == 0u),
                     "disable keeps irq_started while threads running");
    __CPROVER_assert(g_cancel_io_cnt == 1u, "disable cancels pending overlapped I/O");
    __CPROVER_assert(g_req_send_cnt == 2u, "disable wakes both tx and rx threads");
    __CPROVER_assert(g_stream_fini_cnt == 0u && g_req_fini_cnt == 0u,
                     "resources not destroyed before threads exit");

    /* While is_to_exit is set, evthandler must not send */
    unsigned send_before = g_req_send_cnt;
    __vsf_hostos_usart_evthandler(&u.tx.stream.use_as__vsf_stream_t, &u, VSF_STREAM_ON_IN);
    __vsf_hostos_usart_evthandler(&u.rx.stream.use_as__vsf_stream_t, &u, VSF_STREAM_ON_OUT);
    __CPROVER_assert(g_req_send_cnt == send_before, "evthandler suppressed during exit");

    /* Once both threads exit, disable completes and cleans up */
    u.rx.exited = true;
    u.tx.exited = true;
    __CPROVER_assert(vsf_hostos_usart_disable(&u) == fsm_rt_cpl, "disable completes after threads exit");
    __CPROVER_assert(!u.irq_started && g_stream_fini_cnt == 2u && g_req_fini_cnt == 2u,
                     "disable finalizes streams and requests");

    /* Post-disable evthandler must not touch finalized irq_request */
    __vsf_hostos_usart_evthandler(&u.tx.stream.use_as__vsf_stream_t, &u, VSF_STREAM_ON_IN);
    __CPROVER_assert(g_req_send_on_uninit_cnt == 0u, "no use-after-fini on irq_request");
}

static void check_thread_event_and_backpressure(void)
{
    vsf_hostos_usart_t u = {
        .handle = (HANDLE)&g_dummy_handle_obj,
        .port_idx = 4,
        .irq_started = true,
        .is_to_exit = false,
    };
    u.rx.irq_request.is_inited = true;
    u.tx.irq_request.is_inited = true;

    /* 1. CreateEvent returning NULL must NOT call CloseHandle(NULL) and must set exited=true without setting is_to_exit */
    g_create_event_ok = false;
    __vsf_hostos_usart_rx_thread(&u.rx.irq_thread);
    __vsf_hostos_usart_tx_thread(&u.tx.irq_thread);
    __CPROVER_assert(g_close_null_cnt == 0u, "never CloseHandle(NULL) on CreateEvent failure");
    __CPROVER_assert(u.rx.exited && u.tx.exited && !u.is_to_exit,
                     "threads exit cleanly on NULL event without clobbering is_to_exit");

    /* 2. RX thread when stream write buffer is full (size == 0) must pend, NOT send */
    u.rx.exited = false;
    u.is_to_exit = false;
    g_create_event_ok = true;
    g_stream_wbuf_ret = 0;
    g_active_usart = &u;
    g_pend_sets_exit = true;
    unsigned send_before = g_req_send_cnt;
    unsigned pend_before = g_req_pend_cnt;
    __vsf_hostos_usart_rx_thread(&u.rx.irq_thread);
    __CPROVER_assert(g_req_pend_cnt == pend_before + 1u, "rx_thread pends when RX FIFO full");
    __CPROVER_assert(g_req_send_cnt == send_before, "rx_thread does not self-send when RX FIFO full");
    __CPROVER_assert(u.rx.exited && g_close_null_cnt == 0u, "rx_thread closes valid event and exits");
}

int main(void)
{
    uint8_t scenario = nondet_u8();
    __CPROVER_assume(scenario <= 3u);

    if (scenario == 0u) {
        check_fill_dcb();
    } else if (scenario == 1u) {
        check_init_fini_lifecycle();
    } else if (scenario == 2u) {
        check_enable_disable_and_guards();
    } else {
        check_thread_event_and_backpressure();
    }
    return 0;
}
