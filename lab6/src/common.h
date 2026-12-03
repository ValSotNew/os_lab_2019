#ifndef LAB6_COMMON_H
#define LAB6_COMMON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

/* Запрос содержит начало участка, конец и модуль. */
enum { BEGIN, END, MOD, TASK_FIELDS };

bool ReadUint64(const char *text, uint64_t *value);
uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod);

void SplitTask(const uint64_t task[TASK_FIELDS], size_t index, size_t count,
               uint64_t part[TASK_FIELDS]);

int SetSocketTimeouts(int fd);
int SendAll(int fd, const void *buffer, size_t size);
ssize_t ReadAll(int fd, void *buffer, size_t size);

#endif