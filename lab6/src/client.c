#define _POSIX_C_SOURCE 200809L

#include "common.h"

#include <arpa/inet.h>
#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct Server {
  struct sockaddr_in address;
  uint64_t task[TASK_FIELDS];
  uint64_t answer;
  int error;
};

static bool ReadAddress(char *line, struct sockaddr_in *address) {
  char *separator = strchr(line, ':');
  uint64_t port;

  if (separator == NULL || !ReadUint64(separator + 1, &port) ||
      port == 0 || port > UINT16_MAX) {
    return false;
  }

  *separator = '\0';
  if (inet_pton(AF_INET, line, &address->sin_addr) != 1) {
    return false;
  }

  address->sin_family = AF_INET;
  address->sin_port = htons((uint16_t)port);
  return true;
}

static bool LoadServers(const char *path, struct Server **servers, size_t *count) {
  FILE *file = fopen(path, "r");
  if (file == NULL) {
    perror(path);
    return false;
  }

  char *line = NULL;
  size_t line_capacity = 0;
  size_t line_number = 0;
  size_t capacity = 0;
  bool ok = true;

  while (getline(&line, &line_capacity, file) != -1) {
    ++line_number;
    line[strcspn(line, "\r\n")] = '\0';
    if (line[0] == '\0') {
      continue;
    }

    struct Server server = {0};
    if (!ReadAddress(line, &server.address)) {
      fprintf(stderr, "%s:%zu: expected IPv4:port\n", path, line_number);
      ok = false;
      break;
    }

    if (*count == capacity) {
      size_t new_capacity = capacity ? capacity * 2 : 4;
      struct Server *grown = realloc(*servers, new_capacity * sizeof(*grown));
      if (grown == NULL) {
        perror("realloc");
        ok = false;
        break;
      }
      *servers = grown;
      capacity = new_capacity;
    }
    (*servers)[(*count)++] = server;
  }

  if (ferror(file) || !feof(file)) {
    if (ok) {
      perror(path);
    }
    ok = false;
  }
  free(line);
  fclose(file);

  if (ok && *count == 0) {
    fprintf(stderr, "%s: no servers listed\n", path);
    return false;
  }
  return ok;
}

static void *RequestPart(void *argument) {
  struct Server *server = argument;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd == -1) {
    server->error = errno;
    return NULL;
  }

  if (SetSocketTimeouts(fd) == -1 ||
      connect(fd, (struct sockaddr *)&server->address, sizeof(server->address)) == -1 ||
      SendAll(fd, server->task, sizeof(server->task)) == -1) {
    server->error = errno;
  } else {
    ssize_t received = ReadAll(fd, &server->answer, sizeof(server->answer));
    if (received == -1) {
      server->error = errno;
    } else if (received != sizeof(server->answer) || server->answer >= server->task[MOD]) {
      server->error = EPROTO;
    }
  }

  close(fd);
  return NULL;
}

static void PrintUsage(const char *program) {
  fprintf(stderr, "Usage: %s --k N --mod N --servers FILE\n", program);
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t mod = 0;
  const char *path = NULL;
  bool has_k = false;

  static const struct option options[] = {
      {"k", required_argument, NULL, 'k'},
      {"mod", required_argument, NULL, 'm'},
      {"servers", required_argument, NULL, 's'},
      {NULL, 0, NULL, 0},
  };

  int option;
  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    if (option == 'k' && ReadUint64(optarg, &k)) {
      has_k = true;
    } else if (option == 'm' && ReadUint64(optarg, &mod)) {
      continue;
    } else if (option == 's') {
      path = optarg;
    } else {
      PrintUsage(argv[0]);
      return EXIT_FAILURE;
    }
  }

  if (!has_k || mod == 0 || path == NULL || optind != argc) {
    PrintUsage(argv[0]);
    return EXIT_FAILURE;
  }

  struct Server *servers = NULL;
  size_t count = 0;
  if (!LoadServers(path, &servers, &count)) {
    free(servers);
    return EXIT_FAILURE;
  }

  pthread_t *threads = calloc(count, sizeof(*threads));
  if (threads == NULL) {
    perror("calloc");
    free(servers);
    return EXIT_FAILURE;
  }

  uint64_t task[TASK_FIELDS] = {1, k, mod};
  size_t started = 0;
  for (; started < count; ++started) {
    SplitTask(task, started, count, servers[started].task);
    int error = pthread_create(&threads[started], NULL, RequestPart, &servers[started]);
    if (error != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(error));
      break;
    }
  }

  bool ok = started == count;
  uint64_t result = 1 % mod;
  for (size_t i = 0; i < started; ++i) {
    int error = pthread_join(threads[i], NULL);
    if (error != 0) {
      fprintf(stderr, "pthread_join: %s\n", strerror(error));
      return EXIT_FAILURE;
    }
    if (servers[i].error != 0) {
      char ip[INET_ADDRSTRLEN];
      inet_ntop(AF_INET, &servers[i].address.sin_addr, ip, sizeof(ip));
      fprintf(stderr, "%s:%u: %s\n", ip, (unsigned)ntohs(servers[i].address.sin_port),
              strerror(servers[i].error));
      ok = false;
    } else {
      result = MultModulo(result, servers[i].answer, mod);
    }
  }

  free(threads);
  free(servers);
  if (!ok) {
    return EXIT_FAILURE;
  }

  printf("answer: %" PRIu64 "\n", result);
  return EXIT_SUCCESS;
}