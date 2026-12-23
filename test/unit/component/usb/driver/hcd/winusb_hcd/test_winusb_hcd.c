#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/hcd/winusb_hcd/vsf_winusb_hcd.h"
#include <Windows.h>
#include <SetupAPI.h>
#include <cfgmgr32.h>
#include <winusb.h>
#include <dbt.h>
#include <Usbiodef.h>
#include "usb_unit_os.h"

/*============================ TYPES =========================================*/

typedef struct eda_item_t {
    vsf_eda_t *eda;
    vsf_evt_t evt;
    void *msg;
} eda_item_t;

typedef struct mock_event_obj_t {
    usb_unit_event_t *evt;
} mock_event_obj_t;

typedef struct pending_read_t {
    LPOVERLAPPED ov;
    UCHAR *buf;
    ULONG len;
    usb_unit_event_t *ready_sig;
    bool active;
    bool done;
    ULONG result_len;
    BOOL result_ok;
} pending_read_t;

typedef struct mock_winusb_env_t {
    usb_unit_mutex_t *q_mtx;
    usb_unit_event_t *q_evt;
    eda_item_t q[128];
    int head;
    int tail;
    void *cur_msg;
    vsf_eda_t *cur_eda;
    vsf_eda_t *sync_waiter;

    usb_unit_mutex_t *io_mtx;
    int raw_io_set_cnt;
    int timeout_policy_cnt;
    ULONG last_timeout_policy;
    int abort_pipe_cnt;
    UCHAR last_aborted_pipe;

    bool async_read_mode;
    pending_read_t reads[4];
    int read_cnt;

    bool simulate_ctrl_timeout;
    LPOVERLAPPED ctrl_ov;

    vk_usbh_hcd_urb_t *completed_order[16];
    int completed_cnt;
    usb_unit_event_t *complete_sig;

    vk_usbh_dev_t usbh_dev;
    vk_usbh_hcd_dev_t hcd_dev;
    vk_usbh_t usbh_stub;
    vsf_eda_t init_eda;
    volatile bool hcd_ready;
    volatile int new_dev_cnt;

    volatile long alloc_cnt;
    volatile long free_cnt;
} mock_winusb_env_t;

static mock_winusb_env_t __g_wu;

#ifdef _MSC_VER
#   define __WU_TLS __declspec(thread)
#else
#   define __WU_TLS _Thread_local
#endif
static __WU_TLS DWORD __tls_last_err = 0;

/*============================ ASSERT / CHECK ================================*/

void usb_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    exit(1);
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        exit(1);
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

/*============================ KERNEL / HEAP / USBH STUBS ====================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    usb_unit_mutex_lock(__g_wu.q_mtx);
    __g_wu.alloc_cnt++;
    usb_unit_mutex_unlock(__g_wu.q_mtx);
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        usb_unit_mutex_lock(__g_wu.q_mtx);
        __g_wu.free_cnt++;
        usb_unit_mutex_unlock(__g_wu.q_mtx);
        free(buffer);
    }
}

static void __push_eda_item(vsf_eda_t *eda, vsf_evt_t evt, void *msg)
{
    usb_unit_mutex_lock(__g_wu.q_mtx);
    CHECK((__g_wu.tail - __g_wu.head) < 128);
    int idx = __g_wu.tail++ % 128;
    __g_wu.q[idx].eda = eda;
    __g_wu.q[idx].evt = evt;
    __g_wu.q[idx].msg = msg;
    usb_unit_mutex_unlock(__g_wu.q_mtx);
    usb_unit_event_set(__g_wu.q_evt);
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __push_eda_item(this_ptr, VSF_EVT_INIT, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    __push_eda_item(this_ptr, evt, NULL);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    __push_eda_item(this_ptr, VSF_EVT_MESSAGE, msg);
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_wu.cur_msg;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    memset(pthis, 0, sizeof(*pthis));
    pthis->cur_union.cur_value = cur_value;
    pthis->max_union.max_value = max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    usb_unit_mutex_lock(__g_wu.q_mtx);
    if (pthis->cur_union.cur_value > 0) {
        pthis->cur_union.cur_value--;
        usb_unit_mutex_unlock(__g_wu.q_mtx);
        return VSF_ERR_NONE;
    }
    __g_wu.sync_waiter = __g_wu.cur_eda;
    usb_unit_mutex_unlock(__g_wu.q_mtx);
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    vsf_eda_t *waiter = NULL;
    usb_unit_mutex_lock(__g_wu.q_mtx);
    if (__g_wu.sync_waiter != NULL) {
        waiter = __g_wu.sync_waiter;
        __g_wu.sync_waiter = NULL;
    } else {
        pthis->cur_union.cur_value++;
    }
    usb_unit_mutex_unlock(__g_wu.q_mtx);
    if (waiter != NULL) {
        __push_eda_item(waiter, VSF_EVT_SYNC, NULL);
    }
    return VSF_ERR_NONE;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb_hcd) { (void)urb_hcd; }

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *hcd_urb)
{
    usb_unit_mutex_lock(__g_wu.io_mtx);
    if (__g_wu.completed_cnt < 16) {
        __g_wu.completed_order[__g_wu.completed_cnt++] = hcd_urb;
    }
    usb_unit_mutex_unlock(__g_wu.io_mtx);
    usb_unit_event_set(__g_wu.complete_sig);
}

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh; (void)speed; (void)dev_parent; (void)idx;
    vk_winusb_hcd_drv.alloc_device(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, &__g_wu.hcd_dev);
    __g_wu.new_dev_cnt++;
    return &__g_wu.usbh_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh; (void)dev;
    vk_winusb_hcd_drv.free_device(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, &__g_wu.hcd_dev);
}

/*============================ MOCK WIN32 / SETUPAPI / WINUSB ================*/

DWORD GetLastError(void) { return __tls_last_err; }
void SetLastError(DWORD err) { __tls_last_err = err; }
DWORD FormatMessageA(DWORD f, const void *s, DWORD m, DWORD l, LPSTR b, DWORD sz, void *a)
{
    (void)f; (void)s; (void)m; (void)l; (void)b; (void)sz; (void)a;
    return 0;
}
void *LocalAlloc(UINT flags, size_t bytes) { (void)flags; return calloc(1, bytes ? bytes : 1); }
void *LocalFree(void *mem) { free(mem); return NULL; }

HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, void *sa, DWORD disp, DWORD flags, HANDLE tmpl)
{
    (void)name; (void)access; (void)share; (void)sa; (void)disp; (void)flags; (void)tmpl;
    return (HANDLE)(uintptr_t)0x1001;
}

BOOL CloseHandle(HANDLE h)
{
    if ((h != NULL) && (h != INVALID_HANDLE_VALUE) && (h != (HANDLE)(uintptr_t)0x1001)) {
        mock_event_obj_t *ev = (mock_event_obj_t *)h;
        usb_unit_event_destroy(ev->evt);
        free(ev);
    }
    return TRUE;
}

HANDLE CreateEvent(void *sa, BOOL manualReset, BOOL initState, LPCSTR name)
{
    (void)sa; (void)name;
    mock_event_obj_t *ev = (mock_event_obj_t *)calloc(1, sizeof(*ev));
    CHECK(ev != NULL);
    ev->evt = usb_unit_event_create(manualReset != 0, initState != 0);
    return (HANDLE)ev;
}

BOOL ResetEvent(HANDLE hEvent)
{
    if (hEvent != NULL) {
        mock_event_obj_t *ev = (mock_event_obj_t *)hEvent;
        usb_unit_event_reset(ev->evt);
    }
    return TRUE;
}

DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds)
{
    if ((__g_wu.simulate_ctrl_timeout) && (dwMilliseconds == 5000)) {
        return WAIT_TIMEOUT;
    }
    mock_event_obj_t *ev = (mock_event_obj_t *)hHandle;
    return usb_unit_event_wait(ev->evt, dwMilliseconds) ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
}

void InitializeCriticalSection(CRITICAL_SECTION *cs) { cs->impl = usb_unit_mutex_create(); }
void EnterCriticalSection(CRITICAL_SECTION *cs) { usb_unit_mutex_lock((usb_unit_mutex_t *)cs->impl); }
void LeaveCriticalSection(CRITICAL_SECTION *cs) { usb_unit_mutex_unlock((usb_unit_mutex_t *)cs->impl); }
void DeleteCriticalSection(CRITICAL_SECTION *cs)
{
    usb_unit_mutex_destroy((usb_unit_mutex_t *)cs->impl);
    cs->impl = NULL;
}

HDEVNOTIFY RegisterDeviceNotification(HANDLE hRecipient, void *NotificationFilter, DWORD Flags)
{
    (void)hRecipient; (void)NotificationFilter; (void)Flags;
    return (HDEVNOTIFY)(uintptr_t)0x2001;
}
BOOL UnregisterDeviceNotification(HDEVNOTIFY Handle) { (void)Handle; return TRUE; }
LRESULT DefWindowProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam) { (void)hWnd; (void)Msg; (void)wParam; (void)lParam; return 0; }
HINSTANCE GetModuleHandle(LPCSTR lpModuleName) { (void)lpModuleName; return (HINSTANCE)(uintptr_t)0x3001; }
USHORT RegisterClass(const WNDCLASS *lpWndClass) { (void)lpWndClass; return 1; }
HWND CreateWindow(LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent, void *menu, HINSTANCE inst, void *param)
{
    (void)cls; (void)name; (void)style; (void)x; (void)y; (void)w; (void)h; (void)parent; (void)menu; (void)inst; (void)param;
    return (HWND)(uintptr_t)0x4001;
}
BOOL GetMessage(MSG *lpMsg, HWND hWnd, UINT minFilter, UINT maxFilter)
{
    (void)lpMsg; (void)hWnd; (void)minFilter; (void)maxFilter;
    /* Wait briefly and return 0 so detect_thread exits cleanly without blocking teardown. */
    usb_unit_sleep_ms(10);
    return FALSE;
}
BOOL TranslateMessage(const MSG *lpMsg) { (void)lpMsg; return TRUE; }
LRESULT DispatchMessage(const MSG *lpMsg) { (void)lpMsg; return 0; }

HDEVINFO SetupDiGetClassDevsA(const GUID *ClassGuid, LPCSTR Enumerator, HWND hwndParent, DWORD Flags)
{
    (void)ClassGuid; (void)Enumerator; (void)hwndParent; (void)Flags;
    return (HDEVINFO)(uintptr_t)0x5001;
}
BOOL SetupDiEnumDeviceInfo(HDEVINFO DeviceInfoSet, DWORD MemberIndex, PSP_DEVINFO_DATA DeviceInfoData)
{
    (void)DeviceInfoSet; (void)DeviceInfoData;
    return (MemberIndex == 0) ? TRUE : FALSE;
}
BOOL SetupDiEnumDeviceInterfaces(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData,
    const GUID *InterfaceClassGuid, DWORD MemberIndex, PSP_DEVICE_INTERFACE_DATA DeviceInterfaceData)
{
    (void)DeviceInfoSet; (void)DeviceInfoData; (void)InterfaceClassGuid; (void)DeviceInterfaceData;
    return (MemberIndex == 0) ? TRUE : FALSE;
}
BOOL SetupDiGetDeviceInterfaceDetailA(HDEVINFO DeviceInfoSet, PSP_DEVICE_INTERFACE_DATA DeviceInterfaceData,
    PSP_DEVICE_INTERFACE_DETAIL_DATA_A DeviceInterfaceDetailData, DWORD DeviceInterfaceDetailDataSize,
    PULONG RequiredSize, PSP_DEVINFO_DATA DeviceInfoData)
{
    (void)DeviceInfoSet; (void)DeviceInterfaceData; (void)DeviceInterfaceDetailDataSize; (void)DeviceInfoData;
    if (DeviceInterfaceDetailData == NULL) {
        if (RequiredSize != NULL) {
            *RequiredSize = (ULONG)sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        }
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    strcpy(DeviceInterfaceDetailData->DevicePath, "\\\\?\\usb#vid_1234&pid_5678#0001");
    return TRUE;
}
BOOL SetupDiGetDeviceInstanceIdA(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData,
    LPSTR DeviceInstanceId, DWORD DeviceInstanceIdSize, PULONG RequiredSize)
{
    (void)DeviceInfoSet; (void)DeviceInfoData; (void)DeviceInstanceIdSize; (void)RequiredSize;
    strcpy(DeviceInstanceId, "USB\\VID_1234&PID_5678\\0001");
    return TRUE;
}
BOOL SetupDiDestroyDeviceInfoList(HDEVINFO DeviceInfoSet) { (void)DeviceInfoSet; return TRUE; }

BOOL WinUsb_Initialize(HANDLE DeviceHandle, WINUSB_INTERFACE_HANDLE *InterfaceHandle)
{
    (void)DeviceHandle;
    *InterfaceHandle = (WINUSB_INTERFACE_HANDLE)(uintptr_t)0x6001;
    return TRUE;
}
BOOL WinUsb_Free(WINUSB_INTERFACE_HANDLE InterfaceHandle) { (void)InterfaceHandle; return TRUE; }
BOOL WinUsb_QueryDeviceInformation(WINUSB_INTERFACE_HANDLE InterfaceHandle, ULONG InformationType, PULONG BufferLength, PVOID Buffer)
{
    (void)InterfaceHandle; (void)InformationType;
    if ((Buffer != NULL) && (BufferLength != NULL) && (*BufferLength >= 1)) {
        *(UCHAR *)Buffer = HighSpeed;
        *BufferLength = 1;
    }
    return TRUE;
}
BOOL WinUsb_QueryInterfaceSettings(WINUSB_INTERFACE_HANDLE InterfaceHandle, UCHAR AlternateSetting, PUSB_INTERFACE_DESCRIPTOR Desc)
{
    (void)InterfaceHandle; (void)AlternateSetting;
    memset(Desc, 0, sizeof(*Desc));
    Desc->bNumEndpoints = 2;
    return TRUE;
}
BOOL WinUsb_QueryPipe(WINUSB_INTERFACE_HANDLE InterfaceHandle, UCHAR Alt, UCHAR PipeIndex, PWINUSB_PIPE_INFORMATION PipeInfo)
{
    (void)InterfaceHandle; (void)Alt;
    memset(PipeInfo, 0, sizeof(*PipeInfo));
    PipeInfo->PipeType = UsbdPipeTypeBulk;
    PipeInfo->PipeId = (PipeIndex == 0) ? 0x81u : 0x02u;
    PipeInfo->MaximumPacketSize = 64;
    return TRUE;
}
BOOL WinUsb_QueryPipeEx(WINUSB_INTERFACE_HANDLE InterfaceHandle, UCHAR Alt, UCHAR PipeIndex, PWINUSB_PIPE_INFORMATION_EX PipeInfo)
{
    (void)InterfaceHandle; (void)Alt;
    memset(PipeInfo, 0, sizeof(*PipeInfo));
    PipeInfo->PipeType = UsbdPipeTypeBulk;
    PipeInfo->PipeId = (PipeIndex == 0) ? 0x81u : 0x02u;
    PipeInfo->MaximumPacketSize = 64;
    return TRUE;
}
BOOL WinUsb_GetAssociatedInterface(WINUSB_INTERFACE_HANDLE InterfaceHandle, UCHAR Idx, WINUSB_INTERFACE_HANDLE *Out)
{
    (void)InterfaceHandle; (void)Idx; (void)Out;
    return FALSE;
}
BOOL WinUsb_SetPipePolicy(WINUSB_INTERFACE_HANDLE InterfaceHandle, UCHAR PipeID, ULONG PolicyType, ULONG ValueLength, PVOID Value)
{
    (void)InterfaceHandle; (void)PipeID; (void)ValueLength;
    usb_unit_mutex_lock(__g_wu.io_mtx);
    if (PolicyType == RAW_IO) {
        __g_wu.raw_io_set_cnt++;
    } else if (PolicyType == PIPE_TRANSFER_TIMEOUT) {
        __g_wu.timeout_policy_cnt++;
        __g_wu.last_timeout_policy = *(ULONG *)Value;
    }
    usb_unit_mutex_unlock(__g_wu.io_mtx);
    return TRUE;
}
BOOL WinUsb_SetCurrentAlternateSetting(WINUSB_INTERFACE_HANDLE h, UCHAR s) { (void)h; (void)s; return TRUE; }
BOOL WinUsb_ResetPipe(WINUSB_INTERFACE_HANDLE h, UCHAR p) { (void)h; (void)p; return TRUE; }
BOOL WinUsb_AbortPipe(WINUSB_INTERFACE_HANDLE h, UCHAR p)
{
    (void)h;
    usb_unit_mutex_lock(__g_wu.io_mtx);
    __g_wu.abort_pipe_cnt++;
    __g_wu.last_aborted_pipe = p;
    usb_unit_mutex_unlock(__g_wu.io_mtx);
    return TRUE;
}
BOOL WinUsb_ControlTransfer(WINUSB_INTERFACE_HANDLE h, WINUSB_SETUP_PACKET s, UCHAR *b, ULONG len, PULONG got, LPOVERLAPPED ov)
{
    (void)h; (void)s; (void)b; (void)len; (void)got;
    if (__g_wu.simulate_ctrl_timeout) {
        __g_wu.ctrl_ov = ov;
        SetLastError(ERROR_IO_PENDING);
        return FALSE;
    }
    return TRUE;
}
BOOL WinUsb_ReadPipe(WINUSB_INTERFACE_HANDLE h, UCHAR pipe, UCHAR *buf, ULONG len, PULONG got, LPOVERLAPPED ov)
{
    (void)h; (void)pipe; (void)got;
    if (__g_wu.async_read_mode) {
        usb_unit_mutex_lock(__g_wu.io_mtx);
        int idx = __g_wu.read_cnt++;
        CHECK(idx < 4);
        __g_wu.reads[idx].ov = ov;
        __g_wu.reads[idx].buf = buf;
        __g_wu.reads[idx].len = len;
        __g_wu.reads[idx].active = true;
        __g_wu.reads[idx].done = false;
        usb_unit_event_t *sig = __g_wu.reads[idx].ready_sig;
        usb_unit_mutex_unlock(__g_wu.io_mtx);
        if (sig != NULL) {
            usb_unit_event_set(sig);
        }
        SetLastError(ERROR_IO_PENDING);
        return FALSE;
    }
    return TRUE;
}
BOOL WinUsb_WritePipe(WINUSB_INTERFACE_HANDLE h, UCHAR pipe, UCHAR *buf, ULONG len, PULONG got, LPOVERLAPPED ov)
{
    (void)h; (void)pipe; (void)buf; (void)len; (void)got; (void)ov;
    return TRUE;
}
BOOL WinUsb_GetOverlappedResult(WINUSB_INTERFACE_HANDLE h, LPOVERLAPPED ov, PULONG transferred, BOOL bWait)
{
    (void)h;
    if (__g_wu.simulate_ctrl_timeout && (ov == __g_wu.ctrl_ov)) {
        *transferred = 0;
        SetLastError(WAIT_TIMEOUT);
        return FALSE;
    }
    if (bWait && (ov != NULL) && (ov->hEvent != NULL)) {
        usb_unit_mutex_lock(__g_wu.io_mtx);
        bool found_pending = false;
        for (int i = 0; i < __g_wu.read_cnt; i++) {
            if ((__g_wu.reads[i].ov == ov) && !__g_wu.reads[i].done) {
                found_pending = true;
                break;
            }
        }
        usb_unit_mutex_unlock(__g_wu.io_mtx);
        if (found_pending) {
            WaitForSingleObject(ov->hEvent, INFINITE);
        }
    }
    usb_unit_mutex_lock(__g_wu.io_mtx);
    for (int i = 0; i < __g_wu.read_cnt; i++) {
        if (__g_wu.reads[i].ov == ov) {
            *transferred = __g_wu.reads[i].result_len;
            BOOL ok = __g_wu.reads[i].result_ok;
            usb_unit_mutex_unlock(__g_wu.io_mtx);
            return ok;
        }
    }
    usb_unit_mutex_unlock(__g_wu.io_mtx);
    *transferred = 0;
    return TRUE;
}
BOOL WinUsb_RegisterIsochBuffer(WINUSB_INTERFACE_HANDLE h, UCHAR p, UCHAR *b, ULONG l, WINUSB_ISOCH_BUFFER_HANDLE *o)
{
    (void)h; (void)p; (void)b; (void)l; *o = (WINUSB_ISOCH_BUFFER_HANDLE)(uintptr_t)0x7001; return TRUE;
}
BOOL WinUsb_UnregisterIsochBuffer(WINUSB_ISOCH_BUFFER_HANDLE h) { (void)h; return TRUE; }
BOOL WinUsb_ReadIsochPipeAsap(WINUSB_ISOCH_BUFFER_HANDLE h, ULONG o, ULONG l, BOOL c, ULONG n, PUSBD_ISO_PACKET_DESCRIPTOR d, LPOVERLAPPED ov)
{
    (void)h; (void)o; (void)l; (void)c; (void)n; (void)d; (void)ov; return TRUE;
}
BOOL WinUsb_WriteIsochPipeAsap(WINUSB_ISOCH_BUFFER_HANDLE h, ULONG o, ULONG l, BOOL c, LPOVERLAPPED ov)
{
    (void)h; (void)o; (void)l; (void)c; (void)ov; return TRUE;
}

/*============================ TEST HELPERS ==================================*/

static void __init_eda_cb(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (vk_winusb_hcd_drv.init_evthandler(eda, evt, &__g_wu.usbh_stub.use_as__vk_usbh_hcd_t) == VSF_ERR_NONE) {
        __g_wu.hcd_ready = true;
    }
}

static void __pump_eda_once(void)
{
    while (1) {
        eda_item_t item;
        bool has = false;
        usb_unit_mutex_lock(__g_wu.q_mtx);
        if (__g_wu.head < __g_wu.tail) {
            item = __g_wu.q[__g_wu.head++ % 128];
            has = true;
        }
        usb_unit_mutex_unlock(__g_wu.q_mtx);
        if (!has) {
            break;
        }
        __g_wu.cur_eda = item.eda;
        __g_wu.cur_msg = item.msg;
        if ((item.eda != NULL) && (item.eda->fn.evthandler != NULL)) {
            item.eda->fn.evthandler(item.eda, item.evt);
        }
        __g_wu.cur_msg = NULL;
        __g_wu.cur_eda = NULL;
    }
}

static void __complete_mock_read(int idx, uint8_t fill, ULONG wire_len, ULONG report_len)
{
    usb_unit_mutex_lock(__g_wu.io_mtx);
    memset(__g_wu.reads[idx].buf, fill, wire_len);
    __g_wu.reads[idx].result_len = report_len;
    __g_wu.reads[idx].result_ok = TRUE;
    __g_wu.reads[idx].done = true;
    mock_event_obj_t *ev = (mock_event_obj_t *)__g_wu.reads[idx].ov->hEvent;
    usb_unit_mutex_unlock(__g_wu.io_mtx);
    usb_unit_event_set(ev->evt);
}

/*============================ TESTS =========================================*/

static void __test_raw_io_fifo_ordering_bounce_timeout_and_free(void)
{
    memset(&__g_wu, 0, sizeof(__g_wu));
    __g_wu.q_mtx = usb_unit_mutex_create();
    __g_wu.q_evt = usb_unit_event_create(false, false);
    __g_wu.io_mtx = usb_unit_mutex_create();
    __g_wu.complete_sig = usb_unit_event_create(false, false);
    for (int i = 0; i < 4; i++) {
        __g_wu.reads[i].ready_sig = usb_unit_event_create(true, false);
    }

    static vk_winusb_hcd_param_t param = { .priority = vsf_arch_prio_0 };
    __g_wu.usbh_stub.use_as__vk_usbh_hcd_t.drv = &vk_winusb_hcd_drv;
    __g_wu.usbh_stub.use_as__vk_usbh_hcd_t.param = &param;
    __g_wu.init_eda.fn.evthandler = __init_eda_cb;

    CHECK(vk_winusb_hcd_drv.init_evthandler(&__g_wu.init_eda, VSF_EVT_INIT,
          &__g_wu.usbh_stub.use_as__vk_usbh_hcd_t) == VSF_ERR_NOT_READY);

    for (int i = 0; i < 100 && (!__g_wu.hcd_ready || __g_wu.new_dev_cnt == 0); i++) {
        __pump_eda_once();
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_wu.hcd_ready);
    CHECK(__g_wu.new_dev_cnt == 1);
    CHECK(__g_wu.raw_io_set_cnt == 1);

    /* 1. RAW_IO FIFO ordering + aligned bounce buffer for non-maxpkt-multiple read. */
    __g_wu.async_read_mode = true;
    vk_usbh_hcd_urb_t *urb_a = vk_winusb_hcd_drv.alloc_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t);
    vk_usbh_hcd_urb_t *urb_b = vk_winusb_hcd_drv.alloc_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t);
    CHECK(urb_a != NULL && urb_b != NULL);

    uint8_t buf_a[10] = { 0 };
    uint8_t buf_b[64] = { 0 };
    urb_a->dev_hcd = &__g_wu.hcd_dev;
    urb_a->pipe.is_pipe = 1;
    urb_a->pipe.endpoint = 1;
    urb_a->pipe.dir_in1out0 = 1;
    urb_a->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_a->pipe.size = 64;
    urb_a->buffer = buf_a;
    urb_a->transfer_length = sizeof(buf_a); /* 10 -> must bounce to 64! */
    urb_a->timeout = 1000;

    urb_b->dev_hcd = &__g_wu.hcd_dev;
    urb_b->pipe = urb_a->pipe;
    urb_b->buffer = buf_b;
    urb_b->transfer_length = sizeof(buf_b);
    urb_b->timeout = 1000;

    CHECK(vk_winusb_hcd_drv.submit_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_a) == VSF_ERR_NONE);
    __pump_eda_once();
    CHECK(usb_unit_event_wait(__g_wu.reads[0].ready_sig, 1000));
    CHECK(__g_wu.reads[0].len == 64); /* Aligned bounce buffer used */
    CHECK(__g_wu.reads[0].buf != buf_a);

    CHECK(vk_winusb_hcd_drv.submit_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_b) == VSF_ERR_NONE);
    __pump_eda_once();
    CHECK(usb_unit_event_wait(__g_wu.reads[1].ready_sig, 1000));
    CHECK(__g_wu.reads[1].len == 64);
    CHECK(__g_wu.reads[1].buf == buf_b);
    /* Same timeout -> SetPipePolicy(PIPE_TRANSFER_TIMEOUT) called only ONCE. */
    CHECK(__g_wu.timeout_policy_cnt == 1);

    /* Complete URB B FIRST! It must wait behind URB A in in_order_list. */
    __complete_mock_read(1, 0xBB, 64, 64);
    for (int i = 0; i < 20; i++) {
        __pump_eda_once();
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_wu.completed_cnt == 0);

    /* Now complete URB A (report 20 bytes read -> clamped to transfer_length=10). */
    __complete_mock_read(0, 0xAA, 20, 20);
    for (int i = 0; i < 100 && __g_wu.completed_cnt < 2; i++) {
        __pump_eda_once();
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_wu.completed_cnt == 2);
    CHECK(__g_wu.completed_order[0] == urb_a);
    CHECK(__g_wu.completed_order[1] == urb_b);
    CHECK(urb_a->actual_length == 10);
    CHECK(buf_a[0] == 0xAA && buf_a[9] == 0xAA);
    CHECK(urb_b->actual_length == 64);
    CHECK(buf_b[0] == 0xBB && buf_b[63] == 0xBB);

    /* 2. Control transfer 5s timeout -> WinUsb_AbortPipe + timeout recorded. */
    __g_wu.async_read_mode = false;
    __g_wu.simulate_ctrl_timeout = true;
    vk_usbh_hcd_urb_t *urb_ctrl = vk_winusb_hcd_drv.alloc_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t);
    CHECK(urb_ctrl != NULL);
    urb_ctrl->dev_hcd = &__g_wu.hcd_dev;
    urb_ctrl->pipe.is_pipe = 1;
    urb_ctrl->pipe.endpoint = 0;
    urb_ctrl->pipe.dir_in1out0 = 1;
    urb_ctrl->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb_ctrl->pipe.size = 64;
    urb_ctrl->setup_packet.bRequestType = 0x80;
    urb_ctrl->setup_packet.bRequest = 0x06;
    urb_ctrl->setup_packet.wLength = 8;
    uint8_t ctrl_buf[8] = { 0 };
    urb_ctrl->buffer = ctrl_buf;
    urb_ctrl->transfer_length = 8;

    __g_wu.completed_cnt = 0;
    CHECK(vk_winusb_hcd_drv.submit_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_ctrl) == VSF_ERR_NONE);
    for (int i = 0; i < 100 && __g_wu.completed_cnt < 1; i++) {
        __pump_eda_once();
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_wu.completed_cnt == 1);
    CHECK(__g_wu.abort_pipe_cnt == 1);
    CHECK(__g_wu.last_aborted_pipe == 0x80);
    CHECK(urb_ctrl->status < 0);
    __g_wu.simulate_ctrl_timeout = false;

    /* 3. Free URBs: urb_a/urb_b (idle with !is_msg_processed) + urb_ctrl (queued). */
    urb_a->transfer_flags |= __URB_NEED_FREE;
    urb_b->transfer_flags |= __URB_NEED_FREE;
    urb_ctrl->transfer_flags |= __URB_NEED_FREE;

    vk_winusb_hcd_drv.free_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_a);
    vk_winusb_hcd_drv.free_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_b);

    /* Re-submit then immediately free urb_ctrl while QUEUED in urb_list. */
    CHECK(vk_winusb_hcd_drv.submit_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_ctrl) == VSF_ERR_NONE);
    vk_winusb_hcd_drv.free_urb(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t, urb_ctrl);

    for (int i = 0; i < 100 && __g_wu.alloc_cnt != __g_wu.free_cnt; i++) {
        __pump_eda_once();
        usb_unit_sleep_ms(5);
    }
    CHECK(__g_wu.alloc_cnt == __g_wu.free_cnt);

    CHECK(vk_winusb_hcd_drv.fini(&__g_wu.usbh_stub.use_as__vk_usbh_hcd_t) == VSF_ERR_NONE);

    usb_unit_arch_stop_all();
    for (int i = 0; i < 4; i++) {
        usb_unit_event_destroy(__g_wu.reads[i].ready_sig);
    }
    usb_unit_event_destroy(__g_wu.complete_sig);
    usb_unit_mutex_destroy(__g_wu.io_mtx);
    usb_unit_event_destroy(__g_wu.q_evt);
    usb_unit_mutex_destroy(__g_wu.q_mtx);
    printf("[PASS] winusb_hcd_raw_io_fifo_bounce_timeout_and_free\n");
}

int main(void)
{
    __test_raw_io_fifo_ordering_bounce_timeout_and_free();
    printf("ALL VSF WINUSB_HCD UNIT TESTS PASSED\n");
    return 0;
}
