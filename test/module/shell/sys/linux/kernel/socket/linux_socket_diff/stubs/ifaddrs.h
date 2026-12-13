#ifndef __VSF_TEST_IFADDRS_H__
#define __VSF_TEST_IFADDRS_H__

#include "sys/socket.h"

struct ifaddrs {
    struct ifaddrs *ifa_next;
    char *ifa_name;
    unsigned int ifa_flags;
    struct sockaddr *ifa_addr;
    struct sockaddr *ifa_netmask;
};

extern int getifaddrs(struct ifaddrs **ifaddrs);
extern void freeifaddrs(struct ifaddrs *ifaddrs);

#endif
