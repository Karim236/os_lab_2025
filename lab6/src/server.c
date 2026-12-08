
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>

#include <getopt.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>

#include <pthread.h>

#include "common.h"

struct FactorialArgs {
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
};

uint64_t Factorial(const struct FactorialArgs *args) {
  uint64_t ans = 1 % args->mod;

  for (uint64_t i = args->begin; i <= args->end; i++) {
    ans = MultModulo(ans, i, args->mod);

    if (i == args->end)
      break;
  }

  return ans;
}

void *ThreadFactorial(void *args) {
  struct FactorialArgs *fargs = (struct FactorialArgs *)args;

  fargs->result = Factorial(fargs);

  return NULL;
}

bool ParsePositiveInt(const char *str, int max, int *value) {
  char *end;
  errno = 0;

  long number = strtol(str, &end, 10);

  if (errno != 0 || end == str || *end != '\0' ||
      number <= 0 || number > max)
    return false;

  *value = (int)number;
  return true;
}

int main(int argc, char **argv) {
  int tnum = -1;
  int port = -1;

  while (true) {
    static struct option options[] = {
        {"port", required_argument, 0, 0},
        {"tnum", required_argument, 0, 0},
        {0, 0, 0, 0}
    };

    int option_index = 0;
    int c = getopt_long(argc, argv, "", options, &option_index);

    if (c == -1)
      break;

    switch (c) {
    case 0:
      switch (option_index) {
      case 0:
        if (!ParsePositiveInt(optarg, 65535, &port)) {
          fprintf(stderr, "Invalid port\n");
          return 1;
        }
        break;

      case 1:
        if (!ParsePositiveInt(optarg, INT_MAX, &tnum)) {
          fprintf(stderr, "Invalid thread number\n");
          return 1;
        }
        break;
      }
      break;

    default:
      fprintf(stderr, "Unknown argument\n");
      return 1;
    }
  }

  if (port == -1 || tnum == -1 || optind != argc) {
    fprintf(stderr, "Using: %s --port 20001 --tnum 4\n",
            argv[0]);
    return 1;
  }

  signal(SIGPIPE, SIG_IGN);

  int server_fd = socket(AF_INET, SOCK_STREAM, 0);

  if (server_fd < 0) {
    perror("socket");
    return 1;
  }

  struct sockaddr_in server = {0};

  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)port);
  server.sin_addr.s_addr = htonl(INADDR_ANY);

  int opt_val = 1;

  if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR,
                 &opt_val, sizeof(opt_val)) < 0) {
    perror("setsockopt");
    close(server_fd);
    return 1;
  }

  if (bind(server_fd, (struct sockaddr *)&server,
           sizeof(server)) < 0) {
    perror("bind");
    close(server_fd);
    return 1;
  }

  if (listen(server_fd, 128) < 0) {
    perror("listen");
    close(server_fd);
    return 1;
  }

  printf("Server listening at %d\n", port);

  while (true) {
    struct sockaddr_in client;
    socklen_t client_len = sizeof(client);

    int client_fd = accept(
        server_fd,
        (struct sockaddr *)&client,
        &client_len
    );

    if (client_fd < 0) {
      perror("accept");
      continue;
    }

    while (true) {
      char from_client[sizeof(uint64_t) * 3];

      int status = RecvAll(client_fd, from_client,
                           sizeof(from_client));

      if (status == 0)
        break;

      if (status < 0) {
        fprintf(stderr, "Client read failed\n");
        break;
      }

      uint64_t begin = 0;
      uint64_t end = 0;
      uint64_t mod = 0;

      memcpy(&begin, from_client, sizeof(uint64_t));
      memcpy(&end, from_client + sizeof(uint64_t),
             sizeof(uint64_t));
      memcpy(&mod, from_client + 2 * sizeof(uint64_t),
             sizeof(uint64_t));

      if (mod == 0 || begin == 0) {
        fprintf(stderr, "Invalid task\n");
        break;
      }

      printf("Receive: %" PRIu64 " %" PRIu64 " %" PRIu64 "\n",
             begin, end, mod);

      uint64_t total = 1 % mod;

      if (begin <= end) {
        uint64_t count = end - begin + 1;

        int workers = tnum;

        if (count < (uint64_t)workers)
          workers = (int)count;

        pthread_t *threads = calloc(workers, sizeof(pthread_t));
        struct FactorialArgs *args =
            calloc(workers, sizeof(struct FactorialArgs));

        if (threads == NULL || args == NULL) {
          fprintf(stderr, "Memory allocation failed\n");
          free(threads);
          free(args);
          break;
        }

        uint64_t base = count / workers;
        uint64_t remainder = count % workers;

        int created = 0;

        for (int i = 0; i < workers; i++) {
          uint64_t offset =
              (uint64_t)i * base +
              ((uint64_t)i < remainder ? (uint64_t)i : remainder);

          uint64_t length =
              base + ((uint64_t)i < remainder ? 1 : 0);

          args[i].begin = begin + offset;
          args[i].end = args[i].begin + (length - 1);
          args[i].mod = mod;
          args[i].result = 1 % mod;

          if (pthread_create(&threads[i], NULL,
                             ThreadFactorial, &args[i]) != 0) {
            fprintf(stderr, "Error: pthread_create failed\n");
            break;
          }

          created++;
        }

        for (int i = 0; i < created; i++) {
          if (pthread_join(threads[i], NULL) != 0) {
            fprintf(stderr, "Error: pthread_join failed\n");
            exit(1);
          }

          total = MultModulo(total, args[i].result, mod);
        }

        free(threads);
        free(args);

        if (created != workers)
          break;
      }

      printf("Total: %" PRIu64 "\n", total);

      char buffer[sizeof(total)];

      memcpy(buffer, &total, sizeof(total));

      if (!SendAll(client_fd, buffer, sizeof(buffer))) {
        fprintf(stderr, "Can't send data to client\n");
        break;
      }
    }

    shutdown(client_fd, SHUT_RDWR);
    close(client_fd);
  }

  return 0;
}
