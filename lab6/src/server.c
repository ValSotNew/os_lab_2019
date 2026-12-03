#define _POSIX_C_SOURCE 200809L

#include "common.h"

#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <limits.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

struct Worker {
  uint64_t task[TASK_FIELDS];
  uint64_t answer;
};

static void *CalculatePart(void *argument) {
  struct Worker *worker = argument;
  uint64_t begin = worker->task[BEGIN];
  uint64_t end = worker->task[END];
  uint64_t mod = worker->task[MOD];

  uint64_t result = 1 % mod;
  for (uint64_t number = begin; number <= end && result != 0; ++number) {
    result = MultModulo(result, number, mod);
    if (number == end) {
      break;
    }
  }

  worker->answer = result;
  return NULL;
}

static bool Calculate(const uint64_t task[TASK_FIELDS], size_t count, uint64_t *answer) {
  pthread_t *threads = calloc(count, sizeof(*threads));
  struct Worker *workers = calloc(count, sizeof(*workers));
  if (threads == NULL || workers == NULL) {
    perror("calloc");
    free(threads);
    free(workers);
    return false;
  }

  size_t started = 0;
  for (; started < count; ++started) {
    SplitTask(task, started, count, workers[started].task);
    int error = pthread_create(&threads[started], NULL, CalculatePart, &workers[started]);
    if (error != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(error));
      break;
    }
  }

  uint64_t result = 1 % task[MOD];
  for (size_t i = 0; i < started; ++i) {
    int error = pthread_join(threads[i], NULL);
    if (error != 0) {
      fprintf(stderr, "pthread_join: %s\n", strerror(error));
      exit(EXIT_FAILURE);
    }
    result = MultModulo(result, workers[i].answer, task[MOD]);
  }

  free(threads);
  free(workers);
  *answer = result;
  return started == count;
}

static void ServeConnection(int fd, size_t thread_count) {
  if (SetSocketTimeouts(fd) == -1) {
    perror("setsockopt");
    return;
  }

  for (;;) {
    uint64_t task[TASK_FIELDS];
    ssize_t received = ReadAll(fd, task, sizeof(task));
    if (received == -1) {
      perror("recv");
      return;
    }
    if (received == 0) {
      return;
    }
    if (received != sizeof(task) || task[BEGIN] == 0 || task[MOD] == 0) {
      fprintf(stderr, "Invalid task\n");
      return;
    }

    uint64_t answer;
    if (!Calculate(task, thread_count, &answer)) {
      return;
    }
    if (SendAll(fd, &answer, sizeof(answer)) == -1) {
      perror("send");
      return;
    }
    printf("[%" PRIu64 ", %" PRIu64 "], mod %" PRIu64 " -> %" PRIu64 "\n",
           task[BEGIN], task[END], task[MOD], answer);
    fflush(stdout);
  }
}

static void PrintUsage(const char *program) {
  fprintf(stderr, "Usage: %s --port PORT --tnum N\n", program);
}

int main(int argc, char **argv) {
  uint64_t port = 0;
  uint64_t thread_count = 0;

  static const struct option options[] = {
      {"port", required_argument, NULL, 'p'},
      {"tnum", required_argument, NULL, 't'},
      {NULL, 0, NULL, 0},
  };

  int option;
  while ((option = getopt_long(argc, argv, "", options, NULL)) != -1) {
    if (option == 'p' && ReadUint64(optarg, &port)) {
      continue;
    }
    if (option == 't' && ReadUint64(optarg, &thread_count)) {
      continue;
    }
    PrintUsage(argv[0]);
    return EXIT_FAILURE;
  }

  if (port == 0 || port > UINT16_MAX || thread_count == 0 ||
      thread_count > INT_MAX || optind != argc) {
    PrintUsage(argv[0]);
    return EXIT_FAILURE;
  }

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);
  if (server_fd == -1) {
    perror("socket");
    return EXIT_FAILURE;
  }

  int reuse = 1;
  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) == -1) {
    perror("setsockopt");
    close(server_fd);
    return EXIT_FAILURE;
  }

  struct sockaddr_in address = {0};
  address.sin_family = AF_INET;
  address.sin_port = htons((uint16_t)port);
  address.sin_addr.s_addr = htonl(INADDR_ANY);

  if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
    perror("bind");
    close(server_fd);
    return EXIT_FAILURE;
  }
  if (listen(server_fd, 16) == -1) {
    perror("listen");
    close(server_fd);
    return EXIT_FAILURE;
  }

  printf("Server listening at %" PRIu64 "\n", port);
  fflush(stdout);

  for (;;) {
    int client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1 && errno == EINTR) {
      continue;
    }
    if (client_fd == -1) {
      perror("accept");
      break;
    }

    ServeConnection(client_fd, (size_t)thread_count);
    close(client_fd);
  }

  close(server_fd);
  return EXIT_FAILURE;
}