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

#include "usbd_usbip_itf_common.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int __hex_nibble(char ch)
{
    if ((ch >= '0') && (ch <= '9')) {
        return ch - '0';
    }
    if ((ch >= 'a') && (ch <= 'f')) {
        return 10 + (ch - 'a');
    }
    if ((ch >= 'A') && (ch <= 'F')) {
        return 10 + (ch - 'A');
    }
    return -1;
}

int usbd_usbip_itf_hex_decode(const char *hex, uint8_t *out, uint32_t cap)
{
    if ((hex == NULL) || (strcmp(hex, "-") == 0)) {
        return 0;
    }
    size_t slen = strlen(hex);
    if ((slen % 2u) != 0u) {
        return -1;
    }
    uint32_t bytes = (uint32_t)(slen / 2u);
    if (bytes > cap) {
        return -1;
    }
    for (uint32_t i = 0u; i < bytes; i++) {
        int hi = __hex_nibble(hex[i * 2u]);
        int lo = __hex_nibble(hex[i * 2u + 1u]);
        if ((hi < 0) || (lo < 0)) {
            return -1;
        }
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return (int)bytes;
}

void usbd_usbip_itf_print_rep(const usbip_e2e_urb_rep_t *rep)
{
    printf("RES status=%d len=%u data=", (int)rep->status, (unsigned)rep->actual_length);
    if (rep->actual_length == 0u) {
        putchar('-');
    } else {
        for (uint32_t i = 0u; i < rep->actual_length; i++) {
            printf("%02x", rep->data[i]);
        }
    }
    putchar('\n');
    fflush(stdout);
}

static void __handle_ctrl_cmd(usbip_e2e_t *e2e, const char *line)
{
    unsigned rt = 0u, req = 0u, wv = 0u, wi = 0u, wl = 0u;
    char hex_buf[2056] = "-";
    int n = sscanf(line, "CTRL %x %x %x %x %u %2055s", &rt, &req, &wv, &wi, &wl, hex_buf);
    if (n < 5) {
        printf("ERR BAD_CTRL_ARGS\n");
        fflush(stdout);
        return;
    }
    uint8_t out_data[USBIP_E2E_MAX_DATA];
    memset(out_data, 0xA5, sizeof(out_data));
    if (n >= 6) {
        int decoded = usbd_usbip_itf_hex_decode(hex_buf, out_data, sizeof(out_data));
        if (decoded < 0) {
            printf("ERR BAD_HEX\n");
            fflush(stdout);
            return;
        }
    }
    usbip_e2e_urb_rep_t rep = {0};
    if (!usbip_e2e_ctrl(e2e, (uint8_t)rt, (uint8_t)req, (uint16_t)wv, (uint16_t)wi, (uint16_t)wl,
                        ((rt & 0x80u) == 0u && wl > 0u) ? out_data : NULL, &rep)) {
        printf("RES status=-110 len=0 data=-\n");
        fflush(stdout);
        return;
    }
    usbd_usbip_itf_print_rep(&rep);
}

static void __handle_ep_cmd(usbip_e2e_t *e2e, const char *line, bool is_out)
{
    unsigned ep = 0u, len = 0u;
    char hex_buf[2056] = "-";
    if (is_out) {
        int n = sscanf(line, "EP_OUT %u %u %2055s", &ep, &len, hex_buf);
        if ((n < 2) || (len > USBIP_E2E_MAX_DATA)) {
            printf("ERR BAD_EP_OUT\n");
            fflush(stdout);
            return;
        }
        uint8_t out_data[USBIP_E2E_MAX_DATA];
        memset(out_data, 0, sizeof(out_data));
        if (n >= 3) {
            if (usbd_usbip_itf_hex_decode(hex_buf, out_data, sizeof(out_data)) < 0) {
                printf("ERR BAD_HEX\n");
                fflush(stdout);
                return;
            }
        }
        usbip_e2e_urb_rep_t rep = {0};
        if (!usbip_e2e_submit(e2e, ep, USBIP_E2E_DIR_OUT, len, out_data, NULL, &rep)) {
            printf("RES status=-110 len=0 data=-\n");
            fflush(stdout);
            return;
        }
        usbd_usbip_itf_print_rep(&rep);
    } else {
        int n = sscanf(line, "EP_IN %u %u", &ep, &len);
        if ((n < 2) || (len > USBIP_E2E_MAX_DATA)) {
            printf("ERR BAD_EP_IN\n");
            fflush(stdout);
            return;
        }
        usbip_e2e_urb_rep_t rep = {0};
        if (!usbip_e2e_submit(e2e, ep, USBIP_E2E_DIR_IN, len, NULL, NULL, &rep)) {
            printf("RES status=-110 len=0 data=-\n");
            fflush(stdout);
            return;
        }
        usbd_usbip_itf_print_rep(&rep);
    }
}

static bool __boot_and_attach(usbip_e2e_t *e2e, const usbip_e2e_cfg_t *cfg)
{
    if (!usbip_e2e_start(e2e, cfg)) {
        return false;
    }
    usbip_e2e_desc_summary_t sum = {0};
    if (!usbip_e2e_attach(e2e, &sum)) {
        usbip_e2e_stop(e2e);
        return false;
    }
    return true;
}

int usbd_usbip_itf_run_loop(usbip_e2e_t *e2e, const usbip_e2e_cfg_t *cfg,
                            usbd_usbip_itf_ext_cmd_fn ext_fn, void *ctx)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (!__boot_and_attach(e2e, cfg)) {
        fprintf(stderr, "USBIP ITF boot/attach failed\n");
        return 1;
    }
    printf("READY port=%u\n", (unsigned)e2e->tcp_port);
    fflush(stdout);

    char line[4096];
    while (fgets(line, sizeof(line), stdin) != NULL) {
        size_t len = strlen(line);
        while ((len > 0u) && ((line[len - 1u] == '\n') || (line[len - 1u] == '\r'))) {
            line[--len] = '\0';
        }
        if (len == 0u) {
            continue;
        }
        if (strcmp(line, "QUIT") == 0) {
            break;
        } else if (strncmp(line, "CTRL ", 5) == 0) {
            __handle_ctrl_cmd(e2e, line);
        } else if (strncmp(line, "EP_OUT ", 7) == 0) {
            __handle_ep_cmd(e2e, line, true);
        } else if (strncmp(line, "EP_IN ", 6) == 0) {
            __handle_ep_cmd(e2e, line, false);
        } else if (strncmp(line, "EP_STALL ", 9) == 0) {
            unsigned ep_addr = 0u;
            if (sscanf(line, "EP_STALL %x", &ep_addr) == 1) {
                usbip_e2e_urb_rep_t rep = {0};
                if (!usbip_e2e_ctrl(e2e, 0x82u, USB_REQ_GET_STATUS, 0u, (uint16_t)ep_addr, 2u, NULL, &rep)) {
                    printf("RES status=-110 len=0 data=-\n");
                } else {
                    usbd_usbip_itf_print_rep(&rep);
                }
                fflush(stdout);
            }
        } else if (strcmp(line, "RESET_DEV") == 0) {
            usbip_e2e_stop(e2e);
            if (!__boot_and_attach(e2e, cfg)) {
                printf("ERR RESET_FAILED\n");
                fflush(stdout);
                return 1;
            }
            printf("OK RESET\n");
            fflush(stdout);
        } else if ((ext_fn == NULL) || !ext_fn(e2e, line, ctx)) {
            printf("ERR UNKNOWN_CMD\n");
            fflush(stdout);
        }
    }

    usbip_e2e_stop(e2e);
    return 0;
}
