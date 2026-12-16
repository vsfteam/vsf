/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *                                                                           *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software       *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  either express or implied. See the License for the specific language     *
 *  governing permissions and limitations under the License.                 *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "./vsf_wifi_aic8800d.h"
#include "./vsf_wifi_aic8800d_priv.h"
#include "../../vsf_wifi_priv.h"
#if VSF_WIFI_USE_WPA == ENABLED
#include "../../vsf_wifi_wpa.h"
#endif
#include "service/heap/vsf_heap.h"

#if VSF_USE_WIFI == ENABLED && VSF_WIFI_USE_AIC8800D == ENABLED

/*============================ MACROS ========================================*/

#define AIC8800D_USB_CMD_TYPE       0x11
#define AIC8800D_USB_DATA_TYPE      0x01
#define AIC8800D_USB_DUMMY_LEN      4

/* Default TX power table for AIC8800D80 (Linux txpwr_lvl_v3 as overridden by
 * aic_userconfig_8800d80.txt from the reference dongle package; the 11a slots
 * 0..3 stay 0x80 = N/A, matching the Linux parser defaults). */
static const struct aic8800d_txpwr_lvl_conf_v3 __aic8800d_txpwr_lvl_v3_default = {
    .enable = 1,
    .pwrlvl_11b_11ag_2g4 = { 20, 20, 20, 20, 20, 20, 20, 20, 20, 19, 18, 17 },
    .pwrlvl_11n_11ac_2g4 = { 20, 20, 20, 20, 20, 19, 18, 17, 17, 16 },
    .pwrlvl_11ax_2g4     = { 20, 20, 20, 20, 20, 19, 18, 17, 17, 16, 15, 15 },
    .pwrlvl_11a_5g       = { 0x80, 0x80, 0x80, 0x80, 19, 19, 19, 18, 18, 18, 18, 18 },
    .pwrlvl_11n_11ac_5g  = { 19, 19, 19, 18, 18, 18, 18, 17, 15, 15 },
    .pwrlvl_11ax_5g      = { 19, 19, 19, 18, 18, 18, 18, 17, 15, 15, 13, 13 },
};

/*============================ FORWARD DECLARATIONS ==========================*/

static uint8_t __aic8800d_freq_to_channel(uint16_t freq);
static void __aic8800d_parse_rsn(const uint8_t *body, uint8_t len,
        vsf_wifi_scan_result_t *result);
static void __aic8800d_scan_finish(vsf_wifi_t *wifi);
static void __aic8800d_scan_finish_timer_cb(vsf_callback_timer_t *timer);
static void __aic8800d_connect_cancel_cfm(vsf_wifi_t *wifi, vsf_err_t err);
static void __aic8800d_init_wd_cb(vsf_callback_timer_t *timer);
static void __aic8800d_key_retry(vsf_callback_timer_t *timer);

/*============================ LOCAL FUNCTIONS ===============================*/

aic8800d_priv_t *__aic8800d_priv(vsf_wifi_t *wifi)
{
    return (aic8800d_priv_t *)wifi->chip_priv;
}

static const vsf_wifi_aic8800d_bus_ops_t *__aic8800d_bus_ops(vsf_wifi_t *wifi)
{
    return (const vsf_wifi_aic8800d_bus_ops_t *)wifi->bus_ops;
}

static aic8800d_cmd_t *__aic8800d_cmd_alloc(aic8800d_priv_t *priv)
{
    for (int i = 0; i < AIC8800D_MAX_PENDING_CMDS; i++) {
        if (!priv->cmds[i].busy) {
            priv->cmds[i].busy = true;
            priv->cmds[i].token = priv->next_token++;
            return &priv->cmds[i];
        }
    }
    return NULL;
}

static void __aic8800d_cmd_free(aic8800d_cmd_t *cmd)
{
    if (cmd != NULL) {
        memset(cmd, 0, sizeof(*cmd));
    }
}

static aic8800d_cmd_t *__aic8800d_cmd_find_by_cfm(aic8800d_priv_t *priv,
        uint16_t cfm_id)
{
    for (int i = 0; i < AIC8800D_MAX_PENDING_CMDS; i++) {
        if (priv->cmds[i].busy && priv->cmds[i].cfm_id == cfm_id)
            return &priv->cmds[i];
    }
    return NULL;
}

vsf_err_t __aic8800d_send_msg(vsf_wifi_t *wifi, uint16_t id,
        const void *param, uint16_t param_len,
        uint16_t cfm_id, void *cfm_param, uint16_t cfm_param_len,
        vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    const vsf_wifi_aic8800d_bus_ops_t *bus_ops = __aic8800d_bus_ops(wifi);
    uint16_t lmac_len = (uint16_t)(sizeof(struct aic8800d_lmac_msg) + param_len);
    uint16_t usb_len  = (uint16_t)(4 + AIC8800D_USB_DUMMY_LEN + lmac_len);
    uint16_t usb_payload_len = (uint16_t)(lmac_len + 4);
    uint8_t *buf;
    uint16_t idx = 0;

    if (NULL == bus_ops || NULL == bus_ops->send)
        return VSF_ERR_NOT_READY;
    if (usb_len > AIC8800D_CMD_BUF_SIZE)
        return VSF_ERR_NOT_SUPPORT;

    aic8800d_cmd_t *cmd = NULL;
    if (cfm_id != 0) {
        cmd = __aic8800d_cmd_alloc(priv);
        if (NULL == cmd) return VSF_ERR_NOT_ENOUGH_RESOURCES;
        cmd->id            = id;
        cmd->cfm_id        = cfm_id;
        cmd->done          = done;
        cmd->cfm_param      = cfm_param;
        cmd->cfm_param_len  = cfm_param_len;
    }

    buf = vsf_heap_malloc(usb_len);
    if (NULL == buf) {
        __aic8800d_cmd_free(cmd);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    memset(buf, 0, usb_len);

    /* USB header */
    buf[idx++] = (usb_payload_len >> 0) & 0xFF;
    buf[idx++] = (usb_payload_len >> 8) & 0x0F;
    buf[idx++] = AIC8800D_USB_CMD_TYPE;
    buf[idx++] = 0;
    /* Dummy word */
    idx += AIC8800D_USB_DUMMY_LEN;

    /* lmac_msg */
    buf[idx++] = (id >> 0) & 0xFF;
    buf[idx++] = (id >> 8) & 0xFF;
    uint16_t dest_id = AIC8800D_MSG_T(id);
    buf[idx++] = (dest_id >> 0) & 0xFF;
    buf[idx++] = (dest_id >> 8) & 0xFF;
    buf[idx++] = (AIC8800D_DRV_TASK_ID >> 0) & 0xFF;
    buf[idx++] = (AIC8800D_DRV_TASK_ID >> 8) & 0xFF;
    buf[idx++] = (param_len >> 0) & 0xFF;
    buf[idx++] = (param_len >> 8) & 0xFF;

    if (param_len > 0) {
        memcpy(&buf[idx], param, param_len);
    }

    if (id == AIC8800D_SM_CONNECT_REQ) {
        const struct aic8800d_sm_connect_req *creq = (const struct aic8800d_sm_connect_req *)param;
        vsf_wifi_aic8800d_trace_debug("aic8800d: SM_CONNECT_REQ id=0x%04X param_len=%u usb_len=%u" VSF_TRACE_CFG_LINEEND, id, param_len, usb_len);
        vsf_wifi_aic8800d_trace_debug("aic8800d: connect fields: ssid_len=%u bssid=%02X:%02X:%02X:%02X:%02X:%02X freq=%u band=%u flags=0x%08X ethertype=0x%04X ie_len=%u auth=%u uapsd=0x%02X vif=%u rsn_cap=0x%04X" VSF_TRACE_CFG_LINEEND,
                creq->ssid.length,
                creq->bssid.array[0] & 0xFF, (creq->bssid.array[0] >> 8) & 0xFF,
                creq->bssid.array[1] & 0xFF, (creq->bssid.array[1] >> 8) & 0xFF,
                creq->bssid.array[2] & 0xFF, (creq->bssid.array[2] >> 8) & 0xFF,
                creq->chan.freq, creq->chan.band, creq->flags,
                creq->ctrl_port_ethertype, creq->ie_len,
                creq->auth_type, creq->uapsd_queues, creq->vif_idx,
                priv->ap_rsn_cap);
    }

    vsf_err_t err = bus_ops->send(wifi, buf, usb_len, NULL);

    vsf_heap_free(buf);
    if (VSF_ERR_NONE != err) {
        __aic8800d_cmd_free(cmd);
    }
    return err;
}

void __aic8800d_cmd_cfm(vsf_wifi_t *wifi, aic8800d_cmd_t *cmd,
        const struct aic8800d_ipc_e2a_msg *msg)
{
    if (cmd == NULL) return;
    if (cmd->cfm_param != NULL && msg->param_len > 0) {
        uint16_t copy_len = msg->param_len;
        if (copy_len > cmd->cfm_param_len)
            copy_len = cmd->cfm_param_len;
        memcpy(cmd->cfm_param, msg->param, copy_len);
    }
    vsf_wifi_done_t done = cmd->done;
    __aic8800d_cmd_free(cmd);
    if (done != NULL) {
        done(wifi, VSF_ERR_NONE);
    }
}

static void __aic8800d_handle_e2a(vsf_wifi_t *wifi,
        const struct aic8800d_ipc_e2a_msg *msg)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);

    /* Confirmations first */
    aic8800d_cmd_t *cmd = __aic8800d_cmd_find_by_cfm(priv, msg->id);
    if (cmd != NULL) {
        __aic8800d_cmd_cfm(wifi, cmd, msg);
        return;
    }

    /* Indications */
    switch (msg->id) {
    case AIC8800D_SM_CONNECT_IND: {
        struct aic8800d_sm_connect_ind *ind =
                (struct aic8800d_sm_connect_ind *)msg->param;
        vsf_wifi_aic8800d_trace_info("aic8800d: connect_ind status=%d vif=%u ap=%u qos=%u ch=%u freq=%u"
                VSF_TRACE_CFG_LINEEND,
                ind->status_code, ind->vif_idx, ind->ap_idx,
                ind->qos, ind->ch_idx, ind->center_freq);
        if (ind->status_code == 0) {
            priv->ap_idx  = ind->ap_idx;
            priv->sta_idx = ind->ap_idx; /* AIC uses ap_idx as STA index */
            priv->qos     = ind->qos;
        }
        if (priv->connect_active && priv->connect_done != NULL) {
            priv->connect_active = false;
            vsf_wifi_done_t done = priv->connect_done;
            priv->connect_done = NULL;
            done(wifi, (ind->status_code == 0) ? VSF_ERR_NONE : VSF_ERR_FAIL);
        } else {
            /* async link-up from firmware */
            if (ind->status_code == 0) {
                vsf_wifi_link_info_t info;
                memset(&info, 0, sizeof(info));
                memcpy(info.bssid, &ind->bssid, 6);
                info.channel = __aic8800d_freq_to_channel(ind->center_freq);
                info.flags   = WIFI_LINK_FLAG_CONNECTED | WIFI_LINK_FLAG_AUTHORIZED;
                vsf_wifi_on_link_up(wifi, &info);
            }
        }
        break;
    }
    case AIC8800D_SM_CONNECT_CFM: {
        struct aic8800d_sm_connect_cfm *cfm =
                (struct aic8800d_sm_connect_cfm *)msg->param;
        uint8_t status = (msg->param_len >= 1) ? ((uint8_t *)msg->param)[0] : 0xFF;
        vsf_wifi_aic8800d_trace_info("aic8800d: connect_cfm status=%u"
                VSF_TRACE_CFG_LINEEND, status);
        if (status != 0) {
            /* Synchronous rejection: firmware will not send SM_CONNECT_IND.
             * Fail the pending connect immediately so the upper layer does
             * not block forever. */
            if (priv->connect_active && priv->connect_done != NULL) {
                priv->connect_active = false;
                vsf_wifi_done_t done = priv->connect_done;
                priv->connect_done = NULL;
                done(wifi, VSF_ERR_FAIL);
            }
        }
        break;
    }
    case AIC8800D_SM_DISCONNECT_IND: {
        struct aic8800d_sm_disconnect_ind *ind =
                (struct aic8800d_sm_disconnect_ind *)msg->param;
        vsf_wifi_aic8800d_trace_info("aic8800d: disconnect_ind reason=%d"
                VSF_TRACE_CFG_LINEEND, ind->reason_code);
        vsf_wifi_on_link_down(wifi, (uint8_t)ind->reason_code);
        break;
    }
    case AIC8800D_SCANU_RESULT_IND: {
        struct aic8800d_scanu_result_ind *ind =
                (struct aic8800d_scanu_result_ind *)msg->param;
        const uint8_t *frame = (const uint8_t *)ind->payload;
        uint16_t frame_len = ind->length;
        uint16_t freq = ind->center_freq;

        vsf_wifi_aic8800d_trace_flow("aic8800d: scan_result len=%u rssi=%d freq=%u fc=0x%04X"
                VSF_TRACE_CFG_LINEEND, ind->length, ind->rssi, freq, ind->framectrl);

        if (priv->scan_finish_pending) {
            /* Results keep arriving after SCANU_START_CFM; extend the guard
             * window so the upper layer sees all of them before scan_done.
             * HARD CAP on the total number of extensions: with beacon-heavy
             * channels the results arrive every <500ms and a plain re-arm
             * extends forever, hanging the shell in wifi_scan(2026-11-21).
             * scan_finish_retries is shared with the cb's lost-IND budget;
             * >=30 extensions (~15s of guard) forces the finish. */
            if (priv->scan_finish_retries >= 30) {
                vsf_wifi_aic8800d_trace_flow("aic8800d: scan guard hard cap, forcing finish"
                        VSF_TRACE_CFG_LINEEND);
            } else {
                priv->scan_finish_retries++;
                vsf_callback_timer_remove(&priv->scan_finish_timer);
                vsf_callback_timer_add_ms(&priv->scan_finish_timer, 500);
            }
        }
        priv->scan_results_received++;

        if (frame_len < 36) break;          /* min mgmt header + fixed params */

        uint8_t fc0 = frame[0];
        uint8_t subtype = (fc0 >> 4) & 0x0F;
        /* beacon(8) or probe response(5) */
        if (subtype != 5 && subtype != 8) break;

        const uint8_t *bssid = frame + 16;  /* address 3 */
        const uint8_t *body  = frame + 24;  /* after sequence control */
        uint16_t body_len = frame_len > 24 ? (frame_len - 24) : 0;
        if (body_len < 12) break;

        vsf_wifi_scan_result_t result;
        memset(&result, 0, sizeof(result));
        memcpy(result.bssid, bssid, 6);
        result.capability = (uint16_t)body[10] | ((uint16_t)body[11] << 8);
        result.channel    = __aic8800d_freq_to_channel(freq);
        result.rssi       = ind->rssi;
        result.flags      = (subtype == 5) ? 1u : 0u; /* bit0 = probe response */

        const uint8_t *ie  = body + 12;
        const uint8_t *end = body + body_len;
        while (ie + 2 <= end) {
            uint8_t tag = ie[0];
            uint8_t l   = ie[1];
            if (ie + 2 + l > end) break;
            if (tag == 0 && l <= 32) {          /* SSID */
                memcpy(result.ssid, ie + 2, l);
                result.ssid_len = l;
            } else if (tag == 3 && l == 1) {   /* DS Param Set */
                result.channel = ie[2];
            } else if (tag == 48) {             /* RSN IE (WPA2) */
                __aic8800d_parse_rsn(ie + 2, l, &result);
            } else if (tag == 61 && l >= 2) {  /* HT Operation IE */
                result.ht40_width = (ie[2 + 1] & 0x01) ? 1 : 0;
                uint8_t sco = (uint8_t)((ie[2 + 1] >> 2) & 0x03);
                result.ht40_plus = (sco == 1) ? 1 : 0;
            } else if (tag == 221 && l >= 7 &&
                       ie[2] == 0x00 && ie[3] == 0x50 &&
                       ie[4] == 0xF2 && ie[5] == 0x02) {
                /* WMM Information/Parameter Element (OUI 00:50:F2, type 2) */
                result.wmm = 1;
            }
            ie += 2 + l;
        }

        vsf_wifi_aic8800d_trace_flow(
                "aic8800d: scan bssid=%02X:%02X:%02X:%02X:%02X:%02X "
                "ssid=%.*s ch=%u rssi=%d caps=0x%04X wmm=%u ht40=%u%s rsn_cap=0x%04X"
                VSF_TRACE_CFG_LINEEND,
                bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5],
                result.ssid_len, result.ssid,
                result.channel, result.rssi, result.capability,
                (unsigned)result.wmm,
                (unsigned)result.ht40_width,
                result.ht40_plus ? "+" : (result.ht40_width ? "-" : ""),
                result.rsn_cap);

        /* Cache RSN capabilities keyed by BSSID for connect(). */
        if (priv->scan_rsn_cap_cache_num < AIC8800D_SCAN_RSN_CAP_CACHE_SIZE) {
            uint8_t n = priv->scan_rsn_cap_cache_num;
            memcpy(priv->scan_rsn_cap_cache[n].bssid, bssid, 6);
            priv->scan_rsn_cap_cache[n].rsn_cap = result.rsn_cap;
            priv->scan_rsn_cap_cache_num++;
        }

        vsf_wifi_on_scan_result(wifi, &result);
        break;
    }
    case AIC8800D_SCANU_START_CFM: {
        struct aic8800d_scanu_start_cfm *cfm =
                (struct aic8800d_scanu_start_cfm *)msg->param;
        vsf_wifi_aic8800d_trace_flow("aic8800d: scanu_start_cfm vif=%u status=%u result_cnt=%u"
                VSF_TRACE_CFG_LINEEND,
                cfm->vif_idx, cfm->status, cfm->result_cnt);
        if (priv->scan_active) {
            /* 0x1001 (SCANU_START_CFM) reports scan completion with the expected
             * result count. Start a guard window so any trailing
             * SCANU_RESULT_IND indications are processed before scan_done.
             * Do NOT reset scan_results_received here: SCANU_RESULT_IND may
             * arrive before the completion confirm. */
            priv->scan_results_expected = cfm->result_cnt;
            priv->scan_finish_pending = true;
            priv->scan_finish_retries = 0;
            vsf_callback_timer_remove(&priv->scan_finish_timer);
            vsf_callback_timer_add_ms(&priv->scan_finish_timer, 2500);
        }
        break;
    }
    default:
        break;
    }
}

/* Process one AIC8800D USB sub-packet.
 * The firmware aggregates multiple LMAC messages / data frames into a single
 * bulk IN transfer.  Each sub-packet starts with a 4-byte USB header:
 *   [0:1] payload length (12-bit LE), [2] type, [3] flags/reserved.
 * Data sub-packets: type & 0x10 == 0, payload is hw_rxhdr + MPDU.
 * Config sub-packets: type & 0x10 != 0, payload length is cfg payload size. */
static void __aic8800d_on_rx_subpacket(vsf_wifi_t *wifi,
        uint8_t *buf, uint16_t len)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    uint16_t payload_len;
    uint8_t  type;
    (void)priv;

    if (len < 4) return;
    payload_len = buf[0] | ((buf[1] & 0x0F) << 8);
    type        = buf[2];
    vsf_wifi_aic8800d_trace_debug("aic8800d: on_rx type=0x%02X payload=%u" VSF_TRACE_CFG_LINEEND,
            type, payload_len);

    if ((type & AIC8800D_USB_TYPE_CFG) == 0) {
        /* Data path: RX_HWHRD_LEN (60, already includes the 4-byte sub-packet
         * header) of hw rxhdr, then the 802.11 data MPDU.  The firmware has
         * already decrypted CCMP; strip the 802.11 header/LLC and rebuild the
         * Ethernet frame. */
        const uint16_t hdr_total = AIC8800D_RX_HWHDR_LEN;
        if (len < hdr_total + 24) {
            vsf_wifi_aic8800d_trace_debug("aic8800d: rx data too short (%u)" VSF_TRACE_CFG_LINEEND, len);
            return;
        }

        const uint8_t *mpdu = buf + hdr_total;
        uint16_t mpdu_len = len - hdr_total;
        uint8_t fc0 = mpdu[0];
        uint8_t fc1 = mpdu[1];
        uint8_t subtype = (fc0 >> 4) & 0x0F;
        uint8_t to_from_ds = fc1 & 0x03;
        uint8_t hdr_len = 24;
        uint8_t ccmp_len = 0;
        bool is_qos = false;

        if ((fc0 & 0x0F) != 0x08) {
            /* not a data frame */
            return;
        }
        if (subtype == 0x08) { /* QoS data */
            is_qos = true;
            hdr_len = 26;
        }
        if (fc1 & 0x80) /* Order bit = HTC present */
            hdr_len += 4;
        if (fc1 & 0x40) { /* Protected: the firmware keeps the 8-byte CCMP
                           * header between the 802.11 header and the LLC/SNAP
                           * payload. */
            hdr_len += 8;
            ccmp_len = 8;
        }
        (void)is_qos;
        if (mpdu_len < hdr_len + 8)
            return;

        const uint8_t *sa, *da;
        switch (to_from_ds) {
        case 0x01: /* to DS */
            da = mpdu + 16;
            sa = mpdu + 10;
            break;
        case 0x02: /* from DS */
            da = mpdu + 4;
            sa = mpdu + 10;
            break;
        default:
            /* adhoc / WDS: skip for now */
            return;
        }

        const uint8_t *llc = mpdu + hdr_len;
        /* ethertype in network byte order (EAPOL = 0x888E) */
        uint16_t ethertype = ((uint16_t)llc[6] << 8) | (uint16_t)llc[7];
        uint16_t eth_payload_len = mpdu_len - hdr_len - 8;

#if VSF_WIFI_USE_WPA == ENABLED
        if ((ethertype == 0x888E) && (wifi->mlme_state == WIFI_MLME_4WAY)) {
            /* EAPOL frame during the 4-way handshake: hand the EAPOL payload
             * (after the LLC/SNAP header) to the WPA supplicant. */
            uint8_t *eth = vsf_heap_malloc(14 + eth_payload_len);
            if (eth == NULL) return;
            memcpy(eth + 0, da, 6);
            memcpy(eth + 6, sa, 6);
            eth[12] = llc[6];
            eth[13] = llc[7];
            memcpy(eth + 14, llc + 8, eth_payload_len);
            vsf_wifi_aic8800d_trace_flow("aic8800d: EAPOL -> supplicant len=%u state=%u anonce=%02X%02X%02X%02X"
                    VSF_TRACE_CFG_LINEEND, eth_payload_len, wifi->mlme_state,
                    eth[14+17], eth[14+18], eth[14+19], eth[14+20]);
            vsf_wifi_eapol_rx(wifi, eth + 14, eth_payload_len);
            vsf_heap_free(eth);
        } else
#endif
        {
            /* Business frame: the netdrv backend expects a naked, decrypted
             * 802.11 data frame (FC .. LLC/payload), NOT an Ethernet frame.
             * The firmware already decrypted CCMP but keeps the 8-byte CCMP
             * header in place; strip it and clear the Protected bit so the
             * generic dot11 -> eth bridge parses the frame correctly. */

            /* DHCP ACK (sport 67 -> dport 68, msg type ACK): report our
             * assigned IP to the firmware's ARP offload engine so ARP traffic
             * for that IP is relayed to the host (Linux rwnx arpoffload_proc). */
            if (!priv->arp_offload_done && (ethertype == 0x0800)
                    && (eth_payload_len >= 20 + 8 + 240)) {
                const uint8_t *ip = llc + 8;
                uint8_t ihl = (uint8_t)((ip[0] & 0x0F) * 4);
                if ((ihl >= 20) && (ip[9] == 17 /* UDP */)) {
                    const uint8_t *udp = ip + ihl;
                    uint16_t sport = (uint16_t)((udp[0] << 8) | udp[1]);
                    uint16_t dport = (uint16_t)((udp[2] << 8) | udp[3]);
                    if ((sport == 67) && (dport == 68)) {
                        const uint8_t *dhcp = udp + 8;
                        const uint8_t *end = llc + 8 + eth_payload_len;
                        if ((dhcp[0] == 2)
                                && (dhcp[236] == 0x63) && (dhcp[237] == 0x82)
                                && (dhcp[238] == 0x53) && (dhcp[239] == 0x63)
                                && !memcmp(&dhcp[28], wifi->mac, 6)) {
                            const uint8_t *opt = dhcp + 240;
                            while ((opt + 3 <= end) && (opt[0] != 0xFF)) {
                                if ((opt[0] == 53) && (opt[2] == 5 /* ACK */)) {
                                    struct aic8800d_mm_set_arpoffload_en_req areq;
                                    memset(&areq, 0, sizeof(areq));
                                    memcpy(&areq.ipaddr, &dhcp[16], 4); /* yiaddr */
                                    areq.enable  = 1;   /* secured (CCMP) */
                                    areq.vif_idx = priv->vif_idx;
                                    priv->arp_offload_done = true;
                                    vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_ARPOFFLOAD_REQ ip=%u.%u.%u.%u"
                                            VSF_TRACE_CFG_LINEEND,
                                            dhcp[16], dhcp[17], dhcp[18], dhcp[19]);
                                    __aic8800d_send_msg(wifi, AIC8800D_MM_SET_ARPOFFLOAD_REQ,
                                            &areq, sizeof(areq),
                                            AIC8800D_MM_SET_ARPOFFLOAD_CFM, NULL, 0, NULL);
                                    break;
                                }
                                opt += 2 + opt[1];
                            }
                        }
                    }
                }
            }

            uint16_t base_hdr_len = hdr_len - ccmp_len;
            uint16_t out_len = base_hdr_len + 8 + eth_payload_len;
            uint8_t *out = vsf_heap_malloc(out_len);
            if (out == NULL) return;
            memcpy(out, mpdu, base_hdr_len);
            out[1] &= (uint8_t)~0x40;               /* clear Protected bit */
            memcpy(out + base_hdr_len, llc, 8 + eth_payload_len);
            vsf_wifi_data_rx(wifi, out, out_len);
            vsf_heap_free(out);
        }
        return;
    }

    if (type == AIC8800D_USB_TYPE_CFG_CMD_RSP) {
        /* E2A message follows immediately after the 4-byte USB header
         * (Linux aic_txrxif.c passes skb_inblock->data + 4 to rwnx_rx_handle_msg). */
        const uint8_t e2a_header_size = 4 + 12; /* id/dest/src/param_len/pattern */
        if (len < e2a_header_size) {
            vsf_wifi_aic8800d_trace_error("aic8800d: on_rx cmd_rsp too short (%u < %u)" VSF_TRACE_CFG_LINEEND,
                    len, e2a_header_size);
            return;
        }
        struct aic8800d_ipc_e2a_msg msg;
        memset(&msg, 0, sizeof(msg));
        uint8_t *p = buf + 4;
        msg.id            = p[0] | (p[1] << 8);
        msg.dummy_dest_id = p[2] | (p[3] << 8);
        msg.dummy_src_id  = p[4] | (p[5] << 8);
        msg.param_len     = p[6] | (p[7] << 8);
        msg.pattern       = p[8] | (p[9] << 8) | (p[10] << 16) | (p[11] << 24);
        vsf_wifi_aic8800d_trace_debug("aic8800d: on_rx e2a id=0x%04X param_len=%u pattern=0x%08X" VSF_TRACE_CFG_LINEEND,
                msg.id, msg.param_len, msg.pattern);
        if (len < e2a_header_size + msg.param_len) {
            vsf_wifi_aic8800d_trace_error("aic8800d: on_rx e2a truncated (%u < %u)" VSF_TRACE_CFG_LINEEND,
                    len, e2a_header_size + msg.param_len);
            return;
        }
        if (msg.param_len > sizeof(msg.param)) {
            vsf_wifi_aic8800d_trace_error(
                    "aic8800d: e2a param_len=%u exceeds buffer %u" VSF_TRACE_CFG_LINEEND,
                    msg.param_len, (unsigned)sizeof(msg.param));
            return;
        }
        memcpy(msg.param, p + 12, msg.param_len);
        __aic8800d_handle_e2a(wifi, &msg);
        return;
    }

    if (type == AIC8800D_USB_TYPE_CFG_PRINT) {
        /* firmware print string */
        vsf_wifi_aic8800d_trace_flow("aic8800d_fw: %.*s" VSF_TRACE_CFG_LINEEND,
                payload_len, (char *)buf + 4);
        return;
    }
}

void vsf_wifi_aic8800d_on_rx(vsf_wifi_t *wifi, uint8_t *buf, uint16_t len)
{
    uint16_t offset = 0;
    uint8_t  parsed = 0;

    if (len < 4 || buf == NULL) return;

    /* AIC8800D USB RX aggregation: one bulk IN transfer may contain multiple
     * sub-packets.  Sub-packets START at 4-byte aligned offsets, but the LAST
     * one in a URB is not padded — so process with the real length and only
     * round up when advancing to the next one. */
    while (offset + 4 <= len) {
        uint16_t payload_len = buf[offset + 0] | ((buf[offset + 1] & 0x0F) << 8);
        uint8_t  type        = buf[offset + 2];
        uint16_t real_len, walk_len;

        if (payload_len == 0) {
            break;
        }

        if ((type & AIC8800D_USB_TYPE_CFG) == 0) {
            /* data: the pkt_len field already covers the 4-byte sub-packet
             * header (pkt_len = 4 + MPDU_len), so the real content length is
             * pkt_len + hw_rxhdr (Linux: aggr_len = pkt_len + RX_HWHRD_LEN). */
            real_len = AIC8800D_RX_HWHDR_LEN + payload_len;
        } else {
            /* config: pkt_len field is the cfg message length */
            real_len = 4 + payload_len;
        }
        walk_len = (real_len + (AIC8800D_USB_RX_ALIGNMENT - 1))
                & ~(AIC8800D_USB_RX_ALIGNMENT - 1);

        if (offset + real_len > len) {
            vsf_wifi_aic8800d_trace_error(
                    "aic8800d: rx aggregation truncated offset=%u real_len=%u len=%u"
                    VSF_TRACE_CFG_LINEEND,
                    (unsigned)offset, (unsigned)real_len, (unsigned)len);
            break;
        }

        __aic8800d_on_rx_subpacket(wifi, buf + offset, real_len);
        offset += walk_len;
        parsed++;

        /* sanity guard: malformed aggregation could loop forever */
        if (parsed > 64 || real_len == 0) break;
    }
}

/*============================ INIT STATE MACHINE ============================*/

static void __aic8800d_init_step(vsf_wifi_t *wifi, vsf_err_t err);

static void __aic8800d_init_done_cb(vsf_wifi_t *wifi, vsf_err_t err)
{
    if (VSF_ERR_NONE != err) {
        aic8800d_priv_t *priv = __aic8800d_priv(wifi);
        if (priv->init_done != NULL) {
            vsf_wifi_done_t done = priv->init_done;
            priv->init_done = NULL;
            done(wifi, err);
        }
        return;
    }
    __aic8800d_init_step(wifi, VSF_ERR_NONE);
}

static void __aic8800d_init_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_mm_get_mac_addr_cfm mac_cfm;
    struct aic8800d_mm_add_if_cfm add_if_cfm;
    struct aic8800d_mm_version_cfm version_cfm;
    struct aic8800d_mm_reset_cfm reset_cfm;
    struct aic8800d_mm_set_channel_cfm channel_cfm;
    struct aic8800d_mm_start_cfm start_cfm;
    struct aic8800d_mm_set_stack_start_cfm stack_cfm;
    struct aic8800d_mm_set_txpwr_lvl_req txpwr_req;
    struct aic8800d_mm_set_rf_calib_req rf_calib_req;
    struct aic8800d_mm_set_rf_calib_cfm rf_calib_cfm;
    struct aic8800d_mm_add_if_req add_if_req;
    struct aic8800d_mm_reset_req reset_req;
    struct aic8800d_mm_get_mac_addr_req mac_req;
    struct aic8800d_mm_set_stack_start_req stack_req;
    struct aic8800d_mm_version_req version_req;
    struct aic8800d_mm_set_channel_req channel_req;
    (void)err;

    if (VSF_ERR_NONE != err) {
        if (priv->init_done != NULL) {
            vsf_wifi_done_t done = priv->init_done;
            priv->init_done = NULL;
            done(wifi, err);
        }
        return;
    }

    switch (priv->init_step) {
    case 0:
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_STACK_START_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&stack_req, 0, sizeof(stack_req));
        stack_req.is_stack_start = 1;
        stack_req.efuse_valid = 0;
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
        /* DC/D40L: 2.4G only, no CO_BIT(5) vendor page(official sends
         * (1,0,0,0) and forces is_5g_support false) */
        stack_req.set_vendor_info = 0;
#else
        stack_req.set_vendor_info = 0x20; /* CO_BIT(5) */
#endif
        stack_req.fwtrace_redir = 0;
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_SET_STACK_START_REQ,
                &stack_req, sizeof(stack_req),
                AIC8800D_MM_SET_STACK_START_CFM, &stack_cfm, sizeof(stack_cfm),
                __aic8800d_init_done_cb);
        break;

    case 1:
        vsf_wifi_aic8800d_trace_flow("aic8800d: stack_start_cfm 5g=%u vendor=0x%02X"
                VSF_TRACE_CFG_LINEEND, stack_cfm.is_5g_support, stack_cfm.vendor_info);

        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_GET_FW_VERSION_REQ"
                VSF_TRACE_CFG_LINEEND);
        {
            struct aic8800d_mm_get_fw_version_req fw_req;
            struct aic8800d_mm_get_fw_version_cfm fw_cfm;
            memset(&fw_req, 0, sizeof(fw_req));
            priv->init_step++;
            extern volatile uint8_t __aic8800d_sdio_event_rx;
            __aic8800d_sdio_event_rx = 1;
            __aic8800d_send_msg(wifi, AIC8800D_MM_GET_FW_VERSION_REQ,
                    &fw_req, sizeof(fw_req),
                    AIC8800D_MM_GET_FW_VERSION_CFM, &fw_cfm, sizeof(fw_cfm),
                    __aic8800d_init_done_cb);
        }
        break;

    case 2:
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    {   /* DC: the official DC chain sends MM_SET_TXPWR_IDX_LVL_REQ here
         * (between STACK_START and the gain tables) - the wire capture
         * (wifi_3b_official_payload3_20261121.log, msg 0x0077) carries a
         * 69-byte payload replicated VERBATIM below. Note: with the official
         * build's CONFIG_LOAD_USERCONFIG off, rwnx_send_txpwr_lvl_req sends
         * UNINITIALIZED STACK as the conf table (the capture even contains
         * leftover message ids 0x7b/0x7c and PSRAM pointers past byte ~35) -
         * the die firmware accepted that stream and produced working RF, so
         * these bytes are the validated baseline, NOT meaningful calibration
         * data; inventing "cleaner" values would diverge from it. */
        static const uint8_t __aic8800d_dc_txpwr_lvl_v2[69] = {
            0x01, 0x12, 0x12, 0x12, 0x12, 0x14, 0x14, 0x14,
            0x14, 0x12, 0x12, 0x10, 0x10, 0x14, 0x14, 0x14,
            0x14, 0x12, 0x12, 0x10, 0x10, 0x10, 0x10, 0x14,
            0x14, 0x14, 0x14, 0x12, 0x12, 0x10, 0x10, 0x10,
            0x10, 0x0f, 0x0f, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x7b, 0x00, 0x7c, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x0c, 0x3d, 0xe1, 0x40, 0x48, 0x24, 0x23, 0x23,
            0x22, 0x00, 0x00, 0x00, 0xf4, 0x13, 0xe0, 0x40,
            0x00, 0x00, 0x00, 0x00, 0xa0,
        };
        if (!priv->dc_txpwr_done) {
            priv->dc_txpwr_done = true;
            vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_TXPWR_IDX_LVL_REQ"
                    VSF_TRACE_CFG_LINEEND);
            __aic8800d_send_msg(wifi, AIC8800D_MM_SET_TXPWR_IDX_LVL_REQ,
                    __aic8800d_dc_txpwr_lvl_v2,
                    sizeof(__aic8800d_dc_txpwr_lvl_v2),
                    AIC8800D_MM_SET_TXPWR_IDX_LVL_CFM, NULL, 0,
                    __aic8800d_init_done_cb);
            return;
        }
        /* DC: the official set_rf_config_8800dc pushes 4 gain tables before
         * rf_calib(rf_cfg_idx walks them). txgain tables are H-variant
         * selected, rxgain tables are shared */
        struct aic8800d_mm_set_rf_config_req rf_req;
        static const struct {
            uint8_t sel; uint8_t ofst;
            const uint32_t *tbl; const uint32_t *tbl_len;
            const uint32_t *tbl_h; const uint32_t *tbl_h_len;
        } rf_cfgs[4] = {
            { 1,  0, __aic8800d_dc_txgain_24g,     &__aic8800d_dc_txgain_24g_len,
                   __aic8800d_dc_txgain_24g_h,     &__aic8800d_dc_txgain_24g_h_len },
            { 1, 16, __aic8800d_dc_txgain_24g_1,   &__aic8800d_dc_txgain_24g_1_len,
                   __aic8800d_dc_txgain_24g_1_h,   &__aic8800d_dc_txgain_24g_1_h_len },
            { 0,  0, __aic8800d_dc_rxgain_24g_20m, &__aic8800d_dc_rxgain_24g_20m_len,
                   NULL, NULL },
            { 0, 32, __aic8800d_dc_rxgain_24g_40m, &__aic8800d_dc_rxgain_24g_40m_len,
                   NULL, NULL },
        };
        bool is_h = (priv->chip_rev & 0xC0) == 0xC0;
        if (priv->rf_cfg_idx >= dimof(rf_cfgs)) {
            priv->rf_cfg_idx = 0;
            priv->init_step++;
            __aic8800d_init_done_cb(wifi, VSF_ERR_NONE);
            return;
        }
        memset(&rf_req, 0, sizeof(rf_req));
        rf_req.table_sel  = rf_cfgs[priv->rf_cfg_idx].sel;
        rf_req.table_ofst = rf_cfgs[priv->rf_cfg_idx].ofst;
        rf_req.table_num  = 16;
        rf_req.deft_page  = 0;
        {
            const uint32_t *tbl   = is_h && rf_cfgs[priv->rf_cfg_idx].tbl_h
                    ? rf_cfgs[priv->rf_cfg_idx].tbl_h
                    : rf_cfgs[priv->rf_cfg_idx].tbl;
            uint32_t len = is_h && rf_cfgs[priv->rf_cfg_idx].tbl_h
                    ? *rf_cfgs[priv->rf_cfg_idx].tbl_h_len
                    : *rf_cfgs[priv->rf_cfg_idx].tbl_len;
            memcpy(rf_req.data, tbl, len > sizeof(rf_req.data)
                    ? sizeof(rf_req.data) : len);
        }
        priv->rf_cfg_idx++;
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_RF_CONFIG_REQ"
                " sel=%u ofst=%u(%u/4)" VSF_TRACE_CFG_LINEEND,
                rf_req.table_sel, rf_req.table_ofst, priv->rf_cfg_idx);
        __aic8800d_send_msg(wifi, AIC8800D_MM_SET_RF_CONFIG_REQ,
                &rf_req, sizeof(rf_req),
                AIC8800D_MM_SET_RF_CONFIG_CFM, NULL, 0,
                __aic8800d_init_done_cb);
        return;
    }
#else
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_TXPWR_IDX_LVL_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&txpwr_req, 0, sizeof(txpwr_req));
        txpwr_req.u.txpwr_lvl_v3 = __aic8800d_txpwr_lvl_v3_default;
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_SET_TXPWR_IDX_LVL_REQ,
                &txpwr_req, sizeof(txpwr_req.u.txpwr_lvl_v3),
                AIC8800D_MM_SET_TXPWR_IDX_LVL_CFM, NULL, 0,
                __aic8800d_init_done_cb);
        break;
#endif

    case 3:
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_RF_CALIB_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&rf_calib_req, 0, sizeof(rf_calib_req));
        rf_calib_req.cal_cfg_24g = 0x0f8f;
        rf_calib_req.cal_cfg_5g  = 0x0f0f;
        rf_calib_req.param_alpha = 0x0c34c008;
        rf_calib_req.bt_calib_en = 0;
        rf_calib_req.bt_calib_param = 0x264203;
        /* xtal_cap defaults to enable=0; leave xtal_cap fields zero */
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_SET_RF_CALIB_REQ,
                &rf_calib_req, sizeof(rf_calib_req),
                AIC8800D_MM_SET_RF_CALIB_CFM, &rf_calib_cfm, sizeof(rf_calib_cfm),
                __aic8800d_init_done_cb);
        break;

    case 4:
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_GET_MAC_ADDR_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&mac_req, 0, sizeof(mac_req));
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_GET_MAC_ADDR_REQ,
                &mac_req, sizeof(mac_req),
                AIC8800D_MM_GET_MAC_ADDR_CFM, &mac_cfm, sizeof(mac_cfm),
                __aic8800d_init_done_cb);
        break;

    case 5:
        memcpy(priv->mac_addr, mac_cfm.mac_addr, 6);
        priv->mac_addr_valid = true;
        memcpy(wifi->mac, mac_cfm.mac_addr, 6);
        vsf_wifi_aic8800d_trace_flow("aic8800d: MAC="
                "%02X:%02X:%02X:%02X:%02X:%02X" VSF_TRACE_CFG_LINEEND,
                mac_cfm.mac_addr[0], mac_cfm.mac_addr[1], mac_cfm.mac_addr[2],
                mac_cfm.mac_addr[3], mac_cfm.mac_addr[4], mac_cfm.mac_addr[5]);

        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_RESET_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&reset_req, 0, sizeof(reset_req));
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_RESET_REQ,
                &reset_req, 0 /* no param, matches Linux */,
                AIC8800D_MM_RESET_CFM, &reset_cfm, sizeof(reset_cfm),
                __aic8800d_init_done_cb);
        break;

    case 6:
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_VERSION_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&version_req, 0, sizeof(version_req));
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_VERSION_REQ,
                &version_req, 0 /* no param, matches Linux */,
                AIC8800D_MM_VERSION_CFM, &version_cfm, sizeof(version_cfm),
                __aic8800d_init_done_cb);
        break;

    case 7:
        vsf_wifi_aic8800d_trace_flow("aic8800d: FW version=0x%08X"
                VSF_TRACE_CFG_LINEEND, version_cfm.version_lmac);
        vsf_wifi_aic8800d_trace_flow("aic8800d: ME_CONFIG_REQ"
                VSF_TRACE_CFG_LINEEND);
        {
            /* ME_CONFIG copied byte-for-byte (including the 112-byte length)
             * from the golden Linux usbmon (aic_linux_init.pcap, id=0x1400).
             * Field-wise construction is NOT equivalent: the golden carries a
             * full HT capability (ht_capa_info=0x0963, a_mpdu_param=0x1f),
             * VHT capa info, HE caps and VHT mcs maps (0xFFFE = 1x1 MCS0-9). */
            static const uint8_t __me_config_golden[112] = {
                0x63, 0x09, 0x1f, 0xff, 0x00, 0x00, 0x00, 0x01,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x00, 0x01,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x32, 0x71, 0x98, 0x03, 0xfe, 0xff, 0x86, 0x01,
                0xfe, 0xff, 0x86, 0x01, 0x00, 0x00, 0x02, 0x00,
                0x00, 0x00, 0x06, 0xe0, 0x2b, 0x58, 0x0d, 0xc0,
                0xcf, 0x04, 0x02, 0x30, 0x00, 0x00, 0xfe, 0xff,
                0xfe, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                0xff, 0xff, 0x38, 0x1c, 0xc7, 0x07, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                0x00, 0x00, 0x00, 0x00, 0xe8, 0x03, 0x02, 0x01,
                0x01, 0x01, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00,
            };
            priv->init_step++;
            __aic8800d_send_msg(wifi, AIC8800D_ME_CONFIG_REQ,
                    __me_config_golden, sizeof(__me_config_golden),
                    AIC8800D_ME_CONFIG_CFM, NULL, 0,
                    __aic8800d_init_done_cb);
        }
        break;

    case 8:
        vsf_wifi_aic8800d_trace_flow("aic8800d: ME_CHAN_CONFIG_REQ"
                VSF_TRACE_CFG_LINEEND);
        {
            struct aic8800d_me_chan_config_req req;
            memset(&req, 0, sizeof(req));

            /* 2.4GHz channels 1-14 */
            req.chan2G4_cnt = AIC8800D_MAC_DOMAINCHANNEL_24G_MAX;
            for (int i = 0; i < AIC8800D_MAC_DOMAINCHANNEL_24G_MAX; i++) {
                req.chan2G4[i].band = 0; /* PHY_BAND_2G4 */
                if (i < 13) {
                    req.chan2G4[i].freq = (aic_u16)(2412 + i * 5);
                } else {
                    req.chan2G4[i].freq = 2484; /* channel 14 */
                }
                req.chan2G4[i].tx_power = 20;
            }

            /* 5GHz common channels */
            static const uint16_t __aic8800d_5g_freqs[] = {
                5180, 5200, 5220, 5240, 5260, 5280, 5300, 5320,
                5500, 5520, 5540, 5560, 5580, 5600, 5620, 5640,
                5660, 5680, 5700, 5720, 5745, 5765, 5785, 5805,
                5825, 5845, 5865, 5885,
            };
            req.chan5G_cnt = dimof(__aic8800d_5g_freqs);
            if (req.chan5G_cnt > AIC8800D_MAC_DOMAINCHANNEL_5G_MAX)
                req.chan5G_cnt = AIC8800D_MAC_DOMAINCHANNEL_5G_MAX;
            for (int i = 0; i < req.chan5G_cnt; i++) {
                req.chan5G[i].band = 1; /* PHY_BAND_5G */
                req.chan5G[i].freq = __aic8800d_5g_freqs[i];
                req.chan5G[i].tx_power = 20;
            }

            priv->init_step++;
            __aic8800d_send_msg(wifi, AIC8800D_ME_CHAN_CONFIG_REQ,
                    &req, sizeof(req),
                    AIC8800D_ME_CHAN_CONFIG_CFM, NULL, 0,
                    __aic8800d_init_done_cb);
        }
        break;

    case 9:
        /* Linux sends MM_SET_COEX_REQ (bt_on=1, enable_nullcts=1) before
         * MM_START_REQ; without it the firmware's BT/WiFi coexistence logic
         * can suppress the WiFi data path. */
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_SET_COEX_REQ"
                VSF_TRACE_CFG_LINEEND);
        {
            struct aic8800d_mm_set_coex_req coex_req;
            memset(&coex_req, 0, sizeof(coex_req));
            coex_req.bt_on         = 1;
            coex_req.enable_nullcts = 1;
            priv->init_step++;
            __aic8800d_send_msg(wifi, AIC8800D_MM_SET_COEX_REQ,
                    &coex_req, sizeof(coex_req),
                    AIC8800D_MM_SET_COEX_CFM, NULL, 0,
                    __aic8800d_init_done_cb);
        }
        break;

    case 10:
        /* Linux sends MM_START_REQ (rwnx_open) only after ME_CONFIG_REQ and
         * ME_CHAN_CONFIG_REQ have been programmed at probe time. Keep the same
         * order: starting the MAC before the channel table is configured makes
         * the firmware reject SM_CONNECT_REQ with CO_BAD_PARAM. */
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_START_REQ"
                VSF_TRACE_CFG_LINEEND);
        {
            struct aic8800d_mm_start_req start_req;
            memset(&start_req, 0, sizeof(start_req));
            start_req.uapsd_timeout = 300;
            start_req.lp_clk_accuracy = 20;
            priv->init_step++;
            __aic8800d_send_msg(wifi, AIC8800D_MM_START_REQ,
                    &start_req, sizeof(start_req),
                    AIC8800D_MM_START_CFM, &start_cfm, sizeof(start_cfm),
                    __aic8800d_init_done_cb);
        }
        break;

    case 11:
        if (0 == (priv->mac_addr[0] | priv->mac_addr[1] | priv->mac_addr[2]
                  | priv->mac_addr[3] | priv->mac_addr[4]
                  | priv->mac_addr[5])) {
            /* A zero MAC cannot be used for VIF registration or DHCP.
             * Generate a deterministic locally-administered MAC from the
             * die's identity word. */
            priv->mac_addr[0] = 0x02;   /* locally administered */
            priv->mac_addr[1] = 0xD1;
            priv->mac_addr[2] = 0x26;
            priv->mac_addr[3] = (uint8_t)(priv->chip_id_word >> 16);
            priv->mac_addr[4] = (uint8_t)(priv->chip_id_word >> 8);
            priv->mac_addr[5] = (uint8_t)priv->chip_id_word;
            memcpy(priv->wifi->mac, priv->mac_addr, 6);
            vsf_wifi_aic8800d_trace_flow("aic8800d: MAC fallback (chipid)="
                    "%02X:%02X:%02X:%02X:%02X:%02X" VSF_TRACE_CFG_LINEEND,
                    priv->mac_addr[0], priv->mac_addr[1], priv->mac_addr[2],
                    priv->mac_addr[3], priv->mac_addr[4], priv->mac_addr[5]);
        }
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_ADD_IF_REQ"
                VSF_TRACE_CFG_LINEEND);
        memset(&add_if_req, 0, sizeof(add_if_req));
        memcpy(&add_if_req.addr, priv->mac_addr, 6);
        add_if_req.type = 0; /* VIF_STA */
        priv->init_step++;
        __aic8800d_send_msg(wifi, AIC8800D_MM_ADD_IF_REQ,
                &add_if_req, sizeof(add_if_req),
                AIC8800D_MM_ADD_IF_CFM, &add_if_cfm, sizeof(add_if_cfm),
                __aic8800d_init_done_cb);
        break;

    case 12:
        priv->vif_idx = add_if_cfm.inst_nbr;
        vsf_wifi_aic8800d_trace_flow("aic8800d: vif_idx=%u status=%u"
                VSF_TRACE_CFG_LINEEND, add_if_cfm.inst_nbr, add_if_cfm.status);

        /* Linux probe does NOT send MM_SET_FILTER_REQ (firmware default RX
         * filter is used); matching it.  Do not restrict the filter below the
         * firmware default. */
        priv->init_step++;
        __aic8800d_init_done_cb(wifi, VSF_ERR_NONE);
        break;

    case 13:
        vsf_wifi_aic8800d_trace_info("aic8800d: init done" VSF_TRACE_CFG_LINEEND);
        vsf_callback_timer_remove(&priv->init_wd_timer);
        if (priv->init_done != NULL) {
            vsf_wifi_done_t done = priv->init_done;
            priv->init_done = NULL;
            done(wifi, VSF_ERR_NONE);
        }
        break;

    default:
        break;
    }
}

/*============================ CHIP DRIVER HOOKS =============================*/

/*============================ FIRMWARE LOAD =================================*/

static void __aic8800d_fw_done(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    vsf_wifi_done_t done = priv->fw_done;

    priv->fw_done = NULL;
    /* a pending PWRON settle must not resume a finished chain */
    vsf_callback_timer_remove(&priv->patch_settle_timer);
    priv->patch_settle_resume = NULL;
    /* fw_buf points to embedded const array; do not free. */
    priv->fw_buf = NULL;
    priv->fw_size   = 0;
    priv->fw_offset = 0;

    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d: firmware load failed (%d)"
                VSF_TRACE_CFG_LINEEND, err);
    } else {
        vsf_wifi_aic8800d_trace_info("aic8800d: firmware load completed"
                VSF_TRACE_CFG_LINEEND);
        /* fw is up: its flow-control credit service starts serving now */
        vsf_wifi_aic8800d_sdio_set_fw_running(true);
    }

    if (done != NULL) {
        done(wifi, err);
    }
}

/* D80-breed download chain(variant selection, runtime patch config, boot
 * patch table, main image upload, D80 system config). Not compiled in the
 * DC breed - the DC machine below reuses the fw_* fields only. */
#if VSF_WIFI_AIC8800D_PROTO_DC != ENABLED

/* download-failure hook the shared SDIO transport calls(poll exhaustion, TX
 * errors): the DC breed defines it below, the D80 breed maps it onto
 * fw_done like every other chain abort */
void vsf_wifi_aic8800d_dl_fail(vsf_wifi_t *wifi)
{
    __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
}

static void __aic8800d_fw_step(vsf_wifi_t *wifi, vsf_err_t err);

static void __aic8800d_fw_next(vsf_wifi_t *wifi, vsf_err_t err)
{
    if (err != VSF_ERR_NONE) {
        __aic8800d_fw_done(wifi, err);
        return;
    }
    __aic8800d_fw_step(wifi, VSF_ERR_NONE);
}

static void __aic8800d_patch_config_step(vsf_wifi_t *wifi, vsf_err_t err);
static void __aic8800d_rf_config_step(vsf_wifi_t *wifi, vsf_err_t err);

static void __aic8800d_patch_config_next(vsf_wifi_t *wifi, vsf_err_t err)
{
    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d: patch config failed (%d)"
                VSF_TRACE_CFG_LINEEND, err);
        __aic8800d_fw_done(wifi, err);
        return;
    }
    __aic8800d_patch_config_step(wifi, VSF_ERR_NONE);
}

static void __aic8800d_patch_config_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_read_req rd_req;
    struct aic8800d_dbg_mem_write_req wr_req;
    struct aic8800d_dbg_start_app_req start_req;
    uint32_t addr;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }

    switch (priv->patch_step) {
    case 0:
        vsf_wifi_aic8800d_trace_flow("aic8800d: patch config start"
                VSF_TRACE_CFG_LINEEND);
        rd_req.mem_addr = AIC8800D_FW_LOAD_ADDR + 0x0198;
        priv->patch_step = 1;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->patch_rd_cfm, sizeof(priv->patch_rd_cfm),
                __aic8800d_patch_config_next);
        break;

    case 1:
        priv->config_base = priv->patch_rd_cfm.mem_data;
        vsf_wifi_aic8800d_trace_debug("aic8800d: config_base=0x%08X"
                VSF_TRACE_CFG_LINEEND, priv->config_base);
        rd_req.mem_addr = AIC8800D_FW_LOAD_ADDR + 0x01A0;
        priv->patch_step = 2;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->patch_rd_cfm, sizeof(priv->patch_rd_cfm),
                __aic8800d_patch_config_next);
        break;

    case 2:
        priv->patch_str_base = priv->patch_rd_cfm.mem_data;
        vsf_wifi_aic8800d_trace_debug("aic8800d: patch_str_base=0x%08X"
                VSF_TRACE_CFG_LINEEND, priv->patch_str_base);
        rd_req.mem_addr = AIC8800D_FW_LOAD_ADDR + 0x01C;
        priv->patch_step = 3;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->patch_rd_cfm, sizeof(priv->patch_rd_cfm),
                __aic8800d_patch_config_next);
        break;

    case 3:
        priv->fw_version = priv->patch_rd_cfm.mem_data;
        vsf_wifi_aic8800d_trace_debug("aic8800d: fw_version=0x%08X"
                VSF_TRACE_CFG_LINEEND, priv->fw_version);
        if (priv->fw_version > 0x06090100) {
            rd_req.mem_addr = AIC8800D_FW_LOAD_ADDR + 0x01A4;
            priv->patch_step = 4;
            __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                    &rd_req, sizeof(rd_req),
                    AIC8800D_DBG_MEM_READ_CFM, &priv->patch_rd_cfm, sizeof(priv->patch_rd_cfm),
                    __aic8800d_patch_config_next);
        } else {
            priv->patch_buff_base = 0x001D7000;
            priv->patch_step = 5;
            __aic8800d_patch_config_step(wifi, VSF_ERR_NONE);
        }
        break;

    case 4:
        priv->patch_buff_base = priv->patch_rd_cfm.mem_data;
        vsf_wifi_aic8800d_trace_debug("aic8800d: patch_buff_base=0x%08X"
                VSF_TRACE_CFG_LINEEND, priv->patch_buff_base);
        priv->patch_step = 5;
        /* fall through */

    case 5: {
        uint32_t offset;
        if (priv->patch_str_base == 0) {
            __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
            return;
        }
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->magic_num - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = AIC8800D_PATCH_MAGIC_NUM;
        priv->patch_step = 6;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 6: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->magic_num_2 - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = AIC8800D_PATCH_MAGIC_NUM_2;
        priv->patch_step = 7;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 7: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->pair_start - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = priv->patch_buff_base;
        priv->patch_step = 8;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 8: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->pair_count - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = AIC8800D_PATCH_TBL_COUNT;
        priv->patch_step = 9;
        priv->patch_write_idx = 0;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 9:
        if (priv->patch_write_idx >= AIC8800D_PATCH_TBL_COUNT) {
            priv->patch_step = 11;
            __aic8800d_patch_config_step(wifi, VSF_ERR_NONE);
            return;
        }
        wr_req.mem_addr = priv->patch_buff_base + 8 * priv->patch_write_idx;
        wr_req.mem_data = __aic8800d_patch_tbl[priv->patch_write_idx][0] + priv->config_base;
        priv->patch_step = 10;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;

    case 10:
        wr_req.mem_addr = priv->patch_buff_base + 8 * priv->patch_write_idx + 4;
        wr_req.mem_data = __aic8800d_patch_tbl[priv->patch_write_idx][1];
        priv->patch_write_idx++;
        priv->patch_step = 9;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;

    case 11: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->block_size[0] - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = 0;
        priv->patch_step = 12;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 12: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->block_size[1] - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = 0;
        priv->patch_step = 13;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 13: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->block_size[2] - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = 0;
        priv->patch_step = 14;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 14: {
        uint32_t offset;
        offset = (uint32_t)((uint8_t *)&((struct aic8800d_patch_desc *)0)->block_size[3] - (uint8_t *)0);
        wr_req.mem_addr = priv->patch_str_base + offset;
        wr_req.mem_data = 0;
        priv->patch_step = 15;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                __aic8800d_patch_config_next);
        break;
    }

    case 15:
        vsf_wifi_aic8800d_trace_flow("aic8800d: patch config done"
                VSF_TRACE_CFG_LINEEND);
        /* Proceed to RF config, then start app */
        priv->rf_cfg_idx = 0;
        __aic8800d_rf_config_step(wifi, VSF_ERR_NONE);
        break;

    default:
        __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
        break;
    }
}

static void __aic8800d_rf_config_step(vsf_wifi_t *wifi, vsf_err_t err);

static void __aic8800d_rf_config_next(vsf_wifi_t *wifi, vsf_err_t err)
{
    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d: rf config failed (%d)"
                VSF_TRACE_CFG_LINEEND, err);
        __aic8800d_fw_done(wifi, err);
        return;
    }
    __aic8800d_rf_config_step(wifi, VSF_ERR_NONE);
}

static void __aic8800d_rf_config_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_mask_write_req req;
    struct aic8800d_dbg_start_app_req start_req;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }

    if (priv->rf_cfg_idx >= AIC8800D_RF_CFG_COUNT) {
        vsf_wifi_aic8800d_trace_flow("aic8800d: rf config done"
                VSF_TRACE_CFG_LINEEND);
        memset(&start_req, 0, sizeof(start_req));
        start_req.boot_addr = AIC8800D_FW_LOAD_ADDR;
        start_req.boot_type = AIC8800D_FW_START_APP_TYPE;
        /* Linux driver does not wait for DBG_START_APP_CFM; the device may
         * reboot/run the firmware immediately after this command. */
        __aic8800d_send_msg(wifi, AIC8800D_DBG_START_APP_REQ,
                &start_req, sizeof(start_req),
                0, NULL, 0,
                NULL);
        __aic8800d_fw_done(wifi, VSF_ERR_NONE);
        return;
    }

    req.mem_addr = __aic8800d_rf_cfg[priv->rf_cfg_idx][0];
    req.mem_mask = __aic8800d_rf_cfg[priv->rf_cfg_idx][1];
    req.mem_data = __aic8800d_rf_cfg[priv->rf_cfg_idx][2];
    priv->rf_cfg_idx++;

    vsf_wifi_aic8800d_trace_debug("aic8800d: rf config @0x%08X mask=0x%08X data=0x%08X"
            VSF_TRACE_CFG_LINEEND, req.mem_addr, req.mem_mask, req.mem_data);

    __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_MASK_WRITE_REQ,
            &req, sizeof(req),
            AIC8800D_DBG_MEM_MASK_WRITE_CFM, NULL, 0,
            __aic8800d_rf_config_next);
}
#endif      /* !PROTO_DC(D80 download chain, part 1 - family-neutral helpers
             * below serve both breeds: the DC bt phase(100-106) parses the
             * bt patch table too) */

static uint32_t __aic8800d_get_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8)
            | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
/* Parse the AICBT_PT_INF record(type 0) of the patch table for the boot
 * image upload addresses, replicating aicbt_patch_info_unpack() semantics:
 * the record data is u32 pairs {adid_addrinf, addr_adid, patch_addrinf,
 * addr_patch, reset_addr, reset_val, adid_flag_addr, adid_flag,
 * ext_patch_nb_addr, ext_patch_nb, [ext (id, addr) pairs...]}. ext ids are
 * ignored(SDK uploads the same EXT image to every ext address). */
static bool __aic8800d_bt_inf_parse(const uint8_t *table, uint32_t size,
        uint32_t *addr_adid, uint32_t *addr_patch, uint32_t *addr_ext,
        uint32_t *ext_nb)
{
    uint32_t offset = 16;       /* AICBT_PT_TAG */

    if ((size < 16) || memcmp(table, "AICBT_PT_TAG", 12)) {
        return false;
    }
    while (offset + 24 <= size) {
        uint32_t type = __aic8800d_get_le32(table + offset + 16);
        uint32_t len  = __aic8800d_get_le32(table + offset + 20);
        const uint8_t *data = table + offset + 24;

        offset += 24;
        if (type >= 1000 || len == 0) {
            continue;
        }
        if (offset + len * 8 > size) {
            return false;
        }
        if (0 == type) {        /* AICBT_PT_INF */
            if (len < 4) {
                return false;
            }
            *addr_adid  = __aic8800d_get_le32(data + 1 * 4);
            *addr_patch = __aic8800d_get_le32(data + 3 * 4);
            *ext_nb     = len > 5 ? __aic8800d_get_le32(data + 9 * 4) : 0;
            *addr_ext   = *ext_nb > 0 ? __aic8800d_get_le32(data + 11 * 4) : 0;
            return true;
        }
        offset += len * 8;
    }
    return false;
}
#endif

/* Select the firmware bundle for the attached chip and log it.
 * The default bundle is the AIC8800D80 U02 USB-transport image(the Mercury/
 * TP-Link dongle baseline); SDIO-attached dies(D126 in-package AIC8800D40L
 * among them) take the SDIO build embedded in
 * vsf_wifi_aic8800d_firmware_sdio.c, with the h_u02 image for chip_sub_rev 2
 * chosen at runtime. Key further variants on chip_rev / chip_sub_rev / USB
 * VID:PID here when adding more AIC8800D series chips - always verify the
 * image matches the chip, otherwise the download stalls or the firmware
 * misbehaves (e.g. no data forwarding). */
#if VSF_WIFI_AIC8800D_USE_SDIO_FW == ENABLED
extern const uint8_t __aic8800d_sdio_fw_u02[];
extern const uint32_t __aic8800d_sdio_fw_u02_size;
#if VSF_WIFI_AIC8800D_SDIO_FW_H_U02 == ENABLED
extern const uint8_t __aic8800d_sdio_fw_h_u02[];
extern const uint32_t __aic8800d_sdio_fw_h_u02_size;
#endif
extern const uint8_t __aic8800d_sdio_adid[];
extern const uint32_t __aic8800d_sdio_adid_size;
extern const uint8_t __aic8800d_sdio_patch[];
extern const uint32_t __aic8800d_sdio_patch_size;
extern const uint8_t __aic8800d_sdio_patch_ext0[];
extern const uint32_t __aic8800d_sdio_patch_ext0_size;
extern const uint8_t __aic8800d_sdio_patch_table[];
extern const uint32_t __aic8800d_sdio_patch_table_size;
#endif

static vsf_err_t __aic8800d_fw_select_variant(aic8800d_priv_t *priv)
{
    aic8800d_fw_variant_t *v = &priv->fw_variant;
    memset(v, 0, sizeof(*v));

#if VSF_WIFI_AIC8800D_USE_SDIO_FW == ENABLED
    if ((priv->bus_ops != NULL) && priv->bus_ops->is_sdio) {
        /* chip_sub_rev: 1 -> u02, 2 -> h_u02(SDK aic_fw.c:331-346). The
         * sub-rev is not latched from the die yet(only chip_rev is), so the
         * u02 image runs by default - a bring-up item, see
         * ref/wifi_bt.md section 7 item 1. */
        const uint8_t *fw = __aic8800d_sdio_fw_u02;
        uint32_t fw_size = __aic8800d_sdio_fw_u02_size;
        const char *name = "aic8800d80-sdio-u02";
        if (priv->chip_rev == 0xFE) {          /* placeholder for sub_rev 2 */
#if VSF_WIFI_AIC8800D_SDIO_FW_H_U02 == ENABLED
            fw = __aic8800d_sdio_fw_h_u02;
            fw_size = __aic8800d_sdio_fw_h_u02_size;
            name = "aic8800d80-sdio-h_u02";
#else
            /* the h_u02 image is not embedded(VSF_WIFI_AIC8800D_SDIO_FW_H_U02
             * DISABLED): fail the download chain loudly rather than feed the
             * die the wrong-variant image(ref/plan/wifi.md 2 P5) */
            vsf_wifi_aic8800d_trace_error("aic8800d: die asks for h_u02 but"
                    " VSF_WIFI_AIC8800D_SDIO_FW_H_U02 is DISABLED"
                    VSF_TRACE_CFG_LINEEND);
            return VSF_ERR_NOT_SUPPORT;
#endif
        }

        v->name        = name;
        v->img[AIC8800D_FW_IMG_MAIN].addr = AIC8800D_FW_LOAD_ADDR;
        v->img[AIC8800D_FW_IMG_MAIN].data = fw;
        v->img[AIC8800D_FW_IMG_MAIN].size = fw_size;
        v->patch_table      = __aic8800d_sdio_patch_table;
        v->patch_table_size = __aic8800d_sdio_patch_table_size;
#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
        /* BT boot chain(SDK aicbt_init -> aicbt_patch_trap_data_load): the
         * adid and boot-patch images are uploaded to the AICBT_PT_INF record
         * addresses BEFORE the patch-table direct writes, both through the
         * existing DBG_MEM(BLOCK_)WRITE chain below. This table build has
         * ext_patch_nb == 0, so the ext slot stays empty(ext0/ext1 unused:
         * the SDK FW_PATCH_8800D80_U02_EXT1 record has no consumer either). */
        {
            uint32_t addr_adid = 0, addr_patch = 0, addr_ext = 0, ext_nb = 0;
            if (__aic8800d_bt_inf_parse(v->patch_table, v->patch_table_size,
                    &addr_adid, &addr_patch, &addr_ext, &ext_nb)) {
                v->img[AIC8800D_FW_IMG_ADID].addr  = addr_adid;
                v->img[AIC8800D_FW_IMG_ADID].data  = (const uint8_t *)__aic8800d_sdio_adid;
                v->img[AIC8800D_FW_IMG_ADID].size  = __aic8800d_sdio_adid_size;
                v->img[AIC8800D_FW_IMG_PATCH].addr = addr_patch;
                v->img[AIC8800D_FW_IMG_PATCH].data = (const uint8_t *)__aic8800d_sdio_patch;
                v->img[AIC8800D_FW_IMG_PATCH].size = __aic8800d_sdio_patch_size;
                if (ext_nb > 0) {
                    v->img[AIC8800D_FW_IMG_EXT].addr = addr_ext;
                    v->img[AIC8800D_FW_IMG_EXT].data = (const uint8_t *)__aic8800d_sdio_patch_ext0;
                    v->img[AIC8800D_FW_IMG_EXT].size = __aic8800d_sdio_patch_ext0_size;
                }
                vsf_wifi_aic8800d_trace_debug("aic8800d: bt boot chain adid@0x%08X patch@0x%08X ext=%u"
                        VSF_TRACE_CFG_LINEEND, addr_adid, addr_patch, (unsigned int)ext_nb);
            } else {
                vsf_wifi_aic8800d_trace_error("aic8800d: no AICBT_PT_INF record, bt boot chain skipped"
                        VSF_TRACE_CFG_LINEEND);
            }
        }
#else
        (void)__aic8800d_sdio_adid; (void)__aic8800d_sdio_patch; (void)__aic8800d_sdio_patch_ext0;
#endif

        vsf_wifi_aic8800d_trace_flow("aic8800d: fw variant=%s chip_rev=0x%02X size=%u"
                VSF_TRACE_CFG_LINEEND, v->name, priv->chip_rev,
                v->img[AIC8800D_FW_IMG_MAIN].size);
        return VSF_ERR_NONE;
    }
#endif

#if VSF_WIFI_AIC8800D_USE_USB_FW == ENABLED
    v->name        = "aic8800d80-u02";
    v->img[AIC8800D_FW_IMG_MAIN].addr = AIC8800D_FW_LOAD_ADDR;
    v->img[AIC8800D_FW_IMG_MAIN].data = __aic8800d_firmware_data;
    v->img[AIC8800D_FW_IMG_MAIN].size = __aic8800d_firmware_size;
    v->patch_table      = __aic8800d_patch_table_data;
    v->patch_table_size = __aic8800d_patch_table_size;

    vsf_wifi_aic8800d_trace_flow("aic8800d: fw variant=%s chip_rev=0x%02X size=%u"
            VSF_TRACE_CFG_LINEEND, v->name, priv->chip_rev,
            v->img[AIC8800D_FW_IMG_MAIN].size);
    return VSF_ERR_NONE;
#else
    /* non-SDIO attach with the USB bundle compiled out: no image to serve */
    vsf_wifi_aic8800d_trace_error("aic8800d: USB bundle not embedded"
                    " (VSF_WIFI_AIC8800D_USE_USB_FW DISABLED)"
                    VSF_TRACE_CFG_LINEEND);
    return VSF_ERR_NOT_SUPPORT;
#endif
}

static void __aic8800d_fw_set_image(aic8800d_priv_t *priv, uint8_t idx)
{
    priv->fw_addr   = priv->fw_variant.img[idx].addr;
    priv->fw_buf    = (uint8_t *)priv->fw_variant.img[idx].data;
    priv->fw_size   = priv->fw_variant.img[idx].size;
    priv->fw_offset = 0;
}

/* Parse the embedded fw_patch_table_8800d80_u02.bin into a flat (addr, value)
 * write list, replicating aicbt_patch_table_load(): records of
 * [name 16B][type u32][len u32][len * (addr,value) pairs], skip type 0x06
 * (version string) and type >= 1000 / len == 0; fill BTMODE host fields. */
#define AIC8800D_PT_REC_BTMODE    3
#define AIC8800D_PT_REC_PWRON     4
#define AIC8800D_PT_REC_VER_INFO  6
static vsf_err_t __aic8800d_patch_table_parse(aic8800d_priv_t *priv)
{
    const uint8_t *p   = priv->fw_variant.patch_table;
    uint32_t size      = priv->fw_variant.patch_table_size;
    uint32_t offset    = 16; /* AICBT_PT_TAG */
    uint16_t count     = 0;
    bool is_sdio       = (priv->bus_ops != NULL) && priv->bus_ops->is_sdio;

    if (size < 16 || memcmp(p, "AICBT_PT_TAG", 12)) {
        return VSF_ERR_FAIL;
    }
    priv->patch_tbl_delay_idx = 0xFFFF;
    while (offset + 24 <= size && count < dimof(priv->patch_tbl_pairs)) {
        uint32_t type, len, i;
        offset += 16; /* name */
        type = __aic8800d_get_le32(p + offset);
        len  = __aic8800d_get_le32(p + offset + 4);
        offset += 8;
        if (type >= 1000 || len == 0) {
            continue;
        }
        if (offset + len * 8 > size) {
            return VSF_ERR_FAIL;
        }
        if (type == AIC8800D_PT_REC_VER_INFO) {
            offset += len * 8;
            continue;
        }
        for (i = 0; i < len && count < dimof(priv->patch_tbl_pairs); i++) {
            uint32_t addr = __aic8800d_get_le32(p + offset + i * 8);
            uint32_t val  = __aic8800d_get_le32(p + offset + i * 8 + 4);
            if (type == AIC8800D_PT_REC_BTMODE) {
                /* aicbt_patch_table_load() fills host-side fields (pairs 0-8
                 * only; later pairs keep the values from the file). USB
                 * bundle(D81): zeros, no bt fields. SDIO bundle(D80/D40L):
                 * the aicbt_info_880080 profile - EXCEPT flow control: the
                 * SDK default is ENABLE, but the D126 16550 driver has no
                 * RTS/CTS mode and an FC-enabled die waiting for host CTS
                 * would stall, so it is stamped DISABLE(deviation from the
                 * SDK default, see ref/plan/bt_hci.md). */
                if (is_sdio) {
                    switch (i) {
                    case 0:  val = 1;          break; /* hwinfo < 0 */
                    case 1:  val = 0xFFFFFFFF; break; /* hwinfo = -1 */
                    case 2:  val = 0;          break; /* cpmode: 0 on non-DC */
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
                    /* luban DC profile(aicbt_info_8800dc): BT_WIFI_COMBO */
                    case 3:  val = 1;          break; /* btmode = COMBO */
#else
                    case 3:  val = 2;          break; /* btmode = BT_ONLY */
#endif
                    case 4:  val = 2;          break; /* btport = UART */
                    case 5:  val = 1500000;    break; /* uart_baud = 1.5M */
#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
                    /* luban DC stamps ENABLE and runs its NimBLE H4 transport
                     * with CTSRTS+auto-flow(ble_hci_rtthread_uart.c:473) - the
                     * old DISABLE deviation left the die TX-gated on our RTS
                     * (measured 2026-12-02: hci silence). the d126 uart driver
                     * now asserts RTS on enable */
                    case 6:  val = 1;          break; /* flowctrl ENABLE(luban) */
#else
                    case 6:  val = 0;          break; /* flowctrl DISABLE(deviation) */
#endif
                    case 7:  val = 0;          break; /* lpm */
                    case 8:  val = 0x00006f2f; break; /* txpwr */
                    default: break;                   /* keep file value */
                    }
                } else {
                    switch (i) {
                    case 0:  val = 1;          break; /* hwinfo < 0 */
                    case 1:  val = 0xFFFFFFFF; break; /* hwinfo */
                    case 2:  val = 0;          break; /* cpmode = WORK */
                    case 3: case 4: case 5: case 6: case 7: case 8:
                             val = 0;          break; /* btmode..txpwr: none for D81 */
                    default: break;                   /* keep file value */
                    }
                }
            }
            priv->patch_tbl_pairs[count][0] = addr;
            priv->patch_tbl_pairs[count][1] = val;
            count++;
        }
        offset += len * 8;
        if (type == AIC8800D_PT_REC_PWRON) {
            /* SDK settles 500us after each PWRON record's writes */
            priv->patch_tbl_delay_idx = count;
        }
    }
    priv->patch_tbl_count = count;
    priv->patch_tbl_idx   = 0;
    return VSF_ERR_NONE;
}

/* PWRON settle(SDK aicbt: 500us after the record's writes). Realized as a
 * callback timer instead of a spin, so the kernel stays free during the
 * window: 1ms >= the SDK's 500us and matches the length of the spin it
 * replaces(the D126 CORET systimer runs at 4MHz, so ms granularity is
 * exact). */
static void __aic8800d_patch_settle_cb(vsf_callback_timer_t *timer)
{
    aic8800d_priv_t *priv = vsf_container_of(timer, aic8800d_priv_t,
            patch_settle_timer);
    vsf_wifi_done_t resume = priv->patch_settle_resume;

    priv->patch_settle_resume = NULL;
    if (resume != NULL) {
        resume(priv->wifi, VSF_ERR_NONE);
    }
}

/* Defer the walker to resume() until the settle window elapsed. The marker
 * patch_tbl_delay_idx is consumed here, so the resumed walker does not
 * re-enter the settle. */
static void __aic8800d_patch_settle(aic8800d_priv_t *priv,
        vsf_wifi_done_t resume)
{
    priv->patch_tbl_delay_idx = 0xFFFF;
    priv->patch_settle_resume = resume;
    if (VSF_ERR_NONE != vsf_callback_timer_add_ms(&priv->patch_settle_timer, 1)) {
        /* the walker is strictly sequential, so a busy timer cannot happen
         * unless something else armed it: fail explicitly, never spin */
        priv->patch_settle_resume = NULL;
        vsf_wifi_aic8800d_trace_error("aic8800d: patch settle timer busy"
                VSF_TRACE_CFG_LINEEND);
        __aic8800d_fw_done(priv->wifi, VSF_ERR_FAIL);
    }
}

/* Arm the settle timer for a download chain. MUST run before the chain
 * starts: the patch table walk lives in __aic8800d_firmware_load, which
 * runs BEFORE __aic8800d_init, and the kernel silently skips a NULL
 * on_timer(vsf_eda.c:1113) - a walker armed with no callback just stalls
 * forever with no error line. */
static void __aic8800d_patch_settle_init(aic8800d_priv_t *priv)
{
    vsf_callback_timer_remove(&priv->patch_settle_timer);
    vsf_callback_timer_init(&priv->patch_settle_timer);
    priv->patch_settle_timer.on_timer = __aic8800d_patch_settle_cb;
    priv->patch_settle_resume = NULL;
}

#if VSF_WIFI_AIC8800D_PROTO_DC != ENABLED
/* D80-breed download chain resumes(patch table walk + fw upload ladder) */

static void __aic8800d_patch_table_step(vsf_wifi_t *wifi, vsf_err_t err);

static void __aic8800d_patch_table_next(vsf_wifi_t *wifi, vsf_err_t err)
{
    if (err != VSF_ERR_NONE) {
        vsf_wifi_aic8800d_trace_error("aic8800d: patch table write failed (%d)"
                VSF_TRACE_CFG_LINEEND, err);
        __aic8800d_fw_done(wifi, err);
        return;
    }
    __aic8800d_patch_table_step(wifi, VSF_ERR_NONE);
}

static void __aic8800d_patch_table_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_write_req wr_req;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }

    if (priv->patch_tbl_count == 0) {
        if (__aic8800d_patch_table_parse(priv) != VSF_ERR_NONE) {
            vsf_wifi_aic8800d_trace_error("aic8800d: patch table parse failed"
                    VSF_TRACE_CFG_LINEEND);
            __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
            return;
        }
        vsf_wifi_aic8800d_trace_flow("aic8800d: patch table writes=%u"
                VSF_TRACE_CFG_LINEEND, priv->patch_tbl_count);
    }

    if (priv->patch_tbl_idx >= priv->patch_tbl_count) {
        /* boot patch table done -> upload the main firmware image */
        priv->fw_img_idx = 3;
        __aic8800d_fw_set_image(priv, 3);
        __aic8800d_fw_step(wifi, VSF_ERR_NONE);
        return;
    }

    /* SDK aicbt: 500us settle after the PWRON record's writes: deferred
     * with a callback timer instead of spinning the CPU. */
    if (priv->patch_tbl_idx == priv->patch_tbl_delay_idx) {
        __aic8800d_patch_settle(priv, __aic8800d_patch_table_step);
        return;
    }

    wr_req.mem_addr = priv->patch_tbl_pairs[priv->patch_tbl_idx][0];
    wr_req.mem_data = priv->patch_tbl_pairs[priv->patch_tbl_idx][1];
    priv->patch_tbl_idx++;
    __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
            &wr_req, sizeof(wr_req),
            AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
            __aic8800d_patch_table_next);
}

static void __aic8800d_fw_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    uint32_t chunk, remaining, param_len;
    uint8_t *param;
    struct aic8800d_dbg_mem_block_write_req *wr;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }

    if (priv->fw_offset >= priv->fw_size) {
        if (priv->fw_img_idx < 2) {
            /* ADID -> boot patch -> patch ext */
            priv->fw_img_idx++;
            __aic8800d_fw_set_image(priv, priv->fw_img_idx);
        } else if (priv->fw_img_idx == 2) {
            /* ext patch done -> boot patch table writes BEFORE the main
             * firmware image (Linux order: the table configures the RAM/patch
             * mapping that the main image download relies on) */
            __aic8800d_patch_table_step(wifi, VSF_ERR_NONE);
            return;
        } else {
            /* main firmware done -> runtime patch config */
            priv->patch_step = 0;
            __aic8800d_patch_config_step(wifi, VSF_ERR_NONE);
            return;
        }
    }

    remaining = priv->fw_size - priv->fw_offset;
    chunk = remaining > AIC8800D_FW_CHUNK_SIZE ? AIC8800D_FW_CHUNK_SIZE : remaining;

    param_len = (uint32_t)(sizeof(struct aic8800d_dbg_mem_block_write_req) + chunk);
    param = vsf_heap_malloc(param_len);
    if (NULL == param) {
        __aic8800d_fw_done(wifi, VSF_ERR_NOT_ENOUGH_RESOURCES);
        return;
    }
    memset(param, 0, param_len);

    wr = (struct aic8800d_dbg_mem_block_write_req *)param;
    wr->mem_addr = priv->fw_addr + priv->fw_offset;
    wr->mem_size = chunk;
    memcpy(wr->mem_data, priv->fw_buf + priv->fw_offset, chunk);

    priv->fw_offset += chunk;

    vsf_wifi_aic8800d_trace_debug("aic8800d: fw chunk @0x%08X size=%u"
            VSF_TRACE_CFG_LINEEND, wr->mem_addr, chunk);

    vsf_err_t send_err = __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_BLOCK_WRITE_REQ,
            param, (uint16_t)param_len,
            AIC8800D_DBG_MEM_BLOCK_WRITE_CFM, NULL, 0,
            __aic8800d_fw_next);

    vsf_heap_free(param);

    if (VSF_ERR_NONE != send_err) {
        __aic8800d_fw_done(wifi, send_err);
    }
}
#endif      /* !PROTO_DC(D80 download chain, first half) */

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
/* ---------------------------------------------------------------------------
 * DC protocol family(D126 in-package die, official PRODUCT_ID_AIC8800DC).
 * Mirrors luban-lite v1.3.3 rwnx_fdrv_init for the DC/DW branch:
 * system_config_8800dc -> rwnx_plat_patch_load(patch@0x180000 +
 * misc_ram) -> aicwf_patch_config_8800dc(wifisetting/ldpc/agc/txgain/
 * patch table) -> start_from_bootrom_8800dc(start_app DUMMY) ->
 * sdio_release_func2. The shared init chain then takes over(stack_start
 * without the 5G bit, rf-config gain tables, rf_calib). Map documented in
 * ref/plan/wifi.md 4.4. The D80 chain is not compiled in this breed, so
 * the fw_* download fields are reused for the block uploads.
 * ------------------------------------------------------------------------ */
#define AIC8800D_DC_ROM_PATCH_ADDR       0x00180000
#define AIC8800D_DC_RAM_FMAC_ADDR        0x00120000
#define AIC8800D_DC_CFG_BASE             0x10164
#define AIC8800D_DC_START_APP_DUMMY      5

/* aicwf_compat_8800dc.c syscfg_tbl_8800dc */
static const uint32_t __aic8800d_dc_syscfg[][2] = {
    {0x40500010, 0x00000004},
    {0x40500010, 0x00000006},          /* 160m clk */
};
/* syscfg_tbl_8800dc_sdio_u02(chip_mcu_id == 0 only) */
static const uint32_t __aic8800d_dc_syscfg_sdio_u02[][2] = {
    {0x40030000, 0x00036DA4},          /* loop forever after assert_err */
    {0x0011E800, 0xE7FE4070},
    {0x40030084, 0x0011E800},
    {0x40030080, 0x00000001},
    {0x4010001C, 0x00000000},
};
/* syscfg_tbl_masked_8800dc, VRF_DCDC rows(walker stops on the zero row,
 * exactly like the official loop) */
static const uint32_t __aic8800d_dc_syscfg_masked[][3] = {
    {0x7000216C, (0x3 << 2), (0x1 << 2)},
    {0x700021BC, (0x3 << 2), (0x1 << 2)},
    {0x70002118, ((0x7 << 4) | (0x1 << 7)), ((0x2 << 4) | (0x1 << 7))},
    {0x70002104, ((0x3F << 0) | (0x1 << 6)), ((0x2 << 0) | (0x1 << 6))},
    {0x7000210C, ((0x3F << 0) | (0x1 << 6)), ((0x2 << 0) | (0x1 << 6))},
    {0x70002170, (0xF << 0), (0x1 << 0)},
    {0x70002190, (0x3F << 0), (24 << 0)},
    {0x700021CC, ((0x7 << 4) | (0x1 << 7)), ((0x0 << 4) | (0x0 << 7))},
    {0x700010A0, (0x1 << 11), (0x1 << 11)},
    {0x70001034, ((0x1 << 20) | (0x7 << 26)), ((0x0 << 20) | (0x2 << 26))},
    {0x70001038, (0x1 << 8), (0x1 << 8)},
    {0x70001094, (0x3 << 2), (0x0 << 2)},
    {0x700021D0, ((0x1 << 5) | (0x1 << 6)), ((0x1 << 5) | (0x1 << 6))},
    {0x70001000, ((0x1 << 0) | (0x1 << 20) | (0x1 << 22)),
                 ((0x1 << 0) | (0x1 << 20) | (0x0 << 22))},
    {0x70001028, (0xf << 2), (0x1 << 2)},
    {0x00000000, 0x00000000, 0x00000000},
};
/* syscfg_tbl_masked_8800dc_h(chip_id & 0xC0 == 0xC0) */
static const uint32_t __aic8800d_dc_syscfg_masked_h[][3] = {
    {0x7000216C, ((0x3 << 2) | (0x3 << 4)), ((0x2 << 2) | (0x2 << 4))},
    {0x70002138, (0xFF << 0), (0xFF << 0)},
    {0x7000213C, (0xFF << 0), (0xFF << 0)},
    {0x70002144, (0xFF << 0), (0xFF << 0)},
    {0x700021BC, (0x3 << 2), (0x1 << 2)},
    {0x70002118, ((0x7 << 4) | (0x1 << 7)), ((0x2 << 4) | (0x1 << 7))},
    {0x70002104, ((0x3F << 0) | (0x1 << 6)), ((0x2 << 0) | (0x1 << 6))},
    {0x7000210C, ((0x3F << 0) | (0x1 << 6)), ((0x2 << 0) | (0x1 << 6))},
    {0x70002170, (0xF << 0), (0x1 << 0)},
    {0x70002190, (0x3F << 0), (24 << 0)},
    {0x700021CC, ((0x7 << 4) | (0x1 << 7)), ((0x0 << 4) | (0x0 << 7))},
    {0x700010A0, (0x1 << 11), (0x1 << 11)},
    {0x70001038, (0x1 << 8), (0x1 << 8)},
    {0x70001094, (0x3 << 2), (0x0 << 2)},
    {0x700021D0, ((0x1 << 5) | (0x1 << 6)), ((0x1 << 5) | (0x1 << 6))},
    {0x70001000, ((0x1 << 0) | (0x1 << 20) | (0x1 << 22)),
                 ((0x1 << 0) | (0x1 << 20) | (0x0 << 22))},
    {0x70001028, (0xf << 2), (0x1 << 2)},
    {0x00000000, 0x00000000, 0x00000000},
};
/* patch_tbl_wifisetting_8800dc_u02(no bus-pwrctrl build). the 0x0124 row
 * also flips the die's SDIO routing - the transport RX moves to func1
 * right after this write(official func_flag_rx=false) */
static const uint32_t __aic8800d_dc_wifisetting[][2] = {
    {0x0124, 0x01001E01},
};

static void __aic8800d_dc_step(vsf_wifi_t *wifi, vsf_err_t err);
#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
static void __aic8800d_dc_bt_tbl_step(vsf_wifi_t *wifi, vsf_err_t err);
static bool __aic8800d_bt_inf_parse(const uint8_t *table, uint32_t size,
        uint32_t *addr_adid, uint32_t *addr_patch, uint32_t *addr_ext,
        uint32_t *ext_nb);
#endif
static vsf_err_t __aic8800d_patch_table_parse(aic8800d_priv_t *priv);

/* streams priv->fw_buf -> priv->fw_addr in dc_blk_chunk-sized message
 * chunks(0 = whole image in one message), chaining back into the DC machine;
 * chunk sizes follow the official callers: patch 1024B
 * (rwnx_plat_bin_fw_upload_2), ldpc/agc 512B (aicwf_patch_config_8800dc),
 * txgain one message */
static void __aic8800d_dc_blk_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_block_write_req *wr;
    uint32_t chunk, remaining, param_len;
    uint8_t *param;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }
    if (priv->fw_offset >= priv->fw_size) {
        __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        return;
    }
    remaining = priv->fw_size - priv->fw_offset;
    chunk = (priv->dc_blk_chunk != 0) && (remaining > priv->dc_blk_chunk)
            ? priv->dc_blk_chunk : remaining;

    param_len = (uint32_t)(sizeof(*wr) + chunk);
    param = vsf_heap_malloc(param_len);
    if (NULL == param) {
        __aic8800d_fw_done(wifi, VSF_ERR_NOT_ENOUGH_RESOURCES);
        return;
    }
    memset(param, 0, param_len);
    wr = (struct aic8800d_dbg_mem_block_write_req *)param;
    wr->mem_addr = priv->fw_addr + priv->fw_offset;
    wr->mem_size = chunk;
    memcpy(wr->mem_data, priv->fw_buf + priv->fw_offset, chunk);
    priv->fw_offset += chunk;

    vsf_err_t send_err = __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_BLOCK_WRITE_REQ,
            param, (uint16_t)param_len,
            AIC8800D_DBG_MEM_BLOCK_WRITE_CFM, NULL, 0,
            __aic8800d_dc_blk_step);
    vsf_heap_free(param);
    if (VSF_ERR_NONE != send_err) {
        __aic8800d_fw_done(wifi, send_err);
    }
}

static void __aic8800d_dc_blk_start(aic8800d_priv_t *priv,
            const uint32_t *words, uint32_t len_bytes, uint32_t addr,
            uint16_t chunk)
{
    priv->fw_buf    = (uint8_t *)words;
    priv->fw_size   = len_bytes;
    priv->fw_offset = 0;
    priv->fw_addr   = addr;
    priv->dc_blk_chunk = chunk;
}

/* {addr,val} table walker; the table pointer rides patch_buff_base */
static void __aic8800d_dc_tbl_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_write_req wr_req;
    const uint32_t (*tbl)[2];

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }
    tbl = (const uint32_t (*)[2])(uintptr_t)priv->patch_buff_base;
    if (priv->dc_tbl_idx >= priv->patch_tbl_count) {
        __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        return;
    }
    if ((tbl == __aic8800d_dc_wifisetting) && (tbl[priv->dc_tbl_idx][0] == 0x0124)) {
        /* sdio_func_config row: die-side routing change, mirror it host-side
         * BEFORE the write so the confirm is read from func1(official sets
         * func_flag_rx=false in the same spot) */
        vsf_wifi_aic8800d_sdio_rx_use_func1();
    }
    wr_req.mem_addr = tbl[priv->dc_tbl_idx][0];
    if (tbl == __aic8800d_dc_wifisetting) {
        /* official writes wifisetting_cfg_addr + row offset, not the raw
         * offset(aicwf_patch_config_8800dc) */
        wr_req.mem_addr += priv->dc_wifisetting_base;
    }
    wr_req.mem_data = tbl[priv->dc_tbl_idx][1];
    priv->dc_tbl_idx++;
    __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
            &wr_req, sizeof(wr_req),
            AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
            __aic8800d_dc_tbl_step);
}

#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
/* DC bt patch-table walker(priv->patch_tbl_pairs, stamped by
 * __aic8800d_patch_table_parse): one DBG_MEM_WRITE per pair, ~1ms settle
 * after the PWRON record(same pattern as the d80 walker), then back into
 * the ladder at step 3 */
static void __aic8800d_dc_bt_tbl_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_write_req wr_req;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }
    if (priv->patch_tbl_idx >= priv->patch_tbl_count) {
        vsf_wifi_aic8800d_trace_flow("aic8800d-dc: bt patch table writes=%u"
                VSF_TRACE_CFG_LINEEND, priv->patch_tbl_count);
        priv->dc_step = 3;
        __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        return;
    }
    if (priv->patch_tbl_idx == priv->patch_tbl_delay_idx) {
        __aic8800d_patch_settle(priv, __aic8800d_dc_bt_tbl_step);
        return;
    }
    wr_req.mem_addr = priv->patch_tbl_pairs[priv->patch_tbl_idx][0];
    wr_req.mem_data = priv->patch_tbl_pairs[priv->patch_tbl_idx][1];
    priv->patch_tbl_idx++;
    __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
            &wr_req, sizeof(wr_req),
            AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
            __aic8800d_dc_bt_tbl_step);
}
#endif

static void __aic8800d_dc_walk(aic8800d_priv_t *priv,
            const uint32_t (*tbl)[2], uint16_t count, uint8_t next_step)
{
    priv->patch_buff_base = (uint32_t)(uintptr_t)tbl;
    priv->dc_tbl_idx = 0;
    priv->patch_tbl_count = count;
    priv->dc_step = next_step;
}

static void __aic8800d_dc_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_read_req rd_req;
    struct aic8800d_dbg_mem_mask_write_req mwr_req;
    struct aic8800d_dbg_mem_write_req wr_req;
    struct aic8800d_dbg_start_app_req app_req;
    bool is_h = (priv->chip_rev & 0xC0) == 0xC0;
    const uint32_t (*msk)[3];

    if (VSF_ERR_NONE != err) {
        vsf_wifi_aic8800d_trace_error("aic8800d-dc: step %u err=%d"
                VSF_TRACE_CFG_LINEEND, priv->dc_step, err);
        __aic8800d_fw_done(wifi, err);
        return;
    }

    switch (priv->dc_step) {
    case 0:    /* chip identity @0x40500000 */
        rd_req.mem_addr = 0x40500000;
        priv->dc_step = 1;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 1:
        priv->chip_id_word = priv->sysconfig_rd_cfm.mem_data;
        priv->chip_rev    = (uint8_t)(priv->sysconfig_rd_cfm.mem_data >> 16);
        priv->chip_mcu_id = ((priv->sysconfig_rd_cfm.mem_data >> 25) & 1) ? 0 : 1;
        rd_req.mem_addr = 0x00000020;      /* sub id: full byte on DC */
        priv->dc_step = 2;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 2:
        priv->chip_sub_id = (uint8_t)priv->sysconfig_rd_cfm.mem_data;
        vsf_wifi_aic8800d_trace_flow("aic8800d-dc: chip_id=0x%02X sub_id=%u"
                " mcu=%u%s" VSF_TRACE_CFG_LINEEND,
                priv->chip_rev, priv->chip_sub_id, priv->chip_mcu_id,
                is_h ? " [H]" : "");
        if ((priv->chip_sub_id != 1) && (priv->chip_sub_id != 2)) {
            vsf_wifi_aic8800d_trace_error("aic8800d-dc: unsupported sub_id %u"
                    VSF_TRACE_CFG_LINEEND, priv->chip_sub_id);
            __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
            return;
        }
#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
        /* bt phase first(luban order: aicbt_init before the whole fw
         * download, rwnx_main.c:912) - steps 100-106 then back to step 3 */
        priv->dc_step = 100;
        __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        return;
#else
        rd_req.mem_addr = 0x40500010;      /* official reads it, unused */
        priv->dc_step = 3;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, NULL, 0, __aic8800d_dc_step);
        break;
#endif
    case 3: {  /* syscfg walk(common rows) */
        /* official walks the sdio variant table for mcu_id==0 && sub_id==1
         * ONLY(aicwf_compat_8800dc.c:1525-1545); h_u02(sub_id=2) goes straight
         * to the masked phase */
        priv->dc_msk_started = false;
        __aic8800d_dc_walk(priv, __aic8800d_dc_syscfg,
                dimof(__aic8800d_dc_syscfg),
                ((priv->chip_mcu_id == 0) && (priv->chip_sub_id == 1)) ? 4 : 5);
        __aic8800d_dc_tbl_step(wifi, VSF_ERR_NONE);
        break;
    }
    case 4:    /* mcu_id==0 && sub_id==1 only: sdio_u02 rows */
        __aic8800d_dc_walk(priv, __aic8800d_dc_syscfg_sdio_u02,
                dimof(__aic8800d_dc_syscfg_sdio_u02), 5);
        __aic8800d_dc_tbl_step(wifi, VSF_ERR_NONE);
        break;
    case 5:    /* masked rows from 0(H picks its own table); official walks
                * every row from index 0(aicwf_compat_8800dc.c:1564-1581) */
        if (!priv->dc_msk_started) {
            priv->dc_msk_started = true;
            priv->dc_tbl_idx = 0;
        }
        msk = is_h ? __aic8800d_dc_syscfg_masked_h : __aic8800d_dc_syscfg_masked;
        if (msk[priv->dc_tbl_idx][0] == 0) {
            priv->dc_msk_started = false;
            priv->dc_step = 6;
            __aic8800d_dc_step(wifi, VSF_ERR_NONE);
            return;
        }
        mwr_req.mem_addr = msk[priv->dc_tbl_idx][0];
        mwr_req.mem_mask = msk[priv->dc_tbl_idx][1];
        mwr_req.mem_data = msk[priv->dc_tbl_idx][2];
        if ((mwr_req.mem_addr == 0x70001000) && (priv->chip_mcu_id == 0)) {
            mwr_req.mem_mask |= ((1UL << 8) | (1UL << 15));
            mwr_req.mem_data |= ((1UL << 8) | (1UL << 15));
        }
        priv->dc_tbl_idx++;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_MASK_WRITE_REQ,
                &mwr_req, sizeof(mwr_req),
                AIC8800D_DBG_MEM_MASK_WRITE_CFM, NULL, 0,
                __aic8800d_dc_step);
        break;
    case 6:    /* ROM fmac patch upload(1024B chunks @0x180000, official
                * rwnx_plat_bin_fw_upload_2) */
        priv->dc_step = 7;
        __aic8800d_dc_blk_start(priv,
                (priv->chip_sub_id == 2) ? __aic8800d_dc_patch_h_u02
                                         : __aic8800d_dc_patch_u02,
                (uint32_t)((priv->chip_sub_id == 2) ? __aic8800d_dc_patch_h_u02_len
                                                    : __aic8800d_dc_patch_u02_len),
                AIC8800D_DC_ROM_PATCH_ADDR, 1024);
        vsf_wifi_aic8800d_trace_flow("aic8800d-dc: patch upload %uB @0x%08X"
                VSF_TRACE_CFG_LINEEND, priv->fw_size, priv->fw_addr);
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    case 7:    /* misc ram base from cfg_base+0x14 */
        rd_req.mem_addr = AIC8800D_DC_CFG_BASE + 0x14;
        priv->dc_step = 8;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 8:    /* clear 12 bytes of rf misc ram(3 word writes) */
        priv->dc_misc_ram_addr = priv->sysconfig_rd_cfm.mem_data;
        priv->dc_tbl_idx = 0;
        priv->dc_step = 9;
        wr_req.mem_addr = priv->dc_misc_ram_addr;
        wr_req.mem_data = 0;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0, __aic8800d_dc_step);
        break;
    case 9:
        priv->dc_tbl_idx++;
        if (priv->dc_tbl_idx < 3) {
            wr_req.mem_addr = priv->dc_misc_ram_addr
                            + (uint32_t)priv->dc_tbl_idx * 4;
            wr_req.mem_data = 0;
            __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                    &wr_req, sizeof(wr_req),
                    AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0, __aic8800d_dc_step);
        } else {
            /* advance before re-entering: re-entry with dc_step still 9
             * loops this case forever(the chain never got here before the
             * FBR block-size fix made the multi-block path pass) */
            priv->dc_step = 10;
            __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        }
        break;
    case 10:   /* wifisetting base @cfg_base */
        rd_req.mem_addr = AIC8800D_DC_CFG_BASE;
        priv->dc_step = 11;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 11:   /* ldpc base @cfg+8(official reads all image bases before the
                * wifisetting rows: aicwf_patch_config_8800dc) */
        priv->dc_wifisetting_base = priv->sysconfig_rd_cfm.mem_data;
        rd_req.mem_addr = AIC8800D_DC_CFG_BASE + 0x08;
        priv->dc_step = 12;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 12:
        priv->dc_ldpc_addr = priv->sysconfig_rd_cfm.mem_data;
        rd_req.mem_addr = AIC8800D_DC_CFG_BASE + 0x0C;
        priv->dc_step = 13;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 13:
        priv->dc_agc_addr = priv->sysconfig_rd_cfm.mem_data;
        rd_req.mem_addr = AIC8800D_DC_CFG_BASE + 0x10;
        priv->dc_step = 14;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm,
                sizeof(priv->sysconfig_rd_cfm), __aic8800d_dc_step);
        break;
    case 14:   /* wifisetting walk(base + row offset) */
        priv->dc_txgain_addr = priv->sysconfig_rd_cfm.mem_data;
        __aic8800d_dc_walk(priv, __aic8800d_dc_wifisetting,
                dimof(__aic8800d_dc_wifisetting), 15);
        __aic8800d_dc_tbl_step(wifi, VSF_ERR_NONE);
        break;
    case 15:   /* ldpc config image(512B chunks, official aicwf_patch_config) */
        priv->dc_step = 16;
        __aic8800d_dc_blk_start(priv, __aic8800d_dc_ldpc_cfg,
                (uint32_t)__aic8800d_dc_ldpc_cfg_len,
                priv->dc_ldpc_addr, 512);
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    case 16:   /* agc config image(512B chunks) */
        priv->dc_step = 17;
        __aic8800d_dc_blk_start(priv, __aic8800d_dc_agc_cfg,
                (uint32_t)__aic8800d_dc_agc_cfg_len,
                priv->dc_agc_addr, 512);
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    case 17:   /* txgain map(one message, official sends the full size once) */
        priv->dc_step = 18;
        __aic8800d_dc_blk_start(priv,
                is_h ? __aic8800d_dc_txgain_map_h : __aic8800d_dc_txgain_map,
                (uint32_t)(is_h ? __aic8800d_dc_txgain_map_h_len
                                : __aic8800d_dc_txgain_map_len),
                priv->dc_txgain_addr, 0);
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    case 18: { /* patch table: 128B describe block then (addr,val) pairs */
        const uint32_t *tbl = (priv->chip_sub_id == 2)
                ? __aic8800d_dc_patch_tbl_h_u02 : __aic8800d_dc_patch_tbl_u02;
        priv->dc_step = 19;
        priv->dc_tbl_idx = 0;
        /* describe = tbl[0](base) + 124B descriptor, one block write */
        priv->dc_patch_tbl_base = tbl[0];
        __aic8800d_dc_blk_start(priv, tbl, 128, tbl[0], 0);
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    }
    case 19: { /* remaining (addr,val) pairs from word 32 on */
        const uint32_t *tbl = (priv->chip_sub_id == 2)
                ? __aic8800d_dc_patch_tbl_h_u02 : __aic8800d_dc_patch_tbl_u02;
        uint32_t words = ((uint32_t)((priv->chip_sub_id == 2)
                ? __aic8800d_dc_patch_tbl_h_u02_len
                : __aic8800d_dc_patch_tbl_u02_len)) / 4;
        if (priv->dc_tbl_idx == 0) {
            priv->dc_tbl_idx = 32;      /* describe block was 128B = 32 words */
        }
        if ((uint32_t)priv->dc_tbl_idx + 1 >= words) {
            priv->dc_step = 20;
            __aic8800d_dc_step(wifi, VSF_ERR_NONE);
            return;
        }
        wr_req.mem_addr = tbl[priv->dc_tbl_idx];
        wr_req.mem_data = tbl[priv->dc_tbl_idx + 1];
        priv->dc_tbl_idx += 2;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0, __aic8800d_dc_step);
        break;
    }
    case 20:   /* read the RAM fmac entry(official logs it), then start */
        rd_req.mem_addr = AIC8800D_DC_RAM_FMAC_ADDR;
        priv->dc_step = 21;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, NULL, 0, __aic8800d_dc_step);
        break;
    case 21:   /* start the ROM fmac + patch(HOST_START_APP_DUMMY) */
        memset(&app_req, 0, sizeof(app_req));
        app_req.boot_addr = AIC8800D_DC_RAM_FMAC_ADDR;
        app_req.boot_type = AIC8800D_DC_START_APP_DUMMY;
        priv->dc_step = 22;
        vsf_wifi_aic8800d_trace_flow("aic8800d-dc: start_app 0x%08X DUMMY"
                VSF_TRACE_CFG_LINEEND, app_req.boot_addr);
        /* the die DOES confirm this one(0x040E observed on the wire, official
         * waits for it too via the msgcfm poll); cfm_id=0 drops the done
         * callback silently(the cmd object is never allocated) and the chain
         * hung right here */
        __aic8800d_send_msg(wifi, AIC8800D_DBG_START_APP_REQ,
                &app_req, sizeof(app_req),
                AIC8800D_DBG_START_APP_CFM, NULL, 0, __aic8800d_dc_step);
        break;
    case 22:   /* TX back to func1(official sdio_release_func2), done.
                * the die interrupt enables went out before the chain
                * started(stage 3B: official sdio_host_init order) */
        vsf_wifi_aic8800d_sdio_release_func2();
        __aic8800d_fw_done(wifi, VSF_ERR_NONE);
        break;
#if VSF_WIFI_AIC8800D_SDIO_BT == ENABLED
    case 100: { /* bt: INF addresses from the DC bt patch table, then the
                 * DC-specific boot remap pokes - LUBAN ORDER: the two
                 * 0x40506004 writes come BEFORE the image uploads
                 * (aicbt_patch_trap_data_load DC branch) */
        bool bt_h = (priv->chip_sub_id == 2);
        const uint8_t *tbl = bt_h ? __aic8800d_bt_dc_table_u02h
                                  : __aic8800d_bt_dc_table_u02;
        uint32_t tbl_size = bt_h ? __aic8800d_bt_dc_table_u02h_size
                                 : __aic8800d_bt_dc_table_u02_size;
        if (!__aic8800d_bt_inf_parse(tbl, tbl_size,
                &priv->dc_bt_addr_adid, &priv->dc_bt_addr_patch,
                &priv->dc_bt_addr_ext, &priv->dc_bt_ext_nb)) {
            vsf_wifi_aic8800d_trace_error("aic8800d-dc: no bt INF record,"
                    " bt boot chain skipped" VSF_TRACE_CFG_LINEEND);
            __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
            return;
        }
        vsf_wifi_aic8800d_trace_flow("aic8800d-dc: bt boot chain adid@0x%08X"
                " patch@0x%08X ext=%u" VSF_TRACE_CFG_LINEEND,
                priv->dc_bt_addr_adid, priv->dc_bt_addr_patch,
                (unsigned)priv->dc_bt_ext_nb);
        {
            struct aic8800d_dbg_mem_write_req wr_req = {
                .mem_addr = 0x40506004, .mem_data = 0x04318000,
            };
            priv->dc_step = 101;
            __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                    &wr_req, sizeof(wr_req),
                    AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0, __aic8800d_dc_step);
        }
        break;
    }
    case 101: { /* bt: remap poke #2(0x04338000) */
        struct aic8800d_dbg_mem_write_req wr_req = {
            .mem_addr = 0x40506004, .mem_data = 0x04338000,
        };
        priv->dc_step = 102;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                &wr_req, sizeof(wr_req),
                AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0, __aic8800d_dc_step);
        break;
    }
    case 102: { /* bt: adid image upload */
        bool bt_h = (priv->chip_sub_id == 2);
        __aic8800d_dc_blk_start(priv,
                (const uint32_t *)(bt_h ? __aic8800d_bt_dc_adid_u02h
                                        : __aic8800d_bt_dc_adid_u02),
                bt_h ? __aic8800d_bt_dc_adid_u02h_size
                     : __aic8800d_bt_dc_adid_u02_size,
                priv->dc_bt_addr_adid, 512);
        priv->dc_step = 103;
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    }
    case 103: { /* bt: boot patch image upload */
        bool bt_h = (priv->chip_sub_id == 2);
        __aic8800d_dc_blk_start(priv,
                (const uint32_t *)(bt_h ? __aic8800d_bt_dc_patch_u02h
                                        : __aic8800d_bt_dc_patch_u02),
                bt_h ? __aic8800d_bt_dc_patch_u02h_size
                     : __aic8800d_bt_dc_patch_u02_size,
                priv->dc_bt_addr_patch, 512);
        priv->dc_step = 104;
        __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        break;
    }
    case 104:   /* bt: ext patch(if the INF declares one) or straight on */
        if (priv->dc_bt_ext_nb > 0) {
            __aic8800d_dc_blk_start(priv,
                    (const uint32_t *)__aic8800d_bt_dc_patch_ext0,
                    __aic8800d_bt_dc_patch_ext0_size,
                    priv->dc_bt_addr_ext, 512);
            priv->dc_step = 105;
            __aic8800d_dc_blk_step(wifi, VSF_ERR_NONE);
        } else {
            priv->dc_step = 105;
            __aic8800d_dc_step(wifi, VSF_ERR_NONE);
        }
        break;
    case 105: { /* bt: stamp + walk the DC bt patch table(BTMODE=COMBO,
                 * UART@1.5M, FC disabled - the h4 port has no RTS/CTS,
                 * same deviation as the d80 path); back to step 3 after */
        bool bt_h = (priv->chip_sub_id == 2);
        priv->fw_variant.patch_table = bt_h ? __aic8800d_bt_dc_table_u02h
                                            : __aic8800d_bt_dc_table_u02;
        priv->fw_variant.patch_table_size = bt_h
                ? __aic8800d_bt_dc_table_u02h_size
                : __aic8800d_bt_dc_table_u02_size;
        if (VSF_ERR_NONE != __aic8800d_patch_table_parse(priv)) {
            __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
            return;
        }
        priv->patch_tbl_idx = 0;
        __aic8800d_dc_bt_tbl_step(wifi, VSF_ERR_NONE);
        break;
    }
#endif
    default:
        __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
        break;
    }
}

void vsf_wifi_aic8800d_dl_fail(vsf_wifi_t *wifi)
{
    __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
}
#endif      /* PROTO_DC */

/* D80 system config ladder(the rest of the D80 download chain) */
#if VSF_WIFI_AIC8800D_PROTO_DC != ENABLED
static void __aic8800d_system_config_step(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_dbg_mem_read_req rd_req;

    if (VSF_ERR_NONE != err) {
        __aic8800d_fw_done(wifi, err);
        return;
    }

    switch (priv->fw_load_step) {
    case 0:
        vsf_wifi_aic8800d_trace_flow("aic8800d: system_config read 0x40500000"
                VSF_TRACE_CFG_LINEEND);
        rd_req.mem_addr = 0x40500000;
        priv->fw_load_step = 1;
        __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_READ_REQ,
                &rd_req, sizeof(rd_req),
                AIC8800D_DBG_MEM_READ_CFM, &priv->sysconfig_rd_cfm, sizeof(priv->sysconfig_rd_cfm),
                __aic8800d_system_config_step);
        break;

    case 1: {
        uint32_t rd_data = priv->sysconfig_rd_cfm.mem_data;
        priv->chip_mcu_id = ((rd_data >> 25) & 0x01UL) ? 0 : 1;
        priv->chip_rev    = (uint8_t)(rd_data >> 16);
        priv->chip_id_word = rd_data;
        vsf_wifi_aic8800d_trace_flow("aic8800d: chip_id=0x%02X chip_mcu_id=%u"
                VSF_TRACE_CFG_LINEEND, priv->chip_rev, priv->chip_mcu_id);
        /* chip_rev is known now: pick the matching firmware bundle */
        vsf_err_t verr = __aic8800d_fw_select_variant(priv);
        priv->fw_load_step = 2;
        __aic8800d_system_config_step(wifi, verr);
        break;
    }

    case 2:
        if (priv->syscfg_idx < AIC8800D_SYSCFG_COUNT) {
            struct aic8800d_dbg_mem_write_req wr_req;
            wr_req.mem_addr = __aic8800d_syscfg[priv->syscfg_idx][0];
            wr_req.mem_data = __aic8800d_syscfg[priv->syscfg_idx][1];
            vsf_wifi_aic8800d_trace_flow("aic8800d: syscfg write 0x%08X=0x%08X"
                    VSF_TRACE_CFG_LINEEND, wr_req.mem_addr, wr_req.mem_data);
            priv->syscfg_idx++;
            __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_WRITE_REQ,
                    &wr_req, sizeof(wr_req),
                    AIC8800D_DBG_MEM_WRITE_CFM, NULL, 0,
                    __aic8800d_system_config_step);
        } else {
            priv->fw_load_step = 3;
            __aic8800d_system_config_step(wifi, VSF_ERR_NONE);
        }
        break;

    case 3:
        if (priv->syscfg_masked_idx < AIC8800D_SYSCFG_MASKED_COUNT) {
            struct aic8800d_dbg_mem_mask_write_req wr_req;
            wr_req.mem_addr = __aic8800d_syscfg_masked[priv->syscfg_masked_idx][0];
            wr_req.mem_mask = __aic8800d_syscfg_masked[priv->syscfg_masked_idx][1];
            wr_req.mem_data = __aic8800d_syscfg_masked[priv->syscfg_masked_idx][2];
            vsf_wifi_aic8800d_trace_flow("aic8800d: syscfg mask write 0x%08X mask=0x%08X data=0x%08X"
                    VSF_TRACE_CFG_LINEEND, wr_req.mem_addr, wr_req.mem_mask, wr_req.mem_data);
            priv->syscfg_masked_idx++;
            __aic8800d_send_msg(wifi, AIC8800D_DBG_MEM_MASK_WRITE_REQ,
                    &wr_req, sizeof(wr_req),
                    AIC8800D_DBG_MEM_MASK_WRITE_CFM, NULL, 0,
                    __aic8800d_system_config_step);
        } else {
            vsf_wifi_aic8800d_trace_flow("aic8800d: system_config done"
                    VSF_TRACE_CFG_LINEEND);
            priv->fw_load_step = 4;
            __aic8800d_fw_step(wifi, VSF_ERR_NONE);
        }
        break;

    default:
        __aic8800d_fw_done(wifi, VSF_ERR_FAIL);
        break;
    }
}
#endif      /* !PROTO_DC(D80 download chain) */

static vsf_err_t __aic8800d_firmware_load(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    const vsf_wifi_aic8800d_bus_ops_t *bus_ops = __aic8800d_bus_ops(wifi);

    vsf_wifi_aic8800d_trace_flow("aic8800d: firmware_load entry"
            VSF_TRACE_CFG_LINEEND);

    if (NULL == priv) {
        priv = vsf_heap_malloc(sizeof(aic8800d_priv_t));
        if (NULL == priv) return VSF_ERR_NOT_ENOUGH_RESOURCES;
        memset(priv, 0, sizeof(*priv));
        priv->wifi = wifi;
        priv->bus_ops = bus_ops;
        wifi->chip_priv = priv;
    }

    __aic8800d_patch_settle_init(priv);

    if ((bus_ops != NULL) && bus_ops->skip_firmware_load) {
        vsf_wifi_aic8800d_trace_info("aic8800d: runtime device, skip firmware load"
                VSF_TRACE_CFG_LINEEND);
        if (done != NULL) {
            done(wifi, VSF_ERR_NONE);
        }
        return VSF_ERR_NONE;
    }

#if VSF_WIFI_AIC8800D_USE_USB_FW == ENABLED
    vsf_wifi_aic8800d_trace_flow("aic8800d: loading firmware (embedded, size=%u)"
            VSF_TRACE_CFG_LINEEND, __aic8800d_firmware_size);
#else
    vsf_wifi_aic8800d_trace_flow("aic8800d: loading firmware (SDIO bundle)"
            VSF_TRACE_CFG_LINEEND);
#endif

    priv->fw_img_idx = 0;
    priv->fw_done   = done;
    priv->fw_load_step = 0;
    priv->patch_tbl_count = 0;
    priv->patch_tbl_idx   = 0;

#if VSF_WIFI_AIC8800D_PROTO_DC == ENABLED
    priv->dc_step = 0;
    priv->dc_tbl_idx = 0;
    vsf_wifi_aic8800d_trace_flow("aic8800d-dc: download chain start"
            VSF_TRACE_CFG_LINEEND);
    __aic8800d_dc_step(wifi, VSF_ERR_NONE);
#else
    __aic8800d_system_config_step(wifi, VSF_ERR_NONE);
#endif
    return VSF_ERR_NONE;
}

/* Init watchdog: fires when the init chain stalls on a runtime-mode device
 * (stale firmware does not answer MM_SET_STACK_START_REQ — verified against
 * a previously-connected dongle).  Reboot the chip into boot ROM so it
 * re-enumerates as a boot device and the cold download + init flow runs.
 * Fire-and-forget like the firmware-load start_app: the device disconnects
 * itself on reboot and the usbh teardown handles the rest. */
#define AIC8800D_INIT_WD_TIMEOUT_MS     5000
static void __aic8800d_init_wd_cb(vsf_callback_timer_t *timer)
{
    aic8800d_priv_t *priv = vsf_container_of(timer, aic8800d_priv_t, init_wd_timer);
    vsf_wifi_t *wifi = priv->wifi;
    struct aic8800d_dbg_start_app_req reboot_req;

    vsf_wifi_aic8800d_trace_info("aic8800d: init stalled on runtime device, rebooting to boot ROM"
            VSF_TRACE_CFG_LINEEND);
    memset(&reboot_req, 0, sizeof(reboot_req));
    reboot_req.boot_addr = 2000;    /* firmware delay before reboot (ms) */
    reboot_req.boot_type = AIC8800D_START_APP_REBOOT;
    __aic8800d_send_msg(wifi, AIC8800D_DBG_START_APP_REQ,
            &reboot_req, sizeof(reboot_req),
            0, NULL, 0,
            NULL);
}

static vsf_err_t __aic8800d_init(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    if (priv == NULL) {
        priv = vsf_heap_malloc(sizeof(aic8800d_priv_t));
        if (NULL == priv) return VSF_ERR_NOT_ENOUGH_RESOURCES;
        memset(priv, 0, sizeof(*priv));
        priv->wifi = wifi;
        priv->bus_ops = (const vsf_wifi_aic8800d_bus_ops_t *)wifi->bus_ops;
        wifi->chip_priv = priv;
    }

    priv->init_step  = 0;
    priv->init_done = done;
    vsf_callback_timer_init(&priv->init_wd_timer);
    priv->init_wd_timer.on_timer = __aic8800d_init_wd_cb;
    vsf_callback_timer_init(&priv->key_timer);
#if VSF_WIFI_USE_WPA == ENABLED
    /* the retry handler lives in the WPA-only section below(key install is
     * a WPA-path concern); a !WPA build never adds this timer */
    priv->key_timer.on_timer = __aic8800d_key_retry;
#endif
    __aic8800d_patch_settle_init(priv);
    if ((priv->bus_ops != NULL) && priv->bus_ops->skip_firmware_load) {
        /* Runtime device whose firmware was NOT loaded by us: it may be a
         * stale one from a previous run that never answers the init chain.
         * Arm the watchdog; a healthy firmware completes init in ~2s. */
        vsf_callback_timer_add_ms(&priv->init_wd_timer, AIC8800D_INIT_WD_TIMEOUT_MS);
    }
    priv->scan_finish_timer.on_timer = __aic8800d_scan_finish_timer_cb;
    priv->scan_finish_pending = false;
    __aic8800d_init_step(wifi, VSF_ERR_NONE);
    return VSF_ERR_NONE;
}

static void __aic8800d_fini(vsf_wifi_t *wifi)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    if (priv != NULL) {
        vsf_callback_timer_remove(&priv->init_wd_timer);
        vsf_callback_timer_remove(&priv->key_timer);
        vsf_callback_timer_remove(&priv->scan_finish_timer);
        vsf_callback_timer_remove(&priv->patch_settle_timer);
        vsf_heap_free(priv);
        wifi->chip_priv = NULL;
    }
}

static uint8_t __aic8800d_freq_to_channel(uint16_t freq)
{
    if (freq == 2484) {
        return 14;
    } else if (freq >= 2412 && freq <= 2472) {
        return (uint8_t)((freq - 2412) / 5 + 1);
    } else if (freq >= 5000 && freq <= 5900) {
        return (uint8_t)((freq - 5000) / 5);
    }
    return 0;
}

static uint8_t __aic8800d_rsn_cipher(uint8_t cipher)
{
    switch (cipher) {
    case 1:  return WIFI_CIPHER_WEP40;
    case 2:  return WIFI_CIPHER_TKIP;
    case 4:  return WIFI_CIPHER_CCMP;
    case 5:  return WIFI_CIPHER_WEP104;
    default: return WIFI_CIPHER_NONE;
    }
}

/* Parse an RSN IE body (after tag+len) and fill security fields.
 * Only WPA2-PSK is recognised (AKM suite 00-0F-AC-02). */
static void __aic8800d_parse_rsn(const uint8_t *body, uint8_t len,
        vsf_wifi_scan_result_t *result)
{
    static const uint8_t oui[3] = { 0x00, 0x0F, 0xAC };
    const uint8_t *p   = body;
    const uint8_t *end = body + len;
    uint16_t count, k;
    bool     has_psk  = false;
    uint8_t  pairwise = WIFI_CIPHER_NONE;
    uint8_t  group    = WIFI_CIPHER_NONE;

    if (len < 8) return;
    p += 2;                             /* skip version */
    if (!memcmp(p, oui, 3)) group = __aic8800d_rsn_cipher(p[3]);
    p += 4;
    if (p + 2 > end) return;
    count = (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); p += 2;
    for (k = 0; k < count; k++) {
        if (p + 4 > end) return;
        if (!memcmp(p, oui, 3)) {
            uint8_t c = __aic8800d_rsn_cipher(p[3]);
            if (c == WIFI_CIPHER_CCMP)              pairwise = WIFI_CIPHER_CCMP;
            else if (pairwise == WIFI_CIPHER_NONE)  pairwise = c;
        }
        p += 4;
    }
    if (p + 2 > end) return;
    count = (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); p += 2;
    for (k = 0; k < count; k++) {
        if (p + 4 > end) return;
        if (!memcmp(p, oui, 3) && (p[3] == 2)) has_psk = true;
        p += 4;
    }

    if (has_psk) {
        result->auth_mode       = WIFI_AUTH_WPA2_PSK;
        result->pairwise_cipher = (pairwise != WIFI_CIPHER_NONE)
                                ? pairwise : WIFI_CIPHER_CCMP;
        result->group_cipher    = group;
        if (p + 2 <= end) {
            result->rsn_cap = (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
        }
    }
}

static void __aic8800d_scan_cfm_cb(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);

    if (VSF_ERR_NONE != err) {
        vsf_wifi_done_t done = NULL;
        if (priv != NULL) {
            done = priv->scan_done;
            priv->scan_done = NULL;
            priv->scan_active = false;
            priv->scan_finish_pending = false;
            vsf_callback_timer_remove(&priv->scan_finish_timer);
        }
        if (done != NULL) {
            done(wifi, err);
        }
        return;
    }
    /* 0x1009 (SCANU_START_CFM_ADDITIONAL) is an early "scan started" confirm.
     * The actual scan completion message with result count is 0x1001
     * (SCANU_START_CFM), which is handled in handle_e2a. */
    vsf_wifi_aic8800d_trace_flow("aic8800d: scanu_start_cfm_additional (scan started)" VSF_TRACE_CFG_LINEEND);
}

static void __aic8800d_scan_finish_timer_cb(vsf_callback_timer_t *timer)
{
    aic8800d_priv_t *priv = vsf_container_of(timer, aic8800d_priv_t, scan_finish_timer);
    vsf_wifi_t *wifi = priv->wifi;
    vsf_wifi_aic8800d_trace_flow("aic8800d: scan finish timer fired pending=%u got=%u/%u"
            VSF_TRACE_CFG_LINEEND,
            priv->scan_finish_pending, priv->scan_results_received,
            priv->scan_results_expected);
    if (priv->scan_finish_pending) {
        /* If results are still arriving, extend the guard window once more.
         * The timer is reset by every incoming SCANU_RESULT_IND while traffic
         * is flowing, so reaching here means results have paused. Bound the
         * number of extensions: a lost SCANU_RESULT_IND (e.g. under RX event
         * flood) must not stall the scan forever — finish with the results
         * that did arrive. */
        if (priv->scan_results_received < priv->scan_results_expected) {
            if (priv->scan_finish_retries < 3) {
                priv->scan_finish_retries++;
                vsf_callback_timer_add_ms(timer, 1500);
                vsf_wifi_aic8800d_trace_flow(
                        "aic8800d: scan finish delayed, got %u/%u results" VSF_TRACE_CFG_LINEEND,
                        priv->scan_results_received, priv->scan_results_expected);
                return;
            }
            vsf_wifi_aic8800d_trace_flow(
                    "aic8800d: scan finish with %u/%u results (lost IND)" VSF_TRACE_CFG_LINEEND,
                    priv->scan_results_received, priv->scan_results_expected);
        }
        priv->scan_finish_pending = false;
        __aic8800d_scan_finish(wifi);
    }
}

static void __aic8800d_scan_finish(vsf_wifi_t *wifi)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    vsf_wifi_done_t done = NULL;

    if (priv != NULL) {
        priv->scan_finish_pending = false;
        vsf_callback_timer_remove(&priv->scan_finish_timer);
        done = priv->scan_done;
        priv->scan_done = NULL;
        priv->scan_active = false;
    }
    if (done != NULL) {
        done(wifi, VSF_ERR_NONE);
    }
}

static vsf_err_t __aic8800d_scan(vsf_wifi_t *wifi,
        const uint8_t *channels, uint8_t num_channels, uint16_t dwell_ms,
        vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_scanu_start_req req;
    uint16_t freq;

    if (priv == NULL) return VSF_ERR_NOT_READY;
    if (num_channels == 0 || num_channels > AIC8800D_SCAN_CHANNEL_MAX)
        return VSF_ERR_INVALID_PARAMETER;

    memset(&req, 0, sizeof(req));
    vsf_wifi_aic8800d_trace_debug("aic8800d: scan req vif=%u num_channels=%u" VSF_TRACE_CFG_LINEEND,
            priv->vif_idx, num_channels);
    req.vif_idx  = priv->vif_idx;
    req.chan_cnt = num_channels;
    /* Wildcard active scan: one empty SSID entry (length 0), mirroring
     * cfg80211/wpa_supplicant wildcard scans (n_ssids=1, ssid_len=0) so the
     * firmware actively probes instead of passively listening. */
    req.ssid_cnt = 1;
    req.duration = 0;                   /* use firmware default dwell time */
    for (int i = 0; i < num_channels; i++) {
        vsf_wifi_aic8800d_trace_debug("aic8800d: scan chan[%d]=%u" VSF_TRACE_CFG_LINEEND,
                i, channels[i]);
        req.chan[i].band  = (channels[i] <= 14) ? 0 : 1; /* 0=2.4G, 1=5G */
        req.chan[i].flags = 0;
        freq = channels[i];
        if (channels[i] <= 14) {
            freq = 2412 + (channels[i] - 1) * 5;
        } else {
            freq = 5000 + channels[i] * 5;
        }
        req.chan[i].freq      = freq;
        req.chan[i].tx_power  = 20;
        req.chan[i].__pad     = 0;
    }

    memset(&req.bssid, 0xFF, sizeof(req.bssid));
    priv->scan_done           = done;
    priv->scan_active          = true;
    priv->scan_results_received = 0;
    priv->scan_results_expected = 0;
    priv->scan_rsn_cap_cache_num = 0;

    return __aic8800d_send_msg(wifi, AIC8800D_SCANU_START_REQ,
            &req, sizeof(req),
            AIC8800D_SCANU_START_CFM_ADDTIONAL, NULL, 0,
            __aic8800d_scan_cfm_cb);
}


static vsf_err_t __aic8800d_connect(vsf_wifi_t *wifi,
        const uint8_t bssid[6], const uint8_t *ssid, uint8_t ssid_len,
        uint8_t channel, vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_sm_connect_req req;
    uint16_t freq;

    if (priv == NULL) return VSF_ERR_NOT_READY;
    if (ssid_len > 32) return VSF_ERR_INVALID_PARAMETER;

    memset(&req, 0, sizeof(req));
    req.ssid.length = ssid_len;
    memcpy(req.ssid.array, ssid, ssid_len);
    memcpy(&req.bssid, bssid, 6);

    req.chan.band  = (channel <= 14) ? 0 : 1;
    req.chan.flags = 0;
    /* Use the channel frequency pinned to the scan result. Linux also allows
     * (u16)-1 when cfg80211 has no channel pointer, but the AIC8800D80 firmware
     * appears to require a concrete frequency for SM_CONNECT_REQ validation. */
    if (channel <= 14) {
        req.chan.freq = (uint16_t)(2412 + (channel - 1) * 5);
    } else {
        req.chan.freq = (uint16_t)(5000 + channel * 5);
    }
    req.chan.tx_power  = 0;
    req.chan.__pad     = 0;

    req.flags = 0;
    req.ctrl_port_ethertype = 0; /* no control port for open network */
    req.listen_interval = 0;
    req.dont_wait_bcmc = 0;
    req.vif_idx = priv->vif_idx;
    req.auth_type = 0; /* OPEN */

#if VSF_WIFI_USE_WPA == ENABLED
    /* For WPA2-PSK match Linux flags: WPA_WPA2_IN_USE | CONTROL_PORT_HOST.
     * Include RSN, HT capabilities and WMM IEs in the AssocReq buffer. */
    if (wifi->wpa_auth.auth_mode == WIFI_AUTH_WPA2_PSK) {
        req.flags |= AIC8800D_CONNECTION_FLAG_WPA_WPA2_IN_USE
                  |  AIC8800D_CONNECTION_FLAG_CONTROL_PORT_HOST;
        req.ctrl_port_ethertype = 0x8E88; /* EAPOL in network byte order */

        static const uint8_t __aic8800d_assoc_ie[] = {
            /* RSN IE (tag 48) for WPA2-PSK/CCMP, as emitted by Linux cfg80211 */
            0x30, 0x14,             /* tag, length 20 */
            0x01, 0x00,             /* RSN version 1 */
            0x00, 0x0F, 0xAC, 0x04, /* group cipher = CCMP */
            0x01, 0x00,             /* pairwise count = 1 */
            0x00, 0x0F, 0xAC, 0x04, /* pairwise = CCMP */
            0x01, 0x00,             /* AKM count = 1 */
            0x00, 0x0F, 0xAC, 0x02, /* AKM = PSK */
            0x00, 0x00,             /* RSN capabilities, filled from AP below */
            /* Extended Capabilities IE (tag 127), as emitted by Linux cfg80211 */
            0x7F, 0x0B,
            0x04, 0x00, 0x0A, 0x02, 0x00, 0x40, 0x40, 0x40, 0x00, 0x01, 0x20,
            /* Management MIC / AIC-specific IE (tag 0x3B), captured from Linux */
            0x3B, 0x14,
            0x81, 0x51, 0x52, 0x53, 0x54, 0x73, 0x74, 0x75, 0x76, 0x77,
            0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x82,
        };
        uint16_t rsn_cap = 0x8000; /* fallback: most APs set MFPC */
        for (uint8_t k = 0; k < priv->scan_rsn_cap_cache_num; k++) {
            if (!memcmp(priv->scan_rsn_cap_cache[k].bssid, bssid, 6)) {
                rsn_cap = priv->scan_rsn_cap_cache[k].rsn_cap;
                vsf_wifi_aic8800d_trace_flow("aic8800d: rsn_cap cache hit idx=%u bssid=%02X:%02X:%02X:%02X:%02X:%02X rsn_cap=0x%04X" VSF_TRACE_CFG_LINEEND,
                        k, bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5], rsn_cap);
                break;
            }
        }
        memcpy(req.ie_buf, __aic8800d_assoc_ie, sizeof(__aic8800d_assoc_ie));
        /* Copy AP RSN capabilities (e.g. MFPC 0x8000) so the firmware sees the
         * same STA RSN cap bits that Linux cfg80211 derives from the beacon.
         * The reference Linux driver stores RSN cap in the IE buffer in
         * big-endian order (matching the air/IE layout). */
        uint8_t *ie_bytes = (uint8_t *)req.ie_buf;
        ie_bytes[20] = (uint8_t)((rsn_cap >> 8) & 0xFF);
        ie_bytes[21] = (uint8_t)(rsn_cap & 0xFF);
        req.ie_len = sizeof(__aic8800d_assoc_ie);
        priv->ap_rsn_cap = rsn_cap;

        /* Cache the STA RSN IE (first 22 bytes of the assoc IE buffer) so the
         * 4-way handshake M2 can echo it in its key_data — the AP verifies M2's
         * RSN IE matches the assoc-req's.  Without this the M2 carries no RSN
         * IE and the AP rejects the handshake. */
        memcpy(wifi->wpa_rsn_ie, ie_bytes, 22);
        wifi->wpa_rsn_ie_len = 22;
    }
#endif

    req.uapsd_queues = 0x01; /* Linux default IEEE80211_WMM_IE_STA_QOSINFO_AC_VO */

    priv->connect_done   = done;
    priv->connect_active = true;
    memcpy(&priv->connect_req, &req, sizeof(req));

    /* Linux cfg80211_connect sends SM_CONNECT_REQ directly; it does not emit a
     * SCANU_CANCEL_REQ first. Send the connect request immediately. */
    return __aic8800d_send_msg(wifi, AIC8800D_SM_CONNECT_REQ,
            &priv->connect_req, sizeof(priv->connect_req),
            0, NULL, 0,
            NULL);
}

static void __aic8800d_connect_cancel_cfm(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);

    if (err != VSF_ERR_NONE) {
        if (priv->connect_active && priv->connect_done != NULL) {
            priv->connect_active = false;
            vsf_wifi_done_t done = priv->connect_done;
            priv->connect_done = NULL;
            done(wifi, VSF_ERR_FAIL);
        }
        return;
    }

    __aic8800d_send_msg(wifi, AIC8800D_SM_CONNECT_REQ,
            &priv->connect_req, sizeof(priv->connect_req),
            0, NULL, 0,
            NULL);
}

static vsf_err_t __aic8800d_disconnect(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_sm_disconnect_req req;

    if (priv == NULL) return VSF_ERR_NOT_READY;

    /* Tear down the uplink Block Ack session established at connect time
     * (MM_BA_ADD_REQ) before disconnecting.  Fire-and-forget: the firmware
     * clears BA state on deauth anyway and the AP times idle sessions out,
     * so a CFM error here (e.g. no session) must not block the disconnect. */
    {
        struct aic8800d_mm_ba_del_req bareq;
        memset(&bareq, 0, sizeof(bareq));
        bareq.type    = 0;              /* TX (uplink), matches MM_BA_ADD_REQ */
        bareq.sta_idx = priv->sta_idx;
        bareq.tid     = 0;
        __aic8800d_send_msg(wifi, AIC8800D_MM_BA_DEL_REQ,
                &bareq, sizeof(bareq),
                AIC8800D_MM_BA_DEL_CFM, NULL, 0, NULL);
    }

    memset(&req, 0, sizeof(req));
    req.vif_idx = priv->vif_idx;
    req.reason_code = 3;

    return __aic8800d_send_msg(wifi, AIC8800D_SM_DISCONNECT_REQ,
            &req, sizeof(req),
            AIC8800D_SM_DISCONNECT_CFM, NULL, 0,
            done);
}

static vsf_err_t __aic8800d_get_link_info(vsf_wifi_t *wifi,
        vsf_wifi_link_info_t *info)
{
    (void)wifi; (void)info;
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t __aic8800d_tx(vsf_wifi_t *wifi,
        const uint8_t *frame, uint16_t len)
{
    const vsf_wifi_aic8800d_bus_ops_t *bus_ops = __aic8800d_bus_ops(wifi);
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    uint16_t payload_len;
    uint16_t usb_len;
    uint8_t *buf;
    vsf_err_t err;

    if (NULL == bus_ops || NULL == bus_ops->send)
        return VSF_ERR_NOT_READY;
    if (len < 14)
        return VSF_ERR_INVALID_PARAMETER;

    /* USB TX aggregation header + txdesc_api + Ethernet frame payload.
     * The Linux driver builds txdesc_api from the Ethernet header and
     * appends payload after it. */
    payload_len = AIC8800D_TXDESC_API_SIZE + (len - 14);
    usb_len = AIC8800D_USB_TX_HEADER_LEN + AIC8800D_TXDESC_API_SIZE + (len - 14);
    if (usb_len > AIC8800D_CMD_BUF_SIZE)
        return VSF_ERR_NOT_SUPPORT;

    buf = vsf_heap_malloc(usb_len);
    if (NULL == buf) return VSF_ERR_NOT_ENOUGH_RESOURCES;
    memset(buf, 0, usb_len);

    /* USB data TX header (4 bytes): [total_len u16][type=0x01][reserved u8],
     * matching the Linux driver's unaggregated data path (aicwf_usb_send_pkt). */
    buf[0] = (usb_len >> 0) & 0xFF;
    buf[1] = (usb_len >> 8) & 0x0F;
    buf[2] = AIC8800D_USB_DATA_TYPE;
    buf[3] = 0;

    /* host descriptor */
    struct aic8800d_txdesc_api *desc = (struct aic8800d_txdesc_api *)(buf + AIC8800D_USB_TX_HEADER_LEN);
    desc->host.packet_len = len - 14;
    memcpy(&desc->host.eth_dest_addr, frame + 0, 6);
    memcpy(&desc->host.eth_src_addr, frame + 6, 6);
    desc->host.ethertype = (uint16_t)frame[12] | ((uint16_t)frame[13] << 8);
    /* Request a TX confirmation for EAPOL-Key frames (bit31 + desc index),
     * matching the Linux driver (status_desc_addr = (1<<31) | idx). */
    if ((frame[12] == 0x88) && (frame[13] == 0x8E)) {
        desc->host.status_desc_addr = (1u << 31) | 1;
    } else {
        vsf_wifi_aic8800d_trace_debug("aic8800d: biz tx len=%u et=%02X%02X da=%02X:%02X:%02X:%02X:%02X:%02X"
                VSF_TRACE_CFG_LINEEND, len, frame[12], frame[13],
                frame[0], frame[1], frame[2], frame[3], frame[4], frame[5]);
    }
    desc->host.vif_idx = priv->vif_idx;
    desc->host.staid   = priv->sta_idx;
    /* Business data goes out on TID 0 (BE), matching the Linux rwnx data
     * path (desc->host.tid = txq tid = 0 for BE traffic).  A TID-0 uplink
     * Block Ack session is explicitly established via MM_BA_ADD_REQ after the
     * control port opens (see __aic8800d_key_install_done), so the firmware's
     * A-MPDU stream is correctly windowed by the AP.  Without that explicit
     * session the firmware's autonomous TID-0 BA is mis-windowed and the AP
     * drops unicast data after DHCP (the 5G stall). */
    desc->host.tid     = 0;
    desc->host.ac      = 1;    /* BE */
    desc->host.flags   = 0;

    /* Ethernet payload follows the descriptor */
    memcpy(buf + AIC8800D_USB_TX_HEADER_LEN + AIC8800D_TXDESC_API_SIZE, frame + 14, len - 14);

    err = bus_ops->send(wifi, buf, usb_len, NULL);
    vsf_heap_free(buf);
    if (VSF_ERR_NONE != err) {
        vsf_wifi_aic8800d_trace_error("aic8800d: tx send err=%d"
                VSF_TRACE_CFG_LINEEND, (int)err);
    }
    return err;
}

#if VSF_WIFI_USE_WPA == ENABLED
/* Key installation (WPA 4-way handshake backend).
 * PTK (pairwise): MM_KEY_ADD_REQ with sta_idx of the AP; GTK (group): default
 * key with sta_idx=0xFF.  After the GTK is programmed the 802.1X control port
 * is opened via ME_SET_CONTROL_PORT_REQ so business data can flow (Linux
 * flow: KEY_ADD x2 -> SET_CONTROL_PORT). */
static void __aic8800d_key_install_done(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    vsf_wifi_done_t done = priv->key_done;
    bool open_port = priv->key_open_port;
    priv->key_done = NULL;
    priv->key_open_port = false;

    /* Establish the TID-0 uplink Block Ack session explicitly (MM_BA_ADD_REQ)
     * right after the control port opens, before any business data flows.
     * Without this the firmware sets up its TID-0 uplink BA autonomously with
     * a mis-aligned sequence window, and the AP drops the resulting A-MPDU
     * stream (visible on the air as the AP's BlockAckReq resync probes) --
     * unicast data then stalls while broadcast keeps flowing (the 5G failure).
     * The AIC firmware honors the first aggregated MPDU's SN (lmac_msg.h note
     * on mm_ba_add_req.ssn), so ssn=0 is a valid starting hint.  With the
     * session explicitly in place the AP accepts A-MPDU and both short flows
     * (DNS) and bulk transfers (vpm install) work on 5G and 2.4G. */
    if ((err == VSF_ERR_NONE) && open_port) {
        struct aic8800d_mm_ba_add_req bareq;
        memset(&bareq, 0, sizeof(bareq));
        bareq.type    = 0;              /* TX (uplink) */
        bareq.sta_idx = priv->sta_idx;
        bareq.tid     = 0;
        bareq.bufsz   = 64;
        bareq.ssn     = 0;
        vsf_wifi_aic8800d_trace_flow("aic8800d: MM_BA_ADD_REQ sta=%u tid=0 bufsz=64 ssn=0"
                VSF_TRACE_CFG_LINEEND, priv->sta_idx);
        __aic8800d_send_msg(wifi, AIC8800D_MM_BA_ADD_REQ,
                &bareq, sizeof(bareq),
                AIC8800D_MM_BA_ADD_CFM, NULL, 0, NULL);
    }

    if (done != NULL) {
        done(wifi, err);
    }
}

static void __aic8800d_key_add_done(vsf_wifi_t *wifi, vsf_err_t err)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);

    vsf_wifi_aic8800d_trace_flow("aic8800d: key_add done err=%d status=%u"
            VSF_TRACE_CFG_LINEEND, (int)err, priv->key_add_cfm.status);
    if ((err == VSF_ERR_NONE) && (priv->key_add_cfm.status != 0)) {
        err = VSF_ERR_FAIL;
    }
    if (err != VSF_ERR_NONE) {
        __aic8800d_key_install_done(wifi, err);
        return;
    }

    if (priv->key_open_port) {
        struct aic8800d_me_set_control_port_req req;
        req.sta_idx           = priv->sta_idx;
        req.control_port_open = 1;
        vsf_wifi_aic8800d_trace_flow("aic8800d: ME_SET_CONTROL_PORT open"
                VSF_TRACE_CFG_LINEEND);
        vsf_err_t send_err = __aic8800d_send_msg(wifi,
                AIC8800D_ME_SET_CONTROL_PORT_REQ, &req, sizeof(req),
                AIC8800D_ME_SET_CONTROL_PORT_CFM, NULL, 0,
                __aic8800d_key_install_done);
        if (send_err != VSF_ERR_NONE) {
            __aic8800d_key_install_done(wifi, send_err);
        }
        return;
    }
    __aic8800d_key_install_done(wifi, VSF_ERR_NONE);
}

/* Bounded BUSY retry for key installation; see __aic8800d_install_key. */
static void __aic8800d_key_retry(vsf_callback_timer_t *timer)
{
    aic8800d_priv_t *priv = vsf_container_of(timer, aic8800d_priv_t, key_timer);
    vsf_wifi_t *wifi = priv->wifi;
    struct aic8800d_mm_key_add_req req;

    if ((priv->key_done == NULL) || (priv->key_retries >= 20)) {
        vsf_err_t err = (priv->key_retries >= 20) ? VSF_ERR_TIMEOUT
                                                  : VSF_ERR_FAIL;
        priv->key_done = NULL;
        priv->key_open_port = false;
        __aic8800d_key_install_done(wifi, err);
        return;
    }
    priv->key_retries++;
    vsf_wifi_aic8800d_trace_flow("aic8800d: key install retry %u"
            VSF_TRACE_CFG_LINEEND, priv->key_retries);
    memset(&req, 0, sizeof(req));
    req.key_idx      = priv->key_pend_pairwise ? 0 : priv->key_pend_idx;
    req.sta_idx      = priv->key_pend_pairwise ? priv->sta_idx : 0xFF;
    req.key_len      = priv->key_pend_len;
    memcpy(req.key, priv->key_pend_key, priv->key_pend_len);
    req.cipher_suite = AIC8800D_CIPHER_CCMP;
    req.inst_nbr     = priv->vif_idx;
    req.pairwise     = priv->key_pend_pairwise ? 1 : 0;
    vsf_err_t err = __aic8800d_send_msg(wifi, AIC8800D_MM_KEY_ADD_REQ,
            &req, sizeof(req),
            AIC8800D_MM_KEY_ADD_CFM, &priv->key_add_cfm, sizeof(priv->key_add_cfm),
            __aic8800d_key_add_done);
    if (VSF_ERR_BUSY == err) {
        vsf_callback_timer_add_ms(&priv->key_timer, 10);
        return;
    }
    if (err != VSF_ERR_NONE) {
        priv->key_done      = NULL;
        priv->key_open_port = false;
        __aic8800d_key_install_done(wifi, err);
    }
}

static vsf_err_t __aic8800d_install_key(vsf_wifi_t *wifi, uint8_t key_idx,
        bool pairwise, const uint8_t *key, uint8_t key_len,
        const uint8_t *bssid, vsf_wifi_done_t done)
{
    aic8800d_priv_t *priv = __aic8800d_priv(wifi);
    struct aic8800d_mm_key_add_req req;
    (void)bssid;

    if ((priv == NULL) || (key == NULL) || (key_len > AIC8800D_SEC_KEY_LEN)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (priv->key_done != NULL) {
        return VSF_ERR_NOT_AVAILABLE;
    }

    memset(&req, 0, sizeof(req));
    req.key_idx      = pairwise ? 0 : key_idx;
    req.sta_idx      = pairwise ? priv->sta_idx : 0xFF;
    req.key_len      = key_len;
    memcpy(req.key, key, key_len);
    req.cipher_suite = AIC8800D_CIPHER_CCMP;
    req.inst_nbr     = priv->vif_idx;
    req.pairwise     = pairwise ? 1 : 0;

    priv->key_done      = done;
    priv->key_open_port = !pairwise;    /* open the control port after GTK */
    vsf_err_t err = __aic8800d_send_msg(wifi, AIC8800D_MM_KEY_ADD_REQ,
            &req, sizeof(req),
            AIC8800D_MM_KEY_ADD_CFM, &priv->key_add_cfm, sizeof(priv->key_add_cfm),
            __aic8800d_key_add_done);
    if (VSF_ERR_BUSY == err) {
        /* bounded retry: the busy window is the handshake's own EAPOL TX in
         * flight - a dropped install leaves the die HW keyless and every
         * encrypted unicast RX gets dropped on the die (DHCP wedge) */
        memcpy(priv->key_pend_key, key, key_len);
        priv->key_pend_len      = key_len;
        priv->key_pend_idx      = key_idx;
        priv->key_pend_pairwise = pairwise;
        priv->key_retries       = 0;
        vsf_wifi_aic8800d_trace_flow("aic8800d: key install BUSY, retrying"
                VSF_TRACE_CFG_LINEEND);
        vsf_callback_timer_add_ms(&priv->key_timer, 10);
        return VSF_ERR_NONE;    /* install is PENDING, not failed */
    }
    if (err != VSF_ERR_NONE) {
        priv->key_done      = NULL;
        priv->key_open_port = false;
    }
    return err;
}

static const vsf_wifi_crypto_ops_t __aic8800d_crypto_ops = {
    .install_key = __aic8800d_install_key,
};
#endif  /* VSF_WIFI_USE_WPA == ENABLED */

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_wifi_chip_drv_t vsf_wifi_aic8800d_drv = {
    .name           = "aic8800d",
    .flags          = VSF_WIFI_CHIP_FLAG_FULLMAC,
    .firmware_load  = __aic8800d_firmware_load,
    .init           = __aic8800d_init,
    .fini           = __aic8800d_fini,
    .fullmac = {
        .scan           = __aic8800d_scan,
        .connect        = __aic8800d_connect,
        .disconnect     = __aic8800d_disconnect,
        .get_link_info  = __aic8800d_get_link_info,
    },
#if VSF_WIFI_USE_WPA == ENABLED
    .crypto_ops     = &__aic8800d_crypto_ops,
#endif
    .tx             = __aic8800d_tx,
};

#endif      /* VSF_USE_WIFI == ENABLED && VSF_WIFI_USE_AIC8800D == ENABLED */
