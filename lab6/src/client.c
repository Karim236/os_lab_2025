
#define _POSIX_C_SOURCE 200809L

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

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <pthread.h>

#include "common.h"

struct Server {
  char ip[255];
  int port;
};

struct ServerTask {
  struct Server server;
  uint64_t begin;
  uint64_t end;
  uint64_t mod;
  uint64_t result;
  bool success;
};

bool ConvertStringToUI64(const char *str, uint64_t *val) {
  char *end = NULL;

  if (*str == '\0' || strspn(str, "0123456789") != strlen(str))
    return false;

  errno = 0;
  unsigned long long number = strtoull(str, &end, 10);

  if (errno != 0 || end == str ||
      *end != '\0' || number > UINT64_MAX)
    return false;

  *val = (uint64_t)number;

  return true;
}

bool ReadServers(const char *path, struct Server **servers,
                 size_t *servers_num) {
  FILE *file = fopen(path, "r");

  if (file == NULL) {
    perror("fopen");
    return false;
  }

  char *line = NULL;
  size_t capacity = 0;
  bool success = true;

  while (getline(&line, &capacity, file) != -1) {
    line[strcspn(line, "\r\n")] = '\0';

    if (line[0] == '\0')
      continue;

    char *separator = strchr(line, ':');

    if (separator == NULL) {
      fprintf(stderr, "Invalid server format: %s\n", line);
      success = false;
      break;
    }

    *separator = '\0';

    uint64_t port;
    struct in_addr address;

    if (inet_pton(AF_INET, line, &address) != 1 ||
        !ConvertStringToUI64(separator + 1, &port) ||
        port == 0 || port > 65535) {
      fprintf(stderr, "Invalid server address or port\n");
      success = false;
      break;
    }

    struct Server *temp = realloc(
        *servers,
        (*servers_num + 1) * sizeof(struct Server)
    );

    if (temp == NULL) {
      fprintf(stderr, "Memory allocation failed\n");
      success = false;
      break;
    }

    *servers = temp;

    snprintf((*servers)[*servers_num].ip,
             sizeof((*servers)[*servers_num].ip),
             "%s", line);

    (*servers)[*servers_num].port = (int)port;

    (*servers_num)++;
  }

  if (ferror(file))
    success = false;

  free(line);
  fclose(file);

  if (*servers_num == 0) {
    fprintf(stderr, "No servers found\n");
    success = false;
  }

  return success;
}

void *ProcessServer(void *arg) {
  struct ServerTask *task = (struct ServerTask *)arg;

  task->success = false;

  struct sockaddr_in server = {0};

  server.sin_family = AF_INET;
  server.sin_port = htons((uint16_t)task->server.port);

  if (inet_pton(AF_INET, task->server.ip,
                &server.sin_addr) != 1) {
    fprintf(stderr, "Invalid IP address\n");
    return NULL;
  }

  int sck = socket(AF_INET, SOCK_STREAM, 0);

  if (sck < 0) {
    perror("socket");
    return NULL;
  }

  if (connect(sck, (struct sockaddr *)&server,
              sizeof(server)) < 0) {
    fprintf(stderr, "Connection failed: %s:%d\n",
            task->server.ip, task->server.port);
    close(sck);
    return NULL;
  }

  char request[sizeof(uint64_t) * 3];

  memcpy(request, &task->begin, sizeof(uint64_t));

  memcpy(request + sizeof(uint64_t),
         &task->end, sizeof(uint64_t));

  memcpy(request + 2 * sizeof(uint64_t),
         &task->mod, sizeof(uint64_t));

  if (!SendAll(sck, request, sizeof(request))) {
    fprintf(stderr, "Send failed\n");
    close(sck);
    return NULL;
  }

  char response[sizeof(uint64_t)];

  if (RecvAll(sck, response, sizeof(response)) != 1) {
    fprintf(stderr, "Receive failed\n");
    close(sck);
    return NULL;
  }

  memcpy(&task->result, response, sizeof(uint64_t));

  task->success = true;

  close(sck);

  return NULL;
}

int main(int argc, char **argv) {
  uint64_t k = 0;
  uint64_t mod = 0;

  bool k_set = false;
  bool mod_set = false;

  const char *servers_path = NULL;

  while (true) {
    static struct option options[] = {
        {"k", required_argument, 0, 0},
        {"mod", required_argument, 0, 0},
        {"servers", required_argument, 0, 0},
        {0, 0, 0, 0}
    };

    int option_index = 0;

    int c = getopt_long(argc, argv, "",
                        options, &option_index);

    if (c == -1)
      break;

    switch (c) {
    case 0:
      switch (option_index) {
      case 0:
        if (!ConvertStringToUI64(optarg, &k)) {
          fprintf(stderr, "Invalid k\n");
          return 1;
        }

        k_set = true;
        break;

      case 1:
        if (!ConvertStringToUI64(optarg, &mod) ||
            mod == 0) {
          fprintf(stderr, "Invalid mod\n");
          return 1;
        }

        mod_set = true;
        break;

      case 2:
        servers_path = optarg;
        break;
      }
      break;

    default:
      fprintf(stderr, "Unknown argument\n");
      return 1;
    }
  }

  if (!k_set || !mod_set || servers_path == NULL ||
      optind != argc) {
    fprintf(stderr,
            "Using: %s --k 1000 --mod 5 --servers /path/to/file\n",
            argv[0]);
    return 1;
  }

  signal(SIGPIPE, SIG_IGN);

  struct Server *servers = NULL;
  size_t servers_num = 0;

  if (!ReadServers(servers_path, &servers, &servers_num)) {
    free(servers);
    return 1;
  }

  printf("Servers loaded: %zu\n", servers_num);

  if (k == 0) {
    printf("answer: %" PRIu64 "\n", 1 % mod);
    free(servers);
    return 0;
  }

  size_t workers = servers_num;

  if (k < workers)
    workers = (size_t)k;

  pthread_t *threads = calloc(workers, sizeof(pthread_t));

  struct ServerTask *tasks =
      calloc(workers, sizeof(struct ServerTask));

  if (threads == NULL || tasks == NULL) {
    fprintf(stderr, "Memory allocation failed\n");
    free(threads);
    free(tasks);
    free(servers);
    return 1;
  }

  uint64_t base = k / workers;
  uint64_t remainder = k % workers;

  size_t created = 0;

  for (size_t i = 0; i < workers; i++) {
    uint64_t offset =
        i * base + (i < remainder ? i : remainder);

    uint64_t length =
        base + (i < remainder ? 1 : 0);

    tasks[i].server = servers[i];
    tasks[i].begin = offset + 1;
    tasks[i].end = tasks[i].begin + (length - 1);
    tasks[i].mod = mod;

    printf("Server %s:%d -> range %" PRIu64
           " - %" PRIu64 "\n",
           tasks[i].server.ip,
           tasks[i].server.port,
           tasks[i].begin,
           tasks[i].end);

    if (pthread_create(&threads[i], NULL,
                       ProcessServer, &tasks[i]) != 0) {
      fprintf(stderr, "pthread_create failed\n");
      break;
    }

    created++;
  }

  uint64_t answer = 1 % mod;
  bool success = (created == workers);

  for (size_t i = 0; i < created; i++) {
    if (pthread_join(threads[i], NULL) != 0) {
      fprintf(stderr, "pthread_join failed\n");
      exit(1);
    }

    if (!tasks[i].success) {
      success = false;
      continue;
    }

    printf("Server %s:%d -> result: %" PRIu64 "\n",
           tasks[i].server.ip,
           tasks[i].server.port,
           tasks[i].result);

    answer = MultModulo(answer, tasks[i].result, mod);
  }

  free(threads);
  free(tasks);
  free(servers);

  if (!success) {
    fprintf(stderr, "Calculation failed\n");
    return 1;
  }

  printf("answer: %" PRIu64 "\n", answer);

  return 0;
}
