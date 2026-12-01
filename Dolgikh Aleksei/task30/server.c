#include "server.h"

#include <ctype.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    const char* path = argc == 2 ? argv[1] : DEFAULT_SOCKET;
    int listener, client = -1, result = EXIT_SUCCESS;
    char buffer[4096];

    if (argc > 2) {
        fprintf(stderr, "Usage: %s [socket_path]\n", argv[0]);
        return EXIT_FAILURE;
    }
    listener = open_listener(path, 0);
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
