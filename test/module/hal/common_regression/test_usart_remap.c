#include "hal/driver/driver.h"
#include "hal/utilities/remap/usart/vsf_remapped_usart.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_tpl_remapped_usart_t {
    vsf_usart_t use_as__vsf_usart_t;
} vsf_tpl_remapped_usart_t;

#define VSF_USART_CFG_IMP_PREFIX                        vsf_tpl_remapped
#define VSF_USART_CFG_IMP_UPCASE_PREFIX                 VSF_TPL_REMAPPED
#define VSF_USART_CFG_IMP_REMAP_PREFIX                  vsf
#define VSF_USART_CFG_IMP_EXTERN_OP                     DISABLED
#include "hal/driver/common/usart/usart_template.inc"

#ifdef vsf_imp_usart_ctrl
#   error "vsf_imp_usart_ctrl was not undefined after usart_template.inc"
#endif
#ifdef vsf_remap_usart_ctrl
#   error "vsf_remap_usart_ctrl was not undefined after usart_template.inc"
#endif

static int s_ctrl_called = 0;
static vsf_usart_t *s_ctrl_arg = NULL;
static vsf_usart_ctrl_t s_ctrl_cmd = (vsf_usart_ctrl_t)0;
static void *s_ctrl_param = NULL;

static vsf_err_t mock_usart_ctrl(vsf_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param)
{
    s_ctrl_called++;
    s_ctrl_arg = usart_ptr;
    s_ctrl_cmd = ctrl;
    s_ctrl_param = param;
    return VSF_ERR_NONE;
}

int main(void)
{
    vsf_usart_op_t op;
    memset(&op, 0, sizeof(op));
    op.ctrl = mock_usart_ctrl;

    int dummy_param = 0x1234;

    vsf_tpl_remapped_usart_t tpl_dev;
    memset(&tpl_dev, 0, sizeof(tpl_dev));
    tpl_dev.use_as__vsf_usart_t.op = &op;

    s_ctrl_called = 0;
    s_ctrl_arg = NULL;
    if (vsf_tpl_remapped_usart_ctrl(&tpl_dev, (vsf_usart_ctrl_t)7, &dummy_param) != VSF_ERR_NONE ||
        s_ctrl_called != 1 || s_ctrl_arg != &tpl_dev.use_as__vsf_usart_t ||
        s_ctrl_cmd != (vsf_usart_ctrl_t)7 || s_ctrl_param != &dummy_param) {
        fprintf(stderr, "FAIL usart_remap[template_ctrl]: called=%d arg=%p\n",
                s_ctrl_called, (void *)s_ctrl_arg);
        return 1;
    }

    vsf_usart_t target;
    memset(&target, 0, sizeof(target));
    target.op = &op;

    vsf_remapped_usart_t real_dev = {
        .use_as__vsf_usart_t.op = &vsf_remapped_usart_op,
        .target = &target,
    };

    s_ctrl_called = 0;
    s_ctrl_arg = NULL;
    s_ctrl_cmd = (vsf_usart_ctrl_t)0;
    s_ctrl_param = NULL;
    if (vsf_remapped_usart_ctrl(&real_dev, (vsf_usart_ctrl_t)11, &dummy_param) != VSF_ERR_NONE ||
        s_ctrl_called != 1 || s_ctrl_arg != &target ||
        s_ctrl_cmd != (vsf_usart_ctrl_t)11 || s_ctrl_param != &dummy_param) {
        fprintf(stderr, "FAIL usart_remap[real_ctrl]: called=%d arg=%p expected=%p\n",
                s_ctrl_called, (void *)s_ctrl_arg, (void *)&target);
        return 1;
    }

    s_ctrl_called = 0;
    s_ctrl_arg = NULL;
    s_ctrl_cmd = (vsf_usart_ctrl_t)0;
    s_ctrl_param = NULL;
    if (vsf_usart_ctrl(&real_dev.use_as__vsf_usart_t, (vsf_usart_ctrl_t)13, &dummy_param) != VSF_ERR_NONE ||
        s_ctrl_called != 1 || s_ctrl_arg != &target ||
        s_ctrl_cmd != (vsf_usart_ctrl_t)13 || s_ctrl_param != &dummy_param) {
        fprintf(stderr, "FAIL usart_remap[vtable_ctrl]: called=%d arg=%p expected=%p\n",
                s_ctrl_called, (void *)s_ctrl_arg, (void *)&target);
        return 1;
    }

    printf("PASS usart_remap\n");
    return 0;
}
