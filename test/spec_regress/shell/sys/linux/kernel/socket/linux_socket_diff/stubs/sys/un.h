#ifndef __VSF_TEST_SYS_UN_H__
#define __VSF_TEST_SYS_UN_H__

#include "sys/socket.h"

struct sockaddr_un {
    sa_family_t sun_family;
    char sun_path[108];
};

#endif
