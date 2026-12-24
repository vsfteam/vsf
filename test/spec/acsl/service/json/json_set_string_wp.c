/* @acsl-json {"unit": "service_json_set_string", "description": "Service JSON string form-feed escape WP/RTE + mutant", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/json/json_set_string_contracts.acsl,test/spec/acsl/service/json/json_set_string_calls.acsl,test/spec/acsl/service/json/json_set_string_loops.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-literals", "-wp-split", "-wp-model", "Typed+cast"], "functions": ["acsl_json_buf_write_str", "vsf_json_write_str", "vsf_json_set_key", "vsf_json_set_string"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "json_formfeed_wrong_escape", "file": "source/service/json/vsf_json.c", "old": "        case '\\f':  buf[1] = 'f';   goto set_esc;", "new": "        case '\\f':  buf[1] = 'b';   goto set_esc;"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#include "service/json/vsf_json.c"

static char s_acsl_out[8];
static int s_acsl_pos;

int acsl_json_buf_write_str(void *param, char *str, int len)
{
    (void)param;
    if ((len < 1) || (len > 2) || (s_acsl_pos < 0) || (s_acsl_pos + len + 1 > 8)) {
        return -1;
    }
    if (len == 1) {
        s_acsl_out[s_acsl_pos] = str[0];
    } else {
        s_acsl_out[s_acsl_pos] = str[0];
        s_acsl_out[s_acsl_pos + 1] = str[1];
    }
    s_acsl_pos += len;
    s_acsl_out[s_acsl_pos] = '\0';
    return len;
}
