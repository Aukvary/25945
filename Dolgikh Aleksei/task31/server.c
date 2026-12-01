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

#include <ctype.h>
#include <poll.h>
#include <stdlib.h>

#define MAX_CLIENTS 128

int main(int argc, char* argv[]) {
    const char* path = argc == 2 ? argv[1] : DEFAULT_SOCKET;
    struct pollfd sockets[MAX_CLIENTS + 1];
    char buffer[4096];
    int result = EXIT_SUCCESS;

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket_path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    for (size_t i = 0; i <= MAX_CLIENTS; ++i)
        sockets[i] = (struct pollfd){-1, POLLIN, 0};

    sockets[0].fd = open_listener(path, O_NONBLOCK);

    if (sockets[0].fd == -1) {
        perror("open listener");
        return EXIT_FAILURE;
    }

    while (!stopped) {
        if (poll(sockets, MAX_CLIENTS + 1, -1) == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            result = EXIT_FAILURE;
            break;
        }
        if (stopped)
            break;

        if (sockets[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fputs("Listening socket failed\n", stderr);
            result = EXIT_FAILURE;
            break;
        }

        if (sockets[0].revents & POLLIN) {
            int fd = accept(sockets[0].fd, NULL, NULL);

            if (fd != -1) {
                size_t slot = 1;

                while (slot <= MAX_CLIENTS && sockets[slot].fd != -1)
                    ++slot;
                if (slot > MAX_CLIENTS) {
                    fputs("Too many clients\n", stderr);
                    close(fd);
                } else if (fcntl(fd, F_SETFL, O_NONBLOCK) == -1) {
                    perror("fcntl");
                    close(fd);
                } else {
                    sockets[slot] = (struct pollfd){fd, POLLIN, 0};
                }
            } else if (
                errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK
            ) {
                perror("accept");
            }
        }
        for (size_t i = 1; i <= MAX_CLIENTS && !stopped; ++i) {
            ssize_t bytes;

            if (sockets[i].fd == -1 || sockets[i].revents == 0)
                continue;
            bytes = read(sockets[i].fd, buffer, sizeof(buffer));
            if (bytes == -1 &&
                (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK))
                continue;
            if (bytes <= 0) {
                if (bytes == -1)
                    perror("read socket");
                close(sockets[i].fd);
                sockets[i].fd = -1;
                continue;
            }
            for (ssize_t j = 0; j < bytes; ++j)
                buffer[j] = (char)toupper((unsigned char)buffer[j]);
            if (write_all(STDOUT_FILENO, buffer, (size_t)bytes) == -1) {
                perror("write stdout");
                result = EXIT_FAILURE;
                stopped = 1;
            }
        }
    }

    for (size_t i = 0; i <= MAX_CLIENTS; ++i)
        if (sockets[i].fd != -1)
            close(sockets[i].fd);
    unlink(path);
    return result;
}
