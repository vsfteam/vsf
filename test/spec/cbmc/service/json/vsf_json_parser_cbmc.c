/* @cbmc-json {"sources": ["source/service/json/vsf_json.c"], "flags": ["-DVSF_CBMC_USE_JSON=1"], "unwind": 6, "cfg": "core"} */
/* Direct-link CBMC proof for real VSF service/json/vsf_json.c:
 * verifies symbolic untrusted inputs on vsf_json_get_string,
 * vsf_json_enumerate_next, vsf_json_get, and symbolic snprintf truncation
 * on vsf_json_set_integer / vsf_json_set_double. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "service/json/vsf_json.h"

static bool __json_assert_hit = false;
static int __stub_snprintf_ret = 0;
static bool __stub_snprintf_nondet = false;

void __vsf_cbmc_json_assert_fail(void)
{
    __json_assert_hit = true;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static int __nondet_i32(void)
{
    int v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __fill_nondet_cstr(char *buf, size_t cap)
{
    __CPROVER_havoc_object(buf);
    buf[cap - 1u] = '\0';
}

/* Deterministic strtoul model for array-index parsing in vsf_json_get. */
unsigned long strtoul(const char *nptr, char **endptr, int base)
{
    const char *p = nptr;
    unsigned long acc = 0ul;
    for (unsigned s = 0u; s < 4u && ((*p == ' ') || (*p == '\t')); s++) {
        p++;
    }
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        base = 16;
        p += 2;
    } else if (base == 0) {
        base = (p[0] == '0') ? 8 : 10;
    }
    const char *start = p;
    for (unsigned i = 0u; i < 4u && *p != '\0'; i++) {
        unsigned int d;
        if (*p >= '0' && *p <= '9') {
            d = (unsigned int)(*p - '0');
        } else if (*p >= 'a' && *p <= 'f') {
            d = (unsigned int)(*p - 'a') + 10u;
        } else if (*p >= 'A' && *p <= 'F') {
            d = (unsigned int)(*p - 'A') + 10u;
        } else {
            break;
        }
        if (d >= (unsigned int)base) {
            break;
        }
        acc = acc * (unsigned long)base + d;
        p++;
    }
    if (endptr != NULL) {
        *endptr = (char *)((p == start) ? nptr : p);
    }
    return acc;
}

/* Symbolic snprintf stub returning arbitrary lengths (including <0 and >=64). */
int snprintf(char *s, size_t n, const char *format, ...)
{
    (void)format;
    int ret = __stub_snprintf_nondet ? __nondet_i32() : __stub_snprintf_ret;
    __CPROVER_assume(ret >= -2 && ret <= 128);
    if (s != NULL && n > 0u && ret >= 0) {
        size_t wr = ((size_t)ret < n) ? (size_t)ret : (n - 1u);
        s[0] = '0';
        s[wr] = '\0';
    }
    return ret;
}

typedef struct cbmc_json_sink_t {
    vsf_mem_t mem;
    uint8_t calls;
    int max_arg_len;
} cbmc_json_sink_t;

static int __cbmc_write_str(void *param, char *str, int len)
{
    cbmc_json_sink_t *sink = (cbmc_json_sink_t *)param;
    sink->calls++;
    if (sink->calls == 1u || len > sink->max_arg_len) {
        sink->max_arg_len = len;
    }
    __CPROVER_assert(len >= 0 && len < 64, "write_str never receives negative or >=64 len");
    if (len > 0) {
        volatile char head = str[0];
        volatile char tail = str[len - 1];
        (void)head;
        (void)tail;
    }
    return vsf_json_constructor_buffer_write_str(&sink->mem, str, len);
}

static void __verify_get_string(void)
{
    char raw[5];
    __fill_nondet_cstr(raw, sizeof(raw));

    bool use_null_out = (__nondet_u8() & 1u) != 0u;
    uint8_t out_cap = __nondet_u8();
    __CPROVER_assume(out_cap <= 8u);

    char out[8];
    char *out_ptr = use_null_out ? NULL : out;
    __json_assert_hit = false;

    int ret = vsf_json_get_string(raw, out_ptr, (int)out_cap);
    if (raw[0] != '"') {
        __CPROVER_assert(ret == -1 && !__json_assert_hit, "non-quote start returns -1 cleanly");
    } else if (ret == VSF_ERR_NOT_ENOUGH_RESOURCES) {
        __CPROVER_assert(out_ptr != NULL && __json_assert_hit,
                         "overflow returns VSF_ERR_NOT_ENOUGH_RESOURCES after assert");
    } else if (ret > 0) {
        __CPROVER_assert(!__json_assert_hit, "success never triggers assert");
        if (out_ptr != NULL) {
            __CPROVER_assert(ret <= (int)out_cap && out[ret - 1] == '\0',
                             "success NUL-terminates within out_cap");
        }
    } else {
        __CPROVER_assert(ret == -1, "invalid escape or unterminated string returns -1");
    }

    char esc_buf[8];
    __json_assert_hit = false;
    int esc_n = vsf_json_get_string("\"a\\\"b\"", esc_buf, sizeof(esc_buf));
    __CPROVER_assert(esc_n == 4 && esc_buf[0] == 'a' && esc_buf[1] == '"' && esc_buf[2] == 'b' && esc_buf[3] == '\0',
                     "escaped quote inside string does not terminate early");
}

static void __verify_enumerate_next(void)
{
    char raw[5];
    __fill_nondet_cstr(raw, sizeof(raw));

    vsf_json_enumerator_t e;
    vsf_json_type_t t = vsf_json_enumerate_start(&e, raw);
    if (t == VSF_JSON_TYPE_INVALID) {
        return;
    }

    const char *prev = NULL;
    bool terminated = false;
    for (unsigned step = 0u; step < 3u; step++) {
        char *p = vsf_json_enumerate_next(&e);
        if (p == NULL) {
            terminated = true;
            break;
        }
        __CPROVER_assert(p >= raw + 1 && p < raw + 4,
                         "enumerator entry strictly within input bounds");
        __CPROVER_assert(*p != '\0' && *p != '}' && *p != ']',
                         "enumerator entry points to non-empty non-closer");
        if (prev != NULL) {
            __CPROVER_assert(p > prev, "enumerator makes strict forward progress");
        }
        prev = p;
    }
    __CPROVER_assert(terminated, "enumeration terminates without infinite loop");
}

static void __verify_json_get_sym(void)
{
    char obj_raw[9] = "{\"k\"";
    obj_raw[4] = (char)__nondet_u8();
    obj_raw[5] = (char)__nondet_u8();
    obj_raw[6] = (char)__nondet_u8();
    obj_raw[7] = (char)__nondet_u8();
    obj_raw[8] = '\0';
    char *oval = vsf_json_get(obj_raw, "k");
    if (oval != NULL) {
        __CPROVER_assert(oval >= obj_raw + 5 && oval < obj_raw + 8 && *oval != '\0',
                         "object key k match points past colon to non-NUL value");
    }

    char arr_raw[8] = "[1,";
    arr_raw[3] = (char)__nondet_u8();
    arr_raw[4] = (char)__nondet_u8();
    arr_raw[5] = (char)__nondet_u8();
    arr_raw[6] = (char)__nondet_u8();
    arr_raw[7] = '\0';
    char *aval = vsf_json_get(arr_raw, "1");
    if (aval != NULL) {
        __CPROVER_assert(aval >= arr_raw + 3 && aval < arr_raw + 7 && *aval != '\0',
                         "array index 1 match points within arr_raw to non-NUL value");
    }

    __CPROVER_assert(vsf_json_get("{\"k\"", "k") == NULL, "missing colon returns NULL");
    __CPROVER_assert(vsf_json_get("{\"k\":   ", "k") == NULL, "EOF after colon returns NULL");
    __CPROVER_assert(vsf_json_get("{\"a\":{\"b\":   ", "a/b") == NULL, "nested EOF after colon returns NULL");
    char *nested = vsf_json_get("{\"a\":{\"b\":1}}", "a/b");
    __CPROVER_assert(nested != NULL && *nested == '1', "nested key a/b resolves to value");
}

static void __verify_json_get_nested(void)
{
    char nested_raw[13] = "{\"a\":{\"b\"";
    nested_raw[9] = (char)__nondet_u8();
    nested_raw[10] = (char)__nondet_u8();
    nested_raw[11] = (char)__nondet_u8();
    nested_raw[12] = '\0';

    char *val = vsf_json_get(nested_raw, "a/b");
    if (val != NULL) {
        __CPROVER_assert(val >= nested_raw + 10 && val < nested_raw + 12 && *val != '\0',
                         "nested a/b match points past colon to non-NUL value");
    }
}

static void __verify_set_number(void)
{
    bool is_double = (__nondet_u8() & 1u) != 0u;
    bool count_only = (__nondet_u8() & 1u) != 0u;
    uint8_t cap = __nondet_u8();
    __CPROVER_assume(cap <= 80u);

    char out[80];
    cbmc_json_sink_t sink = {
        .mem = { .buffer = (uint8_t *)out, .size = (int32_t)cap },
        .calls = 0u,
        .max_arg_len = 0,
    };
    vsf_json_constructor_t c;
    vsf_json_constructor_init(&c, count_only ? NULL : &sink, count_only ? NULL : __cbmc_write_str);

    int expected_ret = __nondet_i32();
    __CPROVER_assume(expected_ret >= -2 && expected_ret <= 128);
    __stub_snprintf_nondet = false;
    __stub_snprintf_ret = expected_ret;

    int ret = is_double ? vsf_json_set_double(&c, "k", 1.0) : vsf_json_set_integer(&c, "k", 42);
    if ((expected_ret < 0) || (expected_ret >= 64)) {
        __CPROVER_assert(ret == -1 && !c.result,
                         "snprintf error or >=64 truncation sets c->result=false and fails");
        __CPROVER_assert(sink.max_arg_len < 64, "oversized stack len never passed to write_str");
    } else if (count_only) {
        __CPROVER_assert(ret == 0 && c.result && c.len == (uint32_t)(4 + expected_ret),
                         "count-only mode accumulates key + formatted number length");
    } else if ((int32_t)cap >= 4 + expected_ret + 1) {
        __CPROVER_assert(ret == 0 && c.result, "buffered mode succeeds when cap suffices");
    } else {
        __CPROVER_assert(ret < 0 && !c.result, "buffered mode fails cleanly when cap insufficient");
    }
}

int main(void)
{
    uint8_t mode = __nondet_u8();
    __CPROVER_assume(mode < 5u);

    if (mode == 0u) {
        __verify_get_string();
    } else if (mode == 1u) {
        __verify_enumerate_next();
    } else if (mode == 2u) {
        __verify_json_get_sym();
    } else if (mode == 3u) {
        __verify_json_get_nested();
    } else {
        __verify_set_number();
    }
    return 0;
}
