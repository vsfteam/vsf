/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/
#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_HOST == ENABLED && VSF_USBH_USE_HCD_WINUSB == ENABLED

#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_EDA_CLASS_INHERIT__

#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "./vsf_winusb_hcd.h"

#include <Windows.h>
#include <SetupAPI.h>
#include <cfgmgr32.h>
#include <winusb.h>
#include <dbt.h>
#include <initguid.h>
#include <Usbiodef.h>
#include <stdio.h>
#include <stdlib.h>

#if VSF_WINUSB_CFG_INSTALL_DRIVER == ENABLED
#   include "libwdi.h"
#endif

#pragma comment(lib, "SetupAPI.lib")
#pragma comment(lib, "winusb.lib")

/*============================ MACROS ========================================*/

#ifndef VSF_WINUSB_CFG_WIN7
#   define VSF_WINUSB_CFG_WIN7              DISABLED
#endif

#define VSF_EVT_WINUSB_HCD_BASE             ((VSF_EVT_USER + 0x100) & ~0xFF)

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_WINUSB_HCD_DEF_DEV(__N, __BIT)                                      \
            {                                                                   \
                .vid = VSF_WINUSB_HCD_DEV##__N##_VID,                           \
                .pid = VSF_WINUSB_HCD_DEV##__N##_PID,                           \
                .addr = -1,                                                     \
            },

/*============================ TYPES =========================================*/

typedef struct vk_winusb_hcd_dev_ep_t {
    int8_t ep2ifs;
    bool is_raw_io;
    bool is_timeout_set;
    ULONG last_timeout;
    CRITICAL_SECTION io_lock;
    vsf_dlist_t in_order_list;
#if VSF_WINUSB_CFG_WIN7 == ENABLED
    WINUSB_PIPE_INFORMATION pipe_info;
#else
    WINUSB_PIPE_INFORMATION_EX pipe_info;
#endif
} vk_winusb_hcd_dev_ep_t;

typedef struct vk_winusb_hcd_dev_t {
    uint16_t vid, pid;
    HANDLE hDev;
    WINUSB_INTERFACE_HANDLE hUsbIfs[8];
    vk_usbh_dev_t *dev;

    enum usb_device_speed_t speed;
    enum {
        VSF_WINUSB_HCD_DEV_STATE_DETACHED,
        VSF_WINUSB_HCD_DEV_STATE_DETACHING,
        VSF_WINUSB_HCD_DEV_STATE_ATTACHED,
    } state;

    int8_t addr;
    uint8_t ifs_num;
    union {
        uint8_t value;
        struct {
            uint8_t is_resetting    : 1;
            uint8_t is_attaching    : 1;
            uint8_t is_detaching    : 1;
            uint8_t is_detached     : 1;
        };
    } evt_mask;

    vsf_arch_irq_thread_t irq_thread;
    vsf_arch_irq_request_t irq_request;
    vsf_dlist_t urb_pending_list;

    vk_winusb_hcd_dev_ep_t ep[2 * 16];
} vk_winusb_hcd_dev_t;

typedef struct vk_winusb_hcd_t {
    vk_winusb_hcd_dev_t devs[VSF_WINUSB_HCD_CFG_DEV_NUM];
    vk_usbh_hcd_t *hcd;
    uint32_t new_mask;
    uint8_t cur_dev_idx;

    vsf_eda_t *init_eda;
    vsf_arch_irq_request_t poll_request;
    vsf_arch_irq_thread_t init_thread;
    vsf_eda_t eda;
    vsf_sem_t sem;
    vsf_dlist_t urb_list;

    vsf_arch_irq_thread_t detect_thread;
    HWND hWndNotify;
    HDEVNOTIFY hDeviceNotify;
} vk_winusb_hcd_t;

typedef struct vk_winusb_hcd_urb_t {
    vsf_dlist_node_t urb_node;
    vsf_dlist_node_t urb_pending_node;
    vsf_dlist_node_t in_order_node;
    vk_winusb_hcd_dev_ep_t *in_order_ep;

    enum {
        VSF_WINUSB_HCD_URB_STATE_IDLE,
        VSF_WINUSB_HCD_URB_STATE_QUEUED,
        VSF_WINUSB_HCD_URB_STATE_SUBMITTING,
    } state;

    bool is_to_free;
    bool is_irq_enabled;
    bool is_msg_processed;
    bool is_in_ordered;
    bool is_in_done;

    /* hDev 以 FILE_FLAG_OVERLAPPED 打开(见 CreateFileA 处), 此时 WinUsb_* 传
     * NULL Overlapped 是未定义用法。每个 urb 自带一套重叠结构与事件, 由该 urb 的
     * 线程独占, 传输后用 WinUsb_GetOverlappedResult(bWait=TRUE) 取长度。 */
    OVERLAPPED overlapped;
    HANDLE overlapped_evt;

    vsf_arch_irq_thread_t irq_thread;
    vsf_arch_irq_request_t irq_request;
} vk_winusb_hcd_urb_t;

enum {
    VSF_EVT_WINUSB_HCD_ATTACH           = VSF_EVT_WINUSB_HCD_BASE + 0x100,
    VSF_EVT_WINUSB_HCD_DETACH           = VSF_EVT_WINUSB_HCD_BASE + 0x200,
    VSF_EVT_WINUSB_HCD_READY            = VSF_EVT_WINUSB_HCD_BASE + 0x300,
};

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_winusb_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_winusb_hcd_fini(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_winusb_hcd_suspend(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_winusb_hcd_resume(vk_usbh_hcd_t *hcd);
static uint_fast16_t __vk_winusb_hcd_get_frame_number(vk_usbh_hcd_t *hcd);
static vsf_err_t __vk_winusb_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static void __vk_winusb_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static vk_usbh_hcd_urb_t * __vk_winusb_hcd_alloc_urb(vk_usbh_hcd_t *hcd);
static void __vk_winusb_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_winusb_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_winusb_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb);
static vsf_err_t __vk_winusb_hcd_reset_dev(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);
static bool __vk_winusb_hcd_is_dev_reset(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev);

static void __vk_winusb_hcd_dev_thread(void *arg);

/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbh_hcd_drv_t vk_winusb_hcd_drv = {
    .init_evthandler    = __vk_winusb_hcd_init_evthandler,
    .fini               = __vk_winusb_hcd_fini,
    .suspend            = __vk_winusb_hcd_suspend,
    .resume             = __vk_winusb_hcd_resume,
    .get_frame_number   = __vk_winusb_hcd_get_frame_number,
    .alloc_device       = __vk_winusb_hcd_alloc_device,
    .free_device        = __vk_winusb_hcd_free_device,
    .alloc_urb          = __vk_winusb_hcd_alloc_urb,
    .free_urb           = __vk_winusb_hcd_free_urb,
    .submit_urb         = __vk_winusb_hcd_submit_urb,
    .relink_urb         = __vk_winusb_hcd_relink_urb,
    .reset_dev          = __vk_winusb_hcd_reset_dev,
    .is_dev_reset       = __vk_winusb_hcd_is_dev_reset,
};

/*============================ LOCAL VARIABLES ===============================*/

static vk_winusb_hcd_t __vk_winusb_hcd = {
    .devs = {
        VSF_MREPEAT(VSF_WINUSB_HCD_CFG_DEV_NUM, VSF_WINUSB_HCD_DEF_DEV, NULL)
    },
};

/*============================ IMPLEMENTATION ================================*/

/* 板层可覆写: 返回 false 即本表位不被认领。在【打开设备之前】问, 故可用来在同一份
 * 设备表里按运行期条件挑一颗 —— 认领之后再拒(如在类驱动的 on_new 回调里)已经晚了,
 * 第一颗被 attach 之后 host 不会再去认第二颗。默认全认领, 行为与加本钩子之前一致。 */
#if VSF_WINUSB_CFG_INSTALL_DRIVER == ENABLED
VSF_CAL_WEAK(vsf_winusb_on_install_driver)
void vsf_winusb_on_install_driver(uint_fast16_t vid, uint_fast16_t pid)
{

}

VSF_CAL_WEAK(vsf_winusb_on_driver_installed)
void vsf_winusb_on_driver_installed(uint_fast16_t vid, uint_fast16_t pid, int result, const char *strerr)
{

}

static bool __vk_winusb_ensure_driver(uint_fast16_t vid, uint_fast16_t pid, bool force)
{
    struct wdi_options_create_list cl_options = {
        .list_all           = TRUE,
        .list_hubs          = TRUE,
        .trim_whitespaces   = TRUE,
    };
    struct wdi_options_prepare_driver pd_options = {
        .driver_type        = WDI_WINUSB,
    };
    struct wdi_device_info *device, *list;
    int r = WDI_ERROR_OTHER;

    wdi_set_log_level(3);
    r = wdi_create_list(&list, &cl_options);
    if (r != WDI_SUCCESS) {
        return false;
    }

    for (device = list; device != NULL; device = device->next) {
        if (    (device->vid == vid) && (device->pid == pid) && !device->is_composite
            &&  (force || strcmp(device->driver, "WinUSB"))) {
            vsf_winusb_on_install_driver(vid, pid);
#if VSF_WINUSB_CFG_INSTALL_EMBEDDED_DRIVER != ENABLED
            int result = wdi_prepare_driver(device, "usb_driver", "winusb_device.inf", &pd_options);
            if (result == WDI_SUCCESS)
#endif
            {
                result = wdi_install_driver(device, "usb_driver", "winusb_device.inf", NULL);
            }
            vsf_winusb_on_driver_installed(vid, pid, result, wdi_strerror(result));
            break;
        }
    }
    wdi_destroy_list(list);
    return true;
}
#endif

static void __vk_winusb_print_last_error(char *header)
{
    DWORD errcode = GetLastError();
    LPSTR lpError = NULL;
    FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, errcode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&lpError, 0, NULL);
    vsf_trace_error("%s: %d %s" VSF_TRACE_CFG_LINEEND, header, errcode, lpError);
    if (lpError != NULL) {
        LocalFree(lpError);
    }
}

static HANDLE __vk_winusb_open_device(uint_fast16_t vid, uint_fast16_t pid)
{
    const vk_winusb_hcd_param_t *param = __vk_winusb_hcd.hcd->param;
    HANDLE hDev = INVALID_HANDLE_VALUE;
    HDEVINFO hDeviceInfo = SetupDiGetClassDevsA(NULL, NULL, NULL, DIGCF_ALLCLASSES | DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);
    if (INVALID_HANDLE_VALUE == hDeviceInfo) {
        return INVALID_HANDLE_VALUE;
    }

    SP_DEVINFO_DATA DeviceInfoData = {
        .cbSize = sizeof(SP_DEVINFO_DATA),
    };
    PSP_DEVICE_INTERFACE_DETAIL_DATA_A pInterfaceDetailData = NULL;
    SP_DEVICE_INTERFACE_DATA deviceInterfaceData;
    ULONG requiredLength = 0;
    for (int i = 0; SetupDiEnumDeviceInfo(hDeviceInfo, i, &DeviceInfoData); i++) {
        if (pInterfaceDetailData) {
            LocalFree(pInterfaceDetailData);
            pInterfaceDetailData = NULL;
        }

        deviceInterfaceData.cbSize = sizeof(SP_INTERFACE_DEVICE_DATA);
        if (0 == pid) {
            const GUID GUID_DEVINTERFACE_CLASS_DEVICE[] = {
                {0xF72FE0D4, 0xCBCB, 0x407d, {0x88, 0x14, 0x9E, 0xD6, 0x73, 0xD0, 0xDD, 0x6B}},         // ADB: Android Debug Bridge
            };

            bool is_match = false;
            for (int i = 0; i < dimof(GUID_DEVINTERFACE_CLASS_DEVICE); i++) {
                if (SetupDiEnumDeviceInterfaces(hDeviceInfo, &DeviceInfoData, &GUID_DEVINTERFACE_CLASS_DEVICE[i], 0, &deviceInterfaceData)) {
                    is_match = true;
                }
            }
            if (!is_match) {
                goto check_normal_driver;
            }
        } else {
        check_normal_driver:
            if (!SetupDiEnumDeviceInterfaces(hDeviceInfo, &DeviceInfoData, &GUID_DEVINTERFACE_USB_DEVICE, 0, &deviceInterfaceData)) {
                continue;
            }
        }

        if (!SetupDiGetDeviceInterfaceDetailA(hDeviceInfo, &deviceInterfaceData, NULL, 0, &requiredLength, NULL)) {
            if ((ERROR_INSUFFICIENT_BUFFER == GetLastError()) && (requiredLength > 0)) {
                //we got the size, allocate buffer
                pInterfaceDetailData = (PSP_DEVICE_INTERFACE_DETAIL_DATA_A)LocalAlloc(LPTR, requiredLength);
                if (!pInterfaceDetailData) {
                    goto done;
                }
            } else {
                goto done;
            }
        }

        pInterfaceDetailData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (!SetupDiGetDeviceInterfaceDetailA(hDeviceInfo, &deviceInterfaceData, pInterfaceDetailData, requiredLength, NULL, NULL)) {
            goto done;
        }

        char str_tmp[9];
        sprintf(str_tmp, "vid_%04x", vid);
        if (NULL != strstr(pInterfaceDetailData->DevicePath, str_tmp)) {
            sprintf(str_tmp, "pid_%04x", pid);
            if ((0 == pid) || (NULL != strstr(pInterfaceDetailData->DevicePath, str_tmp))) {
                if (param->match_device != NULL) {
                    char instance_id[MAX_DEVICE_ID_LEN];
                    if (!SetupDiGetDeviceInstanceIdA(hDeviceInfo, &DeviceInfoData,
                            instance_id, sizeof(instance_id), NULL)
                    ||  !param->match_device(vid, pid, instance_id)) {
                        continue;
                    }
                }
                __vsf_arch_irq_start(&__vk_winusb_hcd.init_thread);
                    vsf_trace_debug("Device path: %s" VSF_TRACE_CFG_LINEEND, pInterfaceDetailData->DevicePath);
                __vsf_arch_irq_end(&__vk_winusb_hcd.init_thread, false);
                hDev = CreateFileA(pInterfaceDetailData->DevicePath, GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, NULL);
                if (hDev != INVALID_HANDLE_VALUE) {
                    goto done;
                }

                __vsf_arch_irq_start(&__vk_winusb_hcd.init_thread);
                    __vk_winusb_print_last_error("Fail to open device");
                __vsf_arch_irq_end(&__vk_winusb_hcd.init_thread, false);
            }
        }
    }

done:
    if (pInterfaceDetailData) {
        LocalFree(pInterfaceDetailData);
    }
    SetupDiDestroyDeviceInfoList(hDeviceInfo);
    return hDev;
}

static void __vk_winusb_hcd_on_left(vk_winusb_hcd_dev_t *winusb_dev)
{
    winusb_dev->evt_mask.is_detaching = true;
    __vsf_arch_irq_request_send(&winusb_dev->irq_request);
}

static void __vk_winusb_hcd_on_arrived(vk_winusb_hcd_dev_t *winusb_dev)
{
    UCHAR speed;
    ULONG length = sizeof(speed);
    if (WinUsb_QueryDeviceInformation(winusb_dev->hUsbIfs[0], DEVICE_SPEED, &length, &speed)) {
        switch (speed) {
        case LowSpeed:  winusb_dev->speed = USB_SPEED_LOW;      break;
        case FullSpeed: winusb_dev->speed = USB_SPEED_FULL;     break;
        case HighSpeed: winusb_dev->speed = USB_SPEED_HIGH;     break;
        default:        winusb_dev->speed = USB_SPEED_UNKNOWN;  break;
        }
    }

    winusb_dev->evt_mask.is_attaching = true;
    __vsf_arch_irq_request_send(&winusb_dev->irq_request);
}

static void __vk_winusb_hcd_assign_endpoints(vk_winusb_hcd_dev_t *winusb_dev, uint_fast8_t ifs, uint_fast8_t alt)
{
    USB_INTERFACE_DESCRIPTOR ifs_desc;
#if VSF_WINUSB_CFG_WIN7 == ENABLED
    WINUSB_PIPE_INFORMATION pipe;
#else
    WINUSB_PIPE_INFORMATION_EX pipe;
#endif
    uint_fast8_t idx;

    VSF_USB_ASSERT(ifs < winusb_dev->ifs_num);
    do {
        if (!WinUsb_QueryInterfaceSettings(winusb_dev->hUsbIfs[ifs], alt, &ifs_desc)) {
            break;
        }
        for (uint_fast8_t i = 0; i < ifs_desc.bNumEndpoints; i++) {
#if VSF_WINUSB_CFG_WIN7 == ENABLED
            if (!WinUsb_QueryPipe(winusb_dev->hUsbIfs[ifs], alt, i, &pipe)) {
#else
            if (!WinUsb_QueryPipeEx(winusb_dev->hUsbIfs[ifs], alt, i, &pipe)) {
#endif
                break;
            }
            idx = USB_ENDPOINT_DIRECTION_IN(pipe.PipeId) ? 0x10 : 0x00;
            idx += pipe.PipeId & USB_ENDPOINT_ADDRESS_MASK;
            winusb_dev->ep[idx].ep2ifs = ifs;
            winusb_dev->ep[idx].pipe_info = pipe;
            winusb_dev->ep[idx].is_raw_io = false;
            winusb_dev->ep[idx].is_timeout_set = false;
            if (    USB_ENDPOINT_DIRECTION_IN(pipe.PipeId)
                &&  ((pipe.PipeType == UsbdPipeTypeBulk) || (pipe.PipeType == UsbdPipeTypeInterrupt))) {
                UCHAR raw_io = 1;
                if (WinUsb_SetPipePolicy(winusb_dev->hUsbIfs[ifs], pipe.PipeId, RAW_IO, sizeof(raw_io), &raw_io)) {
                    winusb_dev->ep[idx].is_raw_io = true;
                }
            }
        }
    } while (0);
}

static LRESULT CALLBACK __WindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE: {
            DEV_BROADCAST_DEVICEINTERFACE NotificationFilter = {
                .dbcc_size = sizeof(DEV_BROADCAST_DEVICEINTERFACE),
                .dbcc_devicetype = DBT_DEVTYP_DEVICEINTERFACE,
                .dbcc_classguid = GUID_DEVINTERFACE_USB_DEVICE,
            };
            __vk_winusb_hcd.hDeviceNotify = RegisterDeviceNotification(
                __vk_winusb_hcd.hWndNotify, // events recipient
                &NotificationFilter,        // type of device
                DEVICE_NOTIFY_WINDOW_HANDLE | DEVICE_NOTIFY_ALL_INTERFACE_CLASSES // type of recipient handle
            );
            VSF_USB_ASSERT(__vk_winusb_hcd.hDeviceNotify != NULL);
        }
        break;
    case WM_DESTROY:
        UnregisterDeviceNotification(__vk_winusb_hcd.hWndNotify);
        break;
    case WM_DEVICECHANGE:
        __vsf_arch_irq_request_send(&__vk_winusb_hcd.poll_request);
        break;
    default:
        return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

static void __vk_winusb_hcd_dev_detect_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    __vsf_arch_irq_set_background(irq_thread);

    WNDCLASS wc = {
        .hInstance = (HINSTANCE)GetModuleHandle(NULL),
        .lpfnWndProc = (WNDPROC)__WindowProc,
        .lpszClassName = TEXT("vsf_winusb_hcd"),
    };
    if (!RegisterClass(&wc)) {
        VSF_USB_ASSERT(false);
    }
    __vk_winusb_hcd.hWndNotify = CreateWindow(wc.lpszClassName,
        NULL, WS_OVERLAPPED,
        CW_USEDEFAULT, CW_USEDEFAULT,
        0, 0, NULL, NULL, wc.hInstance, NULL
    );
    VSF_USB_ASSERT(__vk_winusb_hcd.hWndNotify != NULL);

    MSG Msg;
    while (GetMessage(&Msg, NULL, 0, 0) > 0) {
        TranslateMessage(&Msg);
        DispatchMessage(&Msg);
    }
    __vsf_arch_irq_fini(irq_thread);
}

// return 0 on success, non-0 otherwise
static int __vk_winusb_hcd_init(void)
{
    vk_winusb_hcd_param_t *param = __vk_winusb_hcd.hcd->param;
    vk_winusb_hcd_dev_t *winusb_dev;

    for (int i = 0; i < dimof(__vk_winusb_hcd.devs); i++) {
        winusb_dev = &__vk_winusb_hcd.devs[i];
        winusb_dev->state = VSF_WINUSB_HCD_DEV_STATE_DETACHED;
        winusb_dev->evt_mask.value = 0;
        winusb_dev->hDev = INVALID_HANDLE_VALUE;
        winusb_dev->addr = -1;
        for (int e = 0; e < dimof(winusb_dev->ep); e++) {
            InitializeCriticalSection(&winusb_dev->ep[e].io_lock);
            vsf_dlist_init(&winusb_dev->ep[e].in_order_list);
        }

        __vsf_arch_irq_request_init(&winusb_dev->irq_request);
        __vsf_arch_irq_init(&winusb_dev->irq_thread, "winusb_hcd_dev", __vk_winusb_hcd_dev_thread, param->priority);
    }

    __vsf_arch_irq_init(&__vk_winusb_hcd.detect_thread, "winusb_hcd_dev", __vk_winusb_hcd_dev_detect_thread, param->priority);
    return 0;
}

/* 备好本 urb 的 OVERLAPPED 并复位事件; 与 __vk_winusb_hcd_wait_overlapped() 配对。 */
static LPOVERLAPPED __vk_winusb_hcd_urb_overlapped(vk_usbh_hcd_urb_t *urb)
{
    vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
    memset(&winusb_urb->overlapped, 0, sizeof(winusb_urb->overlapped));
    winusb_urb->overlapped.hEvent = winusb_urb->overlapped_evt;
    ResetEvent(winusb_urb->overlapped_evt);
    return &winusb_urb->overlapped;
}

static volatile uint32_t __winusb_timeout_ep, __winusb_timeout_ms, __winusb_timeout_pending;

static bool __vk_winusb_hcd_wait_overlapped(vk_usbh_hcd_urb_t *urb, bool started,
        WINUSB_INTERFACE_HANDLE handle, PULONG real_size, DWORD timeout_ms)
{
    vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
    if (!started && (ERROR_IO_PENDING != GetLastError())) {
        return false;
    }
    if (timeout_ms != 0) {
        if (WAIT_OBJECT_0 != WaitForSingleObject(winusb_urb->overlapped_evt, timeout_ms)) {
            __winusb_timeout_ep = urb->pipe.endpoint;
            __winusb_timeout_ms = timeout_ms;
            __winusb_timeout_pending = 1;
            WinUsb_AbortPipe(handle, urb->pipe.endpoint |
                    (urb->pipe.dir_in1out0 ? 0x80 : 0x00));
        }
    }
    return WinUsb_GetOverlappedResult(handle, &winusb_urb->overlapped, real_size, TRUE);
}

static bool __vk_winusb_hcd_sumbit_urb_epnz(vk_usbh_hcd_urb_t *urb, WINUSB_INTERFACE_HANDLE handle, PULONG real_size)
{
    vk_usbh_pipe_t pipe = urb->pipe;
    bool result;

    if (pipe.type == USB_ENDPOINT_XFER_ISOC) {
#if VSF_WINUSB_CFG_WIN7 == ENABLED
        // TODO: add iso support for win7
        return false;
#else
        VSF_USB_ASSERT(urb->iso_packet.number_of_packets > 0);
        // if assert below, increase VSF_USBH_CFG_ISO_PACKET_LIMIT
        VSF_USB_ASSERT(urb->iso_packet.number_of_packets <= dimof(urb->iso_packet.frame_desc));
        for (int i = 0; i < urb->iso_packet.number_of_packets; i++) {
            urb->iso_packet.frame_desc[i].actual_length = 0;
        }

        WINUSB_ISOCH_BUFFER_HANDLE buffer_handle;
        result = WinUsb_RegisterIsochBuffer(handle, pipe.endpoint | (pipe.dir_in1out0 ? 0x80 : 0x00), urb->buffer, urb->transfer_length, &buffer_handle);
        if (!result) {
            return result;
        }

        if (pipe.dir_in1out0) {
            USBD_ISO_PACKET_DESCRIPTOR desc[urb->iso_packet.number_of_packets];
            LPOVERLAPPED ov = __vk_winusb_hcd_urb_overlapped(urb);
            ULONG iso_size = 0;
            result = WinUsb_ReadIsochPipeAsap(buffer_handle, 0, urb->transfer_length, FALSE,
                        urb->iso_packet.number_of_packets, (PUSBD_ISO_PACKET_DESCRIPTOR)&desc, ov);
            result = __vk_winusb_hcd_wait_overlapped(urb, result, handle, &iso_size, 0);

            if (result) {
                *real_size = 0;
                for (int i = 0; i < urb->iso_packet.number_of_packets; i++) {
                    urb->iso_packet.frame_desc[i].actual_length = desc[i].Length;
                    *real_size += desc[i].Length;
                    urb->iso_packet.frame_desc[i].status = desc[i].Status;
                }
            }
        } else {
            LPOVERLAPPED ov = __vk_winusb_hcd_urb_overlapped(urb);
            ULONG iso_size = 0;
            result = WinUsb_WriteIsochPipeAsap(buffer_handle, 0, urb->transfer_length, FALSE, ov);
            result = __vk_winusb_hcd_wait_overlapped(urb, result, handle, &iso_size, 0);
            for (int i = 0; i < urb->iso_packet.number_of_packets; i++) {
                urb->iso_packet.frame_desc[i].status = result ? URB_OK : URB_FAIL;
            }
        }
        WinUsb_UnregisterIsochBuffer(buffer_handle);
#endif
    } else {
        LPOVERLAPPED ov = __vk_winusb_hcd_urb_overlapped(urb);
        if (pipe.dir_in1out0) {
            vk_winusb_hcd_dev_t *winusb_dev = urb->dev_hcd->dev_priv;
            vk_winusb_hcd_dev_ep_t *ep = &winusb_dev->ep[0x10 | pipe.endpoint];
            vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
            uint16_t maxpkt = ep->pipe_info.MaximumPacketSize;
            uint8_t *read_buf = urb->buffer;
            ULONG read_len = urb->transfer_length;
            uint8_t *aligned_buf = NULL;

            if (ep->is_raw_io && (maxpkt > 0) && ((0 == read_len) || ((read_len % maxpkt) != 0))) {
                ULONG aligned_len = ((read_len + maxpkt - 1) / maxpkt) * maxpkt;
                if (0 == aligned_len) {
                    aligned_len = maxpkt;
                }
                aligned_buf = vsf_usbh_malloc(aligned_len);
                if (NULL == aligned_buf) {
                    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                    return false;
                }
                read_buf = aligned_buf;
                read_len = aligned_len;
            }

            EnterCriticalSection(&ep->io_lock);
                vsf_dlist_init_node(vk_winusb_hcd_urb_t, in_order_node, winusb_urb);
                winusb_urb->in_order_ep = ep;
                winusb_urb->is_in_done = false;
                winusb_urb->is_in_ordered = true;
                vsf_dlist_add_to_tail(vk_winusb_hcd_urb_t, in_order_node, &ep->in_order_list, winusb_urb);
                result = WinUsb_ReadPipe(handle, 0x80 | pipe.endpoint, read_buf, read_len, NULL, ov);
                if (!result && (ERROR_IO_PENDING != GetLastError())) {
                    vsf_dlist_remove(vk_winusb_hcd_urb_t, in_order_node, &ep->in_order_list, winusb_urb);
                    winusb_urb->in_order_ep = NULL;
                    winusb_urb->is_in_ordered = false;
                    LeaveCriticalSection(&ep->io_lock);
                    if (aligned_buf != NULL) {
                        vsf_usbh_free(aligned_buf);
                    }
                    return false;
                }
            LeaveCriticalSection(&ep->io_lock);

            result = __vk_winusb_hcd_wait_overlapped(urb, result, handle, real_size, 0);
            if (aligned_buf != NULL) {
                if (result && (urb->buffer != NULL) && (urb->transfer_length > 0)) {
                    ULONG copy_len = *real_size < urb->transfer_length ? *real_size : urb->transfer_length;
                    memcpy(urb->buffer, aligned_buf, copy_len);
                    *real_size = copy_len;
                }
                vsf_usbh_free(aligned_buf);
            }
        } else {
            result = WinUsb_WritePipe(handle, pipe.endpoint, urb->buffer, urb->transfer_length, NULL, ov);
            result = __vk_winusb_hcd_wait_overlapped(urb, result, handle, real_size, 0);
        }
    }
    return result;
}

static int __vk_winusb_hcd_submit_urb_do(vk_usbh_hcd_urb_t *urb)
{
    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
    vk_winusb_hcd_dev_t *winusb_dev = dev->dev_priv;
    vk_usbh_pipe_t pipe = urb->pipe;
    ULONG real_size = 0;

    if (NULL == winusb_dev) {
        return -1;
    }
    if (NULL == winusb_dev->hDev) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    switch (pipe.type) {
    case USB_ENDPOINT_XFER_CONTROL:
        if (pipe.endpoint != 0) {
            return VSF_ERR_INVALID_PARAMETER;
        } else {
            struct usb_ctrlrequest_t *setup = &urb->setup_packet;

            if (USB_REQ_SET_INTERFACE == setup->bRequest) {
                VSF_USB_ASSERT((setup->wIndex < winusb_dev->ifs_num) && (winusb_dev->hUsbIfs[setup->wIndex] != NULL));
                if (!WinUsb_SetCurrentAlternateSetting(winusb_dev->hUsbIfs[setup->wIndex], setup->wValue)) {
                    return -GetLastError();
                }
                __vk_winusb_hcd_assign_endpoints(winusb_dev, setup->wIndex, setup->wValue);
                return 0;
            } else if ( ((USB_RECIP_ENDPOINT | USB_DIR_OUT) == setup->bRequestType)
                    &&  (USB_REQ_CLEAR_FEATURE == setup->bRequest)
                    &&  (USB_ENDPOINT_HALT == setup->wValue)) {
                // clear endpoint halt, should call WinUsb_ResetPipe
                uint8_t endpoint = setup->wIndex;
                VSF_USB_ASSERT((endpoint & 0x7F) != 0);
                uint8_t ep_idx = (endpoint & 0x0F) | (((endpoint & USB_DIR_MASK) == USB_DIR_IN) ? 0x10 : 0);
                int8_t ifs_idx = winusb_dev->ep[ep_idx].ep2ifs;
                VSF_USB_ASSERT((ifs_idx >= 0) && (winusb_dev->hUsbIfs[ifs_idx] != NULL));
                WINUSB_INTERFACE_HANDLE handle = winusb_dev->hUsbIfs[ifs_idx];
                WinUsb_ResetPipe(handle, endpoint);
                return 0;
            } else {
                WINUSB_SETUP_PACKET SetupPacket = {
                    .RequestType    = setup->bRequestType,
                    .Request        = setup->bRequest,
                    .Value          = setup->wValue,
                    .Index          = setup->wIndex,
                    .Length         = setup->wLength,
                };
                uint8_t ifs_no = (setup->bRequestType & USB_RECIP_MASK) == USB_RECIP_INTERFACE ? setup->wIndex : 0;

                if (USB_REQ_SET_CONFIGURATION == setup->bRequest) {
                    // TODO: update winusbh_dev->ifs_num
                    // workaround: set ifs_num large enough
                    winusb_dev->ifs_num = 0xFF;
                }
                LPOVERLAPPED ov = __vk_winusb_hcd_urb_overlapped(urb);
                BOOL started = WinUsb_ControlTransfer(winusb_dev->hUsbIfs[ifs_no], SetupPacket,
                        urb->buffer, setup->wLength, NULL, ov);
                /* 5s: USB 规范里控制传输的最长完成时间远小于此, 超了就是设备不响应。 */
                if (!__vk_winusb_hcd_wait_overlapped(urb, started, winusb_dev->hUsbIfs[ifs_no], &real_size, 5000)) {
                    return -GetLastError();
                }
                return real_size;
            }
        }
    case USB_ENDPOINT_XFER_ISOC:
    case USB_ENDPOINT_XFER_BULK:
    case USB_ENDPOINT_XFER_INT: {
            uint8_t ep_idx = pipe.endpoint | (pipe.dir_in1out0 ? 0x10 : 0);
            int8_t ifs_idx = winusb_dev->ep[ep_idx].ep2ifs;
            VSF_USB_ASSERT((ifs_idx >= 0) && (winusb_dev->hUsbIfs[ifs_idx] != NULL));
            WINUSB_INTERFACE_HANDLE handle = winusb_dev->hUsbIfs[ifs_idx];

            if ((pipe.type == USB_ENDPOINT_XFER_BULK) || (pipe.type == USB_ENDPOINT_XFER_INT)) {
                // Only update PIPE_TRANSFER_TIMEOUT when the timeout changes to avoid
                // concurrent WinUsb_SetPipePolicy calls while pipelined IN reads are active.
                vk_winusb_hcd_dev_ep_t *ep = &winusb_dev->ep[ep_idx];
                ULONG timeout_ms = urb->timeout;
                EnterCriticalSection(&ep->io_lock);
                    if (!ep->is_timeout_set || (ep->last_timeout != timeout_ms)) {
                        if (WinUsb_SetPipePolicy(handle,
                                pipe.endpoint | (pipe.dir_in1out0 ? 0x80 : 0x00),
                                PIPE_TRANSFER_TIMEOUT, sizeof(timeout_ms), &timeout_ms)) {
                            ep->last_timeout = timeout_ms;
                            ep->is_timeout_set = true;
                        }
                    }
                LeaveCriticalSection(&ep->io_lock);
            }

            if (!__vk_winusb_hcd_sumbit_urb_epnz(urb, handle, &real_size)) {
                return -GetLastError();
            }
            return real_size;
        }
    }
    return VSF_ERR_INVALID_PARAMETER;
}

static void __vk_winusb_hcd_dev_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_winusb_hcd_dev_t *winusb_dev = vsf_container_of(irq_thread, vk_winusb_hcd_dev_t, irq_thread);
    vsf_arch_irq_request_t *irq_request = &winusb_dev->irq_request;
    int idx = winusb_dev - &__vk_winusb_hcd.devs[0];

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        __vsf_arch_irq_request_pend(irq_request);

        if (winusb_dev->evt_mask.is_attaching) {
            winusb_dev->evt_mask.is_attaching = false;
            __vsf_arch_irq_start(irq_thread);
                vsf_eda_post_evt(&__vk_winusb_hcd.eda, VSF_EVT_WINUSB_HCD_ATTACH | idx);
            __vsf_arch_irq_end(irq_thread, false);
        }
        if (winusb_dev->evt_mask.is_detaching) {
            __vsf_arch_irq_start(irq_thread);
                vsf_eda_post_evt(&__vk_winusb_hcd.eda, VSF_EVT_WINUSB_HCD_DETACH | idx);
            __vsf_arch_irq_end(irq_thread, false);
        }
        if (winusb_dev->evt_mask.is_detached) {
            for (int i = 0; (i < dimof(winusb_dev->hUsbIfs)) && (winusb_dev->hUsbIfs[i] != NULL); i++) {
                WinUsb_Free(winusb_dev->hUsbIfs[i]);
                winusb_dev->hUsbIfs[i] = NULL;
            }
            CloseHandle(winusb_dev->hDev);
            winusb_dev->hDev = INVALID_HANDLE_VALUE;
            winusb_dev->evt_mask.is_detached = false;
        }
        if (winusb_dev->evt_mask.is_resetting) {
            /* Reset every open pipe on the host side to give subsequent
             * control/bulk transfers a clean start. */
            for (int i = 0; (i < dimof(winusb_dev->hUsbIfs)) &&
                            (winusb_dev->hUsbIfs[i] != NULL); i++) {
                WINUSB_INTERFACE_HANDLE handle = winusb_dev->hUsbIfs[i];
                for (int ep = 0; ep < dimof(winusb_dev->ep); ep++) {
                    if (winusb_dev->ep[ep].ep2ifs == i) {
                        WinUsb_ResetPipe(handle, winusb_dev->ep[ep].pipe_info.PipeId);
                    }
                }
            }
            winusb_dev->evt_mask.is_resetting = false;
        }
    }
}

static void __vk_winusb_hcd_urb_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;
    vk_winusb_hcd_urb_t *winusb_urb = vsf_container_of(irq_thread, vk_winusb_hcd_urb_t, irq_thread);
    vk_usbh_hcd_urb_t *urb = vsf_container_of(winusb_urb, vk_usbh_hcd_urb_t, priv);
    vsf_arch_irq_request_t *irq_request = &winusb_urb->irq_request;
    bool is_to_free;
    int actual_length;

    __vsf_arch_irq_set_background(irq_thread);
    while (1) {
        __vsf_arch_irq_request_pend(irq_request);

        while (!winusb_urb->is_msg_processed && !winusb_urb->is_to_free) {
            __vsf_arch_irq_sleep(1);
        }

        is_to_free = winusb_urb->is_to_free;
        if (!is_to_free) {
            actual_length = __vk_winusb_hcd_submit_urb_do(urb);
            if (actual_length < 0) {
                urb->status = actual_length;
            } else {
                urb->status = URB_OK;
                urb->actual_length = actual_length;
            }
        }

        __vsf_arch_irq_start(irq_thread);
            if (is_to_free) {
                winusb_urb->is_irq_enabled = false;
                __vsf_arch_irq_request_fini(irq_request);
                __vsf_arch_irq_fini(irq_thread);
            }
            winusb_urb->is_msg_processed = false;
            vsf_eda_post_msg(&__vk_winusb_hcd.eda, urb);
        __vsf_arch_irq_end(irq_thread, is_to_free);

        if (is_to_free) {
            return;
        }
    }
}

static void __vk_winusb_hcd_init_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = arg;

    __vsf_arch_irq_set_background(irq_thread);
        __vk_winusb_hcd_init();
    __vsf_arch_irq_start(irq_thread);
        vsf_eda_post_evt(__vk_winusb_hcd.init_eda, VSF_EVT_WINUSB_HCD_READY);
    __vsf_arch_irq_end(irq_thread, false);

    while (1) {
        __vsf_arch_irq_request_pend(&__vk_winusb_hcd.poll_request);

        vk_winusb_hcd_dev_t *winusb_dev = &__vk_winusb_hcd.devs[0];
        for (int i = 0; i < dimof(__vk_winusb_hcd.devs); i++, winusb_dev++) {
            if ((INVALID_HANDLE_VALUE == winusb_dev->hDev) && (0 == winusb_dev->evt_mask.value)) {
#if VSF_WINUSB_CFG_INSTALL_DRIVER == ENABLED
                __vk_winusb_ensure_driver(winusb_dev->vid, winusb_dev->pid, false);
#endif
                winusb_dev->hDev = __vk_winusb_open_device(winusb_dev->vid, winusb_dev->pid);
                if (winusb_dev->hDev != INVALID_HANDLE_VALUE) {
                    if (WinUsb_Initialize(winusb_dev->hDev, &winusb_dev->hUsbIfs[0])) {
#if VSF_WINUSB_CFG_INSTALL_DRIVER == ENABLED
                    succeed:
#endif
                        for (uint_fast8_t i = 0; i < dimof(winusb_dev->ep); i++) {
                            winusb_dev->ep[i].ep2ifs = -1;
                        }
                        winusb_dev->ifs_num = 1;
                        __vk_winusb_hcd_assign_endpoints(winusb_dev, 0, 0);
                        for (uint_fast8_t i = 0; i < dimof(winusb_dev->hUsbIfs) - 1; i++)  {
                            if (!WinUsb_GetAssociatedInterface(winusb_dev->hUsbIfs[0], i, &winusb_dev->hUsbIfs[i + 1])) {
                                break;
                            }
                            winusb_dev->ifs_num++;
                            __vk_winusb_hcd_assign_endpoints(winusb_dev, i + 1, 0);
                        }
                        /* Reset every opened pipe so that a previously aborted
                         * session (e.g. the process was killed) does not leave
                         * the host-side endpoint in a state that blocks the
                         * next run. */
                        for (uint_fast8_t i = 0; i < dimof(winusb_dev->ep); i++) {
                            int8_t ifs_idx = winusb_dev->ep[i].ep2ifs;
                            if ((ifs_idx >= 0) && (winusb_dev->hUsbIfs[ifs_idx] != NULL)) {
                                WinUsb_ResetPipe(winusb_dev->hUsbIfs[ifs_idx],
                                        winusb_dev->ep[i].pipe_info.PipeId);
                            }
                        }
                        __vk_winusb_hcd_on_arrived(winusb_dev);
                    } else {
                        __vsf_arch_irq_start(irq_thread);
                            __vk_winusb_print_last_error("Fail to initialize winusb");
                        __vsf_arch_irq_end(irq_thread, false);
                        CloseHandle(winusb_dev->hDev);
                        winusb_dev->hDev = INVALID_HANDLE_VALUE;

#if VSF_WINUSB_CFG_INSTALL_DRIVER == ENABLED
                        // fail to open device, force to change driver using libwdi
                        __vk_winusb_ensure_driver(winusb_dev->vid, winusb_dev->pid, true);

                        winusb_dev->hDev = __vk_winusb_open_device(winusb_dev->vid, winusb_dev->pid);
                        if (winusb_dev->hDev != INVALID_HANDLE_VALUE) {
                            if (WinUsb_Initialize(winusb_dev->hDev, &winusb_dev->hUsbIfs[0])) {
                                goto succeed;
                            } else {
                                CloseHandle(winusb_dev->hDev);
                                winusb_dev->hDev = INVALID_HANDLE_VALUE;
                            }
                        }
#endif
                    }
                }
            } else if (winusb_dev->hDev != NULL) {
                UCHAR speed;
                ULONG length = sizeof(speed);
                if (!WinUsb_QueryDeviceInformation(winusb_dev->hUsbIfs[0], DEVICE_SPEED, &length, &speed)) {
                    __vk_winusb_hcd_on_left(winusb_dev);
                }
            }
        }
    }
    __vsf_arch_irq_fini(irq_thread);
}






static bool __vk_winusb_hcd_free_urb_do(vk_usbh_hcd_urb_t *urb)
{
    vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
    if (winusb_urb->is_irq_enabled) {
        VSF_USB_ASSERT(winusb_urb->is_to_free);
        __vsf_arch_irq_request_send(&winusb_urb->irq_request);
        return false;
    } else if (urb->transfer_flags & __URB_NEED_FREE) {
        if (winusb_urb->overlapped_evt != NULL) {
            CloseHandle(winusb_urb->overlapped_evt);
            winusb_urb->overlapped_evt = NULL;
        }
        vk_usbh_hcd_urb_free_buffer(urb);
        vsf_usbh_free(urb);
        return true;
    } else {
        urb->status = URB_CANCELED;
        vk_usbh_hcd_urb_complete(urb);
        return true;
    }
}

static void __vk_winusb_hcd_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vk_winusb_hcd_t *winusb = vsf_container_of(eda, vk_winusb_hcd_t, eda);

    switch (evt) {
    case VSF_EVT_INIT:
        vsf_dlist_init(&__vk_winusb_hcd.urb_list);
        vsf_eda_sem_init(&__vk_winusb_hcd.sem, 0);

    wait_next_urb:
        if (vsf_eda_sem_pend(&__vk_winusb_hcd.sem, -1)) {
            break;
        }
        // fall through
    case VSF_EVT_SYNC: {
            vk_winusb_hcd_urb_t *winusb_urb;
            vsf_protect_t orig = vsf_protect_sched();
                vsf_dlist_remove_head(vk_winusb_hcd_urb_t, urb_node,
                        &__vk_winusb_hcd.urb_list, winusb_urb);
            vsf_unprotect_sched(orig);

            if (winusb_urb != NULL) {
                vk_usbh_hcd_urb_t *urb = vsf_container_of(winusb_urb, vk_usbh_hcd_urb_t, priv);

                if (winusb_urb->is_to_free) {
                    __vk_winusb_hcd_free_urb_do(urb);
                } else {
                    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
                    vk_winusb_hcd_dev_t *winusb_dev = dev->dev_priv;

                    if (NULL == winusb_dev) {
                        goto wait_next_urb;
                    }

                    if (USB_ENDPOINT_XFER_CONTROL == urb->pipe.type) {
                        struct usb_ctrlrequest_t *setup = &urb->setup_packet;

                        // set address is handled here
                        if ((USB_RECIP_DEVICE | USB_DIR_OUT) == setup->bRequestType) {
                            if (USB_REQ_SET_ADDRESS == setup->bRequest) {
                                VSF_USB_ASSERT(0 == winusb_dev->addr);
                                winusb_dev->addr = setup->wValue;
                                urb->status = URB_OK;
                                urb->actual_length = 0;

                                VSF_USB_ASSERT(vsf_dlist_is_empty(&winusb_dev->urb_pending_list));
                                vsf_dlist_add_to_tail(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb);
                                vsf_eda_post_msg(&__vk_winusb_hcd.eda, urb);
                                goto wait_next_urb;
                            }
                        }
                    }

                    if (!urb->pipe.dir_in1out0) {
                        vk_winusb_hcd_urb_t *winusb_urb_head;

                        // add to urb_pending_list for out transfer
                        vsf_dlist_add_to_tail(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb);

                        vsf_dlist_peek_head(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb_head);
                        if (winusb_urb_head != winusb_urb) {
                            goto wait_next_urb;
                        }
                    }

                    // irq_thread will process the urb
                    winusb_urb->state = VSF_WINUSB_HCD_URB_STATE_SUBMITTING;
                    __vsf_arch_irq_request_send(&winusb_urb->irq_request);
                }
            }
            goto wait_next_urb;
        }
        break;
    case VSF_EVT_USER:
        if (__vk_winusb_hcd.new_mask != 0) {
            vk_usbh_t *usbh = (vk_usbh_t *)winusb->hcd;
            if (NULL == usbh->dev_new) {
                int idx = vsf_ffz32(~__vk_winusb_hcd.new_mask);
                VSF_USB_ASSERT(idx < dimof(__vk_winusb_hcd.devs));
                vk_winusb_hcd_dev_t *winusb_dev = &__vk_winusb_hcd.devs[idx];
                VSF_USB_ASSERT(vsf_dlist_is_empty(&winusb_dev->urb_pending_list));
                __vk_winusb_hcd.cur_dev_idx = idx;
                __vk_winusb_hcd.new_mask &= ~(1 << idx);
                winusb_dev->addr = 0;
                winusb_dev->dev = vk_usbh_new_device((vk_usbh_t *)winusb->hcd, winusb_dev->speed, NULL, 0);
                winusb_dev->state = VSF_WINUSB_HCD_DEV_STATE_ATTACHED;
            }
        }
        break;
    case VSF_EVT_MESSAGE: {
            vk_usbh_hcd_urb_t *urb = vsf_eda_get_cur_msg();
            VSF_USB_ASSERT((urb != NULL) && urb->pipe.is_pipe);
            vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;

            do {
                if (!urb->pipe.dir_in1out0) {
                    vk_usbh_hcd_dev_t *dev = urb->dev_hcd;
                    if (NULL == dev) { break; }
                    vk_winusb_hcd_dev_t *winusb_dev = dev->dev_priv;
                    if (NULL == winusb_dev) { break; }
                    vk_winusb_hcd_urb_t *winusb_urb_head;

                    if (vsf_dlist_is_in(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb)) {
                        vsf_dlist_remove_head(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb_head);
                        vsf_dlist_peek_head(vk_winusb_hcd_urb_t, urb_pending_node, &winusb_dev->urb_pending_list, winusb_urb_head);
                        if (winusb_urb_head != NULL) {
                            winusb_urb_head->state = VSF_WINUSB_HCD_URB_STATE_SUBMITTING;
                            __vsf_arch_irq_request_send(&winusb_urb_head->irq_request);
                        }
                    }
                }
            } while (0);

            if (winusb_urb->is_in_ordered) {
                vk_winusb_hcd_dev_ep_t *ep = winusb_urb->in_order_ep;
                if (ep != NULL) {
                    EnterCriticalSection(&ep->io_lock);
                    winusb_urb->is_in_done = true;
                    while (1) {
                        vk_winusb_hcd_urb_t *head = NULL;
                        vsf_dlist_peek_head(vk_winusb_hcd_urb_t, in_order_node, &ep->in_order_list, head);
                        if ((NULL == head) || !head->is_in_done) {
                            break;
                        }
                        vsf_dlist_remove_head(vk_winusb_hcd_urb_t, in_order_node, &ep->in_order_list, head);
                        head->in_order_ep = NULL;
                        head->is_in_ordered = false;
                        head->is_in_done = false;
                        LeaveCriticalSection(&ep->io_lock);

                        vk_usbh_hcd_urb_t *head_urb = vsf_container_of(head, vk_usbh_hcd_urb_t, priv);
                        if (head->is_to_free) {
                            vsf_protect_t orig = vsf_protect_sched();
                                if (vsf_dlist_is_in(vk_winusb_hcd_urb_t, urb_node, &__vk_winusb_hcd.urb_list, head)) {
                                    vsf_dlist_remove(vk_winusb_hcd_urb_t, urb_node, &__vk_winusb_hcd.urb_list, head);
                                }
                            vsf_unprotect_sched(orig);
                            if (!__vk_winusb_hcd_free_urb_do(head_urb)) {
                                head->is_msg_processed = true;
                            }
                        } else {
                            head->state = VSF_WINUSB_HCD_URB_STATE_IDLE;
                            vk_usbh_hcd_urb_complete(head_urb);
                        }
                        EnterCriticalSection(&ep->io_lock);
                    }
                    LeaveCriticalSection(&ep->io_lock);
                    break;
                }
                winusb_urb->is_in_ordered = false;
                winusb_urb->is_in_done = false;
            }

            if (winusb_urb->is_to_free) {
                vsf_protect_t orig = vsf_protect_sched();
                    if (vsf_dlist_is_in(vk_winusb_hcd_urb_t, urb_node, &__vk_winusb_hcd.urb_list, winusb_urb)) {
                        vsf_dlist_remove(vk_winusb_hcd_urb_t, urb_node, &__vk_winusb_hcd.urb_list, winusb_urb);
                    }
                vsf_unprotect_sched(orig);
                if (!__vk_winusb_hcd_free_urb_do(urb)) {
                    winusb_urb->is_msg_processed = true;
                }
            } else {
                /* 不在此放行 urb 线程: vk_usbh_hcd_urb_complete() 只是把完成事件投递
                 * 给上层 eda, 上层此刻尚未读走 buffer 与 actual_length。就地置
                 * is_msg_processed 会让 urb 线程立即发起下一次传输并覆盖两者, 上层
                 * 随后读到的是下一次的长度(实测表现为 ACL 长度整体移位一拍, btstack
                 * 按 wrong size 整包丢弃)。改由 submit_urb 放行 —— 上层重新提交即
                 * 表明它已读完。 */
                winusb_urb->state = VSF_WINUSB_HCD_URB_STATE_IDLE;
                vk_usbh_hcd_urb_complete(urb);
            }
        }
        break;
    default: {
            int idx = evt & 0xFF;
            VSF_USB_ASSERT(idx < dimof(__vk_winusb_hcd.devs));
            vk_winusb_hcd_dev_t *winusb_dev = &__vk_winusb_hcd.devs[idx];

            switch (evt & ~0xFF) {
            case VSF_EVT_WINUSB_HCD_ATTACH:
                if (winusb_dev->state != VSF_WINUSB_HCD_DEV_STATE_ATTACHED) {
                    __vk_winusb_hcd.new_mask |= 1 << idx;
                    vsf_eda_post_evt(&__vk_winusb_hcd.eda, VSF_EVT_USER);
                }
                break;
            case VSF_EVT_WINUSB_HCD_DETACH:
                if (winusb_dev->state != VSF_WINUSB_HCD_DEV_STATE_DETACHED) {
                    winusb_dev->state = VSF_WINUSB_HCD_DEV_STATE_DETACHED;
                    vk_usbh_disconnect_device((vk_usbh_t *)winusb->hcd, winusb_dev->dev);
                    vsf_dlist_init(&winusb_dev->urb_pending_list);
                    winusb_dev->evt_mask.is_detached = true;
                    winusb_dev->evt_mask.is_detaching = false;
                    __vsf_arch_irq_request_send(&winusb_dev->irq_request);
                } else {
                    winusb_dev->evt_mask.is_detaching = false;
                }
                break;
            }
        }
    }
}

static vsf_err_t __vk_winusb_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    vk_winusb_hcd_param_t *param = hcd->param;

    switch (evt) {
    case VSF_EVT_INIT:
        __vk_winusb_hcd.hcd = hcd;
        __vk_winusb_hcd.new_mask = 0;
        __vk_winusb_hcd.cur_dev_idx = 0;

        __vk_winusb_hcd.eda.fn.evthandler = __vk_winusb_hcd_evthandler;
        vsf_eda_init(&__vk_winusb_hcd.eda);

        __vsf_arch_irq_request_init(&__vk_winusb_hcd.poll_request);
        __vsf_arch_irq_request_send(&__vk_winusb_hcd.poll_request);

        __vk_winusb_hcd.init_eda = eda;
        __vsf_arch_irq_init(&__vk_winusb_hcd.init_thread, "winusb_hcd_init", __vk_winusb_hcd_init_thread, param->priority);
        break;
    case VSF_EVT_WINUSB_HCD_READY:
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

static vsf_err_t __vk_winusb_hcd_fini(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_winusb_hcd_suspend(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_winusb_hcd_resume(vk_usbh_hcd_t *hcd)
{
    return VSF_ERR_NONE;
}

static uint_fast16_t __vk_winusb_hcd_get_frame_number(vk_usbh_hcd_t *hcd)
{
    return 0;
}

static vsf_err_t __vk_winusb_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    VSF_USB_ASSERT(__vk_winusb_hcd.cur_dev_idx < dimof(__vk_winusb_hcd.devs));
    dev->dev_priv = &__vk_winusb_hcd.devs[__vk_winusb_hcd.cur_dev_idx];
    return VSF_ERR_NONE;
}

static void __vk_winusb_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    dev->dev_priv = NULL;
}

static vk_usbh_hcd_urb_t * __vk_winusb_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    uint_fast32_t size = sizeof(vk_usbh_hcd_urb_t) + sizeof(vk_winusb_hcd_urb_t);
    vk_usbh_hcd_urb_t *urb = vsf_usbh_malloc(size);

    if (urb != NULL) {
        memset(urb, 0, size);

        vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
        vk_winusb_hcd_param_t *param = __vk_winusb_hcd.hcd->param;
        winusb_urb->overlapped_evt = CreateEvent(NULL, TRUE, FALSE, NULL);
        if (NULL == winusb_urb->overlapped_evt) {
            vsf_usbh_free(urb);
            return NULL;
        }
        __vsf_arch_irq_request_init(&winusb_urb->irq_request);
        winusb_urb->is_msg_processed = true;
        winusb_urb->is_irq_enabled = true;
        __vsf_arch_irq_init(&winusb_urb->irq_thread, "winusb_hcd_urb", __vk_winusb_hcd_urb_thread, param->priority);
    }
    return urb;
}

static void __vk_winusb_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
    bool need_wakeup = false;
    vsf_protect_t orig = vsf_protect_sched();
        if (!winusb_urb->is_to_free) {
            winusb_urb->is_to_free = true;
            winusb_urb->is_msg_processed = true;
            /* If the URB is queued in urb_list, let VSF_EVT_SYNC dequeue and trigger
             * __vk_winusb_hcd_free_urb_do() to avoid racing with urb_thread exit. */
            if (winusb_urb->is_irq_enabled && (winusb_urb->state != VSF_WINUSB_HCD_URB_STATE_QUEUED)) {
                need_wakeup = true;
            }
        }
    vsf_unprotect_sched(orig);
    if (need_wakeup) {
        __vsf_arch_irq_request_send(&winusb_urb->irq_request);
    }
}

static vsf_err_t __vk_winusb_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    vk_winusb_hcd_urb_t *winusb_urb = (vk_winusb_hcd_urb_t *)urb->priv;
    if (__winusb_timeout_pending) {
        __winusb_timeout_pending = 0;
        vsf_trace_error("winusb: ep%d transfer timeout after %dms" VSF_TRACE_CFG_LINEEND,
                (int)__winusb_timeout_ep, (int)__winusb_timeout_ms);
    }
    vsf_dlist_init_node(vk_winusb_hcd_urb_t, urb_node, winusb_urb);
    vsf_dlist_init_node(vk_winusb_hcd_urb_t, urb_pending_node, winusb_urb);
    vsf_protect_t orig = vsf_protect_sched();
        vsf_dlist_add_to_tail(vk_winusb_hcd_urb_t, urb_node, &__vk_winusb_hcd.urb_list, winusb_urb);
        winusb_urb->state = VSF_WINUSB_HCD_URB_STATE_QUEUED;
        /* 上层重新提交 = 它已读完上一次的 buffer 与 actual_length, 此时才放行 urb
         * 线程发起下一次传输。放行点提前会导致数据被覆盖, 见 urb_complete 处注释。 */
        winusb_urb->is_msg_processed = true;
    vsf_unprotect_sched(orig);
    vsf_eda_sem_post(&__vk_winusb_hcd.sem);
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_winusb_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    return __vk_winusb_hcd_submit_urb(hcd, urb);
}

static vsf_err_t __vk_winusb_hcd_reset_dev(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    vk_winusb_hcd_dev_t *winusb_dev = (vk_winusb_hcd_dev_t *)dev->dev_priv;
    winusb_dev->evt_mask.is_resetting = true;
    __vsf_arch_irq_request_send(&winusb_dev->irq_request);
    return VSF_ERR_NONE;
}

static bool __vk_winusb_hcd_is_dev_reset(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    vk_winusb_hcd_dev_t *winusb_dev = (vk_winusb_hcd_dev_t *)dev->dev_priv;
    return winusb_dev->evt_mask.is_resetting;
}

#endif
