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

#ifndef __USBD_UNIT_HOST_H__
#define __USBD_UNIT_HOST_H__

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "hal/vsf_hal.h"
#include "kernel/vsf_kernel.h"
#include "service/vsf_service.h"
#include "component/usb/device/vsf_usbd.h"

#define USBD_UNIT_EP_NUM        16
#define USBD_UNIT_MAX_COPY      512

typedef struct usbd_unit_ep_state_t {
    bool            added;
    usb_ep_type_t   type;
    uint16_t        max_size;
    bool            stalled;
    uint32_t        stall_cnt;
    uint32_t        clear_stall_cnt;
    bool            armed;
    uint8_t        *buf;
    uint32_t        size;
    bool            zlp;
    uint32_t        data_size;
    uint32_t        submit_cnt;
    uint8_t         last_copy[USBD_UNIT_MAX_COPY];
} usbd_unit_ep_state_t;

typedef vsf_err_t (*usbd_unit_user_cb_t)(vk_usbd_dev_t *dev, usb_evt_t evt, void *param, void *ctx);

typedef struct usbd_unit_dcd_state_t {
    usb_dc_evthandler_t evthandler;
    void               *param;
    usb_dc_speed_t      speed;
    uint8_t             address;
    bool                connected;
    uint32_t            init_cnt;
    uint32_t            fini_cnt;
    uint32_t            reset_cnt;
    uint32_t            reconfigure_cnt;
    uint32_t            connect_cnt;
    uint32_t            disconnect_cnt;
    uint32_t            wakeup_cnt;
    bool                last_wakeup_set;
    uint32_t            set_address_cnt;
    uint32_t            status_stage_cnt;
    bool                last_status_is_in;
    vsf_err_t           reconfigure_ret;
    uint8_t             ep_add_fail_ep;
    bool                ep_tx_mode[USBD_UNIT_EP_NUM];
    vsf_err_t           ep_tx_write_buffer_ret;
    vsf_err_t           ep_tx_set_data_size_ret;
    vsf_err_t           ep_tx_enable_out_ret;
    vsf_err_t           ep_transfer_send_ret;
    uint8_t             ep_transfer_send_fail_ep;
    vsf_err_t           ep_transfer_recv_ret;
    uint8_t             ep_transfer_recv_fail_ep;
    uint32_t            ep_tx_write_buffer_cnt;
    uint32_t            ep_tx_set_data_size_cnt;
    uint32_t            ep_tx_enable_out_cnt;
    struct usb_ctrlrequest_t setup_req;
    usbd_unit_ep_state_t in_ep[USBD_UNIT_EP_NUM];
    usbd_unit_ep_state_t out_ep[USBD_UNIT_EP_NUM];

    uint32_t            evt_init_cnt;
    uint32_t            evt_fini_cnt;
    uint32_t            evt_reset_cnt;
    uint32_t            evt_detach_cnt;
    uint32_t            evt_suspend_cnt;
    uint32_t            evt_resume_cnt;
    uint32_t            evt_configured_cnt;
    uint32_t            evt_cfg_cleared_cnt;
    uint32_t            evt_status_query_cnt;
    usbd_unit_user_cb_t user_cb;
    void               *user_ctx;
} usbd_unit_dcd_state_t;

extern const i_usb_dc_t usbd_unit_mock_dcd;
extern usbd_unit_dcd_state_t g_usbd_dcd;

void usbd_unit_host_boot(void);
void usbd_unit_host_pump(void);
void usbd_unit_host_advance_ms(uint32_t ms);

void usbd_unit_mock_reset(void);
void usbd_unit_mock_set_user_cb(usbd_unit_user_cb_t cb, void *ctx);

void usbd_unit_send_reset(void);
void usbd_unit_send_detach(void);
void usbd_unit_send_suspend(void);
void usbd_unit_send_resume(void);
void usbd_unit_send_setup(const struct usb_ctrlrequest_t *req);
void usbd_unit_send_ep_out(uint8_t ep, const uint8_t *data, uint32_t len);
void usbd_unit_send_ep_in_done(uint8_t ep);
void usbd_unit_send_status(void);

vsf_err_t usbd_unit_ctrl_in(const struct usb_ctrlrequest_t *req,
                            uint8_t *out_buf, uint32_t out_cap, uint32_t *out_len);
vsf_err_t usbd_unit_ctrl_out(const struct usb_ctrlrequest_t *req,
                             const uint8_t *in_data, uint32_t in_len);

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            fflush(stderr);                                                     \
            _Exit(1);                                                           \
        }                                                                       \
    } while (0)

#endif
