#ifndef VSF_WIFI_DIFF_CFG_H
#define VSF_WIFI_DIFF_CFG_H

#include <stdint.h>

extern void wifi_diff_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            wifi_diff_assert_fail(#expr, __FILE__, __LINE__);                   \
        }                                                                       \
    } while (0)

#define VSF_WIFI_ASSERT(expr)                   VSF_ASSERT(expr)
#define VSF_TCPIP_ASSERT(expr)                  VSF_ASSERT(expr)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_TCPIP                           ENABLED
#define VSF_USE_LWIP                            ENABLED
#define VSF_TCPIP_USE_WINSOCK                   DISABLED
#define VSF_NETDRV_USE_WPCAP                    DISABLED

#define VSF_USE_WIFI                            ENABLED
#define VSF_WIFI_USE_WPA                        ENABLED
#define VSF_WIFI_USE_RT28XX                     DISABLED
#define VSF_WIFI_USE_MT76                       DISABLED
#define VSF_WIFI_USE_AIC8800D                   DISABLED
#define VSF_WIFI_CFG_KEEPALIVE_PERIOD_MS        0
#define VSF_WIFI_CFG_AUTO_RECONNECT             ENABLED
#define VSF_WIFI_CFG_AUTO_RECONNECT_RETRIES     2
#define VSF_WIFI_CFG_AUTO_RECONNECT_DELAY_MS    100
#ifndef VSF_WIFI_CFG_LOG_LEVEL
#   define VSF_WIFI_CFG_LOG_LEVEL               0
#endif

#endif
