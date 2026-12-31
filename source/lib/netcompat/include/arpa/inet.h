#ifndef NETCOMPAT_ARPA_INET_H
#define NETCOMPAT_ARPA_INET_H

#include <netinet/in.h>

int inet_aton(const char *cp, struct in_addr *addr);
char *inet_ntoa(struct in_addr addr);

#endif
