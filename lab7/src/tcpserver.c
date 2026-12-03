#include "args.h"

#include <limits.h>
#include <netinet/in.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

static void PrintConnection(int client_fd, char *buffer, size_t buffer_size) {
  ssize_t n;
  puts("connection established");
  fflush(stdout);

  while ((n = recv(client_fd, buffer, buffer_size, 0)) > 0) {
    fwrite(buffer, 1, (size_t)n, stdout);
    fflush(stdout);
  }
  if (n == -1) {
    perror("recv");
  }
}

int main(int argc, char *argv[]) {
  if (argc != 3) {
    fprintf(stderr, "Usage: %s PORT BUFSIZE\n", argv[0]);
    return 1;
  }

  int port = ReadNumber(argv[1], 65535);
  int buffer_size = ReadNumber(argv[2], INT_MAX);
  if (port == 0 || buffer_size == 0) {
    fprintf(stderr, "Expected port 1..65535 and positive BUFSIZE\n");
    return 1;
  }

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == -1) {
    perror("socket");
    return 1;
  }

  int reuse = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
    perror("setsockopt");
    close(fd);
    return 1;
  }

  struct sockaddr_in address = {0};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_ANY);
  address.sin_port = htons(port);

  if (bind(fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
    perror("bind");
    close(fd);
    return 1;
  }
  if (listen(fd, 5) == -1) {
    perror("listen");
    close(fd);
    return 1;
  }

  char *buffer = malloc(buffer_size);
  if (buffer == NULL) {
    perror("malloc");
    close(fd);
    return 1;
  }

  printf("TCP server listening on port %d\n", port);
  fflush(stdout);

  for (;;) {
    int client_fd = accept(fd, NULL, NULL);
    if (client_fd == -1 && errno == EINTR) {
      continue;
    }
    if (client_fd == -1) {
      perror("accept");
      break;
    }

    PrintConnection(client_fd, buffer, (size_t)buffer_size);
    close(client_fd);
  }

  free(buffer);
  close(fd);
  return 1;
}