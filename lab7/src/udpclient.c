#include "args.h"

#include <arpa/inet.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static int SendInput(int fd, const struct sockaddr_in *address, char *buffer,
                     size_t buffer_size) {
  ssize_t n;
  while ((n = read(STDIN_FILENO, buffer, buffer_size)) > 0) {
    if (sendto(fd, buffer, (size_t)n, 0, (const struct sockaddr *)address,
               sizeof(*address)) == -1) {
      perror("sendto");
      return 1;
    }

    ssize_t received = recvfrom(fd, buffer, buffer_size, MSG_TRUNC, NULL, NULL);
    if (received == -1) {
      perror("recvfrom");
      return 1;
    }
    if ((size_t)received > buffer_size) {
      fprintf(stderr, "Reply is larger than BUFSIZE\n");
      return 1;
    }

    printf("REPLY FROM SERVER= ");
    fwrite(buffer, 1, (size_t)received, stdout);
    if (received == 0 || buffer[received - 1] != '\n') {
      putchar('\n');
    }
    fflush(stdout);
  }

  if (n == -1) {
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
  int buffer_size = ReadNumber(argv[3], 65507);
  struct sockaddr_in address = {0};
  if (port == 0 || buffer_size == 0 ||
      inet_pton(AF_INET, argv[1], &address.sin_addr) != 1) {
    fprintf(stderr, "Expected IPv4, port 1..65535 and BUFSIZE 1..65507\n");
    return 1;
  }
  address.sin_family = AF_INET;
  address.sin_port = htons(port);

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd == -1) {
    perror("socket");
    return 1;
  }

  char *buffer = malloc(buffer_size);
  if (buffer == NULL) {
    perror("malloc");
    close(fd);
    return 1;
  }

  puts("Enter string");
  fflush(stdout);
  int status = SendInput(fd, &address, buffer, (size_t)buffer_size);
  free(buffer);
  close(fd);
  return status;
}