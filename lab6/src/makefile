CC = gcc
AR = ar
CFLAGS = -std=c17 -Wall -Wextra

.PHONY: all clean

all: client server

client: client.c common.h liblab6.a
	$(CC) $(CFLAGS) -pthread $< liblab6.a -o $@

server: server.c common.h liblab6.a
	$(CC) $(CFLAGS) -pthread $< liblab6.a -o $@

liblab6.a: common.o
	$(AR) rcs $@ $<

common.o: common.c common.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f client server common.o liblab6.a