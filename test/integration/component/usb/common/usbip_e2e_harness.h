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

#ifndef __USBIP_E2E_HARNESS_H__
#define __USBIP_E2E_HARNESS_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

#ifdef __WIN__
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <pthread.h>
#endif

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define USBIP_E2E_POLL_INTERVAL_MS      2u
#define USBIP_E2E_SOCK_TIMEOUT_MS       5000u
#define USBIP_E2E_USBIP_VERSION         0x0111u
#define USBIP_E2E_OP_REQ_DEVLIST        0x8005u
#define USBIP_E2E_OP_REP_DEVLIST        0x0005u
#define USBIP_E2E_OP_REQ_IMPORT         0x8003u
#define USBIP_E2E_OP_REP_IMPORT         0x0003u
#define USBIP_E2E_CMD_SUBMIT            0x0001u
#define USBIP_E2E_RET_SUBMIT            0x0003u
#define USBIP_E2E_DIR_OUT               0u
#define USBIP_E2E_DIR_IN                1u
#define USBIP_E2E_NON_ISO_PACKETS       0xFFFFFFFFu
#define USBIP_E2E_MAX_DATA              1024u
#define USBIP_E2E_MAX_ISO_PKTS          32u

#ifdef __WIN__
#define USBIP_E2E_INVALID_SOCK          INVALID_SOCKET
#else
#define USBIP_E2E_INVALID_SOCK          (-1)
#endif

/*============================ TYPES =========================================*/

#ifdef __WIN__
typedef SOCKET usbip_e2e_sock_t;
#else
typedef int usbip_e2e_sock_t;
#endif

typedef enum usbip_e2e_cmd_t {
    USBIP_E2E_CMD_NONE      = 0u,
    USBIP_E2E_CMD_SUSPEND   = 1u,
    USBIP_E2E_CMD_RESUME    = 2u,
    USBIP_E2E_CMD_QUIT      = 3u,
    USBIP_E2E_CMD_USER_BASE = 0x100u,
} usbip_e2e_cmd_t;

typedef struct usbip_e2e_urb_rep_t {
    int32_t status;
    uint32_t actual_length;
    uint8_t data[USBIP_E2E_MAX_DATA];
} usbip_e2e_urb_rep_t;

typedef struct usbip_e2e_iso_pkt_t {
    uint32_t offset;
    uint32_t length;
    uint32_t actual_length;
    uint32_t status;
} usbip_e2e_iso_pkt_t;

typedef struct usbip_e2e_desc_summary_t {
    uint8_t num_ifs;
    uint8_t num_alt_settings;
    uint8_t num_eps;
    uint8_t hid_desc_count;
    uint16_t hid_report_desc_len;
    uint16_t total_len;
    uint8_t first_if_class;
    uint8_t first_if_subclass;
    uint8_t first_if_proto;
} usbip_e2e_desc_summary_t;

typedef struct usbip_e2e_devlist_info_t {
    uint32_t num_devices;
    char busid[32];
    uint32_t speed;
    uint16_t vid;
    uint16_t pid;
    uint8_t num_configs;
    uint8_t num_ifs;
    uint8_t if_class[8];
    uint8_t if_subclass[8];
    uint8_t if_proto[8];
} usbip_e2e_devlist_info_t;

typedef struct usbip_e2e_import_info_t {
    uint16_t vid;
    uint16_t pid;
    uint32_t devid;
} usbip_e2e_import_info_t;

typedef struct usbip_e2e_t usbip_e2e_t;

typedef struct usbip_e2e_cfg_t {
    uint16_t vid;
    uint16_t pid;
    uint8_t expected_if_count;
    uint8_t expected_if_class;
    uint32_t poll_interval_ms;
    uint32_t sock_timeout_ms;
    void *user_ctx;
    void (*on_init)(usbip_e2e_t *e2e, vk_usbd_dev_t *dev, void *user_ctx);
    void (*on_poll)(usbip_e2e_t *e2e, void *user_ctx);
    void (*on_cmd)(usbip_e2e_t *e2e, uint32_t cmd, void *user_ctx);
    void (*on_fini)(usbip_e2e_t *e2e, void *user_ctx);
    void (*on_usbd_evt)(usbip_e2e_t *e2e, usb_evt_t evt, void *param, void *user_ctx);
} usbip_e2e_cfg_t;

struct usbip_e2e_t {
    usbip_e2e_cfg_t cfg;
    vk_usbip_dcd_t *dcd;
    vk_usbd_dev_t dev;
    vsf_teda_t poll_teda;

    uint16_t tcp_port;
    uint32_t devid;
    uint32_t next_usbip_seq;
    usbip_e2e_sock_t sock;

    uint32_t suspend_count;
    uint32_t resume_count;
    volatile bool suspended;
    bool last_suspended_state;

    volatile bool ready;
    bool started;
    bool quit_requested;
    bool kernel_stopped;
    uint32_t cmd_seq;
    uint32_t cmd_ack;
    uint32_t pending_cmd;

#ifdef __WIN__
    CRITICAL_SECTION lock;
    HANDLE kernel_thread;
#else
    pthread_mutex_t lock;
    pthread_t kernel_thread;
#endif
};

/*============================ GLOBAL VARIABLES ==============================*/

extern const uint8_t usbip_e2e_std_lanid[4];
extern const uint8_t usbip_e2e_std_vendor[8];
extern const uint8_t usbip_e2e_std_product[16];

/*============================ PROTOTYPES ====================================*/

#if defined(__clang__) || defined(__GNUC__)
__attribute__((noreturn))
#elif defined(_MSC_VER)
__declspec(noreturn)
#endif
extern void usbip_e2e_assert_fail(const char *expr, const char *file, int line);
extern void usbip_e2e_sleep_ms(uint32_t ms);

extern bool usbip_e2e_start(usbip_e2e_t *e2e, const usbip_e2e_cfg_t *cfg);
extern void usbip_e2e_stop(usbip_e2e_t *e2e);
extern void usbip_e2e_send_cmd_sync(usbip_e2e_t *e2e, uint32_t cmd);

static inline void usbip_e2e_put_be16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)((val >> 8) & 0xFFu);
    dst[1] = (uint8_t)(val & 0xFFu);
}

static inline void usbip_e2e_put_be32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)((val >> 24) & 0xFFu);
    dst[1] = (uint8_t)((val >> 16) & 0xFFu);
    dst[2] = (uint8_t)((val >> 8) & 0xFFu);
    dst[3] = (uint8_t)(val & 0xFFu);
}

static inline uint16_t usbip_e2e_get_be16(const uint8_t *src)
{
    return (uint16_t)(((uint16_t)src[0] << 8) | (uint16_t)src[1]);
}

static inline uint32_t usbip_e2e_get_be32(const uint8_t *src)
{
    return ((uint32_t)src[0] << 24) | ((uint32_t)src[1] << 16) | ((uint32_t)src[2] << 8) | (uint32_t)src[3];
}

static inline void usbip_e2e_put_le16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)(val & 0xFFu);
    dst[1] = (uint8_t)((val >> 8) & 0xFFu);
}

static inline void usbip_e2e_put_le32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val & 0xFFu);
    dst[1] = (uint8_t)((val >> 8) & 0xFFu);
    dst[2] = (uint8_t)((val >> 16) & 0xFFu);
    dst[3] = (uint8_t)((val >> 24) & 0xFFu);
}

static inline uint16_t usbip_e2e_get_le16(const uint8_t *src)
{
    return (uint16_t)((uint16_t)src[0] | ((uint16_t)src[1] << 8));
}

static inline uint32_t usbip_e2e_get_le32(const uint8_t *src)
{
    return (uint32_t)src[0] | ((uint32_t)src[1] << 8) | ((uint32_t)src[2] << 16) | ((uint32_t)src[3] << 24);
}

extern uint16_t usbip_e2e_pick_free_port(void);
extern bool usbip_e2e_connect(usbip_e2e_t *e2e);
extern void usbip_e2e_disconnect(usbip_e2e_t *e2e);
extern bool usbip_e2e_send_all(usbip_e2e_sock_t sock, const uint8_t *buf, size_t len);
extern bool usbip_e2e_recv_all(usbip_e2e_sock_t sock, uint8_t *buf, size_t len);

extern bool usbip_e2e_devlist(usbip_e2e_t *e2e, usbip_e2e_devlist_info_t *info);
extern bool usbip_e2e_import(usbip_e2e_t *e2e, const char *busid, usbip_e2e_import_info_t *info);
extern bool usbip_e2e_submit(usbip_e2e_t *e2e, uint32_t ep, uint32_t dir, uint32_t len, const uint8_t *out_data,
                             const uint8_t setup[8], usbip_e2e_urb_rep_t *rep);
extern bool usbip_e2e_submit_iso(usbip_e2e_t *e2e, uint32_t ep, uint32_t dir, uint32_t total_len,
                                 const uint8_t *out_data, uint32_t num_pkts, usbip_e2e_iso_pkt_t *pkts,
                                 usbip_e2e_urb_rep_t *rep);
extern bool usbip_e2e_ctrl(usbip_e2e_t *e2e, uint8_t req_type, uint8_t req, uint16_t value, uint16_t index,
                           uint16_t length, const uint8_t *out_data, usbip_e2e_urb_rep_t *rep);
extern bool usbip_e2e_parse_config_desc(const uint8_t *buf, uint32_t len, usbip_e2e_desc_summary_t *sum);
extern bool usbip_e2e_enumerate(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum);
extern bool usbip_e2e_attach(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum);
extern bool usbip_e2e_wait_in_match(usbip_e2e_t *e2e, uint32_t ep, uint32_t req_len,
                                    bool (*pred)(const uint8_t *buf, uint32_t len, void *ctx), void *ctx,
                                    uint8_t *out_buf, uint32_t *out_len);
extern bool usbip_e2e_verify_suspend_resume(usbip_e2e_t *e2e);
extern bool usbip_e2e_verify_hotplug(usbip_e2e_t *e2e, usbip_e2e_desc_summary_t *sum);

#ifdef __cplusplus
}
#endif

#endif /* __USBIP_E2E_HARNESS_H__ */
