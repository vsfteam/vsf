/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_EDA_CLASS_INHERIT__

#include "./usbh_usbip_wire.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VSF_EVT_USBIP_HCD_READY (VSF_EVT_USER + 1)

#define RH_PS_CCS   0x00000001u
#define RH_PS_PES   0x00000002u
#define RH_PS_PSS   0x00000004u
#define RH_PS_POCI  0x00000008u
#define RH_PS_PRS   0x00000010u
#define RH_PS_PPS   0x00000100u
#define RH_PS_LSDA  0x00000200u
#define RH_PS_HSDA  0x00000400u
#define RH_PS_CSC   0x00010000u
#define RH_PS_PESC  0x00020000u
#define RH_PS_PSSC  0x00040000u
#define RH_PS_OCIC  0x00080000u
#define RH_PS_PRSC  0x00100000u

typedef struct usbip_hcd_urb_priv_t {
    vsf_dlist_node_t node;
    uint32_t seqnum;
    uint32_t devid;
    int16_t ret_status;
    uint32_t ret_actual_length;
    bool in_flight;
    bool in_done;
    bool to_free;
} usbip_hcd_urb_priv_t;

typedef struct usbip_hcd_dev_slot_t {
    bool in_use;
    bool is_rh;
    uint32_t devid;
} usbip_hcd_dev_slot_t;

typedef struct usbip_hcd_priv_t {
    vk_usbh_hcd_t *hcd;
    vsf_eda_t *init_eda;
    vsf_teda_t teda;
    vsf_arch_irq_thread_t rx_thread;
    usbip_sock_t sock;
#ifdef __WIN__
    CRITICAL_SECTION sock_lock;
    CRITICAL_SECTION list_lock;
#else
    pthread_mutex_t sock_lock;
    pthread_mutex_t list_lock;
#endif
    vsf_dlist_t inflight_list;
    vsf_dlist_t done_list;
    usbip_hcd_dev_slot_t rh_slot;
    usbip_hcd_dev_slot_t slots[4];
    bool rh_allocated;
    uint32_t base_devid;
    uint32_t next_seqnum;
    uint32_t rh_port_status;
    enum usb_device_speed_t pending_attach_speed;
    bool rh_pending_attach;
    bool connected;
    volatile bool shutting_down;
    volatile bool rx_exited;
    uint32_t submit_count;
    uint32_t complete_count;
} usbip_hcd_priv_t;

static void __lock_sock(usbip_hcd_priv_t *p)
{
#ifdef __WIN__
    EnterCriticalSection(&p->sock_lock);
#else
    pthread_mutex_lock(&p->sock_lock);
#endif
}

static void __unlock_sock(usbip_hcd_priv_t *p)
{
#ifdef __WIN__
    LeaveCriticalSection(&p->sock_lock);
#else
    pthread_mutex_unlock(&p->sock_lock);
#endif
}

static void __lock_list(usbip_hcd_priv_t *p)
{
#ifdef __WIN__
    EnterCriticalSection(&p->list_lock);
#else
    pthread_mutex_lock(&p->list_lock);
#endif
}

static void __unlock_list(usbip_hcd_priv_t *p)
{
#ifdef __WIN__
    LeaveCriticalSection(&p->list_lock);
#else
    pthread_mutex_unlock(&p->list_lock);
#endif
}

static void __complete_or_free_urb(vk_usbh_hcd_urb_t *urb, usbip_hcd_urb_priv_t *hurb)
{
    if (hurb->to_free) {
        if (urb->transfer_flags & __URB_NEED_FREE) {
            vk_usbh_hcd_urb_free_buffer(urb);
            free(urb);
        } else {
            urb->status = URB_CANCELED;
            urb->actual_length = 0u;
            vk_usbh_hcd_urb_complete(urb);
        }
        return;
    }
    urb->status = hurb->ret_status;
    urb->actual_length = hurb->ret_actual_length;
    vk_usbh_hcd_urb_complete(urb);
}

static usbip_hcd_urb_priv_t *__take_inflight_by_seq(usbip_hcd_priv_t *priv, uint32_t seq)
{
    usbip_hcd_urb_priv_t *found = NULL;
    __vsf_dlist_foreach_unsafe(usbip_hcd_urb_priv_t, node, &priv->inflight_list) {
        if (_->seqnum == seq) {
            found = _;
            vsf_dlist_remove(usbip_hcd_urb_priv_t, node, &priv->inflight_list, found);
            found->in_flight = false;
            break;
        }
    }
    return found;
}

static void __push_done_and_notify(usbip_hcd_priv_t *priv, usbip_hcd_urb_priv_t *hurb,
                                   bool from_irq)
{
    __lock_list(priv);
    bool need_notify = vsf_dlist_is_empty(&priv->done_list);
    hurb->in_done = true;
    vsf_dlist_add_to_tail(usbip_hcd_urb_priv_t, node, &priv->done_list, hurb);
    __unlock_list(priv);

    if (need_notify) {
        if (from_irq) {
            __vsf_arch_irq_start(&priv->rx_thread);
                vsf_eda_post_evt(&priv->teda.use_as__vsf_eda_t, VSF_EVT_USER);
            __vsf_arch_irq_end(&priv->rx_thread, false);
        } else {
            vsf_eda_post_evt(&priv->teda.use_as__vsf_eda_t, VSF_EVT_USER);
        }
    }
}

static void __retire_all_inflight_on_disconnect(usbip_hcd_priv_t *priv)
{
    bool need_notify = false;
    __lock_list(priv);
    priv->rh_port_status &= ~(RH_PS_CCS | RH_PS_PES);
    priv->rh_port_status |= RH_PS_CSC;
    while (!vsf_dlist_is_empty(&priv->inflight_list)) {
        usbip_hcd_urb_priv_t *hurb = NULL;
        vsf_dlist_remove_head(usbip_hcd_urb_priv_t, node, &priv->inflight_list, hurb);
        hurb->in_flight = false;
        hurb->ret_status = URB_FAIL;
        hurb->ret_actual_length = 0u;
        if (vsf_dlist_is_empty(&priv->done_list)) {
            need_notify = true;
        }
        hurb->in_done = true;
        vsf_dlist_add_to_tail(usbip_hcd_urb_priv_t, node, &priv->done_list, hurb);
    }
    __unlock_list(priv);

    if (need_notify && !priv->shutting_down) {
        __vsf_arch_irq_start(&priv->rx_thread);
            vsf_eda_post_evt(&priv->teda.use_as__vsf_eda_t, VSF_EVT_USER);
        __vsf_arch_irq_end(&priv->rx_thread, false);
    }
}

static bool __handle_ret_submit(usbip_hcd_priv_t *priv, usbip_sock_t sock, const uint8_t hdr[48])
{
    uint32_t seq = usbh_usbip_get_be32(&hdr[4]);
    uint32_t raw_st = usbh_usbip_get_be32(&hdr[20]);
    int32_t st = (raw_st >= 0x80000000u) ? -(int32_t)(0xFFFFFFFFu - raw_st + 1u) : (int32_t)raw_st;
    uint32_t actual_len = usbh_usbip_get_be32(&hdr[24]);
    uint32_t dir = usbh_usbip_get_be32(&hdr[12]);

    __lock_list(priv);
    usbip_hcd_urb_priv_t *hurb = __take_inflight_by_seq(priv, seq);
    if ((hurb != NULL) && (st == -19) && (hurb->devid == priv->base_devid)) {
        priv->rh_port_status &= ~(RH_PS_CCS | RH_PS_PES);
        priv->rh_port_status |= RH_PS_CSC;
    }
    __unlock_list(priv);

    if (hurb == NULL) {
        return ((dir == 1u) && (actual_len > 0u)) ? usbh_usbip_wire_drain(sock, actual_len) : true;
    }

    vk_usbh_hcd_urb_t *urb = vsf_container_of(hurb, vk_usbh_hcd_urb_t, priv);
    uint32_t copied = 0u;
    if ((dir == 1u) && (actual_len > 0u)) {
        uint32_t cap = (urb->buffer != NULL) ? urb->transfer_length : 0u;
        copied = (actual_len <= cap) ? actual_len : cap;
        if ((copied > 0u) && !usbh_usbip_wire_recv_all(sock, (uint8_t *)urb->buffer, copied)) {
            return false;
        }
        if ((actual_len > copied) && !usbh_usbip_wire_drain(sock, actual_len - copied)) {
            return false;
        }
    }

    hurb->ret_status = (st == 0) ? URB_OK : ((st == -110) ? URB_TIMEOUT : URB_FAIL);
    hurb->ret_actual_length = (dir == 1u) ? copied : actual_len;
    __push_done_and_notify(priv, hurb, true);
    return true;
}

static void __usbh_usbip_rx_thread(void *arg)
{
    vsf_arch_irq_thread_t *irq_thread = (vsf_arch_irq_thread_t *)arg;
    usbip_hcd_priv_t *priv = vsf_container_of(irq_thread, usbip_hcd_priv_t, rx_thread);
    vk_usbh_usbip_hcd_param_t *param = (vk_usbh_usbip_hcd_param_t *)priv->hcd->param;

    __vsf_arch_irq_set_background(irq_thread);

    bool ok = usbh_usbip_wire_handshake(param->host, param->port, &priv->sock,
                                        &priv->base_devid, &priv->pending_attach_speed);
    if (ok) {
        priv->rh_pending_attach = true;
        priv->connected = true;
    }
    __vsf_arch_irq_start(irq_thread);
        vsf_eda_post_evt(priv->init_eda, ok ? VSF_EVT_USBIP_HCD_READY : VSF_EVT_USER);
    __vsf_arch_irq_end(irq_thread, false);

    while (ok && !priv->shutting_down) {
        uint8_t hdr[48] = {0};
        if (!usbh_usbip_wire_recv_all(priv->sock, hdr, sizeof(hdr))) {
            break;
        }
        uint32_t cmd = usbh_usbip_get_be32(&hdr[0]);
        if (cmd == USBH_USBIP_RET_SUBMIT) {
            if (!__handle_ret_submit(priv, priv->sock, hdr)) {
                break;
            }
        } else if (cmd == USBH_USBIP_RET_UNLINK) {
            uint32_t seq = usbh_usbip_get_be32(&hdr[4]);
            __lock_list(priv);
            usbip_hcd_urb_priv_t *hurb = __take_inflight_by_seq(priv, seq);
            __unlock_list(priv);
            if (hurb != NULL) {
                hurb->ret_status = URB_CANCELED;
                hurb->ret_actual_length = 0u;
                __push_done_and_notify(priv, hurb, true);
            }
        } else {
            break;
        }
    }

    __retire_all_inflight_on_disconnect(priv);
    priv->rx_exited = true;
    __vsf_arch_irq_fini(irq_thread);
}

static void __usbh_usbip_hcd_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    usbip_hcd_priv_t *priv = vsf_container_of(eda, usbip_hcd_priv_t, teda);
    if (evt != VSF_EVT_USER) {
        return;
    }

    while (!priv->shutting_down) {
        __lock_list(priv);
        usbip_hcd_urb_priv_t *hurb = NULL;
        vsf_dlist_remove_head(usbip_hcd_urb_priv_t, node, &priv->done_list, hurb);
        if (hurb != NULL) {
            hurb->in_done = false;
        }
        __unlock_list(priv);
        if (hurb == NULL) {
            break;
        }
        priv->complete_count++;
        vk_usbh_hcd_urb_t *urb = vsf_container_of(hurb, vk_usbh_hcd_urb_t, priv);
        __complete_or_free_urb(urb, hurb);
    }
}

static vsf_err_t __usbip_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    vk_usbh_usbip_hcd_param_t *param = (vk_usbh_usbip_hcd_param_t *)hcd->param;
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;

    switch (evt) {
    case VSF_EVT_INIT:
        hcd->rh_speed = USB_SPEED_FULL;
        priv = (usbip_hcd_priv_t *)calloc(1u, sizeof(*priv));
        VSF_USB_ASSERT(priv != NULL);
        hcd->priv = priv;
        priv->hcd = hcd;
        priv->init_eda = eda;
        priv->sock = USBIP_INVALID_SOCK;
        vsf_dlist_init(&priv->inflight_list);
        vsf_dlist_init(&priv->done_list);
#ifdef __WIN__
        InitializeCriticalSection(&priv->sock_lock);
        InitializeCriticalSection(&priv->list_lock);
#else
        pthread_mutex_init(&priv->sock_lock, NULL);
        pthread_mutex_init(&priv->list_lock, NULL);
#endif
        priv->teda.fn.evthandler = __usbh_usbip_hcd_evthandler;
        vsf_teda_init(&priv->teda);
        __vsf_arch_irq_init(&priv->rx_thread, "usbh_usbip_rx", __usbh_usbip_rx_thread, param->priority);
        break;
    case VSF_EVT_USBIP_HCD_READY:
        return VSF_ERR_NONE;
    case VSF_EVT_USER:
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NOT_READY;
}

static vsf_err_t __usbip_hcd_fini(vk_usbh_hcd_t *hcd)
{
    usbh_usbip_hcd_shutdown(hcd);
    return VSF_ERR_NONE;
}

static vsf_err_t __usbip_hcd_suspend(vk_usbh_hcd_t *hcd) { (void)hcd; return VSF_ERR_NONE; }
static vsf_err_t __usbip_hcd_resume(vk_usbh_hcd_t *hcd) { (void)hcd; return VSF_ERR_NONE; }
static uint_fast16_t __usbip_hcd_get_frame(vk_usbh_hcd_t *hcd) { (void)hcd; return 1u; }

static vsf_err_t __usbip_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    if (!priv->rh_allocated) {
        priv->rh_allocated = true;
        priv->rh_slot.in_use = true;
        priv->rh_slot.is_rh = true;
        priv->rh_slot.devid = 0u;
        dev->dev_priv = &priv->rh_slot;
        return VSF_ERR_NONE;
    }
    for (uint32_t i = 0u; i < dimof(priv->slots); i++) {
        if (!priv->slots[i].in_use) {
            priv->slots[i].in_use = true;
            priv->slots[i].is_rh = false;
            priv->slots[i].devid = priv->base_devid + i;
            dev->dev_priv = &priv->slots[i];
            return VSF_ERR_NONE;
        }
    }
    return VSF_ERR_NOT_ENOUGH_RESOURCES;
}

static void __usbip_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    usbip_hcd_dev_slot_t *slot = (usbip_hcd_dev_slot_t *)dev->dev_priv;
    if (slot != NULL) {
        slot->in_use = false;
    }
    dev->dev_priv = NULL;
}

static vk_usbh_hcd_urb_t *__usbip_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    size_t sz = sizeof(vk_usbh_hcd_urb_t) + sizeof(usbip_hcd_urb_priv_t);
    vk_usbh_hcd_urb_t *urb = (vk_usbh_hcd_urb_t *)calloc(1u, sz);
    if (urb != NULL) {
        usbip_hcd_urb_priv_t *hurb = (usbip_hcd_urb_priv_t *)urb->priv;
        vsf_dlist_init_node(usbip_hcd_urb_priv_t, node, hurb);
    }
    return urb;
}

static void __usbip_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    usbip_hcd_urb_priv_t *hurb = (usbip_hcd_urb_priv_t *)urb->priv;

    __lock_list(priv);
    hurb->to_free = true;
    bool active = hurb->in_flight || hurb->in_done;
    uint32_t target_seq = hurb->seqnum;
    uint32_t devid = hurb->devid;
    bool in_flight = hurb->in_flight;
    __unlock_list(priv);

    if (!active) {
        __complete_or_free_urb(urb, hurb);
        return;
    }
    if (in_flight && (priv->sock != USBIP_INVALID_SOCK) && !priv->shutting_down) {
        uint8_t cmd[48] = {0};
        usbh_usbip_put_be32(&cmd[0], USBH_USBIP_CMD_UNLINK);
        usbh_usbip_put_be32(&cmd[4], target_seq);
        usbh_usbip_put_be32(&cmd[8], devid);
        usbh_usbip_put_be32(&cmd[20], target_seq);
        __lock_sock(priv);
        (void)usbh_usbip_wire_send_all(priv->sock, cmd, sizeof(cmd));
        __unlock_sock(priv);
    }
}

static vsf_err_t __usbip_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    usbip_hcd_urb_priv_t *hurb = (usbip_hcd_urb_priv_t *)urb->priv;
    usbip_hcd_dev_slot_t *slot = (urb->dev_hcd != NULL) ? (usbip_hcd_dev_slot_t *)urb->dev_hcd->dev_priv : NULL;
    if ((priv == NULL) || (slot == NULL) || (priv->sock == USBIP_INVALID_SOCK) || priv->shutting_down) {
        return VSF_ERR_FAIL;
    }

    uint32_t dir = urb->pipe.dir_in1out0 ? 1u : 0u;
    uint32_t ep = urb->pipe.endpoint;
    uint32_t len = urb->transfer_length;

    __lock_list(priv);
    uint32_t seq = ++priv->next_seqnum;
    hurb->seqnum = seq;
    hurb->devid = slot->devid;
    hurb->to_free = false;
    hurb->in_flight = true;
    hurb->in_done = false;
    vsf_dlist_add_to_tail(usbip_hcd_urb_priv_t, node, &priv->inflight_list, hurb);
    priv->submit_count++;
    __unlock_list(priv);

    uint8_t cmd[48] = {0};
    usbh_usbip_put_be32(&cmd[0], USBH_USBIP_CMD_SUBMIT);
    usbh_usbip_put_be32(&cmd[4], seq);
    usbh_usbip_put_be32(&cmd[8], slot->devid);
    usbh_usbip_put_be32(&cmd[12], dir);
    usbh_usbip_put_be32(&cmd[16], ep);
    usbh_usbip_put_be32(&cmd[20], urb->transfer_flags);
    usbh_usbip_put_be32(&cmd[24], len);
    usbh_usbip_put_be32(&cmd[32], 0xFFFFFFFFu);
    usbh_usbip_put_be32(&cmd[36], urb->interval);
    if (urb->pipe.type == USB_ENDPOINT_XFER_CONTROL) {
        cmd[40] = urb->setup_packet.bRequestType;
        cmd[41] = urb->setup_packet.bRequest;
        cmd[42] = (uint8_t)(urb->setup_packet.wValue & 0xFFu);
        cmd[43] = (uint8_t)((urb->setup_packet.wValue >> 8) & 0xFFu);
        cmd[44] = (uint8_t)(urb->setup_packet.wIndex & 0xFFu);
        cmd[45] = (uint8_t)((urb->setup_packet.wIndex >> 8) & 0xFFu);
        cmd[46] = (uint8_t)(urb->setup_packet.wLength & 0xFFu);
        cmd[47] = (uint8_t)((urb->setup_packet.wLength >> 8) & 0xFFu);
    }

    __lock_sock(priv);
    bool ok = usbh_usbip_wire_send_all(priv->sock, cmd, sizeof(cmd));
    if (ok && (dir == 0u) && (len > 0u) && (urb->buffer != NULL)) {
        ok = usbh_usbip_wire_send_all(priv->sock, (const uint8_t *)urb->buffer, len);
    }
    __unlock_sock(priv);

    if (!ok) {
        __lock_list(priv);
        (void)__take_inflight_by_seq(priv, seq);
        __unlock_list(priv);
        hurb->ret_status = URB_FAIL;
        hurb->ret_actual_length = 0u;
        __push_done_and_notify(priv, hurb, false);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __usbip_hcd_relink_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    return __usbip_hcd_submit_urb(hcd, urb);
}

static void __rh_apply_attach(usbip_hcd_priv_t *priv)
{
    priv->rh_port_status &= ~(RH_PS_LSDA | RH_PS_HSDA);
    if (priv->pending_attach_speed == USB_SPEED_LOW) {
        priv->rh_port_status |= RH_PS_LSDA;
    } else if (priv->pending_attach_speed == USB_SPEED_HIGH) {
        priv->rh_port_status |= RH_PS_HSDA;
    }
    priv->rh_port_status |= RH_PS_CCS | RH_PS_CSC;
    priv->rh_pending_attach = false;
}

static int __usbip_hcd_rh_control(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    struct usb_ctrlrequest_t *req = &urb->setup_packet;
    uint16_t t_req = (uint16_t)((req->bRequestType << 8) | req->bRequest);
    uint8_t data[16] = {0};
    int len = 0;

    __lock_list(priv);
    switch (t_req) {
    case 0xA000u:
        len = 4;
        break;
    case 0xA300u: {
        uint32_t ps = priv->rh_port_status;
        data[0] = (uint8_t)(ps & 0xFFu);
        data[1] = (uint8_t)((ps >> 8) & 0xFFu);
        data[2] = (uint8_t)((ps >> 16) & 0xFFu);
        data[3] = (uint8_t)((ps >> 24) & 0xFFu);
        len = 4;
        break;
    }
    case 0x2303u:
        if (req->wValue == 8u) {
            priv->rh_port_status |= RH_PS_PPS;
            if (priv->rh_pending_attach) {
                __rh_apply_attach(priv);
            }
        } else if ((req->wValue == 4u) && (priv->rh_port_status & RH_PS_CCS)) {
            priv->rh_port_status &= ~RH_PS_PRS;
            priv->rh_port_status |= RH_PS_PES | RH_PS_PRSC;
        }
        break;
    case 0x2301u:
        switch (req->wValue) {
        case 1u:  priv->rh_port_status &= ~RH_PS_PES;  break;
        case 16u: priv->rh_port_status &= ~RH_PS_CSC;  break;
        case 17u: priv->rh_port_status &= ~RH_PS_PESC; break;
        case 18u: priv->rh_port_status &= ~RH_PS_PSSC; break;
        case 19u: priv->rh_port_status &= ~RH_PS_OCIC; break;
        case 20u: priv->rh_port_status &= ~RH_PS_PRSC; break;
        default: break;
        }
        break;
    case 0xA006u:
        data[0] = 9u;
        data[1] = 0x29u;
        data[2] = 1u;
        data[5] = 1u;
        data[8] = 0xFFu;
        len = (req->wLength < 9u) ? (int)req->wLength : 9;
        break;
    default:
        __unlock_list(priv);
        return -1;
    }
    __unlock_list(priv);

    if ((len > 0) && (urb->buffer != NULL)) {
        uint32_t copy_n = ((uint32_t)len <= urb->transfer_length) ? (uint32_t)len : urb->transfer_length;
        memcpy(urb->buffer, data, copy_n);
        urb->actual_length = copy_n;
        return (int)copy_n;
    }
    return len;
}

void usbh_usbip_hcd_rh_detach(vk_usbh_hcd_t *hcd)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    if (priv == NULL) {
        return;
    }
    __lock_list(priv);
    priv->rh_port_status &= ~(RH_PS_CCS | RH_PS_PES);
    priv->rh_port_status |= RH_PS_CSC;
    __unlock_list(priv);
}

void usbh_usbip_hcd_rh_attach(vk_usbh_hcd_t *hcd, enum usb_device_speed_t speed)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    if (priv == NULL) {
        return;
    }
    __lock_list(priv);
    priv->pending_attach_speed = speed;
    if (priv->rh_port_status & RH_PS_PPS) {
        __rh_apply_attach(priv);
    } else {
        priv->rh_pending_attach = true;
    }
    __unlock_list(priv);
}

void usbh_usbip_hcd_shutdown(vk_usbh_hcd_t *hcd)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    if (priv == NULL) {
        return;
    }
    priv->shutting_down = true;
    __lock_sock(priv);
    usbip_sock_t s = priv->sock;
    priv->sock = USBIP_INVALID_SOCK;
    __unlock_sock(priv);
    usbh_usbip_wire_close(s);

    for (uint32_t i = 0u; (i < 500u) && !priv->rx_exited; i++) {
#ifdef __WIN__
        Sleep(2u);
#else
        usleep(2000u);
#endif
    }
    __lock_list(priv);
    while (!vsf_dlist_is_empty(&priv->inflight_list)) {
        usbip_hcd_urb_priv_t *hurb = NULL;
        vsf_dlist_remove_head(usbip_hcd_urb_priv_t, node, &priv->inflight_list, hurb);
        vk_usbh_hcd_urb_t *urb = vsf_container_of(hurb, vk_usbh_hcd_urb_t, priv);
        if (hurb->to_free || (urb->transfer_flags & __URB_NEED_FREE)) {
            vk_usbh_hcd_urb_free_buffer(urb);
            free(urb);
        }
    }
    while (!vsf_dlist_is_empty(&priv->done_list)) {
        usbip_hcd_urb_priv_t *hurb = NULL;
        vsf_dlist_remove_head(usbip_hcd_urb_priv_t, node, &priv->done_list, hurb);
        vk_usbh_hcd_urb_t *urb = vsf_container_of(hurb, vk_usbh_hcd_urb_t, priv);
        if (hurb->to_free || (urb->transfer_flags & __URB_NEED_FREE)) {
            vk_usbh_hcd_urb_free_buffer(urb);
            free(urb);
        }
    }
    __unlock_list(priv);
    vsf_eda_fini(&priv->teda.use_as__vsf_eda_t);
#ifdef __WIN__
    DeleteCriticalSection(&priv->sock_lock);
    DeleteCriticalSection(&priv->list_lock);
#else
    pthread_mutex_destroy(&priv->sock_lock);
    pthread_mutex_destroy(&priv->list_lock);
#endif
    free(priv);
    hcd->priv = NULL;
}

uint32_t usbh_usbip_hcd_get_submit_count(vk_usbh_hcd_t *hcd)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    return priv ? priv->submit_count : 0u;
}

uint32_t usbh_usbip_hcd_get_complete_count(vk_usbh_hcd_t *hcd)
{
    usbip_hcd_priv_t *priv = (usbip_hcd_priv_t *)hcd->priv;
    return priv ? priv->complete_count : 0u;
}

const vk_usbh_hcd_drv_t vk_usbh_usbip_hcd_drv = {
    .init_evthandler  = __usbip_hcd_init_evthandler,
    .fini             = __usbip_hcd_fini,
    .suspend          = __usbip_hcd_suspend,
    .resume           = __usbip_hcd_resume,
    .get_frame_number = __usbip_hcd_get_frame,
    .alloc_device     = __usbip_hcd_alloc_device,
    .free_device      = __usbip_hcd_free_device,
    .alloc_urb        = __usbip_hcd_alloc_urb,
    .free_urb         = __usbip_hcd_free_urb,
    .submit_urb       = __usbip_hcd_submit_urb,
    .relink_urb       = __usbip_hcd_relink_urb,
    .rh_control       = __usbip_hcd_rh_control,
};
