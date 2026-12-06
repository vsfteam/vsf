#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

extern void win_arch_test_failure(const char *condition, const char *file, int line);
#define VSF_ASSERT(...)                                                         \
    do {                                                                        \
        if (!(__VA_ARGS__)) {                                                   \
            win_arch_test_failure(#__VA_ARGS__, __FILE__, __LINE__);            \
        }                                                                       \
    } while (0)
#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_HEAP                    DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_LINUX                   DISABLED
#define VSF_ARCH_SWI_NUM                3
#define VSF_ARCH_PRI_NUM                64

#endif
