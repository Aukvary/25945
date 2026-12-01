#include "io.h"

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>

int main(int argc, char* argv[]) {
    struct sockaddr_un address = {0};
    struct sigaction action = {0};
    const char* path = argc >= 2 ? argv[1] : DEFAULT_SOCKET;
    int input = STDIN_FILENO;
    int fd;
    int result = EXIT_SUCCESS;
    char buffer[4096];
    ssize_t bytes;

    if (argc > 3 || strlen(path) >= sizeof(address.sun_path)) {
        fprintf(stderr, "Usage: %s [socket_path [file]]\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (argc == 3) {
        input = open(argv[2], O_RDONLY);
        if (input == -1) {
            perror(argv[2]);
            return EXIT_FAILURE;
        }
    }

    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGPIPE, &action, NULL) == -1) {
        perror("sigaction");
        if (input != STDIN_FILENO)
            close(input);
        return EXIT_FAILURE;
    }

    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, path);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (fd == -1 ||
        connect(fd, (struct sockaddr*)&address, sizeof(address)) == -1) {
        perror(fd == -1 ? "socket" : "connect");
        if (fd != -1)
            close(fd);
        if (input != STDIN_FILENO)
            close(input);
        return EXIT_FAILURE;
    }

    for (;;) {
        bytes = read(input, buffer, sizeof(buffer));
        if (bytes == -1 && errno == EINTR)
            continue;
        if (bytes <= 0)
            break;
        if (write_all(fd, buffer, (size_t)bytes) == -1) {
            perror("write socket");
            result = EXIT_FAILURE;
            break;
        }
    }

    if (bytes == -1) {
        perror("read input");
        result = EXIT_FAILURE;
    }

    close(fd);

    if (input != STDIN_FILENO)
        close(input);
    return result;
}
