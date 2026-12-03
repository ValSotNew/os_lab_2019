#include "common.h"

#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/time.h>

bool ReadUint64(const char *text, uint64_t *value) {
  if (text[0] < '0' || text[0] > '9') {
    return false;
  }

  char *end;
  errno = 0;
  uintmax_t number = strtoumax(text, &end, 10);
  if (errno == ERANGE || *end != '\0' || number > UINT64_MAX) {
    return false;
  }

  *value = (uint64_t)number;
  return true;
}

/* Сложение по модулю без переполнения, если a и b меньше mod. */
static uint64_t AddModulo(uint64_t a, uint64_t b, uint64_t mod) {
  return a >= mod - b ? a - (mod - b) : a + b;
}

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  a %= mod;
  b %= mod;
  if (a == 0 || b <= UINT64_MAX / a) {
    return (a * b) % mod;
  }

  uint64_t result = 0;
  while (b > 0) {
    if (b % 2 == 1) {
      result = AddModulo(result, a, mod);
    }
    a = AddModulo(a, a, mod);
    b /= 2;
  }
  return result;
}

void SplitTask(const uint64_t task[TASK_FIELDS], size_t index, size_t count,
               uint64_t part[TASK_FIELDS]) {
  uint64_t length = task[BEGIN] <= task[END] ? task[END] - task[BEGIN] + 1 : 0;
  uint64_t base = length / count;
  uint64_t extra = length % count;
  uint64_t part_length = base + (index < extra);

  part[MOD] = task[MOD];
  if (part_length == 0) {
    part[BEGIN] = 1;
    part[END] = 0;
    return;
  }

  uint64_t offset = base * index + (index < extra ? index : extra);
  part[BEGIN] = task[BEGIN] + offset;
  part[END] = part[BEGIN] + (part_length - 1);
}

int SetSocketTimeouts(int fd) {
  const struct timeval limit = {.tv_sec = 10, .tv_usec = 0};
  if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit)) == -1) {
    return -1;
  }
  return setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
}

int SendAll(int fd, const void *buffer, size_t size) {
  const unsigned char *bytes = buffer;

  while (size > 0) {
    ssize_t sent = send(fd, bytes, size, MSG_NOSIGNAL);
    if (sent == -1 && errno == EINTR) {
      continue;
    }
    if (sent <= 0) {
      if (sent == 0) {
        errno = EPIPE;
      }
      return -1;
    }
    bytes += sent;
    size -= (size_t)sent;
  }
  return 0;
}

ssize_t ReadAll(int fd, void *buffer, size_t size) {
  unsigned char *bytes = buffer;
  size_t used = 0;

  while (used < size) {
    ssize_t received = recv(fd, bytes + used, size - used, 0);
    if (received == -1 && errno == EINTR) {
      continue;
    }
    if (received == -1) {
      return -1;
    }
    if (received == 0) {
      break;
    }
    used += (size_t)received;
  }
  return (ssize_t)used;
}