#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_NETDRV_CLASS_INHERIT_NETIF__
#define __VSF_NETDRV_CLASS_INHERIT_NETLINK__
#define __VSF_SOCKET_CLASS_INHERIT__
#include "component/tcpip/vsf_tcpip.h"

static jmp_buf g_assert_jmp;
static bool g_expect_assert = false;
static int g_assert_hits = 0;

void tcpip_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_expect_assert) {
        g_assert_hits++;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

static bool g_stub_stack_owner = true;
static vsf_eda_t g_stub_eda;

vsf_eda_t * vsf_eda_get_cur(void)
{
    return &g_stub_eda;
}

bool vsf_eda_is_stack_owner(vsf_eda_t *eda)
{
    (void)eda;
    return g_stub_stack_owner;
}

#define MAX_BUFS 8

typedef struct {
    bool allocated;
    uint32_t len;
    uint8_t data[256];
    int32_t header_offset;
} test_netbuf_t;

typedef struct {
    test_netbuf_t bufs[MAX_BUFS];
    int live_bufs;
    int alloc_calls;
    int free_calls;
    int on_connect_calls;
    int on_disconnect_calls;
    int on_netbuf_outputted_calls;
    int on_netlink_outputted_calls;
    int on_inputted_calls;
    vsf_err_t next_connect_err;
    vsf_err_t last_netlink_err;
    uint32_t last_input_size;
} test_adapter_t;

typedef struct {
    int init_calls;
    int fini_calls;
    int output_calls;
    vsf_err_t next_init_err;
    vsf_err_t next_output_err;
    bool slot_busy;
    void *inflight_buf;
    uint8_t slot_token;
} test_netlink_t;

static test_adapter_t g_adapter;
static test_netlink_t g_netlink;
static int g_pnp_prepare_calls = 0;
static int g_pnp_connected_calls = 0;
static int g_pnp_disconnect_calls = 0;

static vsf_err_t adapter_on_connect(void *netif)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->on_connect_calls++;
    return a->next_connect_err;
}

static void adapter_on_disconnect(void *netif)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->on_disconnect_calls++;
}

static void * adapter_alloc_buf(void *netif, uint_fast32_t len)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->alloc_calls++;
    for (int i = 0; i < MAX_BUFS; i++) {
        if (!a->bufs[i].allocated) {
            a->bufs[i].allocated = true;
            a->bufs[i].len = (uint32_t)len;
            a->bufs[i].header_offset = 0;
            a->live_bufs++;
            return &a->bufs[i];
        }
    }
    return NULL;
}

static void adapter_free_buf(void *netbuf)
{
    test_netbuf_t *b = (test_netbuf_t *)netbuf;
    if (!b || !b->allocated) {
        fprintf(stderr, "DOUBLE FREE OR INVALID FREE detected\n");
        abort();
    }
    b->allocated = false;
    g_adapter.live_bufs--;
    g_adapter.free_calls++;
}

static void adapter_on_netbuf_outputted(void *netif, void *netbuf)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->on_netbuf_outputted_calls++;
    adapter_free_buf(netbuf);
}

static void adapter_on_netlink_outputted(void *netif, vsf_err_t err)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->on_netlink_outputted_calls++;
    a->last_netlink_err = err;
}

static void adapter_on_inputted(void *netif, void *netbuf, uint_fast32_t size)
{
    test_adapter_t *a = (test_adapter_t *)netif;
    a->on_inputted_calls++;
    a->last_input_size = (uint32_t)size;
    adapter_free_buf(netbuf);
}

static void * adapter_read_buf(void *netbuf, vsf_mem_t *mem)
{
    test_netbuf_t *b = (test_netbuf_t *)netbuf;
    mem->buffer = b->data;
    mem->size = b->len;
    return NULL;
}

static uint8_t * adapter_header(void *netbuf, int32_t len)
{
    test_netbuf_t *b = (test_netbuf_t *)netbuf;
    b->header_offset += len;
    return b->data;
}

static vk_netdrv_feature_t adapter_feature(void)
{
    return VSF_NETDRV_FEATURE_THREAD;
}

static const vk_netdrv_adapter_op_t g_adapter_op = {
    .on_connect = adapter_on_connect,
    .on_disconnect = adapter_on_disconnect,
    .on_netbuf_outputted = adapter_on_netbuf_outputted,
    .on_netlink_outputted = adapter_on_netlink_outputted,
    .on_inputted = adapter_on_inputted,
    .alloc_buf = adapter_alloc_buf,
    .free_buf = adapter_free_buf,
    .read_buf = adapter_read_buf,
    .header = adapter_header,
    .feature = adapter_feature,
};

static vsf_err_t netlink_init(vk_netdrv_t *netdrv)
{
    (void)netdrv;
    g_netlink.init_calls++;
    return g_netlink.next_init_err;
}

static vsf_err_t netlink_fini(vk_netdrv_t *netdrv)
{
    (void)netdrv;
    g_netlink.fini_calls++;
    return VSF_ERR_NONE;
}

static void * netlink_can_output(vk_netdrv_t *netdrv)
{
    (void)netdrv;
    return g_netlink.slot_busy ? NULL : &g_netlink.slot_token;
}

static vsf_err_t netlink_output(vk_netdrv_t *netdrv, void *slot, void *netbuf)
{
    (void)netdrv;
    (void)slot;
    g_netlink.output_calls++;
    if (g_netlink.next_output_err != VSF_ERR_NONE) {
        return g_netlink.next_output_err;
    }
    g_netlink.slot_busy = true;
    g_netlink.inflight_buf = netbuf;
    return VSF_ERR_NONE;
}

static const vk_netlink_op_t g_netlink_op = {
    .init = netlink_init,
    .fini = netlink_fini,
    .can_output = netlink_can_output,
    .output = netlink_output,
};

void vsf_pnp_on_netdrv_prepare(vk_netdrv_t *netdrv)
{
    g_pnp_prepare_calls++;
    netdrv->adapter.netif = &g_adapter;
    netdrv->adapter.op = &g_adapter_op;
}

void vsf_pnp_on_netdrv_connected(vk_netdrv_t *netdrv)
{
    (void)netdrv;
    g_pnp_connected_calls++;
}

void vsf_pnp_on_netdrv_disconnect(vk_netdrv_t *netdrv)
{
    (void)netdrv;
    g_pnp_disconnect_calls++;
}

typedef struct {
    vk_socket_t base;
    int state;
    int proto;
    int op_count;
    bool last_remote_nonnull;
} mock_socket_t;

static int g_dns_calls = 0;

static vsf_err_t mock_sock_open(vk_socket_t *s, int family, int protocol)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)family;
    if (ms->state != 0) {
        return VSF_ERR_FAIL;
    }
    ms->state = 1;
    ms->proto = protocol;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_close(vk_socket_t *s)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    if (ms->state == 0) {
        return VSF_ERR_FAIL;
    }
    ms->state = 0;
    ms->proto = 0;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_bind(vk_socket_t *s, const vk_socket_addr_t *addr)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)addr;
    if (ms->state != 1) {
        return VSF_ERR_FAIL;
    }
    ms->state = 2;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_listen(vk_socket_t *s, int backlog)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)backlog;
    if (ms->state != 2 || ms->proto != VSF_SOCKET_IPPROTO_TCP) {
        return VSF_ERR_FAIL;
    }
    ms->state = 3;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_connect(vk_socket_t *s, const vk_socket_addr_t *remote)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)remote;
    if ((ms->state != 1 && ms->state != 2) || ms->proto != VSF_SOCKET_IPPROTO_TCP) {
        return VSF_ERR_FAIL;
    }
    ms->state = 4;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_accept(vk_socket_t *s, vk_socket_addr_t *remote)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)remote;
    if (ms->state != 3 || ms->proto != VSF_SOCKET_IPPROTO_TCP) {
        return VSF_ERR_FAIL;
    }
    ms->state = 4;
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_send(vk_socket_t *s, const void *buf, size_t len, int flags,
                                const vk_socket_addr_t *remote)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)buf;
    (void)len;
    (void)flags;
    ms->last_remote_nonnull = (remote != NULL);
    if (ms->proto == VSF_SOCKET_IPPROTO_TCP && ms->state != 4) {
        return VSF_ERR_FAIL;
    }
    if (ms->proto == VSF_SOCKET_IPPROTO_UDP && ms->state != 1 && ms->state != 2) {
        return VSF_ERR_FAIL;
    }
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sock_recv(vk_socket_t *s, void *buf, size_t len, int flags,
                                const vk_socket_addr_t *remote)
{
    mock_socket_t *ms = (mock_socket_t *)s;
    (void)buf;
    (void)len;
    (void)flags;
    ms->last_remote_nonnull = (remote != NULL);
    if (ms->proto == VSF_SOCKET_IPPROTO_TCP && ms->state != 4) {
        return VSF_ERR_FAIL;
    }
    if (ms->proto == VSF_SOCKET_IPPROTO_UDP && ms->state != 1 && ms->state != 2) {
        return VSF_ERR_FAIL;
    }
    ms->op_count++;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_dns_gethostbyname(const char *name, vk_netdrv_addr_t *addr)
{
    (void)name;
    g_dns_calls++;
    addr->size = 4;
    addr->addr32 = 0x7f000001U;
    return VSF_ERR_NONE;
}

static vk_socket_op_t g_sock_op_peda = {
    .feature = VSF_SOCKET_PEDA,
    .socket = mock_sock_open,
    .close = mock_sock_close,
    .bind = mock_sock_bind,
    .listen = mock_sock_listen,
    .connect = mock_sock_connect,
    .accept = mock_sock_accept,
    .send = mock_sock_send,
    .recv = mock_sock_recv,
    .protocols.dns.gethostbyname = mock_dns_gethostbyname,
};

static vk_socket_op_t g_sock_op_thread = {
    .feature = VSF_SOCKET_THREAD,
    .socket = mock_sock_open,
    .close = mock_sock_close,
    .bind = mock_sock_bind,
    .listen = mock_sock_listen,
    .connect = mock_sock_connect,
    .accept = mock_sock_accept,
    .send = mock_sock_send,
    .recv = mock_sock_recv,
    .protocols.dns.gethostbyname = mock_dns_gethostbyname,
};

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static uint32_t g_rng = 0x13579bdfU;
static uint32_t next_rand(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

static int test_netdrv_directed(void)
{
    memset(&g_adapter, 0, sizeof(g_adapter));
    memset(&g_netlink, 0, sizeof(g_netlink));
    g_pnp_prepare_calls = 0;
    g_pnp_connected_calls = 0;
    g_pnp_disconnect_calls = 0;

    vk_netdrv_t netdrv;
    memset(&netdrv, 0, sizeof(netdrv));
    netdrv.mac_header_size = TCPIP_ETH_HEADSIZE;
    netdrv.mtu = 1500;

    vk_netdrv_set_netlink_op(&netdrv, &g_netlink_op, &g_netlink);
    vk_netdrv_prepare(&netdrv);
    CHECK(g_pnp_prepare_calls == 1);
    CHECK(vk_netdrv_get_netif(&netdrv) == &g_adapter);
    CHECK(vk_netdrv_feature(&netdrv) == VSF_NETDRV_FEATURE_THREAD);

    g_netlink.next_init_err = VSF_ERR_FAIL;
    CHECK(vk_netdrv_init(&netdrv) == VSF_ERR_FAIL);
    g_netlink.next_init_err = VSF_ERR_NONE;
    CHECK(vk_netdrv_init(&netdrv) == VSF_ERR_NONE);

    CHECK(vk_netdrv_alloc_buf(&netdrv) == NULL);
    CHECK(g_adapter.live_bufs == 0);

    g_adapter.next_connect_err = VSF_ERR_FAIL;
    CHECK(vk_netdrv_connect(&netdrv) == VSF_ERR_FAIL);
    CHECK(!vk_netdrv_is_connected(&netdrv));
    CHECK(g_pnp_connected_calls == 0);

    g_adapter.next_connect_err = VSF_ERR_NONE;
    CHECK(vk_netdrv_connect(&netdrv) == VSF_ERR_NONE);
    CHECK(vk_netdrv_is_connected(&netdrv));
    CHECK(g_pnp_connected_calls == 1);
    CHECK(vk_netdrv_connect(&netdrv) == VSF_ERR_NONE);
    CHECK(g_adapter.on_connect_calls == 2);
    CHECK(g_pnp_connected_calls == 1);

    void *b1 = vk_netdrv_alloc_buf(&netdrv);
    CHECK(b1 != NULL);
    CHECK(((test_netbuf_t *)b1)->len == 1514U);
    vsf_mem_t mem;
    CHECK(vk_netdrv_read_buf(&netdrv, b1, &mem) == NULL);
    CHECK(mem.size == 1514U);
    CHECK(vk_netdrv_header(&netdrv, b1, 14) != NULL);

    void *slot = vk_netdrv_can_output(&netdrv);
    CHECK(slot != NULL);
    CHECK(vk_netdrv_output(&netdrv, slot, b1) == VSF_ERR_NONE);
    CHECK(g_netlink.slot_busy);
    CHECK(vk_netdrv_can_output(&netdrv) == NULL);

    vk_netdrv_disconnect(&netdrv);
    CHECK(!vk_netdrv_is_connected(&netdrv));
    CHECK(g_pnp_disconnect_calls == 1);
    CHECK(g_adapter.on_disconnect_calls == 1);
    vk_netdrv_disconnect(&netdrv);
    CHECK(g_adapter.on_disconnect_calls == 1);

    void *inflight = g_netlink.inflight_buf;
    g_netlink.slot_busy = false;
    g_netlink.inflight_buf = NULL;
    int prev_free = g_adapter.free_calls;
    int prev_out_cb = g_adapter.on_netbuf_outputted_calls;
    vk_netdrv_on_outputted(&netdrv, inflight, VSF_ERR_NONE);
    CHECK(g_adapter.free_calls == prev_free + 1);
    CHECK(g_adapter.on_netbuf_outputted_calls == prev_out_cb);
    CHECK(g_adapter.live_bufs == 0);

    CHECK(vk_netdrv_connect(&netdrv) == VSF_ERR_NONE);
    void *b2 = vk_netdrv_alloc_buf(&netdrv);
    CHECK(b2 != NULL);
    g_netlink.next_output_err = VSF_ERR_FAIL;
    slot = vk_netdrv_can_output(&netdrv);
    CHECK(vk_netdrv_output(&netdrv, slot, b2) == VSF_ERR_FAIL);
    CHECK(g_adapter.live_bufs == 0);
    CHECK(g_adapter.last_netlink_err == VSF_ERR_FAIL);
    g_netlink.next_output_err = VSF_ERR_NONE;

    void *b3 = vk_netdrv_alloc_buf(&netdrv);
    CHECK(b3 != NULL);
    vk_netdrv_disconnect(&netdrv);
    slot = vk_netdrv_can_output(&netdrv);
    CHECK(vk_netdrv_output(&netdrv, slot, b3) == VSF_ERR_FAIL);
    CHECK(g_adapter.live_bufs == 0);

    CHECK(vk_netdrv_connect(&netdrv) == VSF_ERR_NONE);
    void *r1 = vk_netdrv_alloc_buf(&netdrv);
    void *r2 = vk_netdrv_alloc_buf(&netdrv);
    void *r3 = vk_netdrv_alloc_buf(&netdrv);
    CHECK(r1 && r2 && r3);
    int prev_in = g_adapter.on_inputted_calls;
    vk_netdrv_on_inputted(&netdrv, r1, 0);
    CHECK(g_adapter.on_inputted_calls == prev_in);
    vk_netdrv_on_inputted(&netdrv, r2, -5);
    CHECK(g_adapter.on_inputted_calls == prev_in);
    vk_netdrv_on_inputted(&netdrv, r3, 64);
    CHECK(g_adapter.on_inputted_calls == prev_in + 1);
    CHECK(g_adapter.last_input_size == 64U);
    CHECK(g_adapter.live_bufs == 0);

    vk_netdrv_disconnect(&netdrv);
    CHECK(vk_netdrv_fini(&netdrv) == VSF_ERR_NONE);
    return 0;
}

static int test_socket_directed(void)
{
    mock_socket_t s;
    memset(&s, 0, sizeof(s));
    s.base.op = &g_sock_op_peda;

    vk_socket_addr_t addr;
    memset(&addr, 0, sizeof(addr));
    addr.port = 8080;

    uint8_t buf[16] = {0};
    CHECK(vk_socket_open(&s.base, VSF_SOCKET_AF_INET, VSF_SOCKET_IPPROTO_TCP) == VSF_ERR_NONE);
    CHECK(vk_socket_bind(&s.base, &addr) == VSF_ERR_NONE);
    CHECK(vk_socket_listen(&s.base, 4) == VSF_ERR_NONE);
    CHECK(vk_socket_accept(&s.base, &addr) == VSF_ERR_NONE);
    CHECK(vk_socket_send(&s.base, buf, sizeof(buf), 0) == VSF_ERR_NONE);
    CHECK(!s.last_remote_nonnull);
    CHECK(vk_socket_recv(&s.base, buf, sizeof(buf), 0) == VSF_ERR_NONE);
    CHECK(!s.last_remote_nonnull);
    CHECK(vk_socket_close(&s.base) == VSF_ERR_NONE);

    CHECK(vk_socket_open(&s.base, VSF_SOCKET_AF_INET, VSF_SOCKET_IPPROTO_UDP) == VSF_ERR_NONE);
    CHECK(vk_socket_sendto(&s.base, buf, sizeof(buf), 0, &addr) == VSF_ERR_NONE);
    CHECK(s.last_remote_nonnull);
    CHECK(vk_socket_recvfrom(&s.base, buf, sizeof(buf), 0, &addr) == VSF_ERR_NONE);
    CHECK(s.last_remote_nonnull);
    CHECK(vk_socket_close(&s.base) == VSF_ERR_NONE);

    vk_socket_set_default_op(&g_sock_op_peda);
    vk_netdrv_addr_t dns_addr;
    memset(&dns_addr, 0, sizeof(dns_addr));
    CHECK(vk_dns_gethostbyname("localhost", &dns_addr) == VSF_ERR_NONE);
    CHECK(g_dns_calls == 1);
    CHECK(dns_addr.addr32 == 0x7f000001U);

    s.base.op = &g_sock_op_thread;
    g_stub_stack_owner = false;
    g_expect_assert = true;
    int prev_hits = g_assert_hits;
    if (setjmp(g_assert_jmp) == 0) {
        (void)vk_socket_open(&s.base, VSF_SOCKET_AF_INET, VSF_SOCKET_IPPROTO_TCP);
        g_expect_assert = false;
        CHECK(0);
    }
    g_expect_assert = false;
    CHECK(g_assert_hits == prev_hits + 1);

    g_stub_stack_owner = true;
    CHECK(vk_socket_open(&s.base, VSF_SOCKET_AF_INET, VSF_SOCKET_IPPROTO_TCP) == VSF_ERR_NONE);
    CHECK(vk_socket_connect(&s.base, &addr) == VSF_ERR_NONE);
    CHECK(vk_socket_close(&s.base) == VSF_ERR_NONE);
    return 0;
}

static int test_netdrv_random_diff(void)
{
    memset(&g_adapter, 0, sizeof(g_adapter));
    memset(&g_netlink, 0, sizeof(g_netlink));

    vk_netdrv_t netdrv;
    memset(&netdrv, 0, sizeof(netdrv));
    netdrv.mac_header_size = 14;
    netdrv.mtu = 128;

    vk_netdrv_set_netlink_op(&netdrv, &g_netlink_op, &g_netlink);
    vk_netdrv_prepare(&netdrv);
    CHECK(vk_netdrv_init(&netdrv) == VSF_ERR_NONE);

    bool oracle_up = false;
    void *rx_hold = NULL;
    int oracle_live = 0;

    for (int step = 0; step < 3000; step++) {
        uint32_t op = next_rand() % 7;
        switch (op) {
        case 0: {
            bool fail = (next_rand() % 4) == 0;
            g_adapter.next_connect_err = fail ? VSF_ERR_FAIL : VSF_ERR_NONE;
            vsf_err_t err = vk_netdrv_connect(&netdrv);
            if (oracle_up) {
                CHECK(err == VSF_ERR_NONE);
            } else if (fail) {
                CHECK(err == VSF_ERR_FAIL);
            } else {
                CHECK(err == VSF_ERR_NONE);
                oracle_up = true;
            }
            break;
        }
        case 1:
            vk_netdrv_disconnect(&netdrv);
            oracle_up = false;
            break;
        case 2:
            if (!rx_hold) {
                void *b = vk_netdrv_alloc_buf(&netdrv);
                if (oracle_up) {
                    CHECK(b != NULL);
                    rx_hold = b;
                    oracle_live++;
                } else {
                    CHECK(b == NULL);
                }
            }
            break;
        case 3:
            if (rx_hold) {
                int_fast32_t sz = (int_fast32_t)(next_rand() % 5) - 1;
                int prev_in = g_adapter.on_inputted_calls;
                vk_netdrv_on_inputted(&netdrv, rx_hold, sz);
                rx_hold = NULL;
                oracle_live--;
                if (sz > 0 && oracle_up) {
                    CHECK(g_adapter.on_inputted_calls == prev_in + 1);
                } else {
                    CHECK(g_adapter.on_inputted_calls == prev_in);
                }
            }
            break;
        case 4:
            if (!g_netlink.slot_busy) {
                void *b = vk_netdrv_alloc_buf(&netdrv);
                if (oracle_up) {
                    CHECK(b != NULL);
                    oracle_live++;
                    bool sync_err = (next_rand() % 3) == 0;
                    g_netlink.next_output_err = sync_err ? VSF_ERR_FAIL : VSF_ERR_NONE;
                    void *slot = vk_netdrv_can_output(&netdrv);
                    CHECK(slot != NULL);
                    vsf_err_t err = vk_netdrv_output(&netdrv, slot, b);
                    if (sync_err) {
                        CHECK(err == VSF_ERR_FAIL);
                        oracle_live--;
                    } else {
                        CHECK(err == VSF_ERR_NONE);
                        CHECK(g_netlink.slot_busy);
                    }
                    g_netlink.next_output_err = VSF_ERR_NONE;
                } else {
                    CHECK(b == NULL);
                }
            }
            break;
        case 5:
            if (g_netlink.slot_busy) {
                void *inflight = g_netlink.inflight_buf;
                g_netlink.slot_busy = false;
                g_netlink.inflight_buf = NULL;
                vk_netdrv_on_outputted(&netdrv, inflight, VSF_ERR_NONE);
                oracle_live--;
            }
            break;
        default:
            break;
        }
        CHECK(vk_netdrv_is_connected(&netdrv) == oracle_up);
        CHECK(g_adapter.live_bufs == oracle_live);
    }

    if (rx_hold) {
        vk_netdrv_on_inputted(&netdrv, rx_hold, 0);
        rx_hold = NULL;
        oracle_live--;
    }
    if (g_netlink.slot_busy) {
        void *inflight = g_netlink.inflight_buf;
        g_netlink.slot_busy = false;
        g_netlink.inflight_buf = NULL;
        vk_netdrv_on_outputted(&netdrv, inflight, VSF_ERR_NONE);
        oracle_live--;
    }
    vk_netdrv_disconnect(&netdrv);
    CHECK(vk_netdrv_fini(&netdrv) == VSF_ERR_NONE);
    CHECK(g_adapter.live_bufs == 0 && oracle_live == 0);
    return 0;
}

int main(void)
{
    if (test_netdrv_directed() != 0) {
        return 1;
    }
    if (test_socket_directed() != 0) {
        return 1;
    }
    if (test_netdrv_random_diff() != 0) {
        return 1;
    }
    printf("tcpip_diff PASS (directed + 3000 random steps, 0 leaks, 0 double-frees)\n");
    return 0;
}
