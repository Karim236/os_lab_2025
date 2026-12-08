
#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod);

int RecvAll(int fd, void *buffer, size_t size);

bool SendAll(int fd, const void *buffer, size_t size);

#endif
