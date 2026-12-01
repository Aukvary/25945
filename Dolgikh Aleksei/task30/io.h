#ifndef SOCKET_IO_H
#define SOCKET_IO_H

#include <errno.h>
#include <unistd.h>

#define DEFAULT_SOCKET "/tmp/fadeenko.sock"

static int write_all(int fd, const char* buffer, size_t length) {
    while (length != 0) {
        ssize_t bytes = write(fd, buffer, length);

        if (bytes == -1 && errno == EINTR)
            continue;
        if (bytes <= 0)
            return -1;
        buffer += bytes;
        length -= (size_t)bytes;
    }
    return 0;
}

#endif
