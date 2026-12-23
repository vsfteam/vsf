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

#include "service/vsf_service.h"

#include <stdio.h>
#include <string.h>

static void __print_hex(const char *s, size_t len)
{
    for (size_t i = 0u; i < len; i++) {
        printf("%02x", (unsigned char)s[i]);
    }
}

static int __dump_diff_case(const char *input, size_t input_len)
{
    char out[256] = { 0 };
    vsf_mem_t mem = {
        .buffer = (uint8_t *)out,
        .size   = sizeof(out),
    };
    vsf_json_constructor_t ctor;
    vsf_json_constructor_init(&ctor, &mem, vsf_json_constructor_buffer_write_str);
    if (vsf_json_set_string(&ctor, NULL, (char *)input) != 0 || !ctor.result) {
        fprintf(stderr, "FAIL: vsf_json_set_string failed during --dump-diff\n");
        return 1;
    }

    __print_hex(input, input_len);
    putchar('\t');
    __print_hex(out, strlen(out));
    putchar('\n');
    return 0;
}

static int __run_dump_diff(void)
{
    if (__dump_diff_case("", 0u) != 0) {
        return 1;
    }
    for (unsigned int ch = 1u; ch <= 0x7fu; ch++) {
        char buf[2] = { (char)ch, '\0' };
        if (__dump_diff_case(buf, 1u) != 0) {
            return 1;
        }
    }
    const char combo[] = "a\fb\bc\nd\re\tf\"g\\h/i\f\b\f";
    if (__dump_diff_case(combo, sizeof(combo) - 1u) != 0) {
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--dump-diff") == 0)) {
        return __run_dump_diff();
    }

    char out[128] = { 0 };
    vsf_mem_t mem = {
        .buffer = (uint8_t *)out,
        .size   = sizeof(out),
    };
    vsf_json_constructor_t ctor;
    vsf_json_constructor_init(&ctor, &mem, vsf_json_constructor_buffer_write_str);

    char val[] = "a\fb\bc\nd\re\tf\"g\\h/i";
    if (vsf_json_set_string(&ctor, NULL, val) != 0 || !ctor.result) {
        fprintf(stderr, "FAIL: vsf_json_set_string failed\n");
        return 1;
    }

    const char *expected = "\"a\\fb\\bc\\nd\\re\\tf\\\"g\\\\h\\/i\"";
    if (strcmp(out, expected) != 0) {
        fprintf(stderr, "FAIL: escaped JSON mismatch: got '%s', expected '%s'\n", out, expected);
        return 1;
    }

    char ff_val[] = "hello\fworld";
    memset(out, 0, sizeof(out));
    mem.buffer = (uint8_t *)out;
    mem.size = sizeof(out);
    vsf_json_constructor_init(&ctor, &mem, vsf_json_constructor_buffer_write_str);
    if (vsf_json_set_string(&ctor, NULL, ff_val) != 0 || !ctor.result ||
        strcmp(out, "\"hello\\fworld\"") != 0) {
        fprintf(stderr, "FAIL: form-feed JSON mismatch: got '%s'\n", out);
        return 1;
    }

    char decoded[64] = { 0 };
    int dec_len = vsf_json_get_string(out, decoded, (int)sizeof(decoded));
    if (dec_len != (int)(strlen(ff_val) + 1u) || strcmp(decoded, ff_val) != 0) {
        fprintf(stderr, "FAIL: round-trip vsf_json_get_string mismatch (dec_len=%d)\n", dec_len);
        return 1;
    }

    printf("PASS: vsf_json_set_string form-feed escape\n");
    return 0;
}
