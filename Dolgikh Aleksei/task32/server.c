#include "../task30/io.h"

#include <ctype.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
static volatile sig_atomic_t stopped;

static void stop_server(int number) {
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

#ifndef FASYNC
#define FASYNC O_ASYNC
#endif

#define MAX_CLIENTS 128

static void io_notification(int number) {
    (void)number;
}

static int enable_async(int fd) {
    int flags = fcntl(fd, F_GETFL);

    if (flags == -1 || fcntl(fd, F_SETOWN, getpid()) == -1)
        return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK | FASYNC);
}

int main(int argc, char* argv[]) {
    const char* path = argc == 2 ? argv[1] : DEFAULT_SOCKET;
    int listener, clients[MAX_CLIENTS];
    int result = EXIT_SUCCESS;
    sigset_t events;
    struct sigaction action = {0};
    const struct timespec immediately = {0, 0};
    char buffer[4096];

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket_path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    sigemptyset(&events);
    sigaddset(&events, SIGIO);
    sigaddset(&events, SIGINT);
    sigaddset(&events, SIGTERM);
    action.sa_handler = io_notification;
    sigemptyset(&action.sa_mask);
    if (sigprocmask(SIG_BLOCK, &events, NULL) == -1 ||
        sigaction(SIGIO, &action, NULL) == -1) {
        perror("signals");
        return EXIT_FAILURE;
    }
    listener = open_listener(path, O_NONBLOCK);
    if (listener == -1) {
        perror("open listener");
        return EXIT_FAILURE;
    }
    if (enable_async(listener) == -1) {
        perror("enable async listener");
        close(listener);
        unlink(path);
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i < MAX_CLIENTS; ++i)
        clients[i] = -1;

    while (!stopped) {
        int progress = 0;
        int fd = accept(listener, NULL, NULL);

        if (fd != -1) {
            size_t slot = 0;

            progress = 1;
            while (slot < MAX_CLIENTS && clients[slot] != -1)
                ++slot;
            if (slot == MAX_CLIENTS) {
                fputs("Too many clients\n", stderr);
                close(fd);
            } else if (enable_async(fd) == -1) {
                perror("enable async client");
                close(fd);
            } else {
                clients[slot] = fd;
            }
        } else if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("accept");
            result = EXIT_FAILURE;
            break;
        }
        for (size_t i = 0; i < MAX_CLIENTS; ++i) {
            ssize_t bytes;

            if (clients[i] == -1)
                continue;
            bytes = read(clients[i], buffer, sizeof(buffer));
            if (bytes == -1 &&
                (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
                continue;
            progress = 1;
            if (bytes <= 0) {
                if (bytes == -1)
                    perror("read socket");
                close(clients[i]);
                clients[i] = -1;
                continue;
            }
            for (ssize_t j = 0; j < bytes; ++j)
                buffer[j] = (char)toupper((unsigned char)buffer[j]);
            if (write_all(STDOUT_FILENO, buffer, (size_t)bytes) == -1) {
                perror("write stdout");
                result = EXIT_FAILURE;
                stopped = 1;
                break;
            }
        }
        if (stopped)
            break;
        int number = progress ? sigtimedwait(&events, NULL, &immediately)
                              : sigwaitinfo(&events, NULL);
        if (number == SIGINT || number == SIGTERM)
            stopped = 1;
        else if (number == -1 && errno != EINTR && errno != EAGAIN) {
            perror("wait signal");
            result = EXIT_FAILURE;
            break;
        }
    }

    for (size_t i = 0; i < MAX_CLIENTS; ++i)
        if (clients[i] != -1)
            close(clients[i]);
    close(listener);
    unlink(path);
    return result;
}
