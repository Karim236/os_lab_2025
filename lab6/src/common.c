
#include "common.h"

#include <errno.h>
#include <sys/socket.h>

static uint64_t AddModulo(uint64_t a, uint64_t b, uint64_t mod) {
  return a >= mod - b ? a - (mod - b) : a + b;
}

uint64_t MultModulo(uint64_t a, uint64_t b, uint64_t mod) {
  uint64_t result = 0;
  a = a % mod;

  while (b > 0) {
    if (b % 2 == 1)
      result = AddModulo(result, a, mod);

    a = AddModulo(a, a, mod);
    b /= 2;
  }

  return result;
}

int RecvAll(int fd, void *buffer, size_t size) {
  size_t received = 0;

  while (received < size) {
    ssize_t n = recv(fd, (char *)buffer + received,
                     size - received, 0);

    if (n == 0)
      return received == 0 ? 0 : -1;

    if (n < 0) {
      if (errno == EINTR)
        continue;

      return -1;
    }

    received += n;
  }

  return 1;
}

bool SendAll(int fd, const void *buffer, size_t size) {
  size_t sent = 0;

  while (sent < size) {
    ssize_t n = send(fd, (const char *)buffer + sent,
                     size - sent, 0);

    if (n < 0 && errno == EINTR)
      continue;

    if (n <= 0)
      return false;

    sent += n;
  }

  return true;
}
