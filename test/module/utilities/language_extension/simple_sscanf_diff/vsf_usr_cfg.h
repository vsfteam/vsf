#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <setjmp.h>
#include <stdlib.h>

extern jmp_buf vsf_sscanf_diff_jmp;
extern int vsf_sscanf_diff_jmp_armed;

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            if (vsf_sscanf_diff_jmp_armed) {                                    \
                longjmp(vsf_sscanf_diff_jmp, 1);                                \
            } else {                                                            \
                abort();                                                        \
            }                                                                   \
        }                                                                       \
    } while (0)

#define VSF_USE_SIMPLE_SSCANF                   ENABLED

#endif
