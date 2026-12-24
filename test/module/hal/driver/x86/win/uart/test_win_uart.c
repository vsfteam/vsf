#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Windows.h>

static bool s_use_mock_comm = false;
static bool s_fail_set_comm_state = false;
static bool s_force_pending_read = false;
static bool s_fail_create_event = false;
static HANDLE s_mock_comm_handle = INVALID_HANDLE_VALUE;
static DCB s_last_dcb;
static COMMTIMEOUTS s_last_timeouts;
static DWORD s_last_comm_mask = 0;

static HANDLE WINAPI mock_create_event(LPSECURITY_ATTRIBUTES lpEventAttributes, BOOL bManualReset,
                                       BOOL bInitialState, LPCSTR lpName)
{
    if (s_fail_create_event) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return NULL;
    }
    return CreateEventA(lpEventAttributes, bManualReset, bInitialState, lpName);
}

static HANDLE WINAPI mock_create_file_a(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                                        LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                                        DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes,
                                        HANDLE hTemplateFile)
{
    if (s_use_mock_comm && s_mock_comm_handle != INVALID_HANDLE_VALUE &&
        lpFileName != NULL && strncmp(lpFileName, "\\\\.\\COM", 7) == 0) {
        HANDLE dup = INVALID_HANDLE_VALUE;
        if (DuplicateHandle(GetCurrentProcess(), s_mock_comm_handle, GetCurrentProcess(),
                            &dup, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
            return dup;
        }
        return INVALID_HANDLE_VALUE;
    }
    return CreateFileA(lpFileName, dwDesiredAccess, dwShareMode, lpSecurityAttributes,
                       dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile);
}

static BOOL WINAPI mock_get_comm_state(HANDLE hFile, LPDCB lpDCB)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        memset(lpDCB, 0, sizeof(*lpDCB));
        lpDCB->DCBlength = sizeof(*lpDCB);
        return TRUE;
    }
    return GetCommState(hFile, lpDCB);
}

static BOOL WINAPI mock_set_comm_state(HANDLE hFile, LPDCB lpDCB)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        if (s_fail_set_comm_state) {
            SetLastError(ERROR_INVALID_PARAMETER);
            return FALSE;
        }
        s_last_dcb = *lpDCB;
        return TRUE;
    }
    return SetCommState(hFile, lpDCB);
}

static BOOL WINAPI mock_set_comm_timeouts(HANDLE hFile, LPCOMMTIMEOUTS lpCommTimeouts)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        s_last_timeouts = *lpCommTimeouts;
        return TRUE;
    }
    return SetCommTimeouts(hFile, lpCommTimeouts);
}

static BOOL WINAPI mock_purge_comm(HANDLE hFile, DWORD dwFlags)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        (void)dwFlags;
        return TRUE;
    }
    return PurgeComm(hFile, dwFlags);
}

static BOOL WINAPI mock_clear_comm_error(HANDLE hFile, LPDWORD lpErrors, LPCOMSTAT lpStat)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        if (lpErrors != NULL) {
            *lpErrors = 0;
        }
        if (lpStat != NULL) {
            memset(lpStat, 0, sizeof(*lpStat));
            DWORD avail = 0;
            if (!PeekNamedPipe(hFile, NULL, 0, NULL, &avail, NULL)) {
                return FALSE;
            }
            if ((avail == 0) && s_force_pending_read) {
                avail = 16;
            }
            lpStat->cbInQue = avail;
        }
        return TRUE;
    }
    return ClearCommError(hFile, lpErrors, lpStat);
}

static BOOL WINAPI mock_set_comm_mask(HANDLE hFile, DWORD dwEvtMask)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        s_last_comm_mask = dwEvtMask;
        return TRUE;
    }
    return SetCommMask(hFile, dwEvtMask);
}

static BOOL WINAPI mock_wait_comm_event(HANDLE hFile, LPDWORD lpEvtMask, LPOVERLAPPED lpOverlapped)
{
    if (s_use_mock_comm && hFile != INVALID_HANDLE_VALUE) {
        if (lpEvtMask != NULL) {
            *lpEvtMask = EV_RXCHAR;
        }
        DWORD avail = 0;
        if (!PeekNamedPipe(hFile, NULL, 0, NULL, &avail, NULL)) {
            return FALSE;
        }
        if ((avail == 0) && !s_force_pending_read) {
            Sleep(5);
        }
        if ((lpOverlapped != NULL) && (lpOverlapped->hEvent != NULL)) {
            SetEvent(lpOverlapped->hEvent);
        }
        return TRUE;
    }
    return WaitCommEvent(hFile, lpEvtMask, lpOverlapped);
}

#define CreateFileA     mock_create_file_a
#undef CreateEvent
#define CreateEvent     mock_create_event
#define GetCommState    mock_get_comm_state
#define SetCommState    mock_set_comm_state
#define SetCommTimeouts mock_set_comm_timeouts
#define PurgeComm       mock_purge_comm
#define ClearCommError  mock_clear_comm_error
#define SetCommMask     mock_set_comm_mask
#define WaitCommEvent   mock_wait_comm_event
#include "hal/driver/x86/win/uart/uart.c"
#undef CreateFileA
#undef CreateEvent
#define CreateEvent     CreateEventA
#undef GetCommState
#undef SetCommState
#undef SetCommTimeouts
#undef PurgeComm
#undef ClearCommError
#undef SetCommMask
#undef WaitCommEvent

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int test_str_contains_ci(void)
{
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", NULL));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", ""));
    CHECK(!__vsf_hostos_usart_str_contains_ci(NULL, "VID_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "vid_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "FT1234AB"));
    CHECK(!__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "PID_6001"));

    char long_haystack[320];
    char long_needle[270];
    memset(long_haystack, 'a', sizeof(long_haystack) - 1);
    long_haystack[300] = 'Z';
    long_haystack[sizeof(long_haystack) - 1] = '\0';

    memset(long_needle, 'A', sizeof(long_needle) - 1);
    long_needle[260] = 'z';
    long_needle[sizeof(long_needle) - 1] = '\0';

    CHECK(__vsf_hostos_usart_str_contains_ci(long_haystack + 40, long_needle));
    return 0;
}

static int test_high_port_slot_binding(void)
{
    vsf_hostos_usart_t * const (*ports)[VSF_HOSTOS_USART_COUNT] = __vsf_hostos_usart_port.ports;
    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }

    vsf_usart_t *u200 = __vsf_hostos_usart_bind_port(200);
    CHECK(u200 != NULL);
    CHECK(__vsf_hostos_usart_bind_port(200) == u200);

    vsf_usart_t *u255 = __vsf_hostos_usart_bind_port(255);
    CHECK(u255 != NULL && u255 != u200);

    vsf_usart_t *u45 = __vsf_hostos_usart_bind_port(45);
    CHECK(u45 != NULL && u45 != u200 && u45 != u255);

    CHECK(__vsf_hostos_usart_bind_port(99) == NULL);

    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }
    return 0;
}

static int test_live_locate_nonexistent(void)
{
    vsf_hostos_usart_device_t dev;
    memset(&dev, 0xA5, sizeof(dev));

    vsf_hostos_usart_usb_id_t nonexist = {
        .vid = 0xFFFF,
        .pid = 0xFFFF,
        .serial = "__VSF_NONEXISTENT_USB_SERIAL__",
        .desc = "__VSF_NONEXISTENT_DESC__",
    };
    vsf_usart_t *found = vsf_hostos_usart_locate_device(&nonexist, &dev);
    CHECK(found == NULL);

    vsf_hostos_usart_device_t scanned[4] = { 0 };
    (void)vsf_hostos_usart_scan_devices(scanned, 4);
    return 0;
}

static int test_dcb_2mbps_no_parity_no_hwcontrol(void)
{
    DCB dcb;
    memset(&dcb, 0xFF, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);

    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT
                | VSF_USART_NO_HWCONTROL | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 2000000,
    };
    CHECK(__vsf_hostos_usart_fill_dcb(&dcb, &cfg));
    CHECK(dcb.BaudRate == 2000000);
    CHECK(dcb.ByteSize == 8);
    CHECK(dcb.Parity == NOPARITY);
    CHECK(dcb.fParity == FALSE);
    CHECK(dcb.StopBits == ONESTOPBIT);
    CHECK(dcb.fBinary == TRUE);
    CHECK(dcb.fAbortOnError == FALSE);
    CHECK(dcb.fOutxCtsFlow == FALSE);
    CHECK(dcb.fOutxDsrFlow == FALSE);
    CHECK(dcb.fDsrSensitivity == FALSE);
    CHECK(dcb.fOutX == FALSE);
    CHECK(dcb.fInX == FALSE);
    CHECK(dcb.fErrorChar == FALSE);
    CHECK(dcb.fNull == FALSE);
    CHECK(dcb.fDtrControl == DTR_CONTROL_DISABLE);
    CHECK(dcb.fRtsControl == RTS_CONTROL_DISABLE);

    cfg.mode = VSF_USART_8_BIT_LENGTH | VSF_USART_EVEN_PARITY | VSF_USART_2_STOPBIT
               | VSF_USART_RTS_CTS_HWCONTROL;
    CHECK(__vsf_hostos_usart_fill_dcb(&dcb, &cfg));
    CHECK(dcb.Parity == EVENPARITY);
    CHECK(dcb.fParity == TRUE);
    CHECK(dcb.StopBits == TWOSTOPBITS);
    CHECK(dcb.fOutxCtsFlow == TRUE);
    CHECK(dcb.fRtsControl == RTS_CONTROL_HANDSHAKE);
    return 0;
}

static int test_irq_disable_and_reopen_lifecycle(void)
{
    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    u->port_idx = 201;
    u->handle = INVALID_HANDLE_VALUE;
    u->prio = vsf_arch_prio_0;
    u->irq_mask = 0;
    u->irq.isrhandler = NULL;
    u->irq.param = NULL;
    u->irq_started = false;
    u->is_to_exit = false;
    u->tx.is_pending = true;
    u->tx.need_tx_irq = false;

    vsf_hostos_usart_irq_disable(u, VSF_USART_IRQ_MASK_TX);
    CHECK(!u->tx.is_pending);
    u->tx.is_pending = true;
    vsf_hostos_usart_irq_enable(u, VSF_USART_IRQ_MASK_TX);
    CHECK(!u->tx.need_tx_irq);

    for (int round = 0; round < 3; round++) {
        CHECK(fsm_rt_cpl == vsf_hostos_usart_enable(u));
        CHECK(vsf_stream_is_tx_connected(&u->rx.stream.use_as__vsf_stream_t));
        CHECK(vsf_stream_is_rx_connected(&u->tx.stream.use_as__vsf_stream_t));
        CHECK(!u->tx.is_pending);
        CHECK(!u->tx.need_tx_irq);

        uint8_t fill[VSF_HOSTOS_USART_CFG_FIFO_SIZE];
        memset(fill, 0x5A, sizeof(fill));
        uint_fast32_t w = vsf_stream_write(&u->rx.stream.use_as__vsf_stream_t, fill, sizeof(fill));
        CHECK(w == sizeof(fill));
        uint8_t drain[16];
        CHECK(16 == vsf_hostos_usart_rxfifo_read(u, drain, sizeof(drain)));
        CHECK(VSF_HOSTOS_USART_CFG_FIFO_SIZE - 16 == vsf_hostos_usart_rxfifo_get_data_count(u));

        int polls = 0;
        fsm_rt_t rt;
        do {
            rt = vsf_hostos_usart_disable(u);
            if (fsm_rt_on_going == rt) {
                Sleep(1);
            }
            polls++;
        } while ((fsm_rt_on_going == rt) && (polls < 500));
        CHECK(fsm_rt_cpl == rt);
        CHECK(!u->irq_started);
        CHECK(u->tx.exited);
        CHECK(u->rx.exited);
        CHECK(!vsf_stream_is_tx_connected(&u->rx.stream.use_as__vsf_stream_t));
        CHECK(!vsf_stream_is_rx_connected(&u->tx.stream.use_as__vsf_stream_t));

        __vsf_hostos_usart_evthandler(&u->tx.stream.use_as__vsf_stream_t, u, VSF_STREAM_ON_IN);
        __vsf_hostos_usart_evthandler(&u->rx.stream.use_as__vsf_stream_t, u, VSF_STREAM_ON_OUT);
    }

    vsf_hostos_usart_fini(u);
    u->port_idx = 0;
    return 0;
}

typedef struct test_uart_irq_ctx_t {
    volatile LONG rx_cnt;
    volatile LONG tx_cnt;
} test_uart_irq_ctx_t;

static void test_uart_isr(void *target, vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    (void)usart_ptr;
    test_uart_irq_ctx_t *ctx = (test_uart_irq_ctx_t *)target;
    if (irq_mask & VSF_USART_IRQ_MASK_RX) {
        InterlockedIncrement(&ctx->rx_cnt);
    }
    if (irq_mask & VSF_USART_IRQ_MASK_TX) {
        InterlockedIncrement(&ctx->tx_cnt);
    }
}

static int test_init_fini_error_paths(void)
{
    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT
                | VSF_USART_NO_HWCONTROL | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 115200,
    };

    s_use_mock_comm = false;
    u->port_idx = 0;
    u->handle = INVALID_HANDLE_VALUE;
    CHECK(vsf_hostos_usart_init(u, &cfg) == VSF_ERR_NOT_AVAILABLE);

    /* Unmocked CreateFileA on non-existent COM250 must fail cleanly */
    u->port_idx = 250;
    CHECK(vsf_hostos_usart_init(u, &cfg) == VSF_ERR_NOT_ACCESSIBLE);
    CHECK(u->handle == INVALID_HANDLE_VALUE);

    /* fini on INVALID_HANDLE_VALUE must be a safe no-op */
    vsf_hostos_usart_fini(u);
    CHECK(u->handle == INVALID_HANDLE_VALUE);

    u->port_idx = 0;
    return 0;
}

static int create_overlapped_pipe_pair(const char *suffix, HANDLE *out_server, HANDLE *out_client)
{
    char pipe_name[128];
    snprintf(pipe_name, sizeof(pipe_name), "\\\\.\\pipe\\vsf_win_uart_test_%lu_%s",
             (unsigned long)GetCurrentProcessId(), suffix);

    HANDLE hServer = CreateNamedPipeA(
        pipe_name,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
        1, 1024, 1024, 0, NULL);
    CHECK(hServer != INVALID_HANDLE_VALUE);

    OVERLAPPED conn_ov = { 0 };
    conn_ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(conn_ov.hEvent != NULL);
    BOOL conn_ok = ConnectNamedPipe(hServer, &conn_ov);
    DWORD conn_err = GetLastError();
    CHECK(conn_ok || conn_err == ERROR_IO_PENDING || conn_err == ERROR_PIPE_CONNECTED);

    HANDLE hClient = CreateFileA(
        pipe_name,
        GENERIC_READ | GENERIC_WRITE,
        0, NULL, OPEN_EXISTING,
        FILE_FLAG_OVERLAPPED, NULL);
    CHECK(hClient != INVALID_HANDLE_VALUE);

    if (!conn_ok && conn_err == ERROR_IO_PENDING) {
        DWORD dummy = 0;
        CHECK(GetOverlappedResult(hServer, &conn_ov, &dummy, TRUE));
    }
    CloseHandle(conn_ov.hEvent);
    *out_server = hServer;
    *out_client = hClient;
    return 0;
}

static fsm_rt_t disable_usart_with_poll(vsf_hostos_usart_t *u, int max_polls)
{
    int polls = 0;
    fsm_rt_t rt;
    do {
        rt = vsf_hostos_usart_disable(u);
        if (fsm_rt_on_going == rt) {
            Sleep(2);
        }
        polls++;
    } while ((fsm_rt_on_going == rt) && (polls < max_polls));
    return rt;
}

static int test_pipe_init_and_overlapped_io(void)
{
    HANDLE hServer = INVALID_HANDLE_VALUE;
    HANDLE hClient = INVALID_HANDLE_VALUE;
    CHECK(create_overlapped_pipe_pair("io", &hServer, &hClient) == 0);

    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    u->port_idx = 202;
    u->handle = INVALID_HANDLE_VALUE;

    test_uart_irq_ctx_t irq_ctx = { 0 };
    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT
                | VSF_USART_NO_HWCONTROL | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 921600,
        .isr = {
            .handler_fn = test_uart_isr,
            .target_ptr = &irq_ctx,
            .prio = vsf_arch_prio_0,
        },
    };

    s_use_mock_comm = true;
    s_mock_comm_handle = hClient;
    s_force_pending_read = false;

    /* SetCommState failure must close duplicated handle and return VSF_ERR_FAIL */
    s_fail_set_comm_state = true;
    CHECK(vsf_hostos_usart_init(u, &cfg) == VSF_ERR_FAIL);
    CHECK(u->handle == INVALID_HANDLE_VALUE);

    /* Successful init must configure ReadIntervalTimeout=MAXDWORD and DCB defaults */
    s_fail_set_comm_state = false;
    memset(&s_last_timeouts, 0, sizeof(s_last_timeouts));
    memset(&s_last_dcb, 0, sizeof(s_last_dcb));
    s_last_comm_mask = 0;
    CHECK(vsf_hostos_usart_init(u, &cfg) == VSF_ERR_NONE);
    CHECK(u->handle != INVALID_HANDLE_VALUE);
    CHECK(s_last_timeouts.ReadIntervalTimeout == MAXDWORD);
    CHECK(s_last_dcb.BaudRate == 921600);
    CHECK(s_last_dcb.fBinary == TRUE);
    CHECK(s_last_dcb.fParity == FALSE);
    CHECK(s_last_comm_mask == EV_RXCHAR);

    CHECK(fsm_rt_cpl == vsf_hostos_usart_enable(u));
    vsf_hostos_usart_irq_enable(u, VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX);

    /* Real overlapped WriteFile -> server ReadFile */
    const char tx_msg[] = "HELLO_UART";
    CHECK(vsf_hostos_usart_txfifo_write(u, (void *)tx_msg, sizeof(tx_msg) - 1) == sizeof(tx_msg) - 1);

    char srv_rx[32] = { 0 };
    DWORD srv_got = 0;
    OVERLAPPED srv_ov = { 0 };
    srv_ov.hEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
    CHECK(srv_ov.hEvent != NULL);
    if (!ReadFile(hServer, srv_rx, sizeof(tx_msg) - 1, &srv_got, &srv_ov)) {
        CHECK(GetLastError() == ERROR_IO_PENDING);
        CHECK(GetOverlappedResult(hServer, &srv_ov, &srv_got, TRUE));
    }
    CHECK(srv_got == sizeof(tx_msg) - 1);
    CHECK(memcmp(srv_rx, tx_msg, sizeof(tx_msg) - 1) == 0);
    for (int i = 0; i < 200 && irq_ctx.tx_cnt == 0; i++) {
        Sleep(5);
    }
    CHECK(irq_ctx.tx_cnt > 0);

    /* Server WriteFile -> real overlapped ReadFile -> rxfifo_read */
    const char rx_msg[] = "REPLY_42";
    DWORD srv_sent = 0;
    ResetEvent(srv_ov.hEvent);
    if (!WriteFile(hServer, rx_msg, sizeof(rx_msg) - 1, &srv_sent, &srv_ov)) {
        CHECK(GetLastError() == ERROR_IO_PENDING);
        CHECK(GetOverlappedResult(hServer, &srv_ov, &srv_sent, TRUE));
    }
    CHECK(srv_sent == sizeof(rx_msg) - 1);
    CloseHandle(srv_ov.hEvent);

    for (int i = 0; i < 200 && vsf_hostos_usart_rxfifo_get_data_count(u) < sizeof(rx_msg) - 1; i++) {
        Sleep(5);
    }
    CHECK(vsf_hostos_usart_rxfifo_get_data_count(u) == sizeof(rx_msg) - 1);
    char cli_rx[32] = { 0 };
    CHECK(vsf_hostos_usart_rxfifo_read(u, cli_rx, sizeof(rx_msg) - 1) == sizeof(rx_msg) - 1);
    CHECK(memcmp(cli_rx, rx_msg, sizeof(rx_msg) - 1) == 0);
    CHECK(irq_ctx.rx_cnt > 0);

    CHECK(fsm_rt_cpl == disable_usart_with_poll(u, 500));
    vsf_hostos_usart_fini(u);
    CHECK(u->handle == INVALID_HANDLE_VALUE);

    s_use_mock_comm = false;
    s_mock_comm_handle = INVALID_HANDLE_VALUE;
    u->port_idx = 0;
    CloseHandle(hClient);
    CloseHandle(hServer);
    return 0;
}

static int test_pipe_pending_read_cancel_and_fini(void)
{
    HANDLE hServer = INVALID_HANDLE_VALUE;
    HANDLE hClient = INVALID_HANDLE_VALUE;
    CHECK(create_overlapped_pipe_pair("cancel", &hServer, &hClient) == 0);

    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    u->port_idx = 203;
    u->handle = INVALID_HANDLE_VALUE;
    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT
                | VSF_USART_NO_HWCONTROL | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 115200,
        .isr = { .prio = vsf_arch_prio_0 },
    };

    s_use_mock_comm = true;
    s_mock_comm_handle = hClient;
    s_fail_set_comm_state = false;
    s_force_pending_read = true;

    CHECK(vsf_hostos_usart_init(u, &cfg) == VSF_ERR_NONE);
    CHECK(fsm_rt_cpl == vsf_hostos_usart_enable(u));

    /* Let rx_thread enter real blocking overlapped ReadFile (ERROR_IO_PENDING), then CancelIoEx via disable */
    Sleep(30);
    CHECK(fsm_rt_cpl == disable_usart_with_poll(u, 500));
    CHECK(!u->irq_started);
    CHECK(u->tx.exited);
    CHECK(u->rx.exited);

    /* fini closes the real handle cleanly and second fini is a safe no-op */
    vsf_hostos_usart_fini(u);
    CHECK(u->handle == INVALID_HANDLE_VALUE);
    vsf_hostos_usart_fini(u);

    s_use_mock_comm = false;
    s_force_pending_read = false;
    s_mock_comm_handle = INVALID_HANDLE_VALUE;
    u->port_idx = 0;
    CloseHandle(hClient);
    CloseHandle(hServer);
    return 0;
}

static int test_create_event_failure_clean_exit(void)
{
    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    u->port_idx = 204;
    u->handle = INVALID_HANDLE_VALUE;
    u->prio = vsf_arch_prio_0;
    u->irq_mask = 0;
    u->irq.isrhandler = NULL;
    u->irq.param = NULL;
    u->irq_started = false;
    u->is_to_exit = false;

    s_fail_create_event = true;
    CHECK(fsm_rt_cpl == vsf_hostos_usart_enable(u));
    for (int i = 0; i < 200 && (!u->rx.exited || !u->tx.exited); i++) {
        Sleep(2);
    }
    CHECK(u->rx.exited);
    CHECK(u->tx.exited);
    CHECK(!u->is_to_exit);

    CHECK(fsm_rt_cpl == disable_usart_with_poll(u, 500));
    CHECK(!u->irq_started);

    s_fail_create_event = false;
    vsf_hostos_usart_fini(u);
    u->port_idx = 0;
    return 0;
}

int main(void)
{
    vsf_arch_init();
    if (test_str_contains_ci() != 0) {
        return EXIT_FAILURE;
    }
    if (test_high_port_slot_binding() != 0) {
        return EXIT_FAILURE;
    }
    if (test_live_locate_nonexistent() != 0) {
        return EXIT_FAILURE;
    }
    if (test_dcb_2mbps_no_parity_no_hwcontrol() != 0) {
        return EXIT_FAILURE;
    }
    if (test_irq_disable_and_reopen_lifecycle() != 0) {
        return EXIT_FAILURE;
    }
    if (test_init_fini_error_paths() != 0) {
        return EXIT_FAILURE;
    }
    if (test_pipe_init_and_overlapped_io() != 0) {
        return EXIT_FAILURE;
    }
    if (test_pipe_pending_read_cancel_and_fini() != 0) {
        return EXIT_FAILURE;
    }
    if (test_create_event_failure_clean_exit() != 0) {
        return EXIT_FAILURE;
    }
    printf("PASS win_uart_locate\n");
    return EXIT_SUCCESS;
}
