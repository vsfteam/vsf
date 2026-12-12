#ifndef __VSF_TEST_NET_IF_H__
#define __VSF_TEST_NET_IF_H__

#include "sys/socket.h"

#define IFNAMSIZ                16
#define IFF_UP                  0x1
#define IFF_BROADCAST           0x2
#define IFF_LOOPBACK            0x8

struct ifreq {
    char ifr_name[IFNAMSIZ];
    union {
        struct sockaddr ifr_addr;
        struct sockaddr ifr_dstaddr;
        struct sockaddr ifr_broadaddr;
        struct sockaddr ifr_netmask;
        struct sockaddr ifr_hwaddr;
        short ifr_flags;
        int ifr_ifindex;
    };
};

struct ifconf {
    int ifc_len;
    struct ifreq *ifc_req;
};

extern unsigned int if_nametoindex(const char *ifname);
extern char *if_indextoname(unsigned int ifindex, char *ifname);

#endif
