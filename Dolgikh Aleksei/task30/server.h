#ifndef SOCKET_SERVER_H
#define SOCKET_SERVER_H

#include "io.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

static volatile sig_atomic_t stopped;

static void stop_server(int number) {
    (void)number;
    stopped = 1;
}

static int open_listener(const char* path, int flags) {
    struct sockaddr_un address = {0};
    struct sigaction action = {0};
    int fd;

    if (strlen(path) >= sizeof(address.sun_path)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    action.sa_handler = stop_server;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1)
        return -1;
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, path);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1)
        return -1;
    if ((flags != 0 && fcntl(fd, F_SETFL, flags) == -1) ||
        bind(fd, (struct sockaddr*)&address, sizeof(address)) == -1) {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    if (listen(fd, 16) == -1) {
        int error = errno;
        close(fd);
        unlink(path);
        errno = error;
        return -1;
    }
    fprintf(stderr, "Listening: %s\n", path);
    return fd;
}

#endif
