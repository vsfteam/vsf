/* @acsl-json {"unit": "service_json", "description": "Service JSON parser classification and constructor buffer bounds WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/json/json_contracts.acsl,test/spec/acsl/service/json/json_calls.acsl,test/spec/acsl/service/json/json_loops.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["vsf_json_token_match", "vsf_json_get_type", "vsf_json_skip_space", "vsf_json_isdiv", "vsf_json_get_boolean", "vsf_json_get_string", "vsf_json_constructor_init", "vsf_json_write_str", "vsf_json_set_token", "vsf_json_set_integer", "vsf_json_set_double", "vsf_json_constructor_buffer_write_str"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "json_buf_off_by_one_nul", "file": "source/service/json/vsf_json.c", "old": "    if (mem->size < (len + 1)) {\n        return -1;\n    }", "new": "    if (mem->size < len) {\n        return -1;\n    }"}, {"name": "json_get_string_no_nul_guard", "file": "source/service/json/vsf_json.c", "old": "        ch = *json++;\n        if (ch == '\\0') {\n            return -1;\n        }", "new": "        ch = *json++;"}, {"name": "json_set_integer_no_trunc_guard", "file": "source/service/json/vsf_json.c", "old": "    ret = snprintf(buf, sizeof(buf), \"%d\", value);\n    if ((ret < 0) || ((size_t)ret >= sizeof(buf))) {\n        c->result = false;\n        return -1;\n    }", "new": "    ret = snprintf(buf, sizeof(buf), \"%d\", value);"}]} */
#define VSF_ACSL_COUNT_ASSERTS 1
#include <stdio.h>

/*@ requires n > 0 ==> \valid(s + (0 .. n - 1));
    requires valid_read_string(format);
    assigns s[0 .. (n > 0 ? (integer)n - 1 : -1)];
    ensures \result < 0 || \result >= 0;
*/
extern int __vsf_acsl_snprintf(char *s, size_t n, const char *format);

#undef snprintf
#define snprintf(s, n, fmt, ...) __vsf_acsl_snprintf((s), (n), (fmt))

#include "service/json/vsf_json.c"
