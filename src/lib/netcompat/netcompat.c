/****************************************************************************
 * WiiMC
 *
 * netcompat.c
 *
 * BSD sockets over libogc2's net_* calls, which return a negated errno
 * value instead of setting errno. See README.
 ***************************************************************************/

#include <errno.h>
#include <stdarg.h>
#include <stddef.h>
#include <gctypes.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <poll.h>

#undef fcntl

/* network.h clashes with the headers above, so declare what is used */
struct pollsd {
    s32 socket;
    u32 events;
    u32 revents;
};
s32 net_socket(u32 domain, u32 type, u32 protocol);
s32 net_close(s32 s);
s32 net_connect(s32 s, struct sockaddr *addr, socklen_t len);
s32 net_bind(s32 s, struct sockaddr *addr, socklen_t len);
s32 net_listen(s32 s, u32 backlog);
s32 net_accept(s32 s, struct sockaddr *addr, socklen_t *len);
s32 net_shutdown(s32 s, u32 how);
s32 net_send(s32 s, const void *data, size_t size, u32 flags);
s32 net_recv(s32 s, void *mem, size_t len, u32 flags);
s32 net_setsockopt(s32 s, u32 level, u32 name, const void *val, socklen_t len);
s32 net_fcntl(s32 s, u32 cmd, u32 flags);
s32 net_poll(struct pollsd *sds, s32 nsds, s32 timeout);
struct hostent *net_gethostbyname(const char *name);

/* the flag IOS takes for O_NONBLOCK */
#define IOS_O_NONBLOCK 0x04

/* IOS numbers sockets from 0 */
#define MAX_SOCKETS 32

/* the address each socket last tried to connect to, for getsockopt() */
static struct sockaddr peer[MAX_SOCKETS];
static socklen_t peerlen[MAX_SOCKETS];

static int result(s32 ret)
{
    if(ret < 0)
    {
        errno = -ret;
        return -1;
    }
    return ret;
}

int socket(int domain, int type, int protocol)
{
    return result(net_socket(domain, type, protocol));
}

int closesocket(int s)
{
    return result(net_close(s));
}

int connect(int s, const struct sockaddr *addr, socklen_t len)
{
    /* net_connect() writes the length into the address */
    struct sockaddr copy = *addr;

    if(s >= 0 && s < MAX_SOCKETS)
    {
        peer[s] = *addr;
        peerlen[s] = len;
    }

    return result(net_connect(s, &copy, len));
}

int bind(int s, const struct sockaddr *addr, socklen_t len)
{
    struct sockaddr copy = *addr;

    return result(net_bind(s, &copy, len));
}

int listen(int s, int backlog)
{
    return result(net_listen(s, backlog));
}

int accept(int s, struct sockaddr *addr, socklen_t *len)
{
    return result(net_accept(s, addr, len));
}

int shutdown(int s, int how)
{
    return result(net_shutdown(s, how));
}

ssize_t send(int s, const void *buf, size_t len, int flags)
{
    return result(net_send(s, buf, len, flags));
}

ssize_t recv(int s, void *buf, size_t len, int flags)
{
    return result(net_recv(s, buf, len, flags));
}

/*
 * libogc2 declares net_getsockopt() but doesn't have it. FFmpeg needs
 * SO_ERROR, to learn how a non-blocking connect() ended. Connecting again
 * tells: it fails with EISCONN once the socket is connected. FFmpeg does
 * without the other options.
 */
int getsockopt(int s, int level, int name, void *val, socklen_t *len)
{
    struct sockaddr copy;
    s32 ret;

    if(level != SOL_SOCKET || name != SO_ERROR || s < 0 || s >= MAX_SOCKETS ||
       !peerlen[s] || *len < sizeof(int))
    {
        errno = ENOPROTOOPT;
        return -1;
    }

    copy = peer[s];
    ret = net_connect(s, &copy, peerlen[s]);
    *(int *)val = (ret >= 0 || ret == -EISCONN) ? 0 : -ret;
    *len = sizeof(int);
    return 0;
}

int setsockopt(int s, int level, int name, const void *val, socklen_t len)
{
    return result(net_setsockopt(s, level, name, val, len));
}

int netcompat_fcntl(int s, int cmd, ...)
{
    va_list args;
    int flags;
    s32 ret;

    if(cmd == F_GETFL)
    {
        ret = net_fcntl(s, F_GETFL, 0);
        if(ret < 0)
            return result(ret);
        return (ret & IOS_O_NONBLOCK) ? O_NONBLOCK : 0;
    }

    if(cmd != F_SETFL)
        return 0; /* there is nothing to close on exec */

    va_start(args, cmd);
    flags = va_arg(args, int);
    va_end(args);

    return result(net_fcntl(s, F_SETFL, (flags & O_NONBLOCK) ? IOS_O_NONBLOCK : 0));
}

int poll(struct pollfd *fds, nfds_t nfds, int timeout)
{
    struct pollsd sds[8];
    nfds_t i;
    s32 ret;

    if(nfds > sizeof(sds) / sizeof(sds[0]))
    {
        errno = EINVAL;
        return -1;
    }

    for(i = 0; i < nfds; i++)
    {
        sds[i].socket = fds[i].fd;
        sds[i].events = fds[i].events;
        sds[i].revents = 0;
    }

    ret = net_poll(sds, nfds, timeout);

    for(i = 0; i < nfds; i++)
        fds[i].revents = sds[i].revents;

    return result(ret);
}

struct hostent *gethostbyname(const char *name)
{
    return net_gethostbyname(name);
}

/* IOS has no reverse lookup, and FFmpeg prints the number when this fails */
struct hostent *gethostbyaddr(const void *addr, socklen_t len, int type)
{
    (void)addr;
    (void)len;
    (void)type;
    return NULL;
}

struct servent *getservbyport(int port, const char *proto)
{
    (void)port;
    (void)proto;
    return NULL;
}
