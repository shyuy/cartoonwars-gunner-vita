/*
 * The game's servers are only used for rankings, gifts and save transfer. All
 * networking fails cleanly, as on a phone without a connection. epoll and pipe
 * must appear to work, because boost::asio throws if it can't create them.
 */
#ifndef SOLOADER_NET_H
#define SOLOADER_NET_H

#include <stddef.h>

int socket_offline(int domain, int type, int protocol);
int connect_offline(int fd, const void *addr, unsigned int len);
int getaddrinfo_offline(const char *node, const char *service, const void *hints, void **res);
void freeaddrinfo_offline(void *res);

int epoll_create_fake(int size);
int epoll_ctl_fake(int epfd, int op, int fd, void *event);
int epoll_wait_fake(int epfd, void *events, int maxevents, int timeout);
int pipe_fake(int fds[2]);

int writev_soloader(int fd, const void *iov, int count);
char *realpath_soloader(const char *path, char *resolved);
char *getcwd_soloader(char *buf, size_t size);

#endif
