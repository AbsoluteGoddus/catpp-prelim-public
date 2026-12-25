/* Small platform shims for libAether::Net. All socket data calls are declared
 * extern("C") in Net.xpp; this header only selects Winsock or POSIX headers and
 * provides startup, close, and timeout-wait helpers. */
#ifndef CATPP_NET_OS_H
#define CATPP_NET_OS_H

#include <stdint.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

static int32_t catpp_net_os_startup(void) {
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        return -1;
    }
    return 0;
}

static void catpp_net_os_cleanup(void) {
    WSACleanup();
}

static int32_t catpp_net_os_close(int64_t fd) {
    if (closesocket((SOCKET)fd) == 0) {
        return 0;
    }
    return -1;
}

static int32_t catpp_net_os_wait(int64_t fd, int32_t for_read, int32_t timeout_ms) {
    fd_set set;
    struct timeval tv;
    int r;
    if (timeout_ms < 0) {
        timeout_ms = 0;
    }
    FD_ZERO(&set);
    FD_SET((SOCKET)fd, &set);
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    if (for_read != 0) {
        r = select(0, &set, NULL, NULL, &tv);
    } else {
        r = select(0, NULL, &set, NULL, &tv);
    }
    if (r > 0) {
        return 1;
    }
    if (r == 0) {
        return 0;
    }
    return -1;
}
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

static int32_t catpp_net_os_startup(void) {
    return 0;
}

static void catpp_net_os_cleanup(void) {
}

static int32_t catpp_net_os_close(int64_t fd) {
    if (close((int)fd) == 0) {
        return 0;
    }
    return -1;
}

static int32_t catpp_net_os_wait(int64_t fd, int32_t for_read, int32_t timeout_ms) {
    fd_set set;
    struct timeval tv;
    int r;
    if (timeout_ms < 0) {
        timeout_ms = 0;
    }
    FD_ZERO(&set);
    FD_SET((int)fd, &set);
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    if (for_read != 0) {
        r = select((int)fd + 1, &set, NULL, NULL, &tv);
    } else {
        r = select((int)fd + 1, NULL, &set, NULL, &tv);
    }
    if (r > 0) {
        return 1;
    }
    if (r == 0) {
        return 0;
    }
    return -1;
}
#endif

#endif
