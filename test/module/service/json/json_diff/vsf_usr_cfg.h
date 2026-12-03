#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <setjmp.h>

#define VSF_ASSERT(expr)                        assert(expr)

extern jmp_buf vsf_json_diff_jmp;
extern int vsf_json_diff_jmp_armed;
#define VSF_SERVICE_ASSERT(expr)                                                \
    do {                                                                        \
        if (!(expr)) {                                                          \
            if (vsf_json_diff_jmp_armed) {                                      \
                longjmp(vsf_json_diff_jmp, 1);                                  \
            } else {                                                            \
                abort();                                                        \
            }                                                                   \
        }                                                                       \
    } while (0)

#define VSF_USE_JSON ENABLED

#endif      // __VSF_USR_CFG_H__
