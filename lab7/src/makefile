CC = gcc
CFLAGS = -std=c17 -Wall -Wextra
PROGRAMS = tcpclient tcpserver udpclient udpserver

.PHONY: all clean

all: $(PROGRAMS)

$(PROGRAMS): %: %.c args.h
	$(CC) $(CFLAGS) $< -o $@

clean:
	rm -f $(PROGRAMS)