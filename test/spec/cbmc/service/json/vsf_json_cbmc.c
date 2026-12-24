/* @cbmc cfg_dir=test/spec/cbmc/service/json unwind=8 lower_plooc=true sources=source/service/json/vsf_json.c */
/* Direct-link CBMC proof for VSF service/json/vsf_json.c:
 * proves '\f' is escaped to "\\f" (not "\\b", "\\n", or "\\r"),
 * all JSON string escapes round-trip through vsf_json_get_string,
 * and tight/insufficient output buffers have 0 OOB writes.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "service/json/vsf_json.h"

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static char __nondet_char(void)
{
    char c;
    __CPROVER_havoc_object(&c);
    return c;
}

static void __check_single_char_escape(char c0)
{
    __CPROVER_assume(c0 != '\0');

    char out[16] = { 0 };
    vsf_mem_t mem = {
        .buffer = (uint8_t *)out,
        .size   = sizeof(out),
    };
    vsf_json_constructor_t ctor;
    vsf_json_constructor_init(&ctor, &mem, vsf_json_constructor_buffer_write_str);

    char val[2] = { c0, '\0' };
    int ret = vsf_json_set_string(&ctor, NULL, val);
    __CPROVER_assert(ret == 0 && ctor.result, "single-char string encoding succeeds");

    if (c0 == '\f') {
        __CPROVER_assert(out[0] == '"' && out[1] == '\\' && out[2] == 'f' &&
                         out[3] == '"' && out[4] == '\0',
                         "form-feed is escaped strictly to \\f");
        __CPROVER_assert(out[2] != 'b' && out[2] != 'n' && out[2] != 'r',
                         "form-feed is not mis-escaped to b/n/r");
    } else if (c0 == '\b') {
        __CPROVER_assert(out[1] == '\\' && out[2] == 'b' && out[3] == '"',
                         "backspace escapes to \\b");
    } else if (c0 == '\n') {
        __CPROVER_assert(out[1] == '\\' && out[2] == 'n' && out[3] == '"',
                         "newline escapes to \\n");
    } else if (c0 == '\r') {
        __CPROVER_assert(out[1] == '\\' && out[2] == 'r' && out[3] == '"',
                         "carriage return escapes to \\r");
    } else if (c0 == '\t') {
        __CPROVER_assert(out[1] == '\\' && out[2] == 't' && out[3] == '"',
                         "tab escapes to \\t");
    } else if (c0 == '"' || c0 == '\\' || c0 == '/') {
        __CPROVER_assert(out[1] == '\\' && out[2] == c0 && out[3] == '"',
                         "quote/slash escapes to backslash + char");
    } else {
        __CPROVER_assert(out[0] == '"' && out[1] == c0 && out[2] == '"' && out[3] == '\0',
                         "plain char is emitted unescaped");
    }

    char decoded[8] = { 0 };
    int dlen = vsf_json_get_string(out, decoded, (int)sizeof(decoded));
    __CPROVER_assert(dlen == 2 && decoded[0] == c0 && decoded[1] == '\0',
                     "single-char JSON string round-trips");
}

static void __check_bounded_string_and_oom(void)
{
    char c0 = __nondet_char();
    char c1 = __nondet_char();
    __CPROVER_assume(c0 != '\0' && c1 != '\0');

    uint8_t cap = __nondet_u8();
    __CPROVER_assume(cap <= 16u);

    char out[16] = { 0 };
    vsf_mem_t mem = {
        .buffer = (uint8_t *)out,
        .size   = cap,
    };
    vsf_json_constructor_t ctor;
    vsf_json_constructor_init(&ctor, &mem, vsf_json_constructor_buffer_write_str);

    char val[3] = { c0, c1, '\0' };
    int ret = vsf_json_set_string(&ctor, "k", val);
    if (ret == 0) {
        __CPROVER_assert(ctor.result, "ctor.result true when set_string succeeds");
        __CPROVER_assert(mem.size >= 1 && mem.size <= cap, "remaining size stays in bounds");
        __CPROVER_assert(mem.buffer == (uint8_t *)out + (cap - mem.size),
                         "buffer pointer advance matches size decrement");
        __CPROVER_assert(out[cap - mem.size] == '\0', "output is NUL-terminated inside cap");
    } else {
        __CPROVER_assert(!ctor.result, "ctor.result false on OOM failure");
    }
}

int main(void)
{
    char c0 = __nondet_char();
    __check_single_char_escape(c0);
    __check_bounded_string_and_oom();
    return 0;
}
