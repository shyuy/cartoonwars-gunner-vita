#include "reimpl/net.h"
#include "utils/logger.h"

#include <psp2/kernel/threadmgr.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/unistd.h>

#define FAKE_FD 1000

int socket_offline(int domain, int type, int protocol) {
    errno = ENETDOWN;
    return -1;
}

int connect_offline(int fd, const void *addr, unsigned int len) {
    errno = ENETUNREACH;
    return -1;
}

int getaddrinfo_offline(const char *node, const char *service, const void *hints, void **res) {
    l_info("getaddrinfo(%s): offline", node ? node : "(null)");
    if (res) *res = NULL;
    return 4; // EAI_FAIL in bionic
}

void freeaddrinfo_offline(void *res) { }

int epoll_create_fake(int size) { return FAKE_FD; }
int epoll_ctl_fake(int epfd, int op, int fd, void *event) { return 0; }

int epoll_wait_fake(int epfd, void *events, int maxevents, int timeout) {
    // Never report events, but wake up often enough for asio to notice a stop.
    int ms = (timeout < 0 || timeout > 20) ? 20 : timeout;
    if (ms > 0) sceKernelDelayThread(ms * 1000);
    return 0;
}

int pipe_fake(int fds[2]) {
    fds[0] = FAKE_FD + 1;
    fds[1] = FAKE_FD + 2;
    return 0;
}

int writev_soloader(int fd, const void *iov, int count) {
    const struct { const void *base; size_t len; } *v = iov;
    int total = 0;
    for (int i = 0; i < count; i++) {
        int n = write(fd, v[i].base, v[i].len);
        if (n < 0) return total ? total : -1;
        total += n;
        if ((size_t)n < v[i].len) break;
    }
    return total;
}

// Every path the game sees is already absolute ("ux0:...").
char *realpath_soloader(const char *path, char *resolved) {
    if (!path) return NULL;
    if (!resolved) return strdup(path);
    return strcpy(resolved, path);
}

char *getcwd_soloader(char *buf, size_t size) {
    static const char cwd[] = DATA_PATH;
    size_t len = sizeof(cwd) - 1; // without the trailing slash
    if (!buf || size < len) return NULL;
    memcpy(buf, cwd, len - 1);
    buf[len - 1] = '\0';
    return buf;
}
