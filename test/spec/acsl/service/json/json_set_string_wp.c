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
