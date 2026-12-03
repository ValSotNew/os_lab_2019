#ifndef LAB7_ARGS_H
#define LAB7_ARGS_H

#include <errno.h>
#include <stdlib.h>

static int ReadNumber(const char *text, int maximum) {
  char *end;
  errno = 0;
  long value = strtol(text, &end, 10);

  if (errno == ERANGE || end == text || *end != '\0' ||
      value < 1 || value > maximum) {
    return 0;
  }
  return (int)value;
}

#endif