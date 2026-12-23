/* @acsl-json {"unit": "shell_linux_socket_inet", "description": "Linux shell lwIP inet socket fixes (netconn_prepare_delete, getaddrinfo guard, close netbuf/pbuf cleanup) WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/shell/linux/socket/cfg", "-Itest/unit/shell/linux/socket/mock", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-Dstrlcpy=__wrap_strlcpy", "-Dstrscpy=__wrap_strscpy", "-Dgetaddrinfo=__wrap_getaddrinfo", "-Dfreeaddrinfo=__wrap_freeaddrinfo", "-Dgethostbyname=__wrap_gethostbyname"], "wp_args": ["-no-frama-c-stdlib", "-acsl-import", "test/spec/acsl/shell/linux/socket/linux_socket_inet_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["netconn_prepare_delete", "__wrap_getaddrinfo", "__vsf_linux_socket_inet_close"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_netconn_prepare_delete", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "old": "err_t netconn_prepare_delete(struct netconn *conn)\n{\n    return ERR_OK;\n}", "new": "err_t netconn_prepare_delete(struct netconn *conn)\n{\n    return netconn_delete(conn);\n}"}, {"name": "revert_getaddrinfo_guard", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "old": "    if ((0 == result) && (pai != NULL)) {", "new": "    if (1) {"}, {"name": "revert_close_free_netbuf", "file": "source/shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c", "old": "    if (priv->last.netbuf != NULL) {\n        netbuf_delete(priv->last.netbuf);", "new": "    if (0 && (priv->last.netbuf != NULL)) {\n        netbuf_delete(priv->last.netbuf);"}]} */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_LINUX_FS_CLASS_IMPLEMENT
#define __VSF_LINUX_CLASS_IMPLEMENT
#define __VSF_LINUX_SOCKET_CLASS_INHERIT__
#include "vsf_acsl_linux_socket_cfg.h"
#include "vsf.h"
#undef ITIMER_REAL
#undef ITIMER_VIRTUAL
#undef ITIMER_PROF
#include "shell/sys/linux/vsf_linux.h"
#include "shell/sys/linux/kernel/socket/vsf_linux_socket.h"

#include "lwip/api.h"
#include "lwip/igmp.h"
#include "lwip/dns.h"

uint32_t wp_netconn_delete_cnt;
uint32_t wp_netbuf_delete_cnt;
int wp_lwip_gai_ret;

#include "shell/sys/linux/kernel/socket/inet/vsf_linux_socket_inet_lwip.c"
