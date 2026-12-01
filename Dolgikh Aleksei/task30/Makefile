CC = gcc
CFLAGS = -std=c11 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -D__EXTENSIONS__ -Wall -Wextra -Wpedantic
LDLIBS =

all: server client

server: server.c io.h
	$(CC) $(CFLAGS) server.c -o server 

client: client.c io.h
	$(CC) $(CFLAGS) client.c -o client

clean:
	rm -f server client
