#ifndef __VSF_TEST_NETDB_H__
#define __VSF_TEST_NETDB_H__

#include "sys/socket.h"

#define AI_PASSIVE              0x0001
#define AI_CANONNAME            0x0002
#define AI_NUMERICHOST          0x0004
#define AI_V4MAPPED             0x0008
#define AI_ALL                  0x0010
#define AI_ADDRCONFIG           0x0020
#define AI_NUMERICSERV          0x0400

#define NI_NUMERICHOST          1
#define NI_NUMERICSERV          2

#define EAI_BADFLAGS            (-1)
#define EAI_NONAME              (-2)
#define EAI_FAMILY              (-6)
#define EAI_MEMORY              (-10)
#define EAI_OVERFLOW            (-12)

struct hostent {
    char *h_name;
    char **h_aliases;
    int h_addrtype;
    int h_length;
    char **h_addr_list;
};

struct servent {
    char *s_name;
    char **s_aliases;
    int s_port;
    char *s_proto;
};

struct addrinfo {
    int ai_flags;
    int ai_family;
    int ai_socktype;
    int ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    char *ai_canonname;
    struct addrinfo *ai_next;
};

extern struct hostent *gethostbyname(const char *name);
extern struct hostent *gethostbyaddr(const void *addr, socklen_t len, int type);
extern int getnameinfo(const struct sockaddr *addr, socklen_t addrlen,
                       char *host, socklen_t hostlen,
                       char *serv, socklen_t servlen, int flags);
extern int getaddrinfo(const char *name, const char *service, const struct addrinfo *hints,
                       struct addrinfo **pai);
extern void freeaddrinfo(struct addrinfo *ai);

#endif
