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

/*============================ INCLUDES ======================================*/

#include "usbip_e2e_harness.h"

#include <stdio.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define __USBIP_E2E_ERR(...)                   \
    do {                                       \
        fprintf(stderr, "USBIP-E2E FAIL: ");   \
        fprintf(stderr, __VA_ARGS__);          \
        fprintf(stderr, "\n");                 \
        fflush(stderr);                        \
    } while (0)

/*============================ IMPLEMENTATION ================================*/

bool usbip_e2e_devlist(usbip_e2e_t *e2e, usbip_e2e_devlist_info_t *info)
{
    if ((e2e == NULL) || (e2e->sock == USBIP_E2E_INVALID_SOCK) || (info == NULL)) {
        return false;
    }

    uint8_t req[8] = {0};
    usbip_e2e_put_be16(&req[0], USBIP_E2E_USBIP_VERSION);
    usbip_e2e_put_be16(&req[2], USBIP_E2E_OP_REQ_DEVLIST);
    usbip_e2e_put_be32(&req[4], 0u);
    if (!usbip_e2e_send_all(e2e->sock, req, sizeof(req))) {
        __USBIP_E2E_ERR("send OP_REQ_DEVLIST failed");
        return false;
    }

    uint8_t hdr[12] = {0};
    if (!usbip_e2e_recv_all(e2e->sock, hdr, sizeof(hdr))) {
        __USBIP_E2E_ERR("recv OP_REP_DEVLIST header failed");
        return false;
    }
    if ((usbip_e2e_get_be16(&hdr[0]) != USBIP_E2E_USBIP_VERSION) ||
        (usbip_e2e_get_be16(&hdr[2]) != USBIP_E2E_OP_REP_DEVLIST) || (usbip_e2e_get_be32(&hdr[4]) != 0u)) {
        __USBIP_E2E_ERR("bad OP_REP_DEVLIST header");
        return false;
    }

    memset(info, 0, sizeof(*info));
    info->num_devices = usbip_e2e_get_be32(&hdr[8]);
    if (info->num_devices < 1u) {
        __USBIP_E2E_ERR("devlist num_devices=%u", info->num_devices);
        return false;
    }

    uint8_t dev[312] = {0};
    if (!usbip_e2e_recv_all(e2e->sock, dev, sizeof(dev))) {
        __USBIP_E2E_ERR("recv devlist device failed");
        return false;
    }
    memcpy(info->busid, &dev[256], 32u);
    info->busid[31] = '\0';
    info->speed = usbip_e2e_get_be32(&dev[296]);
    info->vid = usbip_e2e_get_be16(&dev[300]);
    info->pid = usbip_e2e_get_be16(&dev[302]);
    info->num_configs = dev[310];
    info->num_ifs = dev[311];

    for (uint8_t i = 0u; i < info->num_ifs; i++) {
        uint8_t if_entry[4] = {0};
        if (!usbip_e2e_recv_all(e2e->sock, if_entry, sizeof(if_entry))) {
            __USBIP_E2E_ERR("recv devlist interface %u failed", i);
            return false;
        }
        if (i < 8u) {
            info->if_class[i] = if_entry[0];
            info->if_subclass[i] = if_entry[1];
            info->if_proto[i] = if_entry[2];
        }
    }
    return true;
}

bool usbip_e2e_import(usbip_e2e_t *e2e, const char *busid, usbip_e2e_import_info_t *info)
{
    if ((e2e == NULL) || (e2e->sock == USBIP_E2E_INVALID_SOCK) || (busid == NULL)) {
        return false;
    }

    uint8_t req[40];
    memset(req, 0, sizeof(req));
    usbip_e2e_put_be16(&req[0], USBIP_E2E_USBIP_VERSION);
    usbip_e2e_put_be16(&req[2], USBIP_E2E_OP_REQ_IMPORT);
    usbip_e2e_put_be32(&req[4], 0u);
    strncpy((char *)&req[8], busid, 31u);
    if (!usbip_e2e_send_all(e2e->sock, req, sizeof(req))) {
        __USBIP_E2E_ERR("send OP_REQ_IMPORT failed");
        return false;
    }

    uint8_t hdr[8] = {0};
    if (!usbip_e2e_recv_all(e2e->sock, hdr, sizeof(hdr))) {
        __USBIP_E2E_ERR("recv OP_REP_IMPORT header failed");
        return false;
    }
    if ((usbip_e2e_get_be16(&hdr[0]) != USBIP_E2E_USBIP_VERSION) ||
        (usbip_e2e_get_be16(&hdr[2]) != USBIP_E2E_OP_REP_IMPORT) || (usbip_e2e_get_be32(&hdr[4]) != 0u)) {
        __USBIP_E2E_ERR("bad OP_REP_IMPORT header");
        return false;
    }

    uint8_t dev[312] = {0};
    if (!usbip_e2e_recv_all(e2e->sock, dev, sizeof(dev))) {
        __USBIP_E2E_ERR("recv OP_REP_IMPORT device failed");
        return false;
    }
    uint32_t busnum = usbip_e2e_get_be32(&dev[288]);
    uint32_t devnum = usbip_e2e_get_be32(&dev[292]);
    e2e->devid = (busnum << 16) | (devnum & 0xFFFFu);
    if (info != NULL) {
        info->devid = e2e->devid;
        info->vid = usbip_e2e_get_be16(&dev[300]);
        info->pid = usbip_e2e_get_be16(&dev[302]);
    }
    return true;
}

static bool __usbip_e2e_submit_common(usbip_e2e_t *e2e, uint32_t ep, uint32_t dir, uint32_t len,
                                      const uint8_t *out_data, const uint8_t setup[8], uint32_t num_pkts,
                                      usbip_e2e_iso_pkt_t *pkts, usbip_e2e_urb_rep_t *rep)
{
    if ((e2e == NULL) || (e2e->sock == USBIP_E2E_INVALID_SOCK) || (rep == NULL)) {
        return false;
    }

    uint32_t seq = ++e2e->next_usbip_seq;
    uint8_t hdr[48];
    memset(hdr, 0, sizeof(hdr));
    usbip_e2e_put_be32(&hdr[0], USBIP_E2E_CMD_SUBMIT);
    usbip_e2e_put_be32(&hdr[4], seq);
    usbip_e2e_put_be32(&hdr[8], e2e->devid);
    usbip_e2e_put_be32(&hdr[12], dir);
    usbip_e2e_put_be32(&hdr[16], ep);
    usbip_e2e_put_be32(&hdr[24], len);
    usbip_e2e_put_be32(&hdr[32], num_pkts);
    if (num_pkts != USBIP_E2E_NON_ISO_PACKETS) {
        usbip_e2e_put_be32(&hdr[36], 1u);
    }
    if (setup != NULL) {
        memcpy(&hdr[40], setup, 8u);
    }

    if (!usbip_e2e_send_all(e2e->sock, hdr, sizeof(hdr))) {
        __USBIP_E2E_ERR("send CMD_SUBMIT hdr failed ep=%u", ep);
        return false;
    }
    if ((dir == USBIP_E2E_DIR_OUT) && (len > 0u) && (out_data != NULL)) {
        if (!usbip_e2e_send_all(e2e->sock, out_data, len)) {
            __USBIP_E2E_ERR("send CMD_SUBMIT out failed ep=%u", ep);
            return false;
        }
    }
    if ((num_pkts != USBIP_E2E_NON_ISO_PACKETS) && (num_pkts > 0u) && (pkts != NULL)) {
        uint8_t iso_wire[USBIP_E2E_MAX_ISO_PKTS * 16u] = {0};
        if (num_pkts > USBIP_E2E_MAX_ISO_PKTS) {
            return false;
        }
        for (uint32_t i = 0u; i < num_pkts; i++) {
            uint8_t *p = &iso_wire[i * 16u];
            usbip_e2e_put_be32(&p[0], pkts[i].offset);
            usbip_e2e_put_be32(&p[4], pkts[i].length);
            usbip_e2e_put_be32(&p[8], pkts[i].actual_length);
            usbip_e2e_put_be32(&p[12], pkts[i].status);
        }
        if (!usbip_e2e_send_all(e2e->sock, iso_wire, num_pkts * 16u)) {
            __USBIP_E2E_ERR("send CMD_SUBMIT iso desc failed ep=%u", ep);
            return false;
        }
    }

    uint8_t rhdr[48] = {0};
    if (!usbip_e2e_recv_all(e2e->sock, rhdr, sizeof(rhdr))) {
        __USBIP_E2E_ERR("recv RET_SUBMIT hdr failed ep=%u", ep);
        return false;
    }
    if ((usbip_e2e_get_be32(&rhdr[0]) != USBIP_E2E_RET_SUBMIT) || (usbip_e2e_get_be32(&rhdr[4]) != seq)) {
        __USBIP_E2E_ERR("RET_SUBMIT mismatch cmd=0x%x seq=%u exp=%u", usbip_e2e_get_be32(&rhdr[0]),
                        usbip_e2e_get_be32(&rhdr[4]), seq);
        return false;
    }

    uint32_t raw_status = usbip_e2e_get_be32(&rhdr[20]);
    rep->status = (raw_status >= 0x80000000u) ? -(int32_t)(0xFFFFFFFFu - raw_status + 1u) : (int32_t)raw_status;
    rep->actual_length = usbip_e2e_get_be32(&rhdr[24]);
    if (rep->actual_length > sizeof(rep->data)) {
        __USBIP_E2E_ERR("RET_SUBMIT data too large: %u", rep->actual_length);
        return false;
    }
    if ((dir == USBIP_E2E_DIR_IN) && (rep->actual_length > 0u)) {
        if (!usbip_e2e_recv_all(e2e->sock, rep->data, rep->actual_length)) {
            __USBIP_E2E_ERR("recv RET_SUBMIT data failed");
            return false;
        }
    }
    uint32_t rep_pkts = usbip_e2e_get_be32(&rhdr[32]);
    if ((num_pkts != USBIP_E2E_NON_ISO_PACKETS) && (rep_pkts > 0u) && (rep_pkts != USBIP_E2E_NON_ISO_PACKETS) &&
        (rep_pkts <= USBIP_E2E_MAX_ISO_PKTS) && (pkts != NULL)) {
        uint8_t iso_wire[USBIP_E2E_MAX_ISO_PKTS * 16u] = {0};
        if (!usbip_e2e_recv_all(e2e->sock, iso_wire, rep_pkts * 16u)) {
            __USBIP_E2E_ERR("recv RET_SUBMIT iso desc failed");
            return false;
        }
        uint32_t copy_n = (rep_pkts < num_pkts) ? rep_pkts : num_pkts;
        for (uint32_t i = 0u; i < copy_n; i++) {
            const uint8_t *p = &iso_wire[i * 16u];
            pkts[i].offset = usbip_e2e_get_be32(&p[0]);
            pkts[i].length = usbip_e2e_get_be32(&p[4]);
            pkts[i].actual_length = usbip_e2e_get_be32(&p[8]);
            pkts[i].status = usbip_e2e_get_be32(&p[12]);
        }
    }
    return true;
}

bool usbip_e2e_submit(usbip_e2e_t *e2e, uint32_t ep, uint32_t dir, uint32_t len, const uint8_t *out_data,
                      const uint8_t setup[8], usbip_e2e_urb_rep_t *rep)
{
    return __usbip_e2e_submit_common(e2e, ep, dir, len, out_data, setup, USBIP_E2E_NON_ISO_PACKETS, NULL, rep);
}

bool usbip_e2e_submit_iso(usbip_e2e_t *e2e, uint32_t ep, uint32_t dir, uint32_t total_len, const uint8_t *out_data,
                          uint32_t num_pkts, usbip_e2e_iso_pkt_t *pkts, usbip_e2e_urb_rep_t *rep)
{
    return __usbip_e2e_submit_common(e2e, ep, dir, total_len, out_data, NULL, num_pkts, pkts, rep);
}

bool usbip_e2e_ctrl(usbip_e2e_t *e2e, uint8_t req_type, uint8_t req, uint16_t value, uint16_t index, uint16_t length,
                    const uint8_t *out_data, usbip_e2e_urb_rep_t *rep)
{
    uint8_t setup[8];
    setup[0] = req_type;
    setup[1] = req;
    usbip_e2e_put_le16(&setup[2], value);
    usbip_e2e_put_le16(&setup[4], index);
    usbip_e2e_put_le16(&setup[6], length);
    uint32_t dir = ((req_type & 0x80u) != 0u) ? USBIP_E2E_DIR_IN : USBIP_E2E_DIR_OUT;
    return usbip_e2e_submit(e2e, 0u, dir, length, out_data, setup, rep);
}

bool usbip_e2e_parse_config_desc(const uint8_t *buf, uint32_t len, usbip_e2e_desc_summary_t *sum)
{
    if ((buf == NULL) || (sum == NULL) || (len < 9u) || (buf[0] != 9u) || (buf[1] != USB_DT_CONFIG)) {
        return false;
    }
    memset(sum, 0, sizeof(*sum));
    sum->total_len = usbip_e2e_get_le16(&buf[2]);
    if (sum->total_len != len) {
        return false;
    }

    uint32_t off = 0u;
    uint8_t cur_if_class = 0u;
    while (off < len) {
        uint8_t blen = buf[off];
        if ((blen < 2u) || ((off + blen) > len)) {
            return false;
        }
        uint8_t btype = buf[off + 1u];
        if ((btype == USB_DT_INTERFACE) && (blen >= 9u)) {
            uint8_t alt = buf[off + 3u];
            cur_if_class = buf[off + 5u];
            if (alt == 0u) {
                if (sum->num_ifs == 0u) {
                    sum->first_if_class = buf[off + 5u];
                    sum->first_if_subclass = buf[off + 6u];
                    sum->first_if_proto = buf[off + 7u];
                }
                sum->num_ifs++;
            } else {
                sum->num_alt_settings++;
            }
        } else if ((btype == USB_HID_DT_HID) && (blen >= 9u) && (cur_if_class == USB_CLASS_HID)) {
            sum->hid_desc_count++;
            sum->hid_report_desc_len = usbip_e2e_get_le16(&buf[off + 7u]);
        } else if ((btype == USB_DT_ENDPOINT) && (blen >= 7u)) {
            sum->num_eps++;
        }
        off += blen;
    }
    return true;
}

bool usbip_e2e_enumerate(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum)
{
    usbip_e2e_urb_rep_t rep = {0};
    if (!usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR, (uint16_t)(USB_DT_DEVICE << 8), 0u, 18u, NULL, &rep) ||
        (rep.status != 0) || (rep.actual_length != 18u)) {
        __USBIP_E2E_ERR("GET_DESCRIPTOR(DEVICE) failed");
        return false;
    }
    uint16_t vid = usbip_e2e_get_le16(&rep.data[8]);
    uint16_t pid = usbip_e2e_get_le16(&rep.data[10]);
    if ((vid != e2e->cfg.vid) || (pid != e2e->cfg.pid)) {
        __USBIP_E2E_ERR("VID:PID %04x:%04x != %04x:%04x", vid, pid, e2e->cfg.vid, e2e->cfg.pid);
        return false;
    }

    if (!usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR, (uint16_t)(USB_DT_CONFIG << 8), 0u, 9u, NULL, &rep) ||
        (rep.status != 0) || (rep.actual_length != 9u)) {
        __USBIP_E2E_ERR("GET_DESCRIPTOR(CONFIG 9B) failed");
        return false;
    }
    uint16_t total_len = usbip_e2e_get_le16(&rep.data[2]);
    if ((total_len < 9u) || (total_len > sizeof(rep.data))) {
        __USBIP_E2E_ERR("bad config wTotalLength=%u", total_len);
        return false;
    }

    if (!usbip_e2e_ctrl(e2e, 0x80u, USB_REQ_GET_DESCRIPTOR, (uint16_t)(USB_DT_CONFIG << 8), 0u, total_len, NULL,
                        &rep) ||
        (rep.status != 0) || (rep.actual_length != total_len)) {
        __USBIP_E2E_ERR("GET_DESCRIPTOR(CONFIG full) failed");
        return false;
    }

    usbip_e2e_desc_summary_t local_sum;
    if (!usbip_e2e_parse_config_desc(rep.data, rep.actual_length, &local_sum)) {
        __USBIP_E2E_ERR("parse config desc failed");
        return false;
    }
    if ((e2e->cfg.expected_if_count != 0u) && (local_sum.num_ifs != e2e->cfg.expected_if_count)) {
        __USBIP_E2E_ERR("num_ifs=%u exp=%u", local_sum.num_ifs, e2e->cfg.expected_if_count);
        return false;
    }
    if ((e2e->cfg.expected_if_class != 0u) && (local_sum.first_if_class != e2e->cfg.expected_if_class)) {
        __USBIP_E2E_ERR("if_class=0x%02x exp=0x%02x", local_sum.first_if_class, e2e->cfg.expected_if_class);
        return false;
    }
    if (sum != NULL) {
        *sum = local_sum;
    }

    if (!usbip_e2e_ctrl(e2e, 0x00u, USB_REQ_SET_CONFIGURATION, 1u, 0u, 0u, NULL, &rep) || (rep.status != 0)) {
        __USBIP_E2E_ERR("SET_CONFIGURATION(1) failed");
        return false;
    }
    return true;
}

bool usbip_e2e_attach(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum)
{
    if (!usbip_e2e_connect(e2e)) {
        return false;
    }
    usbip_e2e_devlist_info_t dlist;
    bool ok = usbip_e2e_devlist(e2e, &dlist);
    usbip_e2e_disconnect(e2e);
    if (!ok) {
        return false;
    }
    if ((dlist.vid != e2e->cfg.vid) || (dlist.pid != e2e->cfg.pid)) {
        __USBIP_E2E_ERR("DEVLIST VID:PID %04x:%04x != %04x:%04x", dlist.vid, dlist.pid, e2e->cfg.vid, e2e->cfg.pid);
        return false;
    }
    if ((e2e->cfg.expected_if_count != 0u) && (dlist.num_ifs != e2e->cfg.expected_if_count)) {
        __USBIP_E2E_ERR("DEVLIST num_ifs=%u exp=%u", dlist.num_ifs, e2e->cfg.expected_if_count);
        return false;
    }
    if ((e2e->cfg.expected_if_class != 0u) && (dlist.if_class[0] != e2e->cfg.expected_if_class)) {
        __USBIP_E2E_ERR("DEVLIST if_class=0x%02x exp=0x%02x", dlist.if_class[0], e2e->cfg.expected_if_class);
        return false;
    }

    if (!usbip_e2e_connect(e2e)) {
        return false;
    }
    usbip_e2e_import_info_t imp;
    if (!usbip_e2e_import(e2e, dlist.busid, &imp) || (imp.vid != e2e->cfg.vid) || (imp.pid != e2e->cfg.pid)) {
        usbip_e2e_disconnect(e2e);
        return false;
    }
    if (!usbip_e2e_enumerate(e2e, sum)) {
        usbip_e2e_disconnect(e2e);
        return false;
    }
    return true;
}

bool usbip_e2e_wait_in_match(usbip_e2e_t *e2e, uint32_t ep, uint32_t req_len,
                             bool (*pred)(const uint8_t *buf, uint32_t len, void *ctx), void *ctx, uint8_t *out_buf,
                             uint32_t *out_len)
{
    usbip_e2e_urb_rep_t rep = {0};
    for (uint32_t i = 0u; i < 64u; i++) {
        if (!usbip_e2e_submit(e2e, ep, USBIP_E2E_DIR_IN, req_len, NULL, NULL, &rep) || (rep.status != 0)) {
            return false;
        }
        if ((pred == NULL) || pred(rep.data, rep.actual_length, ctx)) {
            if ((out_buf != NULL) && (rep.actual_length > 0u)) {
                memcpy(out_buf, rep.data, rep.actual_length);
            }
            if (out_len != NULL) {
                *out_len = rep.actual_length;
            }
            return true;
        }
    }
    __USBIP_E2E_ERR("timed out waiting for matching IN packet on ep=%u", ep);
    return false;
}
