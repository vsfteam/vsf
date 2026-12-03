#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_NETDRV_CLASS_INHERIT_NETIF__
#define __VSF_NETDRV_CLASS_INHERIT_NETLINK__
#include "component/wifi/vsf_wifi.h"
#include "component/wifi/vsf_wifi_priv.h"
#include "component/wifi/vsf_wifi_wpa.h"
#include "component/wifi/vsf_wifi_crypto.h"
#include "component/wifi/vsf_wifi_netdrv.h"

void wifi_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return malloc(size);
}

void * vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc(size);
}

void vsf_heap_free_imp(void *buffer)
{
    free(buffer);
}

static int g_timer_add_calls = 0;
static int g_timer_rm_calls = 0;
static int g_evt_post_calls = 0;

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

void vsf_callback_timer_init(vsf_callback_timer_t *timer)
{
    (void)timer;
}

vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *timer, vsf_systimer_tick_t due)
{
    (void)timer;
    (void)due;
    g_timer_add_calls++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *timer)
{
    (void)timer;
    g_timer_rm_calls++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    (void)evt;
    g_evt_post_calls++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_wifi_prf_ptk(const uint8_t pmk[32], const uint8_t aa[6],
        const uint8_t spa[6], const uint8_t anonce[32],
        const uint8_t snonce[32], uint8_t ptk[48])
{
    for (int i = 0; i < 48; i++) {
        ptk[i] = (uint8_t)(pmk[i % 32] ^ aa[i % 6] ^ spa[i % 6]
                         ^ anonce[i % 32] ^ snonce[i % 32] ^ (uint8_t)i);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_wifi_eapol_mic(const uint8_t kck[16], const uint8_t *eapol,
        uint16_t len, uint8_t mic[16])
{
    uint8_t acc[16];
    memcpy(acc, kck, 16);
    for (uint16_t i = 0; i < len; i++) {
        acc[i & 15] ^= (uint8_t)(eapol[i] + (uint8_t)i);
    }
    memcpy(mic, acc, 16);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_wifi_aes_unwrap(const uint8_t *kek, uint16_t kek_len,
        const uint8_t *cipher, uint16_t cipher_len, uint8_t *plain)
{
    (void)kek;
    (void)kek_len;
    if (cipher_len < 16 || (cipher_len % 8) != 0) {
        return VSF_ERR_FAIL;
    }
    memcpy(plain, cipher + 8, cipher_len - 8);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_wifi_ccmp_encrypt(const uint8_t tk[16],
        const uint8_t *aad, uint16_t aad_len, const uint8_t nonce[13],
        const uint8_t *plain, uint16_t plain_len,
        uint8_t *cipher, uint8_t mic[8])
{
    (void)aad;
    (void)aad_len;
    for (uint16_t i = 0; i < plain_len; i++) {
        cipher[i] = plain[i] ^ tk[i & 15] ^ nonce[i % 13];
    }
    for (int i = 0; i < 8; i++) {
        mic[i] = tk[i] ^ nonce[i];
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_wifi_ccmp_decrypt(const uint8_t tk[16],
        const uint8_t *aad, uint16_t aad_len, const uint8_t nonce[13],
        const uint8_t *cipher, uint16_t cipher_len,
        uint8_t *plain, const uint8_t mic[8])
{
    (void)aad;
    (void)aad_len;
    for (int i = 0; i < 8; i++) {
        if (mic[i] != (uint8_t)(tk[i] ^ nonce[i])) {
            return VSF_ERR_FAIL;
        }
    }
    for (uint16_t i = 0; i < cipher_len; i++) {
        plain[i] = cipher[i] ^ tk[i & 15] ^ nonce[i % 13];
    }
    return VSF_ERR_NONE;
}

static int g_link_up_cnt = 0;
static int g_link_down_cnt = 0;
static uint8_t g_last_down_reason = 0;
static int g_scan_done_cnt = 0;
static int g_tx_cnt = 0;
static uint16_t g_last_tx_len = 0;
static uint8_t g_last_tx_buf[256];
static int g_key_install_cnt = 0;
static vsf_wifi_done_t g_pending_key_done = NULL;
static vsf_err_t g_next_key_err = VSF_ERR_NONE;

void vsf_wifi_on_link_up(vsf_wifi_t *wifi, const vsf_wifi_link_info_t *info)
{
    (void)wifi;
    (void)info;
    g_link_up_cnt++;
}

void vsf_wifi_on_link_down(vsf_wifi_t *wifi, uint8_t reason)
{
    (void)wifi;
    g_link_down_cnt++;
    g_last_down_reason = reason;
}

void vsf_wifi_on_scan_done(vsf_wifi_t *wifi)
{
    (void)wifi;
    g_scan_done_cnt++;
}

static vsf_err_t mock_set_channel(vsf_wifi_t *wifi, uint8_t ch, vsf_wifi_done_t done)
{
    (void)ch;
    if (done) {
        done(wifi, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_set_auth_mode(vsf_wifi_t *wifi, const vsf_wifi_auth_cfg_t *cfg,
        vsf_wifi_done_t done)
{
    (void)wifi;
    (void)cfg;
    if (done) {
        done(wifi, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_connect(vsf_wifi_t *wifi, const uint8_t bssid[6],
        const uint8_t *ssid, uint8_t ssid_len, uint8_t ch, vsf_wifi_done_t done)
{
    (void)bssid;
    (void)ssid;
    (void)ssid_len;
    (void)ch;
    if (done) {
        done(wifi, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_disconnect(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    if (done) {
        done(wifi, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_tx(vsf_wifi_t *wifi, const uint8_t *frame, uint16_t len)
{
    (void)wifi;
    g_tx_cnt++;
    g_last_tx_len = len;
    if (len <= sizeof(g_last_tx_buf)) {
        memcpy(g_last_tx_buf, frame, len);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t mock_install_key(vsf_wifi_t *wifi, uint8_t key_idx, bool pairwise,
        const uint8_t *key, uint8_t key_len, const uint8_t *mac, vsf_wifi_done_t done)
{
    (void)wifi;
    (void)key_idx;
    (void)pairwise;
    (void)key;
    (void)key_len;
    (void)mac;
    g_key_install_cnt++;
    if (g_next_key_err != VSF_ERR_NONE) {
        return g_next_key_err;
    }
    g_pending_key_done = done;
    return VSF_ERR_NONE;
}

static const vsf_wifi_crypto_ops_t g_mock_crypto_ops = {
    .install_key = mock_install_key,
};

static const vsf_wifi_chip_drv_t g_mock_drv = {
    .name = "mock-softmac",
    .flags = 0,
    .softmac = {
        .set_channel = mock_set_channel,
        .set_auth_mode = mock_set_auth_mode,
        .connect = mock_connect,
        .disconnect = mock_disconnect,
    },
    .tx = mock_tx,
    .crypto_ops = &g_mock_crypto_ops,
};

static const vsf_wifi_chip_drv_t g_mock_drv_no_setch = {
    .name = "mock-no-setch",
    .flags = 0,
    .softmac = {
        .set_channel = NULL,
        .set_auth_mode = mock_set_auth_mode,
        .connect = mock_connect,
        .disconnect = mock_disconnect,
    },
    .tx = mock_tx,
};

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static void init_wifi(vsf_wifi_t *wifi, const vsf_wifi_chip_drv_t *drv)
{
    memset(wifi, 0, sizeof(*wifi));
    wifi->drv = drv;
    wifi->is_ready = true;
    wifi->auto_reconnect = true;
    uint8_t mac[6] = {0x02, 0x11, 0x22, 0x33, 0x44, 0x55};
    memcpy(wifi->mac, mac, 6);
}

static void build_mgmt_frame(uint8_t *buf, uint8_t subtype, const uint8_t bssid[6],
        const uint8_t *body, uint16_t body_len)
{
    memset(buf, 0, 24 + body_len);
    buf[0] = (uint8_t)(subtype << 4);
    memcpy(buf + 10, bssid, 6);
    memcpy(buf + 16, bssid, 6);
    memcpy(buf + 24, body, body_len);
}

static void build_eapol_m1(uint8_t *ek, const uint8_t anonce[32], uint8_t replay)
{
    memset(ek, 0, 99);
    ek[0] = 2;
    ek[1] = 3;
    ek[2] = 0; ek[3] = 95;
    ek[4] = 2;
    uint16_t ki = 0x008A;
    ek[5] = (uint8_t)(ki >> 8); ek[6] = (uint8_t)(ki & 0xFF);
    ek[7] = 0; ek[8] = 16;
    ek[16] = replay;
    memcpy(ek + 17, anonce, 32);
}

static void build_eapol_m3(vsf_wifi_t *wifi, uint8_t *ek, uint16_t *out_len,
        const uint8_t anonce[32], uint8_t replay, uint16_t fake_kdl)
{
    uint8_t gtk_kde[24] = {
        0xDD, 22, 0x00, 0x0F, 0xAC, 0x01, 0x01, 0x00,
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
    };
    uint16_t kdl = (fake_kdl > 0) ? fake_kdl : (uint16_t)sizeof(gtk_kde);
    uint16_t total = (fake_kdl > 0) ? 99 : (uint16_t)(99 + sizeof(gtk_kde));
    memset(ek, 0, total);
    ek[0] = 2;
    ek[1] = 3;
    uint16_t body_len = (uint16_t)(total - 4);
    ek[2] = (uint8_t)(body_len >> 8); ek[3] = (uint8_t)(body_len & 0xFF);
    ek[4] = 2;
    uint16_t ki = (fake_kdl > 0) ? 0x03CA : 0x03CA;
    ek[5] = (uint8_t)(ki >> 8); ek[6] = (uint8_t)(ki & 0xFF);
    ek[7] = 0; ek[8] = 16;
    ek[16] = replay;
    memcpy(ek + 17, anonce, 32);
    ek[97] = (uint8_t)(kdl >> 8); ek[98] = (uint8_t)(kdl & 0xFF);
    if (fake_kdl == 0) {
        memcpy(ek + 99, gtk_kde, sizeof(gtk_kde));
    }
    uint8_t mic[16];
    vsf_wifi_eapol_mic(wifi->wpa_ptk, ek, total, mic);
    memcpy(ek + 81, mic, 16);
    *out_len = total;
}

static int test_wifi_directed(void)
{
    vsf_wifi_t wifi;
    init_wifi(&wifi, &g_mock_drv);
    g_link_up_cnt = 0;
    g_link_down_cnt = 0;
    g_scan_done_cnt = 0;
    g_key_install_cnt = 0;
    g_pending_key_done = NULL;
    g_next_key_err = VSF_ERR_NONE;

    uint8_t chs[2] = {1, 6};
    CHECK(vsf_wifi_scan(&wifi, chs, 2, 50) == VSF_ERR_NONE);
    CHECK(wifi.scanning);
    CHECK(vsf_wifi_scan(&wifi, chs, 2, 50) == VSF_ERR_NOT_AVAILABLE);
    CHECK(vsf_wifi_scan_stop(&wifi) == VSF_ERR_NONE);
    CHECK(!wifi.scanning);
    CHECK(g_scan_done_cnt == 1);

    vsf_wifi_auth_cfg_t auth_cfg;
    memset(&auth_cfg, 0, sizeof(auth_cfg));
    auth_cfg.auth_mode = WIFI_AUTH_WPA2_PSK;
    auth_cfg.pairwise_cipher = WIFI_CIPHER_CCMP;
    auth_cfg.group_cipher = WIFI_CIPHER_CCMP;
    memset(auth_cfg.psk, 0x5A, 32);
    auth_cfg.psk_len = 32;
    CHECK(vsf_wifi_set_auth_mode(&wifi, &auth_cfg) == VSF_ERR_NONE);

    uint8_t bssid[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
    const uint8_t ssid[] = "TestAP";
    CHECK(vsf_wifi_connect(&wifi, bssid, ssid, 6, 6) == VSF_ERR_NONE);
    CHECK(wifi.mlme_state == WIFI_MLME_AUTH);

    uint8_t mgmt[64];
    uint8_t auth_body[6] = {0, 0, 2, 0, 0, 0};
    build_mgmt_frame(mgmt, 0xB, bssid, auth_body, sizeof(auth_body));
    vsf_wifi_mlme_rx(&wifi, mgmt, 24 + sizeof(auth_body));
    CHECK(wifi.mlme_state == WIFI_MLME_ASSOC);

    uint8_t assoc_body[6] = {0x31, 0x04, 0, 0, 1, 0};
    build_mgmt_frame(mgmt, 0x1, bssid, assoc_body, sizeof(assoc_body));
    vsf_wifi_mlme_rx(&wifi, mgmt, 24 + sizeof(assoc_body));
    CHECK(wifi.mlme_state == WIFI_MLME_4WAY);
    CHECK(!wifi.wpa_ptk_valid);

    uint8_t anonce[32];
    memset(anonce, 0x33, 32);
    uint8_t m1[99];
    build_eapol_m1(m1, anonce, 1);
    vsf_wifi_eapol_rx(&wifi, m1, sizeof(m1));
    CHECK(wifi.mlme_state == WIFI_MLME_4WAY);

    uint8_t m3[160];
    uint16_t m3_len = 0;
    build_eapol_m3(&wifi, m3, &m3_len, anonce, 2, 0);
    vsf_wifi_eapol_rx(&wifi, m3, m3_len);
    CHECK(wifi.mlme_state == WIFI_MLME_KEY_INSTALL);
    CHECK(wifi.wpa_ptk_valid);
    CHECK(wifi.wpa_gtk_len == 16);
    CHECK(g_pending_key_done != NULL);

    vsf_wifi_done_t ptk_done = g_pending_key_done;
    g_pending_key_done = NULL;
    ptk_done(&wifi, VSF_ERR_NONE);
    CHECK(wifi.mlme_state == WIFI_MLME_KEY_INSTALL);
    CHECK(g_pending_key_done != NULL);

    vsf_wifi_done_t gtk_done = g_pending_key_done;
    g_pending_key_done = NULL;
    gtk_done(&wifi, VSF_ERR_NONE);
    CHECK(wifi.mlme_state == WIFI_MLME_RUN);
    CHECK(g_link_up_cnt == 1);

    uint8_t foreign_bssid[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
    uint8_t deauth_body[2] = {3, 0};
    build_mgmt_frame(mgmt, 0xC, foreign_bssid, deauth_body, 2);
    vsf_wifi_mlme_rx(&wifi, mgmt, 26);
    CHECK(wifi.mlme_state == WIFI_MLME_RUN);

    build_mgmt_frame(mgmt, 0xC, bssid, deauth_body, 2);
    vsf_wifi_mlme_rx(&wifi, mgmt, 26);
    CHECK(wifi.mlme_state == WIFI_MLME_IDLE);
    CHECK(!wifi.wpa_ptk_valid);
    CHECK(g_link_down_cnt == 1);
    CHECK(wifi.auto_reconnect_retries == 1);

    CHECK(vsf_wifi_connect(&wifi, bssid, ssid, 6, 6) == VSF_ERR_NONE);
    CHECK(vsf_wifi_disconnect(&wifi) == VSF_ERR_NONE);
    CHECK(wifi.mlme_state == WIFI_MLME_IDLE);
    CHECK(!wifi.wpa_ptk_valid);
    CHECK(g_last_down_reason == WIFI_REASON_LOCAL_DISCONNECT);
    CHECK(g_tx_cnt > 0 && g_last_tx_len > 0);
    CHECK(g_key_install_cnt == 2);
    CHECK(g_timer_add_calls > 0 && g_timer_rm_calls > 0 && g_evt_post_calls >= 0);
    return 0;
}

static int test_repro_bug2_kdl_oob(void)
{
    vsf_wifi_t wifi;
    init_wifi(&wifi, &g_mock_drv);
    vsf_wifi_auth_cfg_t auth_cfg;
    memset(&auth_cfg, 0, sizeof(auth_cfg));
    auth_cfg.auth_mode = WIFI_AUTH_WPA2_PSK;
    memset(auth_cfg.psk, 0x5A, 32);
    auth_cfg.psk_len = 32;
    vsf_wifi_set_auth_mode(&wifi, &auth_cfg);

    uint8_t bssid[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
    vsf_wifi_connect(&wifi, bssid, (const uint8_t *)"AP", 2, 6);
    uint8_t mgmt[64];
    uint8_t auth_body[6] = {0, 0, 2, 0, 0, 0};
    build_mgmt_frame(mgmt, 0xB, bssid, auth_body, 6);
    vsf_wifi_mlme_rx(&wifi, mgmt, 30);
    uint8_t assoc_body[6] = {0x31, 0x04, 0, 0, 1, 0};
    build_mgmt_frame(mgmt, 0x1, bssid, assoc_body, 6);
    vsf_wifi_mlme_rx(&wifi, mgmt, 30);

    uint8_t anonce[32];
    memset(anonce, 0x44, 32);
    uint8_t m1[99];
    build_eapol_m1(m1, anonce, 1);
    vsf_wifi_eapol_rx(&wifi, m1, sizeof(m1));

    uint8_t *m3_heap = (uint8_t *)malloc(99);
    uint16_t m3_len = 0;
    build_eapol_m3(&wifi, m3_heap, &m3_len, anonce, 2, 64);
    vsf_wifi_eapol_rx(&wifi, m3_heap, m3_len);
    free(m3_heap);
    CHECK(wifi.mlme_state != WIFI_MLME_KEY_INSTALL && wifi.mlme_state != WIFI_MLME_RUN);
    return 0;
}

static int test_repro_bug3_scan_stuck(void)
{
    vsf_wifi_t wifi;
    init_wifi(&wifi, &g_mock_drv_no_setch);
    uint8_t chs[1] = {1};
    vsf_err_t err = vsf_wifi_scan(&wifi, chs, 1, 50);
    CHECK(err == VSF_ERR_NOT_SUPPORT && !wifi.scanning);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-kdl-oob") == 0) {
        return test_repro_bug2_kdl_oob();
    }
    if (argc > 1 && strcmp(argv[1], "--repro-scan-stuck") == 0) {
        return test_repro_bug3_scan_stuck();
    }
    if (test_wifi_directed() != 0) {
        return 1;
    }
    printf("wifi_diff PASS (scan/mlme/4way/key_install/deauth/disconnect verified)\n");
    return 0;
}
