#include "io.h"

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

int main(int argc, char* argv[]) {
    const char* path = argc == 2 ? argv[1] : DEFAULT_SOCKET;
    int listener = open_listener(path, 0);
    int client = -1;
    int result = EXIT_SUCCESS;
    char buffer[4096];

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket_path]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (listener == -1) {
        perror("open listener");
        return EXIT_FAILURE;
    }

    while (!stopped && client == -1) {
        client = accept(listener, NULL, NULL);
        if (client == -1 && errno != EINTR) {
            perror("accept");
            result = EXIT_FAILURE;
            break;
        }
    }
    while (!stopped && client != -1) {
        ssize_t bytes = read(client, buffer, sizeof(buffer));

        if (bytes == -1 && errno == EINTR)
            continue;

        if (bytes <= 0) {
            if (bytes == -1) {
                perror("read socket");
                result = EXIT_FAILURE;
            }
            break;
        }

        for (ssize_t i = 0; i < bytes; ++i)
            buffer[i] = (char)toupper((unsigned char)buffer[i]);

        if (write_all(STDOUT_FILENO, buffer, (size_t)bytes) == -1) {
            perror("write stdout");
            result = EXIT_FAILURE;
            break;
        }
    }

    if (client != -1)
        close(client);

    close(listener);
    unlink(path);
    return result;
}
