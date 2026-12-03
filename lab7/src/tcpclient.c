#include "args.h"

#include <arpa/inet.h>
#include <limits.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static int SendInput(int fd, char *buffer, size_t buffer_size) {
  ssize_t received;
  while ((received = read(STDIN_FILENO, buffer, buffer_size)) > 0) {
    size_t sent = 0;
    while (sent < (size_t)received) {
      ssize_t n = send(fd, buffer + sent, (size_t)received - sent, MSG_NOSIGNAL);
      if (n <= 0) {
        perror("send");
        return 1;
      }
      sent += (size_t)n;
    }
  }

  if (received == -1) {
    perror("read");
    return 1;
  }
  return 0;
}

int main(int argc, char *argv[]) {
  if (argc != 4) {
    fprintf(stderr, "Usage: %s IP PORT BUFSIZE\n", argv[0]);
    return 1;
  }

  int port = ReadNumber(argv[2], 65535);
  int buffer_size = ReadNumber(argv[3], INT_MAX);
  struct sockaddr_in address = {0};
  if (port == 0 || buffer_size == 0 ||
      inet_pton(AF_INET, argv[1], &address.sin_addr) != 1) {
    fprintf(stderr, "Expected IPv4, port 1..65535 and positive BUFSIZE\n");
    return 1;
  }
  address.sin_family = AF_INET;
  address.sin_port = htons(port);

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == -1) {
    perror("socket");
    return 1;
  }
  if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
    perror("connect");
    close(fd);
    return 1;
  }

  char *buffer = malloc(buffer_size);
  if (buffer == NULL) {
    perror("malloc");
    close(fd);
    return 1;
  }

  puts("Input message to send");
  fflush(stdout);
  int status = SendInput(fd, buffer, buffer_size);
  free(buffer);
  close(fd);
  return status;
}