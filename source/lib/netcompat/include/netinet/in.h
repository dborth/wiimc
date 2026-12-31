#ifndef NETCOMPAT_NETINET_IN_H
#define NETCOMPAT_NETINET_IN_H

#include <sys/socket.h>

typedef uint32_t in_addr_t;
typedef uint16_t in_port_t;

struct in_addr {
    in_addr_t s_addr;
};

struct sockaddr_in {
    uint8_t sin_len;
    sa_family_t sin_family;
    in_port_t sin_port;
    struct in_addr sin_addr;
    char sin_zero[8];
};

#define IPPROTO_IP       0
#define IPPROTO_TCP      6
#define IPPROTO_UDP      17
#define INADDR_ANY       0x00000000u
#define INADDR_BROADCAST 0xffffffffu
#define INADDR_LOOPBACK  0x7f000001u
#define INADDR_NONE      0xffffffffu
#define INET_ADDRSTRLEN  16
#define IN_MULTICAST(a)  (((a) & 0xf0000000u) == 0xe0000000u)

/* the Wii is big-endian, as the network is */
#define htonl(x) ((uint32_t)(x))
#define ntohl(x) ((uint32_t)(x))
#define htons(x) ((uint16_t)(x))
#define ntohs(x) ((uint16_t)(x))

#endif
