#ifndef NETCOMPAT_POLL_H
#define NETCOMPAT_POLL_H

#define POLLRDNORM 0x0001
#define POLLRDBAND 0x0002
#define POLLPRI    0x0004
#define POLLWRNORM 0x0008
#define POLLWRBAND 0x0010
#define POLLERR    0x0020
#define POLLHUP    0x0040
#define POLLNVAL   0x0080
#define POLLIN     (POLLRDNORM | POLLRDBAND)
#define POLLOUT    POLLWRNORM

typedef unsigned int nfds_t;

struct pollfd {
    int fd;
    short events;
    short revents;
};

/* linked as netcompat_poll: libsmb2 has a poll() of its own */
int poll(struct pollfd *fds, nfds_t nfds, int timeout) __asm__("netcompat_poll");

#endif
