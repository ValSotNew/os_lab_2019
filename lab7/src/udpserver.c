#include "args.h"

#include <arpa/inet.h>
#include <stdio.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char *argv[]) {
  if (argc != 3) {
    fprintf(stderr, "Usage: %s PORT BUFSIZE\n", argv[0]);
    return 1;
  }

  int port = ReadNumber(argv[1], 65535);
  int buffer_size = ReadNumber(argv[2], 65507);
  if (port == 0 || buffer_size == 0) {
    fprintf(stderr, "Expected port 1..65535 and BUFSIZE 1..65507\n");
    return 1;
  }

  int fd = socket(AF_INET, SOCK_DGRAM, 0);
  if (fd == -1) {
    perror("socket");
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

  char *buffer = malloc(buffer_size);
  if (buffer == NULL) {
    perror("malloc");
    close(fd);
    return 1;
  }

  printf("UDP server listening on port %d\n", port);
  fflush(stdout);

  for (;;) {
    struct sockaddr_in client;
    socklen_t client_size = sizeof(client);
    ssize_t n = recvfrom(fd, buffer, (size_t)buffer_size, MSG_TRUNC,
                         (struct sockaddr *)&client, &client_size);

    if (n == -1 && errno == EINTR) {
      continue;
    }
    if (n == -1) {
      perror("recvfrom");
      break;
    }
    if (n > buffer_size) {
      fprintf(stderr, "Datagram of %zd bytes exceeds BUFSIZE (%d)\n",
              n, buffer_size);
      continue;
    }

    char ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &client.sin_addr, ip, sizeof(ip)) != NULL) {
      printf("REQUEST FROM %s:%u: ", ip, (unsigned)ntohs(client.sin_port));
    } else {
      printf("REQUEST: ");
    }
    fwrite(buffer, 1, (size_t)n, stdout);
    if (n == 0 || buffer[n - 1] != '\n') {
      putchar('\n');
    }
    fflush(stdout);

    if (sendto(fd, buffer, (size_t)n, 0, (struct sockaddr *)&client,
               client_size) == -1) {
      perror("sendto");
    }
  }

  free(buffer);
  close(fd);
  return 1;
}