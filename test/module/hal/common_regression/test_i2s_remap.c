#include "hal/driver/driver.h"
#include "hal/utilities/remap/i2s/vsf_remapped_i2s.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_tpl_remapped_i2s_t {
    vsf_i2s_t use_as__vsf_i2s_t;
} vsf_tpl_remapped_i2s_t;

#define VSF_I2S_CFG_IMP_PREFIX                          vsf_tpl_remapped
#define VSF_I2S_CFG_IMP_UPCASE_PREFIX                   VSF_TPL_REMAPPED
#define VSF_I2S_CFG_IMP_REMAP_PREFIX                    vsf
#define VSF_I2S_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/i2s/i2s_template.inc"

#ifdef vsf_imp_i2s_fini
#   error "vsf_imp_i2s_fini was not undefined after i2s_template.inc"
#endif
#ifdef vsf_remap_i2s_fini
#   error "vsf_remap_i2s_fini was not undefined after i2s_template.inc"
#endif

static int s_fini_called = 0;
static vsf_i2s_t *s_fini_arg = NULL;
static void mock_fini(vsf_i2s_t *i2s_ptr)
{
    s_fini_called++;
    s_fini_arg = i2s_ptr;
}

int main(void)
{
    vsf_i2s_op_t op;
    memset(&op, 0, sizeof(op));
    op.fini = mock_fini;

    vsf_tpl_remapped_i2s_t tpl_dev;
    memset(&tpl_dev, 0, sizeof(tpl_dev));
    tpl_dev.use_as__vsf_i2s_t.op = &op;

    vsf_tpl_remapped_i2s_fini(&tpl_dev);
    if (s_fini_called != 1 || s_fini_arg != &tpl_dev.use_as__vsf_i2s_t) {
        fprintf(stderr, "FAIL i2s_remap[template_fini]: fini_called=%d\n", s_fini_called);
        return 1;
    }

    vsf_i2s_t target;
    memset(&target, 0, sizeof(target));
    target.op = &op;

    vsf_remapped_i2s_t real_dev = {
        .use_as__vsf_i2s_t.op = &vsf_remapped_i2s_op,
        .target = &target,
    };

    s_fini_called = 0;
    s_fini_arg = NULL;
    vsf_remapped_i2s_fini(&real_dev);
    if (s_fini_called != 1 || s_fini_arg != &target) {
        fprintf(stderr, "FAIL i2s_remap[real_fini]: fini_called=%d\n", s_fini_called);
        return 1;
    }

    s_fini_called = 0;
    s_fini_arg = NULL;
    vsf_i2s_fini(&real_dev.use_as__vsf_i2s_t);
    if (s_fini_called != 1 || s_fini_arg != &target) {
        fprintf(stderr, "FAIL i2s_remap[vtable_fini]: fini_called=%d\n", s_fini_called);
        return 1;
    }

    printf("PASS i2s_remap\n");
    return 0;
}
