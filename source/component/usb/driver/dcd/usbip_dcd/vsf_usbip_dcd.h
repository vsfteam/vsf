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

#ifndef __VSF_USBIP_DCD_H__
#define __VSF_USBIP_DCD_H__

/*============================ INCLUDES ======================================*/

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_USBIP == ENABLED

#include "hal/driver/common/template/vsf_template_usb.h"
#include "component/usb/common/usb_common.h"
#include "kernel/vsf_kernel.h"

#if     defined(__VSF_USBIP_DCD_CLASS_IMPLEMENT)
#   define __VSF_CLASS_IMPLEMENT__
#endif

#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_USBIP_DCD_CFG_BACKEND_WIN       1
#define VSF_USBIP_DCD_CFG_BACKEND_VSFSOCK   2
#define VSF_USBIP_DCD_CFG_BACKEND_LWIP      3

#ifndef VSF_USBIP_DCD_CFG_BACKEND
// 1. platform related backend
// 2. tcpip stack related backend
// 3. vsf socket backend
#   if      defined(__WIN__)
#       define VSF_USBIP_DCD_CFG_BACKEND    VSF_USBIP_DCD_CFG_BACKEND_WIN
#   elif    VSF_USE_LWIP == ENABLED
#       define VSF_USBIP_DCD_CFG_BACKEND    VSF_USBIP_DCD_CFG_BACKEND_LWIP
#   elif    VSF_USE_TCPIP == ENABLED
#       define VSF_USBIP_DCD_CFG_BACKEND    VSF_USBIP_DCD_CFG_BACKEND_VSFSOCK
#   endif
#endif

#if VSF_USBIP_DCD_CFG_BACKEND == VSF_USBIP_DCD_CFG_BACKEND_WIN
#   define __VSF_USBIP_DCD_HAS_SESSION_BARRIER  ENABLED
#else
#   define __VSF_USBIP_DCD_HAS_SESSION_BARRIER  DISABLED
#endif

#ifndef VSF_USBIP_DCD_CFG_PATH
#   define VSF_USBIP_DCD_CFG_PATH           "/vsf/usbd/0"
#endif

/* 报给客户端的设备速度, 必须与描述符里 bInterval 的编码口径一致: 全速下 bInterval 是
 * 帧数(1 = 1ms), 高速下是微帧指数(1ms 要写 4)。客户端只在本值低于 USB_SPEED_HIGH 时才
 * 代做这一换算。见 docs/host-runtime/usbip-transport.md */
#ifndef VSF_USBIP_DCD_CFG_SPEED
#   define VSF_USBIP_DCD_CFG_SPEED          USB_SPEED_FULL
#endif

#ifndef VSF_USBIP_SERVER_CFG_REP_BUFFER_SIZE
#   define VSF_USBIP_SERVER_CFG_REP_BUFFER_SIZE 512
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#define vsf_usb_dc_from_usbip_ip(__n, __obj, __drv_name)                        \
        __USB_DC_FROM_IP(__n, (__obj), __drv_name, vk_usbip_usbd)

#if VSF_USBIP_SERVER_CFG_DEBUG == ENABLED
#   define __vk_usbip_server_trace(...)                                         \
            vsf_trace_debug("usbip_server: " __VA_ARGS__)
#   define __vk_usbip_server_trace_buffer(...)                                  \
            vsf_trace_buffer(VSF_TRACE_DEBUG, __VA_ARGS__, VSF_TRACE_DF_DEFAULT)
#else
#   define __vk_usbip_server_trace(...)
#   define __vk_usbip_server_trace_buffer(...)
#endif

#if VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC == ENABLED
#   define __vk_usbip_server_trace_rx(__buffer, __size)                         \
        do {                                                                    \
            __vk_usbip_server_trace("recv %d bytes" VSF_TRACE_CFG_LINEEND, __size);\
            __vk_usbip_server_trace_buffer(__buffer, __size);                   \
        } while (0)

#   define __vk_usbip_server_trace_tx(__buffer, __size)                         \
        do {                                                                    \
            __vk_usbip_server_trace("send %d bytes" VSF_TRACE_CFG_LINEEND, __size);\
            __vk_usbip_server_trace_buffer(__buffer, __size);                   \
        } while (0)
#else
#   define __vk_usbip_server_trace_rx(__buffer, __size)
#   define __vk_usbip_server_trace_tx(__buffer, __size)
#endif

#if VSF_USBIP_SERVER_CFG_DEBUG_URB == ENABLED
#   define __vk_usbip_server_trace_urb_submit(__urb)                            \
        do {                                                                    \
            __vk_usbip_server_trace("submit urb%d %s%d %d bytes" VSF_TRACE_CFG_LINEEND,\
                                    (__urb)->req.seqnum,                        \
                                    (__urb)->req.direction ? "IN" : "OUT",      \
                                    (__urb)->req.ep,                            \
                                    (__urb)->req.transfer_length);              \
            if (!(__urb)->req.ep) {                                             \
                __vk_usbip_server_trace_buffer(&((__urb)->req.setup), 8);       \
            }                                                                   \
            if (!(__urb)->req.direction && (__urb)->req.transfer_length) {      \
                __vk_usbip_server_trace_buffer((__urb)->dynmem.buffer, (__urb)->req.transfer_length);\
            }                                                                   \
        } while (0)

#   define __vk_usbip_server_trace_urb_done(__urb)                              \
        do {                                                                    \
            uint_fast32_t actual_length = be32_to_cpu((__urb)->rep.actual_length);\
            __vk_usbip_server_trace("done urb%d %s%d %d bytes" VSF_TRACE_CFG_LINEEND,\
                                    (__urb)->req.seqnum,                        \
                                    (__urb)->req.direction ? "IN" : "OUT",      \
                                    (__urb)->req.ep,                            \
                                    actual_length);                             \
            if ((__urb)->req.direction && actual_length) {                      \
                __vk_usbip_server_trace_buffer((__urb)->dynmem.buffer, actual_length);\
            }                                                                   \
        } while (0)

#   define __vk_usbip_server_trace_urb_unlink(__urb)                            \
        do {                                                                    \
            __vk_usbip_server_trace("unlink urb%d %s%d " VSF_TRACE_CFG_LINEEND, \
                                    (__urb)->req.seqnum,                        \
                                    (__urb)->req.direction ? "IN" : "OUT",      \
                                    (__urb)->req.ep);                           \
        } while (0)
#else
#   define __vk_usbip_server_trace_urb_submit(__urb)
#   define __vk_usbip_server_trace_urb_done(__urb)
#   define __vk_usbip_server_trace_urb_unlink(__urb)
#endif

/*============================ TYPES =========================================*/

typedef struct vk_usbip_dcd_param_t {
    uint16_t port;
} vk_usbip_dcd_param_t;

typedef struct vk_usbip_dcd_ep_t {
    uint16_t size;
    usb_ep_type_t type;
    bool is_stalled;
    uint8_t ep;

    vsf_dlist_t urb_list;
    struct {
        vsf_mem_t mem;
        uint32_t size;
        bool zlp;
        bool pending;
    } transfer;

    /* 提交时锁存的 IN 数据快照, DCD 私有: 类缓冲区在提交后即可被生产端改写,
     * 复制必须发生在提交时而不是主机请求到达时。 */
    struct {
        uint8_t *buffer;
        uint_fast32_t size;
    } snap;
} vk_usbip_dcd_ep_t;

vsf_class(vk_usbip_dcd_t) {
    public_member(
        vk_usbip_dcd_param_t const * const param;
    )

    private_member(
        struct {
            usb_dc_evthandler_t evthandler;
            void *param;
        } callback;

        union {
            struct {
                vk_usbip_dcd_ep_t ep_out[16];
                vk_usbip_dcd_ep_t ep_in[16];
            };
            vk_usbip_dcd_ep_t ep[32];
        };
        struct usb_ctrlrequest_t setup;
        uint16_t frame_number;
        uint16_t mframe_number;
        uint8_t address;
        bool is_connected;
    )
};

#if     defined(__VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__)                      \
    ||  defined(__VSF_USBIP_DCD_CLASS_IMPLEMENT)

#   undef __VSF_USBIP_DCD_CLASS_IMPLEMENT_BACKEND__

enum {
    VSF_USBIP_SERVER_EVT = VSF_EVT_USER + 0,
    VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE = VSF_USBIP_SERVER_EVT + 0,
    VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED = VSF_USBIP_SERVER_EVT + 1,
    VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED = VSF_USBIP_SERVER_EVT + 2,
    VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE = VSF_USBIP_SERVER_EVT + 3,
    VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE = VSF_USBIP_SERVER_EVT + 4,
    VSF_USBIP_SERVER_EVT_SESSION_CLOSED = VSF_USBIP_SERVER_EVT + 5,
    VSF_USBIP_SERVER_EVT_SESSION_READY = VSF_USBIP_SERVER_EVT + 6,
    VSF_USBIP_SERVER_EVT_SESSION_ABORT = VSF_USBIP_SERVER_EVT + 7,

    VSF_USBIP_USBD_EVT = VSF_EVT_USER + 0x10,
};

typedef struct vk_usbip_rep_ifs_t {
    uint8_t     bInterfaceClass;
    uint8_t     bInterfaceSubClass;
    uint8_t     bInterfaceProtocol;
    uint8_t     padding;
} VSF_CAL_PACKED vk_usbip_rep_ifs_t;

typedef struct vk_usbip_rep_dev_t {
    uint32_t    busnum;
    uint32_t    devnum;
    uint32_t    speed;
    uint16_t    idVendor;
    uint16_t    idProduct;
    uint16_t    bcdDevice;
    uint8_t     bDeviceClass;
    uint8_t     bDeviceSubClass;
    uint8_t     bDeviceProtocol;
    uint8_t     bConfigurationValue;
    uint8_t     bNumConfigurations;
    uint8_t     bNumInterfaces;
    vk_usbip_rep_ifs_t ifs[16];
} VSF_CAL_PACKED vk_usbip_rep_dev_t;

typedef enum vk_usbip_cmd_t {
    USBIP_CMD_INVALID   = 0x00000000,
    USBIP_CMD_SUBMIT    = 0x00000001,
    USBIP_CMD_UNLINK    = 0x00000002,
    USBIP_RET_SUBMIT    = 0x00000003,
    USBIP_RET_UNLINK    = 0x00000004,

    USBIP_REQ_DEVLIST   = 0x8005,
    USBIP_REP_DEVLIST   = 0x8005,
    USBIP_REQ_IMPORT    = 0x8003,
    USBIP_REP_IMPORT    = 0x8003,
} vk_usbip_cmd_t;

typedef struct vk_usbip_op_common_t {
    uint16_t    version_bcd;
    uint16_t    code;
    uint32_t    status;
} VSF_CAL_PACKED vk_usbip_op_common_t;

// OP_REQ_DEVLIST
typedef struct vk_usbip_req_devlist_t {
    implement(vk_usbip_op_common_t)
} VSF_CAL_PACKED vk_usbip_req_devlist_t;

// OP_REP_DEVLIST
//  vk_usbip_rep_devlist_t
//  vk_usbip_rep_dev_t[devnum]
//  vk_usbip_rep_devlist_ifs_t[bNumInterfaces]
typedef struct vk_usbip_rep_devlist_t {
    implement(vk_usbip_op_common_t)
    uint32_t    devnum;     // number of devices
} VSF_CAL_PACKED vk_usbip_rep_devlist_t;

// OP_REQ_IMPORT
typedef struct vk_usbip_req_import_t {
    implement(vk_usbip_op_common_t)
    char        busid[32];
} VSF_CAL_PACKED vk_usbip_req_import_t;

// OP_REP_IMPORT
//  vk_usbip_rep_import_t
//  vk_usbip_rep_dev_t
typedef struct vk_usbip_rep_import_t {
    implement(vk_usbip_op_common_t)
} VSF_CAL_PACKED vk_usbip_rep_import_t;

// USBIP_CMD_SUBMIT
//  vk_usbip_req_submit_t
//  data[transfer_length]
typedef struct vk_usbip_req_submit_t {
    uint32_t    command;
    uint32_t    seqnum;
    uint32_t    devid;
    uint32_t    direction;          // 0: OUT, 1: IN
    uint32_t    ep;
    uint32_t    transfer_flags;
    uint32_t    transfer_length;
    uint32_t    start_frame;        // for ISO
    uint32_t    number_of_packets;  // for ISO
    uint32_t    interval;
    struct usb_ctrlrequest_t setup;
} VSF_CAL_PACKED vk_usbip_req_submit_t;

// USBIP_RET_SUBMIT
//  vk_usbip_rep_submit_t
//  data[actual_length]
typedef struct vk_usbip_rep_submit_t {
    uint32_t    command;
    uint32_t    seqnum;
    uint32_t    devid;
    uint32_t    direction;
    uint32_t    ep;
    uint32_t    status;
    uint32_t    actual_length;
    uint32_t    start_frame;        // for ISO
    uint32_t    number_of_packets;  // for ISO
    uint32_t    error_count;
} VSF_CAL_PACKED vk_usbip_rep_submit_t;

// USBIP_CMD_UNLINK
//  vk_usbip_req_unlink_t
//  data[unknown]
typedef struct vk_usbip_req_unlink_t {
    uint32_t    command;
    uint32_t    seqnum;
    uint32_t    devid;
    uint32_t    direction;          // 0: OUT, 1: IN
    uint32_t    ep;
    uint32_t    seqnum_to_unlink;
} VSF_CAL_PACKED vk_usbip_req_unlink_t;

// USBIP_RET_UNLINK
//  vk_usbip_rep_unlink_t
//  data[unknown]
typedef struct vk_usbip_rep_unlink_t {
    uint32_t    command;
    uint32_t    seqnum;
    uint32_t    devid;
    uint32_t    direction;          // 0: OUT, 1: IN
    uint32_t    ep;
    uint32_t    status;
    uint32_t    zero[6];
} VSF_CAL_PACKED vk_usbip_rep_unlink_t;

/* usbip 线协议的等时包描述符(Linux usbip_common.h 的 usbip_iso_packet_descriptor), 网络序。
 * CMD_SUBMIT 布局 = 头(48) + [OUT 载荷] + 本结构 x number_of_packets;
 * RET_SUBMIT 布局 = 头(48) + [IN 载荷, 包间空洞不上线] + 本结构 x number_of_packets。 */
typedef struct vk_usbip_iso_packet_desc_t {
    uint32_t    offset;
    uint32_t    length;
    uint32_t    actual_length;
    uint32_t    status;
} VSF_CAL_PACKED vk_usbip_iso_packet_desc_t;

/* 非等时传输在 number_of_packets 里填 -1; 0 是合法的等时包数, 不能拿它当"非等时"。 */
#define VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO     ((int32_t)-1)
/* 与对端上限同值(usbip-win2 的 max_iso_packets); 超出即判报文损坏。 */
#define VSF_USBIP_MAX_ISO_PACKETS               1024

typedef struct vk_usbip_urb_t {
    vsf_dlist_node_t urb_node;
    vsf_dlist_node_t urb_node_ep;
    vk_usbip_req_submit_t req;
    union {
        vk_usbip_rep_submit_t rep;
        vk_usbip_rep_unlink_t unlink;
    };
    vsf_mem_t mem;
    vsf_mem_t dynmem;

    /* 等时包描述符数组, iso_num 个; 非等时传输 iso_num 为 0 且 iso 为 NULL。 */
    uint32_t iso_num;
    vk_usbip_iso_packet_desc_t *iso;

    bool is_unlinked;
    enum {
        VSF_USBIP_URB_IDLE = 0,
        VSF_USBIP_URB_QUEUED,
        VSF_USBIP_URB_COMITTED,
        VSF_USBIP_URB_DONE,
    } state;
} vk_usbip_urb_t;

typedef struct vk_usbip_server_t {
    vk_usbip_dcd_t *usbd;
    vsf_teda_t teda;
    uint16_t port;
    vsf_err_t err;

    enum {
        VSF_USBIP_SERVER_REQ_COMMAND,
        VSF_USBIP_SERVER_REQ_PARAM,
        VSF_USBIP_SERVER_REQ_DATA,
        VSF_USBIP_SERVER_REQ_ISO,
    } req_state;
    vk_usbip_cmd_t command;

    enum {
        VSF_USBIP_SERVER_REP_DONE           = 0,
        VSF_USBIP_SERVER_REP_REPLY          = 1,
        VSF_USBIP_SERVER_REP_PARAM          = 2,
        VSF_USBIP_SERVER_REP_DATA           = 3,

        // for devlist
        VSF_USBIP_SERVER_REP_DEVLIST_PATH   = 2,
        VSF_USBIP_SERVER_REP_DEVLIST_BUSID  = 3,
        VSF_USBIP_SERVER_REP_DEVLIST_DEV    = 4,
        VSF_USBIP_SERVER_REP_DEVLIST_CFG    = 5,

        // for import
        VSF_USBIP_SERVER_REP_IMPORT_PATH    = VSF_USBIP_SERVER_REP_DEVLIST_PATH,
        VSF_USBIP_SERVER_REP_IMPORT_BUSID   = VSF_USBIP_SERVER_REP_DEVLIST_BUSID,
        VSF_USBIP_SERVER_REP_IMPORT_DEV     = VSF_USBIP_SERVER_REP_DEVLIST_DEV,
    } rep_state;
    vk_usbip_cmd_t reply;

    bool is_connected;
    bool is_closing;
    bool close_by_device;
    bool is_starting;
    bool is_device_ready;
    union {
        uint32_t cmd32;
        struct {
            uint16_t version_bcd;
            uint16_t cmd16;
        } VSF_CAL_PACKED;
        vk_usbip_req_devlist_t devlist;
        vk_usbip_req_import_t import;
        vk_usbip_req_submit_t submit;
        vk_usbip_req_unlink_t unlink;
    } req;

    union {
        vk_usbip_op_common_t common;
        vk_usbip_rep_devlist_t devlist;
        vk_usbip_rep_import_t import;
        vk_usbip_rep_unlink_t unlink;
        uint8_t buffer[VSF_USBIP_SERVER_CFG_REP_BUFFER_SIZE];
    } rep;

    vk_usbip_rep_dev_t dev;
    vsf_dlist_t urb_list;
    vk_usbip_urb_t *cur_urb;
} vk_usbip_server_t;

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);
extern void __vk_usbip_server_free_urb(vk_usbip_urb_t *urb);
VSF_STATIC_ASSERT(VSF_USBIP_SERVER_CFG_REP_BUFFER_SIZE >= 256, rep_buffer_smaller_than_usbip_path);
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ INCLUDES ======================================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vk_usbip_usbd_init(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg);
extern void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd);
extern void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg);

extern void vk_usbip_usbd_connect(vk_usbip_dcd_t *usbd);
extern void vk_usbip_usbd_disconnect(vk_usbip_dcd_t *usbd);
extern void vk_usbip_usbd_wakeup(vk_usbip_dcd_t *usbd, bool set);

extern void vk_usbip_usbd_set_address(vk_usbip_dcd_t *usbd, uint_fast8_t addr);
extern uint_fast8_t vk_usbip_usbd_get_address(vk_usbip_dcd_t *usbd);

extern uint_fast16_t vk_usbip_usbd_get_frame_number(vk_usbip_dcd_t *usbd);
extern uint_fast8_t vk_usbip_usbd_get_mframe_number(vk_usbip_dcd_t *usbd);

extern void vk_usbip_usbd_get_setup(vk_usbip_dcd_t *usbd, uint8_t *buffer);
extern void vk_usbip_usbd_status_stage(vk_usbip_dcd_t *usbd, bool is_in);

extern uint_fast8_t vk_usbip_usbd_ep_get_feature(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint_fast8_t feature);
extern vsf_err_t vk_usbip_usbd_ep_add(vk_usbip_dcd_t *usbd, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size);
extern uint_fast16_t vk_usbip_usbd_ep_get_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep);

extern vsf_err_t vk_usbip_usbd_ep_set_stall(vk_usbip_dcd_t *usbd, uint_fast8_t ep);
extern bool vk_usbip_usbd_ep_is_stalled(vk_usbip_dcd_t *usbd, uint_fast8_t ep);
extern vsf_err_t vk_usbip_usbd_ep_clear_stall(vk_usbip_dcd_t *usbd, uint_fast8_t ep);

extern uint_fast32_t vk_usbip_usbd_ep_get_data_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep);

extern vsf_err_t vk_usbip_usbd_ep_transaction_read_buffer(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size);
extern vsf_err_t vk_usbip_usbd_ep_transaction_enable_out(vk_usbip_dcd_t *usbd, uint_fast8_t ep);
extern vsf_err_t vk_usbip_usbd_ep_transaction_set_data_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint_fast16_t size);
extern vsf_err_t vk_usbip_usbd_ep_transaction_write_buffer(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size);

extern vsf_err_t vk_usbip_usbd_ep_transfer_recv(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size);
extern vsf_err_t vk_usbip_usbd_ep_transfer_send(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp);

extern void vk_usbip_usbd_irq(vk_usbip_dcd_t *usbd);

#undef __VSF_USBIP_DCD_CLASS_IMPLEMENT

#ifdef __cplusplus
}
#endif

#endif
#endif
/* EOF */
