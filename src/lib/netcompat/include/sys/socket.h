#ifndef NETCOMPAT_SYS_SOCKET_H
#define NETCOMPAT_SYS_SOCKET_H

#include <stdint.h>
#include <sys/types.h>
#include <sys/time.h>
/* before the fcntl() macro below, so it doesn't rewrite the declaration */
#include <fcntl.h>

typedef uint32_t socklen_t;
typedef uint8_t sa_family_t;

/* values and layouts are those of libogc2's network.h */
#define AF_UNSPEC     0
#define AF_INET       2
#define PF_UNSPEC     AF_UNSPEC
#define PF_INET       AF_INET
#define SOCK_STREAM   1
#define SOCK_DGRAM    2
#define SOL_SOCKET    0xffff
#define SO_REUSEADDR  0x0004
#define SO_KEEPALIVE  0x0008
#define SO_SNDBUF     0x1001
#define SO_RCVBUF     0x1002
#define SO_ERROR      0x1007
#define SHUT_RD       0
#define SHUT_WR       1
#define SHUT_RDWR     2

struct sockaddr {
    uint8_t sa_len;
    sa_family_t sa_family;
    char sa_data[14];
};

struct sockaddr_storage {
    uint8_t ss_len;
    sa_family_t ss_family;
    char ss_pad1[2];
    uint32_t ss_align;
    char ss_pad2[120];
};

int socket(int domain, int type, int protocol);
int closesocket(int s);
int connect(int s, const struct sockaddr *addr, socklen_t len);
int bind(int s, const struct sockaddr *addr, socklen_t len);
int listen(int s, int backlog);
int accept(int s, struct sockaddr *addr, socklen_t *len);
int shutdown(int s, int how);
ssize_t send(int s, const void *buf, size_t len, int flags);
ssize_t recv(int s, void *buf, size_t len, int flags);
int getsockopt(int s, int level, int name, void *val, socklen_t *len);
int setsockopt(int s, int level, int name, const void *val, socklen_t len);

/* libogc2's sockets aren't newlib file descriptors */
int netcompat_fcntl(int s, int cmd, ...);
#define fcntl(...) netcompat_fcntl(__VA_ARGS__)

#endif
