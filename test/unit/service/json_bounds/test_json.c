#include "service/json/vsf_json.h"
#include "component/test/vsf_test/vsf_test.h"

#include <string.h>

typedef struct json_rec_buf_t {
    char buf[256];
    int len;
    int calls;
    int max_arg_len;
} json_rec_buf_t;

static int __rec_write_str(void *param, char *str, int len)
{
    json_rec_buf_t *rec = (json_rec_buf_t *)param;
    rec->calls++;
    if (len > rec->max_arg_len) {
        rec->max_arg_len = len;
    }
    if ((len < 0) || ((size_t)(rec->len + len) >= sizeof(rec->buf))) {
        return -1;
    }
    memcpy(rec->buf + rec->len, str, (size_t)len);
    rec->len += len;
    rec->buf[rec->len] = '\0';
    return len;
}

static void __test_json_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0: {
        char out[64];
        /* Escaped quotes inside string must not stop parsing prematurely */
        int n = vsf_json_get_string("\"hello \\\"world\\\" \\\\ \\\"end\\\"\"", out, sizeof(out));
        VSF_TEST_ASSERT_EQ_CTX(ctx, n, 22);
        VSF_TEST_ASSERT_EQ_CTX(ctx, strcmp(out, "hello \"world\" \\ \"end\""), 0);

        /* Unterminated string / escape must return -1 without reading past NUL */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_get_string("\"unterminated", out, sizeof(out)), -1);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_get_string("\"trailing\\", out, sizeof(out)), -1);

        /* Output buffer overflow triggers assert + error */
        char tiny[4];
        VSF_TEST_EXPECT_ASSERT_CTX(ctx, { (void)vsf_json_get_string("\"abcd\"", tiny, sizeof(tiny)); });
        break;
    }
    case 1: {
        vsf_json_enumerator_t e;

        /* Truncated input without delimiter must return NULL on 2nd call (no infinite loop) */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_enumerate_start(&e, "{\"a\":1"), VSF_JSON_TYPE_OBJECT);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) != NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) == NULL);

        /* Truncated after comma must return NULL (no NULL deref at exit) */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_enumerate_start(&e, "{\"a\":1,   "), VSF_JSON_TYPE_OBJECT);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) != NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) == NULL);

        /* Trailing backslash inside string must return NULL (no step past NUL) */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_enumerate_start(&e, "{\"a\":\"x\\"), VSF_JSON_TYPE_OBJECT);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) != NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) == NULL);

        /* Truncated nested object after closing brace */
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_enumerate_start(&e, "{\"a\":{\"b\":1}"), VSF_JSON_TYPE_OBJECT);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) != NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) == NULL);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_enumerate_start(&e, "{\"a\":{\"b\":1},   "), VSF_JSON_TYPE_OBJECT);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) != NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_enumerate_next(&e) == NULL);
        break;
    }
    case 2: {
        /* Malformed object without colon or missing value after colon */
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_get("{\"k\"", "k") == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_get("{\"k\"   ", "k") == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_get("{\"k\":   ", "k") == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_json_get("{\"k\":   ", "k/sub") == NULL);

        /* Valid nested lookup */
        const char *val = vsf_json_get("{\"a\":{\"b\":\"ok\"}}", "a/b");
        VSF_TEST_ASSERT_CTX(ctx, val != NULL);
        char buf[16];
        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_get_string(val, buf, sizeof(buf)), 3);
        VSF_TEST_ASSERT_EQ_CTX(ctx, strcmp(buf, "ok"), 0);
        break;
    }
    case 3: {
        json_rec_buf_t rec;
        memset(&rec, 0, sizeof(rec));
        vsf_json_constructor_t c;
        vsf_json_constructor_init(&c, &rec, __rec_write_str);

        VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_json_set_integer(&c, "i", 42), 0);
        VSF_TEST_ASSERT_CTX(ctx, c.result);
        VSF_TEST_ASSERT_EQ_CTX(ctx, strcmp(rec.buf, "\"i\":42"), 0);

        /* 1e100 under %f overflows the 64-byte stack buffer in vsf_json_set_double; must fail without passing len >= 64 */
        int calls_before = rec.calls;
        int ret = vsf_json_set_double(&c, "big", 1e100);
        VSF_TEST_ASSERT_CTX(ctx, ret < 0);
        VSF_TEST_ASSERT_CTX(ctx, !c.result);
        VSF_TEST_ASSERT_CTX(ctx, rec.max_arg_len < 64);
        /* Only key prefix writes may have happened, never the oversized number */
        VSF_TEST_ASSERT_CTX(ctx, rec.calls >= calls_before);
        break;
    }
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_json = {
    .name          = "service.unit.json",
    .tags          = "unit,service,json",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_json_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_json);
