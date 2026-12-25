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

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_SCSI_CLASS_INHERIT__

#include "./usbh_usbip_hcd.h"

#ifdef __WIN__
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct usbh_replay_ctx_t {
    vk_usbh_t usbh;
    vk_usbh_usbip_hcd_param_t hcd_param;
    vk_usbh_class_t cls_hub;
    vk_usbh_class_t cls_msc;
    vk_usbh_class_t cls_hid;

    vsf_teda_t driver_teda;
    vsf_eda_t msc_eda;
    vsf_eda_t hid_eda;

    char scenario[64];
    uint32_t timeout_ms;
    uint32_t elapsed_ms;

    vk_scsi_t *scsi_devs[4];
    uint32_t scsi_new_count;
    uint32_t scsi_del_count;
    int scsi_stage;
    bool scsi_busy;
    bool scsi_done;
    bool scsi_ok;
    uint8_t scsi_buf[512];
    uint8_t scsi_cbd[16];

    vk_usbh_hid_t *hid_dev;
    uint32_t hid_desc_count;
    uint32_t hid_in_count;
    uint32_t hid_out_count;
    uint32_t hid_feat_count;
    uint32_t hid_free_count;
    uint8_t hid_last_in[64];
    uint32_t hid_last_in_len;
    bool hid_out_done;
    bool hid_feat_done;
    uint8_t hid_tx_buf[16];
    uint8_t hid_feat_buf[16];

    uint32_t match_count;
    uint32_t remove_count;
    bool hub_matched;
    bool msc_matched;
    bool hid_matched;

    bool detach_after_work;
    bool detach_triggered;
    bool cleanup_rh_on_exit;
    bool expect_error;
    volatile bool stopped;
    bool passed;
    int exit_code;
} usbh_replay_ctx_t;

static usbh_replay_ctx_t g_ctx;

void usbh_usbip_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

void *vsf_heap_malloc(unsigned int size)
{
    return calloc(1u, (size > 0u) ? size : 1u);
}

void *vsf_heap_malloc_aligned(unsigned int size, unsigned int alignment)
{
    (void)alignment;
    return calloc(1u, (size > 0u) ? size : 1u);
}

void vsf_heap_free(void *buffer)
{
    free(buffer);
}

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    (void)level;
    (void)format;
    return 0;
}

static void __log_evt(const char *fmt, ...)
{
    va_list ap;
    printf("EVENT ");
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
    fflush(stdout);
}

void vsf_usbh_on_dev_parsed(vk_usbh_dev_t *dev, vk_usbh_dev_parser_t *parser)
{
    (void)dev;
    if ((parser != NULL) && (parser->desc_device != NULL)) {
        __log_evt("dev_parsed vid=0x%04x pid=0x%04x num_ifs=%u",
                  le16_to_cpu(parser->desc_device->idVendor),
                  le16_to_cpu(parser->desc_device->idProduct),
                  parser->num_of_ifs);
    }
}

vsf_err_t vsf_usbh_on_match_interface(vk_usbh_dev_parser_t *parser, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)parser;
    const char *name = (parser_ifs->ifs->drv != NULL) ? parser_ifs->ifs->drv->name : "unknown";
    g_ctx.match_count++;
    if (strcmp(name, "hub") == 0) {
        g_ctx.hub_matched = true;
    } else if (strcmp(name, "msc") == 0) {
        g_ctx.msc_matched = true;
    } else if (strcmp(name, "hid") == 0) {
        g_ctx.hid_matched = true;
    }
    __log_evt("match_ifs drv=%s no=%u total=%u", name, parser_ifs->ifs->no, g_ctx.match_count);
    return VSF_ERR_NONE;
}

void vsf_usbh_on_remove_interface(vk_usbh_ifs_t *ifs)
{
    const char *name = (ifs->drv != NULL) ? ifs->drv->name : "unknown";
    g_ctx.remove_count++;
    __log_evt("remove_ifs drv=%s no=%u total=%u", name, ifs->no, g_ctx.remove_count);
}

static void __msc_exec_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (g_ctx.scsi_new_count == 0u || g_ctx.scsi_devs[0] == NULL) {
        return;
    }
    vk_scsi_t *scsi = g_ctx.scsi_devs[0];

    switch (evt) {
    case VSF_EVT_INIT:
        g_ctx.scsi_stage = 0;
        g_ctx.scsi_busy = true;
        if (vk_scsi_init(scsi) != VSF_ERR_NONE) {
            g_ctx.scsi_busy = false;
            g_ctx.scsi_done = true;
            g_ctx.scsi_ok = false;
        }
        break;
    case VSF_EVT_RETURN: {
        int32_t ret = (int32_t)vsf_eda_get_return_value();
        __log_evt("scsi_step stage=%d ret=%d", g_ctx.scsi_stage, (int)ret);
        if (ret < 0) {
            g_ctx.scsi_busy = false;
            g_ctx.scsi_done = true;
            g_ctx.scsi_ok = false;
            return;
        }
        if (g_ctx.scsi_stage == 0) {
            memset(g_ctx.scsi_cbd, 0, sizeof(g_ctx.scsi_cbd));
            g_ctx.scsi_cbd[0] = 0x12u; /* INQUIRY */
            g_ctx.scsi_cbd[4] = 36u;
            vsf_mem_t mem = { .buffer = g_ctx.scsi_buf, .size = 36u };
            g_ctx.scsi_stage = 1;
            (void)vk_scsi_execute(scsi, g_ctx.scsi_cbd, &mem);
        } else if (g_ctx.scsi_stage == 1) {
            memset(g_ctx.scsi_cbd, 0, sizeof(g_ctx.scsi_cbd));
            g_ctx.scsi_cbd[0] = 0x25u; /* READ_CAPACITY(10) */
            vsf_mem_t mem = { .buffer = g_ctx.scsi_buf, .size = 8u };
            g_ctx.scsi_stage = 2;
            (void)vk_scsi_execute(scsi, g_ctx.scsi_cbd, &mem);
        } else if (g_ctx.scsi_stage == 2) {
            for (uint32_t i = 0u; i < 512u; i++) {
                g_ctx.scsi_buf[i] = (uint8_t)((i ^ 0xA5u) & 0xFFu);
            }
            memset(g_ctx.scsi_cbd, 0, sizeof(g_ctx.scsi_cbd));
            g_ctx.scsi_cbd[0] = 0x2Au; /* WRITE(10) lba=1 blocks=1 */
            g_ctx.scsi_cbd[5] = 1u;
            g_ctx.scsi_cbd[8] = 1u;
            vsf_mem_t mem = { .buffer = g_ctx.scsi_buf, .size = 512u };
            g_ctx.scsi_stage = 3;
            (void)vk_scsi_execute(scsi, g_ctx.scsi_cbd, &mem);
        } else if (g_ctx.scsi_stage == 3) {
            memset(g_ctx.scsi_buf, 0, 512u);
            memset(g_ctx.scsi_cbd, 0, sizeof(g_ctx.scsi_cbd));
            g_ctx.scsi_cbd[0] = 0x28u; /* READ(10) lba=1 blocks=1 */
            g_ctx.scsi_cbd[5] = 1u;
            g_ctx.scsi_cbd[8] = 1u;
            vsf_mem_t mem = { .buffer = g_ctx.scsi_buf, .size = 512u };
            g_ctx.scsi_stage = 4;
            (void)vk_scsi_execute(scsi, g_ctx.scsi_cbd, &mem);
        } else {
            bool match = true;
            for (uint32_t i = 0u; i < 512u; i++) {
                if (g_ctx.scsi_buf[i] != (uint8_t)((i ^ 0xA5u) & 0xFFu)) {
                    match = false;
                    break;
                }
            }
            g_ctx.scsi_busy = false;
            g_ctx.scsi_done = true;
            g_ctx.scsi_ok = match;
            __log_evt("scsi_rw_verify ok=%d", match ? 1 : 0);
        }
        break;
    }
    default:
        break;
    }
}

void vsf_scsi_on_new(vk_scsi_t *scsi)
{
    if (g_ctx.scsi_new_count < dimof(g_ctx.scsi_devs)) {
        g_ctx.scsi_devs[g_ctx.scsi_new_count] = scsi;
    }
    g_ctx.scsi_new_count++;
    __log_evt("scsi_on_new count=%u", g_ctx.scsi_new_count);
    if ((g_ctx.scsi_new_count == 1u) && !g_ctx.scsi_busy && !g_ctx.scsi_done) {
        g_ctx.msc_eda.fn.evthandler = __msc_exec_evthandler;
        vsf_eda_init(&g_ctx.msc_eda, vsf_prio_0);
    }
}

void vsf_scsi_on_delete(vk_scsi_t *scsi)
{
    for (uint32_t i = 0u; i < dimof(g_ctx.scsi_devs); i++) {
        if (g_ctx.scsi_devs[i] == scsi) {
            g_ctx.scsi_devs[i] = NULL;
        }
    }
    g_ctx.scsi_del_count++;
    __log_evt("scsi_on_delete count=%u", g_ctx.scsi_del_count);
}

uint_fast8_t vsf_usbh_hid_on_desc(vk_usbh_hid_t *hid, uint8_t *desc_buf, uint_fast32_t desc_len)
{
    (void)hid;
    (void)desc_buf;
    g_ctx.hid_desc_count++;
    __log_evt("hid_on_desc len=%u", (unsigned)desc_len);
    return (desc_len > 0u) ? 16u : 0u;
}

bool vsf_usbh_hid_on_new(vk_usbh_hid_t *hid)
{
    g_ctx.hid_dev = hid;
    __log_evt("hid_on_new");
    return true; /* auto_mode */
}

void vsf_usbh_hid_on_report_input(vk_usbh_hid_t *hid, uint8_t *report, uint_fast32_t len)
{
    (void)hid;
    g_ctx.hid_in_count++;
    uint32_t cpy = (len <= sizeof(g_ctx.hid_last_in)) ? (uint32_t)len : (uint32_t)sizeof(g_ctx.hid_last_in);
    if ((report != NULL) && (cpy > 0u)) {
        memcpy(g_ctx.hid_last_in, report, cpy);
    }
    g_ctx.hid_last_in_len = cpy;
    __log_evt("hid_in count=%u len=%u b0=0x%02x b1=0x%02x",
              g_ctx.hid_in_count, (unsigned)len,
              (cpy > 0u) ? g_ctx.hid_last_in[0] : 0u,
              (cpy > 1u) ? g_ctx.hid_last_in[1] : 0u);
}

void vsf_usbh_hid_on_report_output(vk_usbh_hid_t *hid, int_fast16_t status)
{
    (void)hid;
    g_ctx.hid_out_count++;
    if (status == URB_OK) {
        g_ctx.hid_out_done = true;
    }
    __log_evt("hid_out status=%d count=%u", (int)status, g_ctx.hid_out_count);
}

void vsf_usbh_hid_on_free(vk_usbh_hid_t *hid)
{
    (void)hid;
    g_ctx.hid_free_count++;
    g_ctx.hid_dev = NULL;
    __log_evt("hid_on_free count=%u", g_ctx.hid_free_count);
}

static bool __check_scenario_complete(void)
{
    const char *sc = g_ctx.scenario;
    if (strcmp(sc, "enum_nominal") == 0) {
        return g_ctx.hid_matched && (g_ctx.hid_desc_count >= 1u);
    }
    if (strcmp(sc, "hid_nominal") == 0) {
        return g_ctx.hid_matched && (g_ctx.hid_in_count >= 2u);
    }
    if (strcmp(sc, "msc_nominal") == 0 || strcmp(sc, "msc_get_max_lun_stall") == 0) {
        return g_ctx.msc_matched && g_ctx.scsi_done && g_ctx.scsi_ok;
    }
    if (strcmp(sc, "msc_bad_csw") == 0 || strcmp(sc, "msc_short_csw") == 0) {
        return g_ctx.msc_matched && g_ctx.scsi_done;
    }
    if (strcmp(sc, "hub_nominal") == 0 || strcmp(sc, "hub_msc") == 0) {
        return g_ctx.hub_matched && g_ctx.msc_matched && g_ctx.scsi_done && g_ctx.scsi_ok;
    }
    if (strcmp(sc, "msc_disconnect") == 0) {
        if (g_ctx.msc_matched && g_ctx.scsi_done && !g_ctx.detach_triggered) {
            g_ctx.detach_triggered = true;
            usbh_usbip_hcd_rh_detach(&g_ctx.usbh.use_as__vk_usbh_hcd_t);
            return false;
        }
        return g_ctx.detach_triggered && (g_ctx.remove_count >= 1u);
    }
    if (strcmp(sc, "hid_disconnect") == 0) {
        if (g_ctx.hid_matched && (g_ctx.hid_in_count >= 1u) && !g_ctx.detach_triggered) {
            g_ctx.detach_triggered = true;
            usbh_usbip_hcd_rh_detach(&g_ctx.usbh.use_as__vk_usbh_hcd_t);
            return false;
        }
        return g_ctx.detach_triggered && (g_ctx.remove_count >= 1u);
    }
    return false;
}

static void __driver_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    switch (evt) {
    case VSF_EVT_INIT:
        g_ctx.usbh.drv = &vk_usbh_usbip_hcd_drv;
        g_ctx.usbh.param = &g_ctx.hcd_param;
        vk_usbh_init(&g_ctx.usbh);

        g_ctx.cls_hub.drv = &vk_usbh_hub_drv;
        g_ctx.cls_msc.drv = &vk_usbh_msc_drv;
        g_ctx.cls_hid.drv = &vk_usbh_hid_drv;
        vk_usbh_register_class(&g_ctx.usbh, &g_ctx.cls_hub);
        vk_usbh_register_class(&g_ctx.usbh, &g_ctx.cls_msc);
        vk_usbh_register_class(&g_ctx.usbh, &g_ctx.cls_hid);

        vsf_teda_set_timer_ms(20u);
        break;
    case VSF_EVT_TIMER:
        g_ctx.elapsed_ms += 20u;
        if (__check_scenario_complete()) {
            g_ctx.passed = true;
            g_ctx.exit_code = 0;
            if (g_ctx.cleanup_rh_on_exit && (g_ctx.usbh.dev_rh != NULL)) {
                vk_usbh_disconnect_device(&g_ctx.usbh, g_ctx.usbh.dev_rh);
                g_ctx.usbh.dev_rh = NULL;
            }
            usbh_usbip_hcd_shutdown(&g_ctx.usbh.use_as__vk_usbh_hcd_t);
            g_ctx.stopped = true;
            return;
        }
        if (g_ctx.elapsed_ms >= g_ctx.timeout_ms) {
            fprintf(stderr, "TIMEOUT scenario=%s elapsed=%ums submits=%u completes=%u matches=%u\n",
                    g_ctx.scenario, g_ctx.elapsed_ms,
                    usbh_usbip_hcd_get_submit_count(&g_ctx.usbh.use_as__vk_usbh_hcd_t),
                    usbh_usbip_hcd_get_complete_count(&g_ctx.usbh.use_as__vk_usbh_hcd_t),
                    g_ctx.match_count);
            if (g_ctx.cleanup_rh_on_exit && (g_ctx.usbh.dev_rh != NULL)) {
                vk_usbh_disconnect_device(&g_ctx.usbh, g_ctx.usbh.dev_rh);
                g_ctx.usbh.dev_rh = NULL;
            }
            usbh_usbip_hcd_shutdown(&g_ctx.usbh.use_as__vk_usbh_hcd_t);
            g_ctx.passed = false;
            g_ctx.exit_code = 2;
            g_ctx.stopped = true;
            return;
        }
        vsf_teda_set_timer_ms(20u);
        break;
    default:
        break;
    }
}

static bool __parse_args(int argc, char **argv, char *host_buf, size_t host_sz)
{
    snprintf(host_buf, host_sz, "127.0.0.1");
    snprintf(g_ctx.scenario, sizeof(g_ctx.scenario), "enum_nominal");
    g_ctx.hcd_param.port = 3240u;
    g_ctx.hcd_param.priority = vsf_arch_prio_0;
    g_ctx.timeout_ms = 5000u;
    g_ctx.cleanup_rh_on_exit = true;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "--host") == 0) && (i + 1 < argc)) {
            snprintf(host_buf, host_sz, "%s", argv[++i]);
        } else if ((strcmp(argv[i], "--port") == 0) && (i + 1 < argc)) {
            g_ctx.hcd_param.port = (uint16_t)atoi(argv[++i]);
        } else if ((strcmp(argv[i], "--scenario") == 0) && (i + 1 < argc)) {
            snprintf(g_ctx.scenario, sizeof(g_ctx.scenario), "%s", argv[++i]);
        } else if ((strcmp(argv[i], "--timeout-ms") == 0) && (i + 1 < argc)) {
            g_ctx.timeout_ms = (uint32_t)atoi(argv[++i]);
        } else if (strcmp(argv[i], "--no-cleanup") == 0) {
            g_ctx.cleanup_rh_on_exit = false;
        }
    }
    g_ctx.hcd_param.host = host_buf;
    return true;
}

int main(int argc, char **argv)
{
    char host_buf[64];
    memset(&g_ctx, 0, sizeof(g_ctx));
    __parse_args(argc, argv, host_buf, sizeof(host_buf));

#ifdef __WIN__
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        return 1;
    }
#endif

    __vsf_kernel_os_start();
    g_ctx.driver_teda.fn.evthandler = __driver_evthandler;
    vsf_err_t err = vsf_teda_init(&g_ctx.driver_teda, vsf_prio_0);
    VSF_ASSERT(err == VSF_ERR_NONE);

    while (!g_ctx.stopped) {
        __vsf_kernel_os_run_priority(vsf_prio_0);
        if (g_ctx.stopped) {
            break;
        }
        vsf_arch_sleep(0);
    }

#ifdef __WIN__
    WSACleanup();
#endif

    printf("RESULT scenario=%s passed=%d scsi_ok=%d hid_in=%u match=%u remove=%u submits=%u\n",
           g_ctx.scenario, g_ctx.passed ? 1 : 0, g_ctx.scsi_ok ? 1 : 0,
           g_ctx.hid_in_count, g_ctx.match_count, g_ctx.remove_count,
           usbh_usbip_hcd_get_submit_count(&g_ctx.usbh.use_as__vk_usbh_hcd_t));
    fflush(stdout);
    return g_ctx.exit_code;
}
