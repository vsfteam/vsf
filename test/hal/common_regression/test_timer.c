#include "hal/driver/driver.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct vsf_mockcap_timer_t {
    vsf_timer_t use_as__vsf_timer_t;
} vsf_mockcap_timer_t;

#define VSF_TIMER_CFG_IMP_PREFIX                        vsf_mockcap
#define VSF_TIMER_CFG_IMP_UPCASE_PREFIX                 VSF_MOCKCAP
#define VSF_TIMER_CFG_REIMPLEMENT_API_CAPABILITY        DISABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_STATUS            ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_CHANNEL           ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_GET_COUNTER       ENABLED
#define VSF_TIMER_CFG_REIMPLEMENT_API_SET_COUNTER       ENABLED
#define VSF_TIMER_CFG_IMP_EXTERN_OP                     DISABLED
#include "hal/driver/common/timer/timer_template.inc"

static int test_default_capability(void)
{
    vsf_mockcap_timer_t dev;
    memset(&dev, 0, sizeof(dev));

    vsf_timer_capability_t cap = vsf_mockcap_timer_capability(&dev);
    if (cap.irq_mask != VSF_TIMER_IRQ_MASK_OVERFLOW || VSF_TIMER_IRQ_COUNT != 1) {
        fprintf(stderr, "FAIL timer_default_capability[irq]: mask=0x%x count=%d\n",
                (unsigned)cap.irq_mask, (int)VSF_TIMER_IRQ_COUNT);
        return 1;
    }

#ifndef VSF_TIMER_CHANNEL_MODE_PWM
    if (cap.support_pwm != 0 || cap.channel_cnt != 0) {
        fprintf(stderr, "FAIL timer_default_capability: support_pwm=%u channel_cnt=%u (want 0/0 when PWM mode disabled)\n",
                (unsigned)cap.support_pwm, (unsigned)cap.channel_cnt);
        return 1;
    }
#endif

    printf("PASS timer_default_capability\n");
    return 0;
}

static int test_doc_irq_mask(void)
{
    FILE *fp = fopen(VSF_TEMPLATE_TIMER_H_PATH, "rb");
    if (fp == NULL) {
        fprintf(stderr, "FAIL timer_doc_irq_mask: cannot open %s\n", VSF_TEMPLATE_TIMER_H_PATH);
        return 1;
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0) {
        fclose(fp);
        return 1;
    }
    char *buf = (char *)malloc((size_t)sz + 1);
    if (buf == NULL) {
        fclose(fp);
        return 1;
    }
    size_t n = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';

    bool has_undef_cpl = strstr(buf, "VSF_TIMER_IRQ_MASK_CHANNEL_REQUEST_COMPLETE") != NULL;
    bool has_undef_half = strstr(buf, "VSF_TIMER_IRQ_MASK_CHANNEL_REQUEST_HALF_COMPLETE") != NULL;
    free(buf);

    if (has_undef_cpl || has_undef_half) {
        fprintf(stderr, "FAIL timer_doc_irq_mask: vsf_template_timer.h references undefined channel request IRQ masks (%d/%d)\n",
                (int)has_undef_cpl, (int)has_undef_half);
        return 1;
    }

    printf("PASS timer_doc_irq_mask\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_default_capability() | test_doc_irq_mask();
    }
    if (strcmp(argv[1], "default_capability") == 0) {
        return test_default_capability();
    }
    if (strcmp(argv[1], "doc_irq_mask") == 0) {
        return test_doc_irq_mask();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
