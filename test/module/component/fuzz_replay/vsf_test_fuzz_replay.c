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

#include "component/test/vsf_test/vsf_test_internal.h"

#if VSF_USE_TEST == ENABLED

#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define FUZZ_ITERS_PER_CASE     256u
#define FUZZ_PRNG_SEED          0xA5A55A5Au
#define FUZZ_SHELL_OUT_CAP      4096u
#define FUZZ_USB_MAX_DESC_STEPS 512u

#define FUZZ_USB_DT_DEVICE      0x01u
#define FUZZ_USB_DT_CONFIG      0x02u
#define FUZZ_USB_DT_STRING      0x03u
#define FUZZ_USB_DT_INTERFACE   0x04u
#define FUZZ_USB_DT_ENDPOINT    0x05u
#define FUZZ_USB_DT_IAD         0x0Bu
#define FUZZ_USB_DT_BOS         0x0Fu

/*============================ TYPES =========================================*/

typedef struct fuzz_shell_io_t {
    const uint8_t *in_buf;
    size_t         in_len;
    size_t         in_pos;
    char           out_buf[FUZZ_SHELL_OUT_CAP];
    size_t         out_len;
    uint32_t       overflow_count;
} fuzz_shell_io_t;

typedef struct fuzz_usb_walk_stats_t {
    bool     valid;
    uint32_t desc_count;
    uint32_t config_count;
    uint32_t interface_count;
    uint32_t endpoint_count;
    size_t   bytes_consumed;
} fuzz_usb_walk_stats_t;

/*============================ PROTOTYPES ====================================*/

static void __vsf_test_fuzz_replay_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

/*============================ DETERMINISTIC PRNG ============================*/

static uint32_t __fuzz_xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    if (x == 0u) {
        x = 0x6D2B79F5u;
    }
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static size_t __fuzz_mutate_bytes(uint32_t *rng, const uint8_t *seed, size_t seed_len, uint8_t *out, size_t out_cap)
{
    if (out_cap == 0u) {
        return 0u;
    }
    size_t len = (seed_len < out_cap) ? seed_len : out_cap;
    if ((len > 0u) && (seed != NULL)) {
        memcpy(out, seed, len);
    }

    uint32_t op = __fuzz_xorshift32(rng) % 5u;
    if ((op == 0u) && (len > 0u)) {
        /* Flip random bytes */
        uint32_t flips = 1u + (__fuzz_xorshift32(rng) % 4u);
        for (uint32_t f = 0u; f < flips; f++) {
            size_t pos = (size_t)(__fuzz_xorshift32(rng) % (uint32_t)len);
            out[pos] ^= (uint8_t)(1u + (__fuzz_xorshift32(rng) % 255u));
        }
    } else if (op == 1u) {
        /* Truncate */
        len = (len > 0u) ? (size_t)(__fuzz_xorshift32(rng) % (uint32_t)(len + 1u)) : 0u;
    } else if (op == 2u) {
        /* Extend with pseudo-random bytes */
        size_t extra = 1u + (size_t)(__fuzz_xorshift32(rng) % 64u);
        size_t target = ((len + extra) <= out_cap) ? (len + extra) : out_cap;
        while (len < target) {
            out[len++] = (uint8_t)(__fuzz_xorshift32(rng) & 0xFFu);
        }
    } else if ((op == 3u) && (len > 0u)) {
        /* Inject embedded NUL or delimiter */
        static const uint8_t delims[] = { 0x00u, '=', ',', ' ', '\t', '"', '\\', '\r', '\n', 0x7Fu };
        size_t pos = (size_t)(__fuzz_xorshift32(rng) % (uint32_t)len);
        out[pos] = delims[__fuzz_xorshift32(rng) % (uint32_t)dimof(delims)];
    } else {
        /* Splice repeat byte run */
        size_t target = 1u + (size_t)(__fuzz_xorshift32(rng) % (uint32_t)out_cap);
        uint8_t fill = (uint8_t)(__fuzz_xorshift32(rng) & 0xFFu);
        size_t start = (len > 0u) ? (size_t)(__fuzz_xorshift32(rng) % (uint32_t)len) : 0u;
        for (size_t i = start; i < target; i++) {
            out[i] = fill;
        }
        len = target;
    }

    return len;
}

/*============================ SANDBOX SHELL TARGET ==========================*/

static int __fuzz_port_write(void *target, const void *buf, uint32_t len)
{
    fuzz_shell_io_t *io = (fuzz_shell_io_t *)target;
    if ((io == NULL) || (buf == NULL) || (len == 0u)) {
        return 0;
    }
    size_t avail = (io->out_len + 1u < sizeof(io->out_buf)) ? (sizeof(io->out_buf) - 1u - io->out_len) : 0u;
    size_t copy_n = ((size_t)len < avail) ? (size_t)len : avail;
    if (copy_n > 0u) {
        memcpy(io->out_buf + io->out_len, buf, copy_n);
        io->out_len += copy_n;
        io->out_buf[io->out_len] = '\0';
    }
    return (int)len;
}

static int __fuzz_port_read_byte(void *target, uint8_t *ch_out)
{
    fuzz_shell_io_t *io = (fuzz_shell_io_t *)target;
    if ((io == NULL) || (ch_out == NULL)) {
        return -1;
    }
    if (io->in_pos >= io->in_len) {
        return -1;
    }
    *ch_out = io->in_buf[io->in_pos++];
    return 1;
}

static void __fuzz_shell_overflow_cb(vsf_test_t *engine, void *user_ptr)
{
    VSF_UNUSED_PARAM(engine);
    fuzz_shell_io_t *io = (fuzz_shell_io_t *)user_ptr;
    if (io != NULL) {
        io->overflow_count++;
    }
}

static bool __fuzz_exec_shell_blob(const uint8_t *data, size_t size, bool check_recovery)
{
    static const char recovery_seq[] = "\nvt info\n";

    fuzz_shell_io_t io;
    memset(&io, 0, sizeof(io));

    size_t recovery_len = sizeof(recovery_seq) - 1u;
    size_t total_len = size + recovery_len;
    uint8_t *stream = (uint8_t *)malloc((total_len > 0u) ? total_len : 1u);
    if (stream == NULL) {
        return false;
    }
    if ((size > 0u) && (data != NULL)) {
        memcpy(stream, data, size);
    }
    memcpy(stream + size, recovery_seq, recovery_len);

    io.in_buf = stream;
    io.in_len = total_len;
    io.in_pos = 0u;

    vsf_test_port_t port;
    memset(&port, 0, sizeof(port));
    port.target = &io;
    port.write = __fuzz_port_write;
    port.read_byte = __fuzz_port_read_byte;

    /* Initialize an isolated vsf_test_t without altering global active engine or collecting suites */
    vsf_test_t sandbox;
    memset(&sandbox, 0, sizeof(sandbox));
    sandbox.port = &port;
    vsf_test_shell_init(&sandbox.shell, &sandbox);
    vsf_test_shell_set_ext_handler(&sandbox, NULL, __fuzz_shell_overflow_cb, &io);
    sandbox.initialized = true;

    vsf_test_shell_run(&sandbox.shell);
    free(stream);

    /* Also exercise direct vsf_test_shell_exec() on an exact-sized NUL-terminated buffer */
    char *line = (char *)malloc(size + 1u);
    if (line == NULL) {
        return false;
    }
    if ((size > 0u) && (data != NULL)) {
        memcpy(line, data, size);
    }
    line[size] = '\0';
    vsf_test_shell_exec(&sandbox.shell, line);
    free(line);

    if (!check_recovery) {
        return true;
    }
    return (strstr(io.out_buf, "> ") != NULL) && (strstr(io.out_buf, "@VT INFO") != NULL);
}

/*============================ KV PARSER TARGET ==============================*/

static bool __fuzz_kv_get_str(const char *kv, const char *key, char *out_buf, size_t out_size)
{
    if ((kv == NULL) || (key == NULL) || (out_buf == NULL) || (out_size == 0u)) {
        return false;
    }
    if (!vsf_test_kv_extract(kv, key, out_buf, out_size)) {
        out_buf[0] = '\0';
        return false;
    }
    return (out_buf[0] != '\0');
}

static bool __fuzz_kv_get_i32(const char *kv, const char *key, int32_t *out_val)
{
    char buf[VSF_TEST_CFG_PARAM_BUF_SIZE];
    if ((kv == NULL) || (key == NULL) || (out_val == NULL)) {
        return false;
    }
    if (!vsf_test_kv_extract(kv, key, buf, sizeof(buf)) || (buf[0] == '\0')) {
        return false;
    }
    errno = 0;
    char *end = NULL;
    long long v = strtoll(buf, &end, 0);
    if ((errno == ERANGE) || (end == buf) || (*end != '\0') || (v < (long long)INT32_MIN) ||
        (v > (long long)INT32_MAX)) {
        return false;
    }
    *out_val = (int32_t)v;
    return true;
}

static bool __fuzz_kv_get_u32(const char *kv, const char *key, uint32_t *out_val)
{
    char buf[VSF_TEST_CFG_PARAM_BUF_SIZE];
    if ((kv == NULL) || (key == NULL) || (out_val == NULL)) {
        return false;
    }
    if (!vsf_test_kv_extract(kv, key, buf, sizeof(buf)) || (buf[0] == '\0')) {
        return false;
    }
    if (buf[0] == '-') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(buf, &end, 0);
    if ((errno == ERANGE) || (end == buf) || (*end != '\0') || (v > (unsigned long long)UINT32_MAX)) {
        return false;
    }
    *out_val = (uint32_t)v;
    return true;
}

static void __fuzz_exec_kv_blob(const uint8_t *data, size_t size)
{
    char *kv_str = (char *)malloc(size + 1u);
    if (kv_str == NULL) {
        return;
    }
    if ((size > 0u) && (data != NULL)) {
        memcpy(kv_str, data, size);
    }
    kv_str[size] = '\0';

    (void)vsf_test_kv_validate(kv_str);

    char append_buf[128];
    append_buf[0] = '\0';
    (void)vsf_test_kv_append(append_buf, sizeof(append_buf), kv_str, true);

    vsf_test_t dummy_eng;
    memset(&dummy_eng, 0, sizeof(dummy_eng));
    vsf_test_ctx_t dummy_ctx;
    memset(&dummy_ctx, 0, sizeof(dummy_ctx));
    dummy_ctx.engine = &dummy_eng;
    dummy_ctx.kv_params = kv_str;

    static const char *const probe_keys[] = { "k", "key", "count", "timeout_ms", "role", "a" };
    for (size_t i = 0u; i < dimof(probe_keys); i++) {
        const char *k = probe_keys[i];
        (void)vsf_test_param_get_ctx(&dummy_ctx, k, "default");
        (void)vsf_test_param_get_int_ctx(&dummy_ctx, k, -1L);

        char str_out[16];
        int32_t i32_out = 0;
        uint32_t u32_out = 0u;
        (void)__fuzz_kv_get_str(kv_str, k, str_out, sizeof(str_out));
        (void)__fuzz_kv_get_i32(kv_str, k, &i32_out);
        (void)__fuzz_kv_get_u32(kv_str, k, &u32_out);
    }

    free(kv_str);
}

/*============================ USB DESCRIPTOR WALKER TARGET ==================*/

static uint16_t __fuzz_read_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static fuzz_usb_walk_stats_t __fuzz_walk_usb_descriptors(const uint8_t *buf, size_t size)
{
    fuzz_usb_walk_stats_t st;
    memset(&st, 0, sizeof(st));

    if ((buf == NULL) || (size < 2u)) {
        return st;
    }

    size_t offset = 0u;
    uint32_t steps = 0u;
    bool malformed = false;

    while (offset < size) {
        if ((steps >= FUZZ_USB_MAX_DESC_STEPS) || ((size - offset) < 2u)) {
            malformed = true;
            break;
        }
        uint8_t bLength = buf[offset];
        uint8_t bType = buf[offset + 1u];

        /* Reject zero-length / sub-header infinite-loop traps and OOB lengths */
        if ((bLength < 2u) || ((size_t)bLength > (size - offset))) {
            malformed = true;
            break;
        }

        switch (bType) {
        case FUZZ_USB_DT_DEVICE:
            if (bLength < 18u) {
                malformed = true;
            }
            break;
        case FUZZ_USB_DT_CONFIG: {
            if (bLength < 9u) {
                malformed = true;
            } else {
                uint16_t wTotalLength = __fuzz_read_le16(&buf[offset + 2u]);
                if (wTotalLength < bLength) {
                    malformed = true;
                }
                st.config_count++;
            }
            break;
        }
        case FUZZ_USB_DT_INTERFACE:
            if (bLength < 9u) {
                malformed = true;
            } else {
                st.interface_count++;
            }
            break;
        case FUZZ_USB_DT_ENDPOINT:
            if (bLength < 7u) {
                malformed = true;
            } else {
                st.endpoint_count++;
            }
            break;
        case FUZZ_USB_DT_IAD:
            if (bLength < 8u) {
                malformed = true;
            }
            break;
        case FUZZ_USB_DT_BOS:
            if (bLength < 5u) {
                malformed = true;
            }
            break;
        default:
            break;
        }

        if (malformed) {
            break;
        }

        st.desc_count++;
        offset += (size_t)bLength;
        steps++;
    }

    st.bytes_consumed = offset;
    st.valid = !malformed && (offset == size) && (st.desc_count > 0u);
    return st;
}

static void __fuzz_exec_usb_desc_blob(const uint8_t *data, size_t size, fuzz_usb_walk_stats_t *out_stats)
{
    uint8_t *exact_buf = (size > 0u) ? (uint8_t *)malloc(size) : NULL;
    if ((size > 0u) && (exact_buf == NULL)) {
        return;
    }
    if ((size > 0u) && (data != NULL)) {
        memcpy(exact_buf, data, size);
    }

    fuzz_usb_walk_stats_t st = __fuzz_walk_usb_descriptors(exact_buf, size);
    if (out_stats != NULL) {
        *out_stats = st;
    }

    free(exact_buf);
}

/*============================ TEST CASES ====================================*/

static void __case_fuzz_vsf_test_shell(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "fuzz_vsf_test_shell", "iters=%u", FUZZ_ITERS_PER_CASE);

    static const uint8_t seed_empty[] = "";
    static const uint8_t seed_ws[] = "   \t  \t  ";
    static const uint8_t seed_nul[] = { 'v', 't', ' ', 'i', 'n', 'f', 'o', 0x00u, 'b', 'a', 'd', '\n' };
    static const uint8_t seed_quote[] = "vt config \"unterminated_suite k=1,k2=\"unclosed";
    static const uint8_t seed_bin[] = { 0xFFu, 0x00u, 0x01u, 0x7Fu, 0x08u, 0xFEu, 0xAAu, 0x55u, 0x1Bu, 0x0Du };
    static const uint8_t seed_help[] = "vt help\nvt list *\nvt cases *\nvt fault-check\nvt trace debug";
    static const uint8_t seed_kv_chain[] =
        "vt run s a=1 b=2 c=3 d=4 e=5 f=6 g=7 h=8 i=9 j=10 k=11 l=12 m=13 n=14 o=15 p=16 q=17 r=18";

    static const struct {
        const uint8_t *ptr;
        size_t         len;
    } seeds[] = {
        { seed_empty,    sizeof(seed_empty) - 1u },
        { seed_ws,       sizeof(seed_ws) - 1u },
        { seed_nul,      sizeof(seed_nul) },
        { seed_quote,    sizeof(seed_quote) - 1u },
        { seed_bin,      sizeof(seed_bin) },
        { seed_help,     sizeof(seed_help) - 1u },
        { seed_kv_chain, sizeof(seed_kv_chain) - 1u },
    };

    uint8_t big_overflow[1024];
    memset(big_overflow, 'A', sizeof(big_overflow));

    uint8_t mut_buf[1024];
    uint32_t rng = FUZZ_PRNG_SEED;

    for (uint32_t i = 0u; i < FUZZ_ITERS_PER_CASE; i++) {
        const uint8_t *in_ptr = NULL;
        size_t in_len = 0u;

        if (i < (uint32_t)dimof(seeds)) {
            in_ptr = seeds[i].ptr;
            in_len = seeds[i].len;
        } else if (i == (uint32_t)dimof(seeds)) {
            in_ptr = big_overflow;
            in_len = sizeof(big_overflow);
        } else {
            uint32_t s_idx = i % (uint32_t)(dimof(seeds) + 1u);
            const uint8_t *base_ptr = (s_idx < (uint32_t)dimof(seeds)) ? seeds[s_idx].ptr : big_overflow;
            size_t base_len = (s_idx < (uint32_t)dimof(seeds)) ? seeds[s_idx].len : sizeof(big_overflow);
            in_len = __fuzz_mutate_bytes(&rng, base_ptr, base_len, mut_buf, sizeof(mut_buf));
            in_ptr = mut_buf;
        }

        VSF_TEST_ASSERT_CTX(ctx, __fuzz_exec_shell_blob(in_ptr, in_len, true));
    }
}

static void __case_fuzz_vsf_test_kv_parse(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "fuzz_vsf_test_kv_parse", "iters=%u", FUZZ_ITERS_PER_CASE);

    /* Explicit deterministic assertions on critical malformed/edge KV inputs */
    {
        char str_out[8];
        int32_t i32_out = 123;
        uint32_t u32_out = 456u;

        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_str("key=", "key", str_out, sizeof(str_out)));
        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_str("=val", "val", str_out, sizeof(str_out)));
        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_u32("k=999999999999999999999", "k", &u32_out));
        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_i32("k=999999999999999999999", "k", &i32_out));
        VSF_TEST_ASSERT_CTX(ctx, __fuzz_kv_get_i32("k=-0", "k", &i32_out));
        VSF_TEST_ASSERT_EQ_CTX(ctx, i32_out, 0);
        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_u32("k=-1", "k", &u32_out));
        VSF_TEST_ASSERT_CTX(ctx, __fuzz_kv_get_u32("k=11,k=22", "k", &u32_out));
        VSF_TEST_ASSERT_EQ_CTX(ctx, u32_out, 11u);
        VSF_TEST_ASSERT_CTX(ctx, !__fuzz_kv_get_str("k=0123456789ABCDEF", "k", str_out, sizeof(str_out)));
        VSF_TEST_ASSERT_EQ_CTX(ctx, str_out[0], '\0');
    }

    static const char *const kv_seeds[] = {
        "",
        "key=",
        "=val",
        "k=999999999999999999999",
        "k=-0",
        "k=-2147483649",
        "k=4294967296",
        "k=0xFFFFFFFF",
        "k=1,k=2,k=3",
        "k=abc,count=42,role=master",
        ",,,===,,,",
        "k1=v1 k2=v2\tk3=v3",
        "k=-2147483648",
        "k=00000000000000000000000000000000000000000000000000000000000000001",
    };

    uint8_t mut_buf[512];
    uint32_t rng = FUZZ_PRNG_SEED ^ 0x13572468u;

    for (uint32_t i = 0u; i < FUZZ_ITERS_PER_CASE; i++) {
        if (i < (uint32_t)dimof(kv_seeds)) {
            __fuzz_exec_kv_blob((const uint8_t *)kv_seeds[i], strlen(kv_seeds[i]));
        } else {
            const char *base = kv_seeds[i % (uint32_t)dimof(kv_seeds)];
            size_t len = __fuzz_mutate_bytes(&rng, (const uint8_t *)base, strlen(base), mut_buf, sizeof(mut_buf));
            __fuzz_exec_kv_blob(mut_buf, len);
        }
    }
}

static void __case_fuzz_usb_desc_walker(vsf_test_ctx_t *ctx)
{
    VSF_TEST_STEP_CTX(ctx, "fuzz_usb_desc_walker", "iters=%u", FUZZ_ITERS_PER_CASE);

    /* 1. bLength = 0 infinite-loop trap */
    static const uint8_t trap_zero_len[] = { 0x00u, 0x04u, 0x00u, 0x00u, 0x01u, 0x03u, 0x00u, 0x00u };
    /* 2. bLength = 1 short header */
    static const uint8_t trap_short_hdr[] = { 0x01u, 0x05u, 0x81u, 0x03u, 0x40u, 0x00u, 0x01u };
    /* 3. bLength > remaining */
    static const uint8_t trap_oob_len[] = {
        0x09u, 0x02u, 0x20u, 0x00u, 0x01u, 0x01u, 0x00u, 0x80u, 0x32u,
        0x40u, 0x04u, 0x00u, 0x00u, 0x01u, 0x03u, 0x00u, 0x00u, 0x00u,
    };
    /* 4. Truncated config descriptor (bLength = 4 < 9) */
    static const uint8_t trap_trunc_cfg[] = { 0x04u, 0x02u, 0x09u, 0x00u };
    /* 5. Truncated interface descriptor (bLength = 5 < 9) */
    static const uint8_t trap_trunc_ifc[] = {
        0x09u, 0x02u, 0x0Eu, 0x00u, 0x01u, 0x01u, 0x00u, 0x80u, 0x32u,
        0x05u, 0x04u, 0x00u, 0x00u, 0x01u,
    };
    /* 6. Truncated endpoint descriptor (bLength = 4 < 7) */
    static const uint8_t trap_trunc_ep[] = {
        0x09u, 0x02u, 0x16u, 0x00u, 0x01u, 0x01u, 0x00u, 0x80u, 0x32u,
        0x09u, 0x04u, 0x00u, 0x00u, 0x01u, 0x03u, 0x00u, 0x00u, 0x00u,
        0x04u, 0x05u, 0x81u, 0x03u,
    };
    /* 7. Valid Config + Interface + 2 Endpoints */
    static const uint8_t valid_cfg[] = {
        0x09u, 0x02u, 0x20u, 0x00u, 0x01u, 0x01u, 0x00u, 0x80u, 0x32u,
        0x09u, 0x04u, 0x00u, 0x00u, 0x02u, 0x08u, 0x06u, 0x50u, 0x00u,
        0x07u, 0x05u, 0x81u, 0x02u, 0x40u, 0x00u, 0x00u,
        0x07u, 0x05u, 0x02u, 0x02u, 0x40u, 0x00u, 0x00u,
    };

    fuzz_usb_walk_stats_t st;
    __fuzz_exec_usb_desc_blob(trap_zero_len, sizeof(trap_zero_len), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.bytes_consumed, 0u);

    __fuzz_exec_usb_desc_blob(trap_short_hdr, sizeof(trap_short_hdr), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);

    __fuzz_exec_usb_desc_blob(trap_oob_len, sizeof(trap_oob_len), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.bytes_consumed, 9u);

    __fuzz_exec_usb_desc_blob(trap_trunc_cfg, sizeof(trap_trunc_cfg), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);

    __fuzz_exec_usb_desc_blob(trap_trunc_ifc, sizeof(trap_trunc_ifc), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);

    __fuzz_exec_usb_desc_blob(trap_trunc_ep, sizeof(trap_trunc_ep), &st);
    VSF_TEST_ASSERT_CTX(ctx, !st.valid);

    __fuzz_exec_usb_desc_blob(valid_cfg, sizeof(valid_cfg), &st);
    VSF_TEST_ASSERT_CTX(ctx, st.valid);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.config_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.interface_count, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.endpoint_count, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, st.bytes_consumed, sizeof(valid_cfg));

    static const struct {
        const uint8_t *ptr;
        size_t         len;
    } seeds[] = {
        { trap_zero_len,  sizeof(trap_zero_len) },
        { trap_short_hdr, sizeof(trap_short_hdr) },
        { trap_oob_len,   sizeof(trap_oob_len) },
        { trap_trunc_cfg, sizeof(trap_trunc_cfg) },
        { trap_trunc_ifc, sizeof(trap_trunc_ifc) },
        { trap_trunc_ep,  sizeof(trap_trunc_ep) },
        { valid_cfg,      sizeof(valid_cfg) },
    };

    uint8_t mut_buf[256];
    uint32_t rng = FUZZ_PRNG_SEED ^ 0xCAFEBABEu;

    for (uint32_t i = 0u; i < FUZZ_ITERS_PER_CASE; i++) {
        const uint8_t *in_ptr = NULL;
        size_t in_len = 0u;
        if (i < (uint32_t)dimof(seeds)) {
            in_ptr = seeds[i].ptr;
            in_len = seeds[i].len;
        } else {
            uint32_t s_idx = i % (uint32_t)dimof(seeds);
            in_len = __fuzz_mutate_bytes(&rng, seeds[s_idx].ptr, seeds[s_idx].len, mut_buf, sizeof(mut_buf));
            in_ptr = mut_buf;
        }
        __fuzz_exec_usb_desc_blob(in_ptr, in_len, &st);
        VSF_TEST_ASSERT_CTX(ctx, st.bytes_consumed <= in_len);
    }
}

static void __vsf_test_fuzz_replay_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    vsf_test_perf_t perf;
    vsf_test_perf_init(&perf, 0u);
    uint64_t c0 = vsf_test_perf_cycles(&perf);

    switch (case_idx) {
    case 0u:
        __case_fuzz_vsf_test_shell(ctx);
        break;
    case 1u:
        __case_fuzz_vsf_test_kv_parse(ctx);
        break;
    case 2u:
        __case_fuzz_usb_desc_walker(ctx);
        break;
    default:
        VSF_TEST_SKIP_CTX(ctx, "invalid_case");
        return;
    }

    uint64_t c1 = vsf_test_perf_cycles(&perf);
    uint64_t elapsed_cycles = vsf_test_perf_elapsed_cycles(c0, c1);
    VSF_TEST_METRIC_CTX(ctx, "fuzz_replay_cycles", "%llu", (unsigned long long)elapsed_cycles);
}

/*============================ LIBFUZZER ENTRYPOINT ==========================*/

#ifdef VSF_FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if ((data == NULL) || (size == 0u)) {
        return 0;
    }
    uint8_t selector = data[0] % 3u;
    const uint8_t *payload = data + 1u;
    size_t payload_size = size - 1u;

    switch (selector) {
    case 0u:
        (void)__fuzz_exec_shell_blob(payload, payload_size, false);
        break;
    case 1u:
        __fuzz_exec_kv_blob(payload, payload_size);
        break;
    default:
        __fuzz_exec_usb_desc_blob(payload, payload_size, NULL);
        break;
    }
    return 0;
}
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_fuzz_replay = {
    .name          = "fuzz.replay.parsers",
    .tags          = "component,fuzz,replay,parsers",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 3u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __vsf_test_fuzz_replay_run,
    .teardown      = NULL,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_fuzz_replay);

#endif /* VSF_USE_TEST == ENABLED */
