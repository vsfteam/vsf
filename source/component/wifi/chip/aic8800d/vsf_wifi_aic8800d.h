/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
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

#ifndef __VSF_WIFI_AIC8800D_H__
#define __VSF_WIFI_AIC8800D_H__

/*============================ INCLUDES ======================================*/

#include "../../vsf_wifi_cfg.h"

#if VSF_USE_WIFI == ENABLED && VSF_WIFI_USE_AIC8800D == ENABLED

#include "../../vsf_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ LOGGING HELPERS ===============================*/

#if VSF_WIFI_CFG_CHIP_AIC8800D_LOG_LEVEL >= 1
#   define vsf_wifi_aic8800d_trace_error(...)    vsf_trace_error(__VA_ARGS__)
#else
#   define vsf_wifi_aic8800d_trace_error(...)    ((void)0)
#endif

#if VSF_WIFI_CFG_CHIP_AIC8800D_LOG_LEVEL >= 2
#   define vsf_wifi_aic8800d_trace_info(...)     vsf_trace_info(__VA_ARGS__)
#else
#   define vsf_wifi_aic8800d_trace_info(...)     ((void)0)
#endif

// message-flow tier(>=3): per-message protocol checkpoints(MM_*/download/
// scan machinery) - the bring-up diff channel. genuine state milestones
// (connect/disconnect/init-done) stay at trace_info(>=2); per-packet rx
// stays at trace_debug(>=4)
#if VSF_WIFI_CFG_CHIP_AIC8800D_LOG_LEVEL >= 3
#   define vsf_wifi_aic8800d_trace_flow(...)     vsf_trace_info(__VA_ARGS__)
#else
#   define vsf_wifi_aic8800d_trace_flow(...)     ((void)0)
#endif

#if VSF_WIFI_CFG_CHIP_AIC8800D_LOG_LEVEL >= 4
#   define vsf_wifi_aic8800d_trace_debug(...)    vsf_trace_info(__VA_ARGS__)
#else
#   define vsf_wifi_aic8800d_trace_debug(...)    ((void)0)
#endif

/*============================ PROTOCOL FAMILY ===============================*/
/* The AIC8800D family spans two protocol breeds over one driver(official
 * fdrv keeps them behind chipid branches; we keep them behind one macro):
 *  - D80(default, upstream): V3 register window, crc8 in message header
 *    byte 3, complete fmac firmware download, single func1.
 *  - DC(D126 in-package die, official DL selection = PRODUCT_ID_AIC8800DC):
 *    V2 register window, header byte 3 == 0, func1+func2(func2 carries the
 *    download traffic), ROM-resident fmac + patch/tbl download. See
 *    ref/plan/wifi.md 4.4 for the full official orchestration. */
#ifndef VSF_WIFI_AIC8800D_PROTO_DC
#   define VSF_WIFI_AIC8800D_PROTO_DC              DISABLED
#endif

/*============================ TYPES =========================================*/

/* Bus operations supplied by the transport(USB host class driver or the
 * SDIO transport in vsf_wifi_aic8800d_sdio.c) to the chip driver. */
typedef struct vsf_wifi_aic8800d_bus_ops_t {
    /* Base register-bus vtable. The generic wifi layer only uses on_ready;
     * reg_read/reg_write are NULL because AIC8800D is message-based. */
    vsf_wifi_reg_bus_t base;

    /* Transport tag: the AIC8800 transport sub-packet format(len12 + type +
     * rsvd + payload) is shared, but the firmware IMAGE is transport
     * specific - USB builds must not be fed to SDIO-attached dies and vice
     * versa(vsf_wifi_aic8800d_firmware_sdio.c vs _firmware_data.c, byte
     * comparison in ref/wifi_bt.md section 5). The firmware variant picker
     * keys on this flag. */
    bool is_sdio;

    /* Submit a raw bulk OUT buffer(transport sub-packets: 8-byte header +
     * payload, 512-block padded by the transport when needed).
     * Completion is fire-and-forget. */
    vsf_err_t (*send)(vsf_wifi_t *wifi,
                      const uint8_t *data, uint16_t len, vsf_wifi_done_t done);

    /* Return true if at least one TX slot is available(USB: URB pool,
     * SDIO: firmware flow-control credit). */
    bool (*can_send)(vsf_wifi_t *wifi);

    /* Set by the bus driver when the device is already running FullMAC
     * firmware (runtime PID after boot-ROM firmware load). The chip driver
     * will skip firmware upload and proceed directly to LMAC init. */
    bool skip_firmware_load;
} vsf_wifi_aic8800d_bus_ops_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_wifi_chip_drv_t vsf_wifi_aic8800d_drv;

/* RX entry point called by the USB bus driver for every completed bulk IN URB. */
void vsf_wifi_aic8800d_on_rx(vsf_wifi_t *wifi, uint8_t *buf, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif      /* VSF_USE_WIFI == ENABLED && VSF_WIFI_USE_AIC8800D == ENABLED */
#endif      /* __VSF_WIFI_AIC8800D_H__ */
