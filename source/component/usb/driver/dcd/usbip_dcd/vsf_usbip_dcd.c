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

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_USBIP == ENABLED

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include "kernel/vsf_kernel.h"
#include "./vsf_usbip_dcd.h"

// for VSF_USBD_CFG_USE_EDA
#include "component/usb/device/vsf_usbd.h"

/*============================ MACROS ========================================*/

#define VSF_USBIP_VERSION                       0x0111

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void __vk_usbip_server_backend_init(vk_usbip_server_t *server);
extern void __vk_usbip_server_backend_fini(void);
extern void __vk_usbip_server_backend_close(void);
extern void __vk_usbip_server_backend_device_ready(bool ready);
extern void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size);
extern void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size);
extern void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb);
#if __VSF_USBIP_DCD_HAS_SESSION_BARRIER == ENABLED
extern void __vk_usbip_server_backend_session_closed(void);
#endif

static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size);
static void __vk_usbip_usbd_ep_snap_free(vk_usbip_dcd_ep_t *dcd_ep);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

static vk_usbip_server_t __vk_usbip_server;

/*============================ IMPLEMENTATION ================================*/

static void __vk_usbip_usbd_notify(vk_usbip_dcd_t *usbd, usb_evt_t evt, uint_fast8_t value)
{
    if (usbd->callback.evthandler != NULL) {
        usbd->callback.evthandler(usbd->callback.param, evt, value);
    }
}

static vk_usbip_dcd_ep_t * __vk_usbip_usbd_get_ep(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep;
    if (((ep & USB_DIR_MASK) == USB_DIR_IN) || !(ep & 0x0F)) {
        ep &= ~USB_DIR_MASK;
        dcd_ep = usbd->ep_in;
    } else {
        dcd_ep = usbd->ep_out;
    }
    VSF_USB_ASSERT(ep < 16);
    return &dcd_ep[ep];
}

/* req.ep 是裸端点号(0~15), 方向在 req.direction 里 —— 要先合成带方向位的端点地址,
 * __vk_usbip_usbd_get_ep() 才分得出 ep_in/ep_out。映射须与 __vk_usbip_server_submit_urb()
 * 手写的那份一致, 否则入队与出队算的不是同一个端点。 */
static vk_usbip_dcd_ep_t * __vk_usbip_usbd_get_ep_by_urb(vk_usbip_dcd_t *usbd, vk_usbip_urb_t *urb)
{
    uint_fast8_t ep = urb->req.ep | (urb->req.direction ? USB_DIR_IN : USB_DIR_OUT);
    return __vk_usbip_usbd_get_ep(usbd, ep);
}

static vk_usbip_urb_t * __vk_usbip_usbd_peek_urb(vk_usbip_dcd_ep_t *dcd_ep)
{
    vk_usbip_urb_t *urb = NULL;
    vsf_dlist_peek_head(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
    return urb;
}

/* 方向由调用方给: send 完成必然是 IN, recv 完成必然是 OUT。不能据 dcd_ep->ep 判 ——
 * EP0 两个方向共用 ep_in[0](见 __vk_usbip_usbd_get_ep), 那个字段被后注册的方向覆盖。 */
static void __vk_usbip_usbd_transfer_done(vk_usbip_dcd_t *usbd, vk_usbip_dcd_ep_t *dcd_ep,
        bool is_in)
{
    uint_fast8_t ep = dcd_ep->ep & 0x0F;

    dcd_ep->transfer.pending = false;
    if (is_in) {
        __vk_usbip_usbd_notify(usbd, USB_ON_IN, ep);
    } else {
        __vk_usbip_usbd_notify(usbd, USB_ON_OUT, ep);
    }
}

static bool __vk_usbip_usbd_is_short(vk_usbip_dcd_ep_t *dcd_ep, uint_fast32_t transfer_size)
{
    if (0 == dcd_ep->size) {
        return true;
    }
    uint_fast32_t short_size = transfer_size % dcd_ep->size;
    return !transfer_size || ((short_size > 0) && (short_size < dcd_ep->size));
}

static void __vk_usbip_usbd_transfer_send(vk_usbip_dcd_t *usbd, vk_usbip_dcd_ep_t *dcd_ep)
{
    vk_usbip_urb_t *urb = __vk_usbip_usbd_peek_urb(dcd_ep);
    if (urb != NULL) {
        uint_fast32_t real_size = vsf_min(urb->req.transfer_length, dcd_ep->transfer.mem.size);

        if (real_size > 0) {
            VSF_USB_ASSERT((urb->mem.buffer != NULL) && (dcd_ep->transfer.mem.buffer != NULL));
            vsf_protect_t orig = vsf_protect_int();
            memcpy(urb->mem.buffer, dcd_ep->transfer.mem.buffer, real_size);
            dcd_ep->transfer.mem.buffer += real_size;
            dcd_ep->transfer.mem.size -= real_size;
            vsf_unprotect_int(orig);
            urb->mem.buffer += real_size;
            urb->mem.size -= real_size;
            urb->rep.actual_length += real_size;
        }

        if ((!urb->mem.size || __vk_usbip_usbd_is_short(dcd_ep, real_size)) && (urb->req.ep != 0)) {
            vsf_dlist_remove(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
            vsf_eda_post_msg(&__vk_usbip_server.teda.use_as__vsf_eda_t, urb);
        }

        if (!dcd_ep->transfer.mem.size) {
            __vk_usbip_usbd_transfer_done(usbd, dcd_ep, true);
        }
    }
}

static void __vk_usbip_usbd_transfer_recv(vk_usbip_dcd_t *usbd, vk_usbip_dcd_ep_t *dcd_ep)
{
    vk_usbip_urb_t *urb = __vk_usbip_usbd_peek_urb(dcd_ep);
    if (urb != NULL) {
        uint_fast32_t real_size = vsf_min(urb->req.transfer_length, dcd_ep->transfer.mem.size);

        if (real_size > 0) {
            VSF_USB_ASSERT((dcd_ep->transfer.mem.buffer != NULL) && (urb->mem.buffer != NULL));
            memcpy(dcd_ep->transfer.mem.buffer, urb->mem.buffer, real_size);
            dcd_ep->transfer.mem.buffer += real_size;
            dcd_ep->transfer.mem.size -= real_size;
            urb->mem.buffer += real_size;
            urb->mem.size -= real_size;
            urb->rep.actual_length += real_size;
        }

        if ((!urb->mem.size) && (urb->req.ep != 0)) {
            vsf_dlist_remove(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
            vsf_eda_post_msg(&__vk_usbip_server.teda.use_as__vsf_eda_t, urb);
        }

        // TODO: check urb->req.transfer_flags for URB_ZERO_PACKET
        if (!dcd_ep->transfer.mem.size || __vk_usbip_usbd_is_short(dcd_ep, real_size)) {
            __vk_usbip_usbd_transfer_done(usbd, dcd_ep, false);
        }
    }
}

static vsf_err_t __vk_usbip_server_commit_urb(vk_usbip_server_t *server, vk_usbip_dcd_ep_t *dcd_ep)
{
    vk_usbip_dcd_t *usbd = server->usbd;
    vk_usbip_urb_t *urb = NULL;
    if (server->is_closing) {
        return VSF_ERR_FAIL;
    }
next:
    vsf_dlist_peek_head(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
    if (urb != NULL) {
        vsf_protect_t orig = vsf_protect_int();
        if (!urb->is_unlinked) {
            urb->state = VSF_USBIP_URB_COMITTED;
            vsf_unprotect_int(orig);
        } else {
            vsf_unprotect_int(orig);

            __vk_usbip_server_backend_send_urb(urb);
            goto next;
        }

        if (0 == urb->req.ep) {
            usbd->setup = urb->req.setup;
            __vk_usbip_usbd_notify(usbd, USB_ON_SETUP, 0);
        } else if (dcd_ep->transfer.pending) {
            // TODO: __vk_usbip_server_commit_urb maybe called in interrupt
            //      make sure it's safe to call __vk_usbip_usbd_transfer_send/recv
            if (urb->req.direction) {
                __vk_usbip_usbd_transfer_send(usbd, dcd_ep);
            } else {
                __vk_usbip_usbd_transfer_recv(usbd, dcd_ep);
            }
        }
        return VSF_ERR_NONE;
    }
    return VSF_ERR_FAIL;
}

static void __vk_usbip_iso_desc_ntoh(vk_usbip_iso_packet_desc_t *iso, uint_fast32_t num)
{
    for (uint_fast32_t i = 0; i < num; i++) {
        iso[i].offset = be32_to_cpu(iso[i].offset);
        iso[i].length = be32_to_cpu(iso[i].length);
        iso[i].actual_length = be32_to_cpu(iso[i].actual_length);
        iso[i].status = be32_to_cpu(iso[i].status);
    }
}

/* 回执里每包的 actual_length 决定客户端怎么切载荷: IN 按实收字节数顺序摊到各包, 载荷不带
 * 包间空洞; OUT 方向客户端不看它, 填 length 表示整包已被设备收下。offset 必须原样回送 ——
 * 客户端拿它与自己的 IsoPacket[].Offset 逐个对账, 对不上即判该 URB 参数非法。 */
static void __vk_usbip_iso_desc_fill_rep(vk_usbip_urb_t *urb)
{
    uint_fast32_t remain = urb->rep.actual_length;

    for (uint_fast32_t i = 0; i < urb->iso_num; i++) {
        vk_usbip_iso_packet_desc_t *pkt = &urb->iso[i];
        uint_fast32_t got = urb->req.direction ? vsf_min(remain, pkt->length) : pkt->length;

        if (urb->req.direction) {
            remain -= got;
        }
        pkt->offset = cpu_to_be32(pkt->offset);
        pkt->length = cpu_to_be32(pkt->length);
        pkt->actual_length = cpu_to_be32(got);
        pkt->status = 0;
    }
}

/* 等时包描述符跟在载荷之后, 收完它才算一条完整的 CMD_SUBMIT。返回 false 表示本条不是
 * 等时传输, 调用方直接提交。 */
static bool __vk_usbip_server_recv_iso_desc(vk_usbip_server_t *server, vk_usbip_urb_t *urb)
{
    if (0 == urb->iso_num) {
        return false;
    }
    server->cur_urb = urb;
    server->req_state = VSF_USBIP_SERVER_REQ_ISO;
    __vk_usbip_server_backend_recv((uint8_t *)urb->iso,
            urb->iso_num * sizeof(vk_usbip_iso_packet_desc_t));
    return true;
}

void __vk_usbip_server_free_urb(vk_usbip_urb_t *urb)
{
    if (urb->dynmem.buffer != NULL) {
        vsf_heap_free(urb->dynmem.buffer);
    }
    if (urb->iso != NULL) {
        vsf_heap_free(urb->iso);
    }
    vsf_heap_free(urb);
}

vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb)
{
    if (server->is_closing) {
        __vk_usbip_server_free_urb(urb);
        return VSF_ERR_NONE;
    }
    if (urb->is_unlinked) {
        __vk_usbip_server_trace_urb_unlink(urb);
        if ((urb->unlink.command = cpu_to_be32(USBIP_RET_UNLINK)) && (0 == urb->unlink.status)) {
            __vk_usbip_server_free_urb(urb);
            return VSF_ERR_NONE;
        }
    } else {
        __vk_usbip_server_trace_urb_done(urb);
    }

    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep_by_urb(server->usbd, urb);
    __vk_usbip_server_free_urb(urb);

    return __vk_usbip_server_commit_urb(server, dcd_ep);
}

static vsf_err_t __vk_usbip_server_submit_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb)
{
    uint_fast8_t ep = urb->req.ep;
    vk_usbip_dcd_ep_t *dcd_ep;
    bool is_to_commit;

    if (server->cur_urb == urb) {
        server->cur_urb = NULL;
    }

    memcpy(&urb->rep, &urb->req, sizeof(urb->rep));
    urb->rep.actual_length = 0;
    urb->rep.error_count = 0;
    urb->rep.status = 0;
    vsf_dlist_init_node(vk_usbip_urb_t, urb_node, urb);
    vsf_dlist_init_node(vk_usbip_urb_t, urb_node_ep, urb);
    if (urb->req.direction || !ep) {
        dcd_ep = &server->usbd->ep_in[ep];
    } else {
        dcd_ep = &server->usbd->ep_out[ep];
    }
    is_to_commit = vsf_dlist_is_empty(&dcd_ep->urb_list);
    vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node, &server->urb_list, urb);
    vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
    urb->state = VSF_USBIP_URB_QUEUED;

    __vk_usbip_server_trace_urb_submit(urb);
    if (is_to_commit) {
        __vk_usbip_server_commit_urb(server, dcd_ep);
    }
    return VSF_ERR_NONE;
}

static void __vk_usbip_server_control_msg(vk_usbip_server_t *server, struct usb_ctrlrequest_t *req, uint8_t *buffer)
{
    vk_usbip_urb_t *urb = vsf_heap_malloc(sizeof(vk_usbip_urb_t));
    VSF_USB_ASSERT(urb != NULL);

    memset(urb, 0, sizeof(*urb));
    urb->state = VSF_USBIP_URB_IDLE;
    urb->req.direction = (req->bRequestType & USB_DIR_MASK) == USB_DIR_IN ? 1 : 0;
    //urb->ep = 0;
    urb->req.transfer_length = req->wLength;
    urb->req.setup = *req;
    urb->mem.buffer = buffer;
    urb->mem.size = urb->req.transfer_length;
    __vk_usbip_server_submit_urb(server, urb);
}

static void __vk_usbip_server_get_descriptor(vk_usbip_server_t *server,
    uint_fast8_t type, uint_fast8_t index, uint_fast16_t size, uint8_t *buffer)
{
    struct usb_ctrlrequest_t req = {
        .bRequestType    =  USB_RECIP_DEVICE | USB_DIR_IN,
        .bRequest        =  USB_REQ_GET_DESCRIPTOR,
        .wValue          =  (type << 8) + index,
        .wIndex          =  index,
        .wLength         =  size,
    };
    __vk_usbip_server_control_msg(server, &req, buffer);
}

static void __vk_usbip_server_session_purge(vk_usbip_server_t *server, vk_usbip_dcd_t *usbd)
{
    vk_usbip_urb_t *urb;

    if (server->cur_urb != NULL) {
        __vk_usbip_server_free_urb(server->cur_urb);
        server->cur_urb = NULL;
    }
    while (!vsf_dlist_is_empty(&server->urb_list)) {
        vsf_dlist_remove_head(vk_usbip_urb_t, urb_node, &server->urb_list, urb);
        __vk_usbip_server_free_urb(urb);
    }
    for (uint_fast8_t i = 0; i < dimof(usbd->ep); i++) {
        __vk_usbip_usbd_ep_snap_free(&usbd->ep[i]);
    }
    memset(usbd->ep, 0, sizeof(usbd->ep));
    memset(&server->req, 0, sizeof(server->req));
    memset(&server->rep, 0, sizeof(server->rep));
    server->req_state = VSF_USBIP_SERVER_REQ_COMMAND;
    server->rep_state = VSF_USBIP_SERVER_REP_DONE;
    server->command = USBIP_CMD_INVALID;
    server->reply = USBIP_CMD_INVALID;
}

static void __vk_usbip_server_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vk_usbip_server_t *server = vsf_container_of(eda, vk_usbip_server_t, teda);
    vk_usbip_dcd_t *usbd = server->usbd;
    vk_usbip_urb_t *urb;
    vsf_protect_t orig;

    switch (evt) {
    case VSF_EVT_INIT:
        __vk_usbip_server_backend_init(server);
        break;
    case VSF_USBIP_SERVER_EVT_BACKEND_INIT_DONE:
        if (server->err != VSF_ERR_NONE) {
            __vk_usbip_server_trace("fail to init usbip_server backend" VSF_TRACE_CFG_LINEEND);
            break;
        }
        server->is_connected = false;

        __vk_usbip_usbd_notify(server->usbd, USB_ON_RESET, 0);
        break;
    case VSF_USBIP_SERVER_EVT_BACKEND_CONNECTED:
        __vk_usbip_server_trace("client connected" VSF_TRACE_CFG_LINEEND);
#if __VSF_USBIP_DCD_HAS_SESSION_BARRIER == ENABLED
        server->is_starting = true;
        __vk_usbip_usbd_notify(usbd, USB_ON_RESET, 0);
        break;
    case VSF_USBIP_SERVER_EVT_SESSION_READY:
        if (!server->is_starting) {
            break;
        }
        server->is_starting = false;
#endif
        server->is_connected = true;
    recv_command:
        server->req_state = VSF_USBIP_SERVER_REQ_COMMAND;
        __vk_usbip_server_backend_recv((uint8_t *)&server->req.cmd32, 4);
        break;
    case VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED:
        __vk_usbip_server_trace("client disconnected" VSF_TRACE_CFG_LINEEND);
        server->is_connected = false;
        server->is_starting = false;
#if __VSF_USBIP_DCD_HAS_SESSION_BARRIER == ENABLED
        if (server->close_by_device) {
            server->close_by_device = false;
            vsf_evtq_clean_evt(VSF_EVT_MESSAGE);
            __vk_usbip_server_session_purge(server, usbd);
            server->is_closing = false;
            __vk_usbip_server_backend_session_closed();
            break;
        }
        server->is_closing = true;
        __vk_usbip_usbd_notify(usbd, USB_ON_DETACH, 0);
        __vk_usbip_usbd_notify(usbd, USB_ON_RESET, 0);
        break;
    case VSF_USBIP_SERVER_EVT_SESSION_CLOSED:
        vsf_evtq_clean_evt(VSF_EVT_MESSAGE);
        __vk_usbip_server_session_purge(server, usbd);
        server->is_closing = false;
        server->close_by_device = false;
        __vk_usbip_server_backend_session_closed();
#else
        __vk_usbip_server_session_purge(server, usbd);
        server->is_closing = false;
        server->close_by_device = false;
#endif
        break;
    case VSF_USBIP_SERVER_EVT_SESSION_ABORT:
        if (server->is_connected || server->is_starting) {
            __vk_usbip_server_backend_close();
        } else if (!server->is_closing) {
            server->close_by_device = false;
        }
        break;
    case VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE:
        if (server->is_connected && (VSF_ERR_NONE == server->err)) {
            switch (server->req_state) {
            case VSF_USBIP_SERVER_REQ_COMMAND:
                switch (be32_to_cpu(server->req.cmd32)) {
                case USBIP_CMD_SUBMIT:
                    server->command = USBIP_CMD_SUBMIT;
                    __vk_usbip_server_backend_recv((uint8_t *)&server->req.submit + 4, 44);
                    break;
                case USBIP_CMD_UNLINK:
                    server->command = USBIP_CMD_UNLINK;
                    __vk_usbip_server_backend_recv((uint8_t *)&server->req.unlink + 4, 44);
                    break;
                default:
                    switch (be16_to_cpu(server->req.cmd16)) {
                    case USBIP_REQ_DEVLIST:
                        server->command = USBIP_REQ_DEVLIST;
                        __vk_usbip_server_backend_recv((uint8_t *)&server->req.devlist + 4, sizeof(server->req.devlist) - 4);
                        break;
                    case USBIP_REQ_IMPORT:
                        server->command = USBIP_REQ_IMPORT;
                        __vk_usbip_server_backend_recv((uint8_t *)&server->req.import + 4, sizeof(server->req.import) - 4);
                        break;
                    default:
                        __vk_usbip_server_trace("unknown command" VSF_TRACE_CFG_LINEEND);
                        server->command = USBIP_CMD_INVALID;
                        break;
                    }
                }
                if (server->command != USBIP_CMD_INVALID) {
                    server->req_state = VSF_USBIP_SERVER_REQ_PARAM;
                    break;
                }
                /* 认不出的命令说明两端对报文边界的理解已经分叉, 但必须重新挂上接收:
                 * 不挂则连接静默僵死, 外观与"服务端没在监听"完全相同。 */
                goto recv_command;
            case VSF_USBIP_SERVER_REQ_PARAM:
                switch (server->command) {
                case USBIP_CMD_SUBMIT:
                    urb = vsf_heap_malloc(sizeof(vk_usbip_urb_t));
                    VSF_USB_ASSERT(urb != NULL);

                    memset(urb, 0, sizeof(*urb));
                    urb->req = server->req.submit;
                    urb->req.seqnum = be32_to_cpu(urb->req.seqnum);
                    urb->req.ep = be32_to_cpu(urb->req.ep);
                    urb->req.transfer_length = be32_to_cpu(urb->req.transfer_length);
                    urb->req.number_of_packets = be32_to_cpu(urb->req.number_of_packets);
                    if ((int32_t)urb->req.number_of_packets != VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO) {
                        VSF_USB_ASSERT((int32_t)urb->req.number_of_packets >= 0);
                        VSF_USB_ASSERT(urb->req.number_of_packets <= VSF_USBIP_MAX_ISO_PACKETS);
                        urb->iso_num = urb->req.number_of_packets;
                    }
                    if (urb->iso_num) {
                        urb->iso = vsf_heap_malloc(urb->iso_num * sizeof(vk_usbip_iso_packet_desc_t));
                        VSF_USB_ASSERT(urb->iso != NULL);
                    }
                    if (urb->req.transfer_length) {
                        urb->dynmem.size = urb->req.transfer_length;
                        urb->dynmem.buffer = vsf_heap_malloc(urb->dynmem.size);
                        VSF_USB_ASSERT(urb->dynmem.buffer != NULL);
                    }
                    urb->mem = urb->dynmem;
                    __vk_usbip_server_trace("USBIP_CMD_SUBMIT %d" VSF_TRACE_CFG_LINEEND, urb->req.seqnum);
                    if (!urb->req.direction && urb->req.transfer_length) {
                        server->cur_urb = urb;
                        server->req_state = VSF_USBIP_SERVER_REQ_DATA;
                        __vk_usbip_server_backend_recv(urb->mem.buffer, urb->mem.size);
                        break;
                    }
                    if (__vk_usbip_server_recv_iso_desc(server, urb)) {
                        break;
                    }
                    __vk_usbip_server_submit_urb(server, urb);
                    goto recv_command;
                case USBIP_CMD_UNLINK:
                    server->req.unlink.seqnum_to_unlink = be32_to_cpu(server->req.unlink.seqnum_to_unlink);
                    __vk_usbip_server_trace("USBIP_CMD_UNLINK %d" VSF_TRACE_CFG_LINEEND, server->req.unlink.seqnum_to_unlink);
                    urb = NULL;
                    __vsf_dlist_foreach_unsafe(vk_usbip_urb_t, urb_node, &server->urb_list) {
                        if (server->req.unlink.seqnum_to_unlink == _->req.seqnum) {
                            urb = _;
                            break;
                        }
                    }
                    if (NULL == urb) {
                        /* 要 unlink 的 URB 已经不在表里(它先完成了, 是与主机 unlink 的竞争):
                         * 照协议回一条 RET_UNLINK status=0 就结束本条命令。
                         * ★这里的回复 URB 必须【另起名字】: 原先写作 `vk_usbip_urb_t *urb = ...`
                         *   遮蔽了外层同名变量, 块结束后外层 urb 仍是 NULL, 下面那句
                         *   `urb->is_unlinked = true;` 就写到 NULL+0x88 —— 进程以 0xC0000005
                         *   退出。2026-09-16 三次独立复现, 三个 dump 的出错指令地址完全相同
                         *   (__vk_usbip_server_evthandler+0x6ae, mov byte ptr [eax+88h],1, eax=0);
                         *   触发面是 Windows 侧播放 UAC 等时流时大量产生的 unlink。
                         *   见 OPEN-BACKLOG.md BL-570。
                         * ★同样关键的是末尾的 goto: 原先处理完这一支还会往下走去碰外层 urb。 */
                        vk_usbip_urb_t *urb_reply = vsf_heap_malloc(sizeof(vk_usbip_urb_t));
                        VSF_USB_ASSERT(urb_reply != NULL);

                        memset(urb_reply, 0, sizeof(*urb_reply));
                        urb_reply->is_unlinked = true;
                        urb_reply->unlink.command = cpu_to_be32(USBIP_RET_UNLINK);
                        urb_reply->unlink.seqnum = server->req.unlink.seqnum;
                        urb_reply->unlink.ep = 0;
                        urb_reply->unlink.status = 0;
                        __vk_usbip_server_backend_send_urb(urb_reply);
                        goto recv_command;
                    }

                    bool is_to_commit;
                    bool is_to_dequeue;
                    orig = vsf_protect_int();
                        urb->is_unlinked = true;
                        is_to_dequeue = urb->state >= VSF_USBIP_URB_QUEUED && urb->state < VSF_USBIP_URB_DONE;
                        is_to_commit = urb->state == VSF_USBIP_URB_COMITTED;
                    vsf_unprotect_int(orig);

                    if (is_to_dequeue) {
                        vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep_by_urb(usbd, urb);
                        vsf_dlist_remove(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
                        vsf_dlist_remove(vk_usbip_urb_t, urb_node, &server->urb_list, urb);

                        urb->unlink.command = cpu_to_be32(USBIP_RET_UNLINK);
                        urb->unlink.seqnum = server->req.unlink.seqnum;
                        urb->unlink.ep = 0;
                        urb->unlink.status = cpu_to_be32((uint_fast32_t)-104);     // -ECONNRESET
                        memset(urb->unlink.zero, 0, sizeof(urb->unlink.zero));
                        __vk_usbip_server_backend_send_urb(urb);

                        if (is_to_commit) {
                            dcd_ep->transfer.mem.size = 0;
                            __vk_usbip_server_commit_urb(server, dcd_ep);
                        }
                    }
                    goto recv_command;
                case USBIP_REQ_DEVLIST:
                    __vk_usbip_server_trace("USBIP_REQ_DEVLIST" VSF_TRACE_CFG_LINEEND);
                    server->reply = USBIP_REP_DEVLIST;
                    server->rep.common.version_bcd = cpu_to_be16(VSF_USBIP_VERSION);
                    server->rep.common.code = cpu_to_be16(USBIP_REP_DEVLIST & ~0x8000);
                    server->rep.common.status = 0;
                    if (usbd->is_connected) {
                        server->rep.devlist.devnum = cpu_to_be32(1);
                        server->rep_state = VSF_USBIP_SERVER_REP_REPLY;
                        __vk_usbip_server_backend_send((uint8_t *)&server->rep.devlist, sizeof(server->rep.devlist));
                    } else {
                        server->rep.devlist.devnum = 0;
                        server->rep_state = VSF_USBIP_SERVER_REP_DONE;
                        __vk_usbip_server_backend_send((uint8_t *)&server->rep.devlist, sizeof(server->rep.devlist));
                    }
                    goto recv_command;
                case USBIP_REQ_IMPORT:
                    __vk_usbip_server_trace("USBIP_REQ_IMPORT" VSF_TRACE_CFG_LINEEND);
                    server->reply = USBIP_REP_IMPORT;
                    server->rep.common.version_bcd = cpu_to_be16(VSF_USBIP_VERSION);
                    server->rep.common.code = cpu_to_be16(USBIP_REP_IMPORT & ~0x8000);
                    if (!strcmp(server->req.import.busid, strrchr(VSF_USBIP_DCD_CFG_PATH, '/') + 1)) {
                        server->rep.common.status = 0;
                        server->rep_state = VSF_USBIP_SERVER_REP_REPLY;
                        __vk_usbip_server_backend_send((uint8_t *)&server->rep.import, sizeof(server->rep.import));
                    } else {
                        server->rep.common.status = 1;
                        server->rep_state = VSF_USBIP_SERVER_REP_DONE;
                        __vk_usbip_server_backend_send((uint8_t *)&server->rep.common, sizeof(server->rep.common));
                    }
                    goto recv_command;
                default:
                    VSF_USB_ASSERT(false);
                    break;
                }
                break;
            case VSF_USBIP_SERVER_REQ_DATA:
                switch (server->command) {
                case USBIP_CMD_SUBMIT:
                    urb = server->cur_urb;
                    if (__vk_usbip_server_recv_iso_desc(server, urb)) {
                        break;
                    }
                    __vk_usbip_server_submit_urb(server, urb);
                    goto recv_command;
                }
                break;
            case VSF_USBIP_SERVER_REQ_ISO:
                switch (server->command) {
                case USBIP_CMD_SUBMIT:
                    urb = server->cur_urb;
                    __vk_usbip_iso_desc_ntoh(urb->iso, urb->iso_num);
                    __vk_usbip_server_submit_urb(server, urb);
                    goto recv_command;
                }
                break;
            }
        }
        break;
    case VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE:
        if (server->is_closing || !server->is_connected) {
            break;
        }
        if (VSF_USBIP_SERVER_REP_DONE == server->rep_state) {
            server->reply = USBIP_CMD_INVALID;
            break;
        }

        switch (server->reply) {
        case USBIP_RET_SUBMIT:
            VSF_USB_ASSERT(VSF_USBIP_SERVER_REP_REPLY == server->rep_state);
            break;
        case USBIP_RET_UNLINK:
            break;
        case USBIP_REP_IMPORT:
            switch (server->rep_state) {
            case VSF_USBIP_SERVER_REP_REPLY:
                goto send_path;
            case VSF_USBIP_SERVER_REP_IMPORT_PATH:
                goto send_busid;
            case VSF_USBIP_SERVER_REP_IMPORT_BUSID:
                goto get_dev_desc;
            default:
                VSF_USB_ASSERT(false);
            }
            break;
        case USBIP_REP_DEVLIST:
            switch (server->rep_state) {
            case VSF_USBIP_SERVER_REP_REPLY:
            send_path:
                memset(&server->rep, 0, 256);
                strcpy((char *)&server->rep, VSF_USBIP_DCD_CFG_PATH);
                server->rep_state = VSF_USBIP_SERVER_REP_DEVLIST_PATH;
                __vk_usbip_server_backend_send((uint8_t *)&server->rep, 256);
                break;
            case VSF_USBIP_SERVER_REP_DEVLIST_PATH:
            send_busid:
                memset(&server->rep, 0, 32);
                strcpy((char *)&server->rep, strrchr(VSF_USBIP_DCD_CFG_PATH, '/') + 1);
                server->rep_state = VSF_USBIP_SERVER_REP_DEVLIST_BUSID;
                __vk_usbip_server_backend_send((uint8_t *)&server->rep, 32);
                break;
            case VSF_USBIP_SERVER_REP_DEVLIST_BUSID:
            get_dev_desc:
                server->rep_state = VSF_USBIP_SERVER_REP_DEVLIST_DEV;
                __vk_usbip_server_get_descriptor(server, USB_DT_DEVICE, 0, USB_DT_DEVICE_SIZE, (uint8_t *)&server->rep);
                break;
            default:
                VSF_USB_ASSERT(false);
            }
            break;
        default:
            VSF_USB_ASSERT(false);
        }
        break;
    case VSF_EVT_MESSAGE: {
            vk_usbip_urb_t *urb = vsf_eda_get_cur_msg();
            VSF_USB_ASSERT(urb != NULL);
            if (server->is_closing) {
                break;
            }

            if (    (server->rep_state != VSF_USBIP_SERVER_REP_DONE)
                &&  (   (USBIP_REP_DEVLIST == server->reply)
                    ||  (USBIP_REP_IMPORT == server->reply))) {
                VSF_USB_ASSERT(0 == urb->rep.status);

                union {
                    void *ptr;
                    struct usb_descriptor_header_t *header;
                    struct usb_device_desc_t *dev;
                    struct usb_config_desc_t *cfg;
                    struct usb_interface_desc_t *ifs;
                } desc;
                desc.ptr = (void *)&server->rep;
                vk_usbip_rep_dev_t *dev = &server->dev;

                vsf_dlist_remove(vk_usbip_urb_t, urb_node, &server->urb_list, urb);

                switch (server->rep_state) {
                case VSF_USBIP_SERVER_REP_DEVLIST_DEV:
                    dev->busnum = 0;
                    dev->devnum = 0;
                    dev->speed = cpu_to_be32(VSF_USBIP_DCD_CFG_SPEED);
                    dev->idVendor = cpu_to_be16(desc.dev->idVendor);
                    dev->idProduct = cpu_to_be16(desc.dev->idProduct);
                    dev->bcdDevice = cpu_to_be16(desc.dev->bcdDevice);
                    dev->bDeviceClass = desc.dev->bDeviceClass;
                    dev->bDeviceSubClass = desc.dev->bDeviceSubClass;
                    dev->bDeviceProtocol = desc.dev->bDeviceProtocol;
                    dev->bNumConfigurations = desc.dev->bNumConfigurations;

                    // get configure descriptor index 0
                    urb->req.transfer_length = USB_DT_CONFIG_SIZE;
                    urb->req.setup.wValue = cpu_to_le16((USB_DT_CONFIG << 8) + 0);
                    urb->req.setup.wLength = cpu_to_le16(urb->req.transfer_length);
                    urb->mem.buffer = (uint8_t *)&server->rep;
                    urb->mem.size = urb->req.transfer_length;

                    server->rep_state = VSF_USBIP_SERVER_REP_DEVLIST_CFG;
                    __vk_usbip_server_submit_urb(server, urb);
                    break;
                case VSF_USBIP_SERVER_REP_DEVLIST_CFG:
                    if (urb->rep.actual_length < desc.cfg->wTotalLength) {
                        VSF_USB_ASSERT(sizeof(server->rep) >= desc.cfg->wTotalLength);
                        // get full configure descriptor index 0
                        urb->req.transfer_length = desc.cfg->wTotalLength;
                        urb->req.setup.wValue = cpu_to_le16((USB_DT_CONFIG << 8) + 0);
                        urb->req.setup.wLength = cpu_to_le16(urb->req.transfer_length);
                        urb->mem.buffer = (uint8_t *)&server->rep;
                        urb->mem.size = urb->req.transfer_length;
                        __vk_usbip_server_submit_urb(server, urb);
                    } else {
                        VSF_USB_ASSERT(urb->rep.actual_length == desc.cfg->wTotalLength);
                        dev->bConfigurationValue = desc.cfg->bConfigurationValue;
                        dev->bNumInterfaces = desc.cfg->bNumInterfaces;
                        VSF_USB_ASSERT(dev->bNumInterfaces <= dimof(dev->ifs));

                        for (uint8_t i = 0; i < dev->bNumInterfaces; i++) {
                            while (desc.header->bDescriptorType != USB_DT_INTERFACE) {
                                desc.header = (struct usb_descriptor_header_t *)((uint8_t *)desc.header + desc.header->bLength);
                            }
                            dev->ifs[i].bInterfaceClass = desc.ifs->bInterfaceClass;
                            dev->ifs[i].bInterfaceSubClass = desc.ifs->bInterfaceSubClass;
                            dev->ifs[i].bInterfaceProtocol = desc.ifs->bInterfaceProtocol;
                            dev->ifs[i].padding = 0;
                            desc.header = (struct usb_descriptor_header_t *)((uint8_t *)desc.header + desc.header->bLength);
                        }

                        vsf_heap_free(urb);
                        server->rep_state = VSF_USBIP_SERVER_REP_DONE;
                        // OP_REP_IMPORT 的设备结构不带 interface 数组, OP_REP_DEVLIST 带。
                        uint_fast32_t dev_size = sizeof(*dev) - sizeof(dev->ifs);
                        if (USBIP_REP_DEVLIST == server->reply) {
                            dev_size += dev->bNumInterfaces * sizeof(dev->ifs[0]);
                        }
                        __vk_usbip_server_backend_send((uint8_t *)dev, dev_size);
                    }
                    break;
                default:
                    VSF_USB_ASSERT(false);
                }
            } else {
                urb->rep.command = cpu_to_be32(USBIP_RET_SUBMIT);
                urb->rep.seqnum = cpu_to_be32(urb->rep.seqnum);
                urb->rep.ep = cpu_to_be32(urb->rep.ep);
                urb->rep.status = cpu_to_be32(urb->rep.status);
                __vk_usbip_iso_desc_fill_rep(urb);
                urb->rep.number_of_packets = cpu_to_be32(urb->iso_num ?
                        (uint32_t)urb->iso_num : (uint32_t)VSF_USBIP_NUMBER_OF_PACKETS_NON_ISO);
                urb->rep.actual_length = cpu_to_be32(urb->rep.actual_length);
                urb->rep.error_count = cpu_to_be32(urb->rep.error_count);
                server->rep_state = VSF_USBIP_SERVER_REP_REPLY;
                vsf_dlist_remove(vk_usbip_urb_t, urb_node, &server->urb_list, urb);
                __vk_usbip_server_backend_send_urb(urb);
                break;
            }
        }
        break;
    default:
        VSF_USB_ASSERT(false);
    }
}

static vsf_err_t __vk_usbip_server_init(vk_usbip_server_t *server, vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)
{
    VSF_UNUSED_PARAM(cfg);
    if (NULL == server->usbd) {
        memset(server, 0, sizeof(*server));
        server->usbd = usbd;
        if ((usbd->param != NULL) && (usbd->param->port != 0)) {
            server->port = usbd->param->port;
        } else {
            server->port = 3240;
        }

        server->teda.fn.evthandler = __vk_usbip_server_evthandler;
#if VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE == ENABLED
        server->teda.on_terminate = NULL;

#endif
        return vsf_teda_init(&server->teda, VSF_USBD_CFG_EDA_PRIORITY);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbip_usbd_init(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)
{
    VSF_USB_ASSERT((usbd != NULL) && (cfg != NULL));

    usbd->is_connected = false;
    usbd->frame_number = 0;
    usbd->callback.evthandler = cfg->evthandler;
    usbd->callback.param = cfg->param;
    // Only a connected peripheral may accept an import from the host.
    __vk_usbip_server.is_device_ready = false;
    return __vk_usbip_server_init(&__vk_usbip_server, usbd, cfg);
}

void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd)
{
    VSF_USB_ASSERT(usbd != NULL);
    vk_usbip_server_t *server = &__vk_usbip_server;

    usbd->is_connected = false;
    usbd->address = 0;
    usbd->callback.evthandler = NULL;
    usbd->callback.param = NULL;
    if (NULL == server->usbd) {
        for (uint_fast8_t i = 0; i < dimof(usbd->ep); i++) {
            __vk_usbip_usbd_ep_snap_free(&usbd->ep[i]);
        }
        memset(usbd->ep, 0, sizeof(usbd->ep));
        return;
    }

    server->is_connected = false;
    server->is_starting = false;
    server->is_device_ready = false;
    server->is_closing = true;
    server->close_by_device = true;
    __vk_usbip_server_backend_device_ready(false);
    __vk_usbip_server_backend_fini();
    (void)vsf_eda_fini(&server->teda.use_as__vsf_eda_t);
    __vk_usbip_server_session_purge(server, usbd);
    server->is_closing = false;
    server->close_by_device = false;
    server->err = VSF_ERR_NONE;
    server->usbd = NULL;
}

void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)
{
    VSF_UNUSED_PARAM(cfg);
    for (uint_fast8_t i = 0; i < dimof(usbd->ep); i++) {
        __vk_usbip_usbd_ep_snap_free(&usbd->ep[i]);
    }
    memset(usbd->ep, 0, sizeof(usbd->ep));
    usbd->address = 0;
#if __VSF_USBIP_DCD_HAS_SESSION_BARRIER == ENABLED
    vk_usbip_server_t *server = &__vk_usbip_server;
    if (server->is_closing) {
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_SESSION_CLOSED);
    } else if (server->is_starting) {
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_SESSION_READY);
    }
#endif
}

void vk_usbip_usbd_connect(vk_usbip_dcd_t *usbd)
{
    if (!usbd->is_connected) {
        usbd->is_connected = true;
        __vk_usbip_server.is_device_ready = true;
        __vk_usbip_server_backend_device_ready(true);
    }
}

void vk_usbip_usbd_disconnect(vk_usbip_dcd_t *usbd)
{
    vk_usbip_server_t *server = &__vk_usbip_server;
    usbd->is_connected = false;
    server->is_device_ready = false;
    __vk_usbip_server_backend_device_ready(false);
    if (!server->close_by_device) {
        server->close_by_device = true;
        vsf_eda_post_evt(&server->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_SESSION_ABORT);
    }
}

void vk_usbip_usbd_wakeup(vk_usbip_dcd_t *usbd, bool set)
{
}

void vk_usbip_usbd_set_address(vk_usbip_dcd_t *usbd, uint_fast8_t addr)
{
    usbd->address = addr;
}

uint_fast8_t vk_usbip_usbd_get_address(vk_usbip_dcd_t *usbd)
{
    return usbd->address;
}

uint_fast16_t vk_usbip_usbd_get_frame_number(vk_usbip_dcd_t *usbd)
{
    return usbd->frame_number;
}

extern uint_fast8_t vk_usbip_usbd_get_mframe_number(vk_usbip_dcd_t *usbd)
{
    return usbd->mframe_number;
}

void vk_usbip_usbd_get_setup(vk_usbip_dcd_t *usbd, uint8_t *buffer)
{
    memcpy(buffer, (uint8_t *)&usbd->setup, sizeof(usbd->setup));
}

void vk_usbip_usbd_status_stage(vk_usbip_dcd_t *usbd, bool is_in)
{
    vk_usbip_dcd_ep_t *dcd_ep = &usbd->ep_in[0];
    vk_usbip_urb_t *urb = NULL;

    vsf_dlist_remove_head(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
    if (NULL == urb) {
        // 该控制传输已被 vk_usbip_usbd_ep_set_stall 完结并回复客户端, 队列里不再有 urb。
        return;
    }

    __vk_usbip_usbd_notify(usbd, USB_ON_STATUS, 0);
    vsf_eda_post_msg(&__vk_usbip_server.teda.use_as__vsf_eda_t, urb);
}

uint_fast8_t vk_usbip_usbd_ep_get_feature(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint_fast8_t feature)
{
    return USB_DC_FEATURE_TRANSFER;
}

vsf_err_t vk_usbip_usbd_ep_add(vk_usbip_dcd_t *usbd, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    dcd_ep->ep = ep;
    dcd_ep->type = type;
    dcd_ep->size = size;
    return VSF_ERR_NONE;
}

uint_fast16_t vk_usbip_usbd_ep_get_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    return dcd_ep->size;
}

vsf_err_t vk_usbip_usbd_ep_set_stall(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    if (!(ep & 0x0F)) {
        vk_usbip_urb_t *urb = __vk_usbip_usbd_peek_urb(dcd_ep);
        if (urb != NULL) {
            urb->rep.status = 1;
            vsf_dlist_remove(vk_usbip_urb_t, urb_node_ep, &dcd_ep->urb_list, urb);
            vsf_eda_post_msg(&__vk_usbip_server.teda.use_as__vsf_eda_t, urb);
        }
    } else {
        dcd_ep->is_stalled = true;
    }
    return VSF_ERR_NONE;
}

bool vk_usbip_usbd_ep_is_stalled(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    return dcd_ep->is_stalled;
}

vsf_err_t vk_usbip_usbd_ep_clear_stall(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    dcd_ep->is_stalled = false;
    return VSF_ERR_NONE;
}

uint_fast32_t vk_usbip_usbd_ep_get_data_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep);
    return dcd_ep->transfer.size - dcd_ep->transfer.mem.size;
}

vsf_err_t vk_usbip_usbd_ep_transaction_read_buffer(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_usbip_usbd_ep_transaction_enable_out(vk_usbip_dcd_t *usbd, uint_fast8_t ep)
{
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_usbip_usbd_ep_transaction_set_data_size(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint_fast16_t size)
{
    return VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_usbip_usbd_ep_transaction_write_buffer(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    return VSF_ERR_NOT_SUPPORT;
}

/* IN 传输提交时把类缓冲区锁进 DCD 私有快照。USB 设备端的契约是提交后到完成事件之前
 * 缓冲区归 DCD 所有, 硬件 DCD 在提交时即锁进 FIFO/DMA; usbip 的复制原本推迟到主机
 * URB 到达, 窗口内类缓冲区被生产端改写会造成旧帧丢失、新帧重复。零长度不锁存。 */
static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size)
{
    if (0 == size) {
        return true;
    }
    if (dcd_ep->snap.size < size) {
        uint8_t *snap = vsf_heap_malloc(size);
        if (NULL == snap) {
            return false;
        }
        if (dcd_ep->snap.buffer != NULL) {
            vsf_heap_free(dcd_ep->snap.buffer);
        }
        dcd_ep->snap.buffer = snap;
        dcd_ep->snap.size = size;
    }
    memcpy(dcd_ep->snap.buffer, buffer, size);
    return true;
}

static void __vk_usbip_usbd_ep_snap_free(vk_usbip_dcd_ep_t *dcd_ep)
{
    if (dcd_ep->snap.buffer != NULL) {
        vsf_heap_free(dcd_ep->snap.buffer);
        dcd_ep->snap.buffer = NULL;
        dcd_ep->snap.size = 0;
    }
}

vsf_err_t vk_usbip_usbd_ep_transfer_recv(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    if (__vk_usbip_server.is_closing) {
        return VSF_ERR_FAIL;
    }
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep | USB_DIR_OUT);
    dcd_ep->transfer.mem.buffer = buffer;
    dcd_ep->transfer.mem.size = size;
    dcd_ep->transfer.size = size;
    dcd_ep->transfer.pending = true;

    __vk_usbip_usbd_transfer_recv(usbd, dcd_ep);
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbip_usbd_ep_transfer_send(vk_usbip_dcd_t *usbd, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    if (__vk_usbip_server.is_closing) {
        return VSF_ERR_FAIL;
    }
    vk_usbip_dcd_ep_t *dcd_ep = __vk_usbip_usbd_get_ep(usbd, ep | USB_DIR_IN);
    if (!__vk_usbip_usbd_ep_snap(dcd_ep, buffer, size)) {
        return VSF_ERR_FAIL;
    }
    dcd_ep->transfer.mem.buffer = (0 == size) ? buffer : dcd_ep->snap.buffer;
    dcd_ep->transfer.mem.size = size;
    dcd_ep->transfer.size = size;
    dcd_ep->transfer.zlp = zlp;
    dcd_ep->transfer.pending = true;

    __vk_usbip_usbd_transfer_send(usbd, dcd_ep);
    return VSF_ERR_NONE;
}

// TODO: call in irq_thread
void vk_usbip_usbd_irq(vk_usbip_dcd_t *usbd)
{

}

#endif
