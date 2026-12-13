#ifndef __VSF_TEST_NETINET_IN_H__
#define __VSF_TEST_NETINET_IN_H__

#include "sys/socket.h"

typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;

#define IPPROTO_IP              0
#define IPPROTO_TCP             6
#define IPPROTO_UDP             17
#define IPPROTO_IPV6            41

#define INADDR_NONE             ((in_addr_t)0xFFFFFFFFu)
#define IN_CLASSA(a)            ((((in_addr_t)(a)) & 0x80000000u) == 0)
#define IN_CLASSA_NET           0xFF000000u
#define IN_CLASSA_NSHIFT        24
#define IN_CLASSA_HOST          (0xFFFFFFFFu & ~IN_CLASSA_NET)
#define IN_CLASSB(a)            ((((in_addr_t)(a)) & 0xC0000000u) == 0x80000000u)
#define IN_CLASSB_NET           0xFFFF0000u
#define IN_CLASSB_NSHIFT        16
#define IN_CLASSB_HOST          (0xFFFFFFFFu & ~IN_CLASSB_NET)
#define IN_CLASSC_NET           0xFFFFFF00u
#define IN_CLASSC_NSHIFT        8
#define IN_CLASSC_HOST          (0xFFFFFFFFu & ~IN_CLASSC_NET)

struct in_addr {
    in_addr_t s_addr;
};

struct in6_addr {
    union {
        uint8_t s6_addr[16];
        uint32_t s6_addr32[4];
    };
};

#define IN6ADDR_ANY_INIT        { { { 0 } } }
#define IN6ADDR_LOOPBACK_INIT   { { { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1 } } }

#define SIN_ZERO_LEN            8
struct sockaddr_in {
    sa_family_t sin_family;
    in_port_t sin_port;
    struct in_addr sin_addr;
    char sin_zero[SIN_ZERO_LEN];
};

struct sockaddr_in6 {
    sa_family_t sin6_family;
    in_port_t sin6_port;
    uint32_t sin6_flowinfo;
    struct in6_addr sin6_addr;
    uint32_t sin6_scope_id;
};

struct ip_mreq {
    struct in_addr imr_multiaddr;
    struct in_addr imr_interface;
};

#endif
