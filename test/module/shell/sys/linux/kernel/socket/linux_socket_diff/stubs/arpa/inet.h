#ifndef __VSF_TEST_ARPA_INET_H__
#define __VSF_TEST_ARPA_INET_H__

#include "netinet/in.h"

extern int inet_aton(const char *cp, struct in_addr *addr);
extern in_addr_t inet_addr(const char *cp);
extern in_addr_t inet_lnaof(struct in_addr in);
extern struct in_addr inet_makeaddr(in_addr_t net, in_addr_t lna);
extern in_addr_t inet_netof(struct in_addr in);
extern char *inet_ntoa(struct in_addr in);
extern in_addr_t inet_network(const char *cp);
extern int inet_pton(int af, const char *src, void *dst);
extern const char *inet_ntop(int af, const void *src, char *dst, socklen_t size);

#endif
