#include <ctype.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>

#include <getopt.h>

#include "find_min_max.h"
#include "utils.h"

#include <signal.h>
#include <errno.h>

volatile sig_atomic_t timeout_expired = 0;

void handle_alarm(int signum) {
    (void)signum;
    timeout_expired = 1;
}

int main(int argc, char **argv) {
  int seed = -1;
  int array_size = -1;
  int pnum = -1;
  bool with_files = false;
  int timeout = 0;

  while (true) {
    static struct option options[] = {{"seed", required_argument, 0, 0},
                                      {"array_size", required_argument, 0, 0},
                                      {"pnum", required_argument, 0, 0},
                                      {"by_files", no_argument, 0, 'f'},
                                      {"timeout", required_argument, 0, 0},
                                      {0, 0, 0, 0}};

    int option_index = 0;
    int c = getopt_long(argc, argv, "f", options, &option_index);

    if (c == -1) break;

    switch (c) {
      case 0:
        switch (option_index) {
          case 0:
              seed = atoi(optarg);

              if (seed <= 0) {
                  fprintf(stderr, "Error: seed must be positive\n");
                  return 1;
              }

              break;
          case 1:
              array_size = atoi(optarg);

              if (array_size <= 0) {
                  fprintf(stderr, "Error: array_size must be positive\n");
                  return 1;
              }

              break;
          case 2:
              pnum = atoi(optarg);

              if (pnum <= 0) {
                  fprintf(stderr, "Error: pnum must be positive\n");
                  return 1;
              }

              break;
          case 3:
            with_files = true;
            break;
          case 4:
            timeout = atoi(optarg);
            if (timeout <= 0){
                fprintf(stderr, "Error: timeout must be positive\n");
                return 1;
              }

              break;

          default:
            printf("Index %d is out of options\n", option_index);


        }
        break;
      case 'f':
        with_files = true;
        break;

      case '?':
        break;

      default:
        printf("getopt returned character code 0%o?\n", c);
    }
  }

  if (optind < argc) {
    printf("Has at least one no option argument\n");
    return 1;
  }

  if (seed == -1 || array_size == -1 || pnum == -1) {
    printf("Usage: %s --seed \"num\" --array_size \"num\" --pnum \"num\" \n",
           argv[0]);
    return 1;
  }

  if (pnum > array_size) {
    fprintf(stderr, "Error: pnum cannot exceed array_size\n");
    return 1;
}

  int *array = malloc(sizeof(int) * array_size);
  GenerateArray(array, array_size, seed);
  int active_child_processes = 0;
  pid_t child_pids[pnum];


  struct timeval start_time;
  gettimeofday(&start_time, NULL);

int pipes[pnum][2];

if (!with_files) {
    for (int j = 0; j < pnum; j++) {
        if (pipe(pipes[j]) == -1) {
            perror("pipe");
            return 1;
        }
    }
}

  for (int i = 0; i < pnum; i++) {
    pid_t child_pid = fork();
    if (child_pid >= 0) {
        // successful fork
        if (child_pid > 0) {
            child_pids[i] = child_pid;
            active_child_processes++;
        }

        if (child_pid == 0) {
        // child process
        int begin = i * array_size / pnum;
        int end = (i + 1) * array_size / pnum;

        struct MinMax local_result = GetMinMax(array, begin, end);
        // parallel somehow

        if (with_files) {
          char filename[64];
      snprintf(filename, sizeof(filename), "result_%d.txt", i);

      FILE *file = fopen(filename, "w");

      if (file == NULL) {
          perror("fopen");
          _exit(1);
      }

      if (fprintf(file, "%d %d\n", local_result.min, local_result.max) < 0) {
          perror("fprintf");
          fclose(file);
          _exit(1);
      }

      if (fclose(file) == EOF) {
          perror("fclose");
          _exit(1);
      }
        } else {
          for (int j = 0; j < pnum; j++) {
              close(pipes[j][0]);

              if (j != i) {
                  close(pipes[j][1]);
              }
          }

          ssize_t written = write(
              pipes[i][1],
              &local_result,
              sizeof(local_result)
          );

          if (written != sizeof(local_result)) {
              fprintf(stderr, "Failed to write result to pipe\n");
              close(pipes[i][1]);
              _exit(1);
          }

          close(pipes[i][1]);
                  }
          return 0;
        }

    } else {
      printf("Fork failed!\n");
      return 1;
    }
  }

  if (!with_files) {
    for (int j = 0; j < pnum; j++) {
        close(pipes[j][1]);
    }
}

// Install handler and start timer only when timeout is specified
if (timeout > 0) {
    if (signal(SIGALRM, handle_alarm) == SIG_ERR) {
        perror("signal");
        return 1;
    }

    alarm(timeout);
}

// Wait for child processes
while (active_child_processes > 0 && !timeout_expired) {
    pid_t finished_pid = waitpid(
        -1, NULL, timeout > 0 ? WNOHANG : 0
    );

    if (finished_pid > 0) {
        active_child_processes--;

        for (int i = 0; i < pnum; i++) {
            if (child_pids[i] == finished_pid) {
                child_pids[i] = 0;
                break;
            }
        }
    } else if (finished_pid == 0) {
        usleep(10000);
    } else {
        if (errno == EINTR) {
            continue;
        }

        perror("waitpid");
        return 1;
    }
}

// Cancel timer
if (timeout > 0) {
    alarm(0);
}

// Kill unfinished children if timeout expired
if (timeout_expired) {
    fprintf(stderr, "Timeout exceeded: %d seconds\n", timeout);

    for (int i = 0; i < pnum; i++) {
        if (child_pids[i] > 0) {
            if (kill(child_pids[i], SIGKILL) == -1) {
                perror("kill");
            }
        }
    }

    // Reap remaining child processes
    for (int i = 0; i < pnum; i++) {
        if (child_pids[i] > 0) {
            while (waitpid(child_pids[i], NULL, 0) == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("waitpid");
                break;
            }
        }
    }

    if (!with_files) {
        for (int i = 0; i < pnum; i++) {
            close(pipes[i][0]);
        }
    } else {
        for (int i = 0; i < pnum; i++) {
            char filename[64];
            snprintf(filename, sizeof(filename),
                     "result_%d.txt", i);
            remove(filename);
        }
    }

    free(array);
    return 1;
}

  struct MinMax min_max;
  min_max.min = INT_MAX;
  min_max.max = INT_MIN;

  for (int i = 0; i < pnum; i++) {
    int min = INT_MAX;
    int max = INT_MIN;

    if (with_files) {
      char filename[64];
      snprintf(filename, sizeof(filename), "result_%d.txt", i);

      FILE *file = fopen(filename, "r");

      if (file == NULL) {
          perror("fopen");
          return 1;
      }

      if (fscanf(file, "%d %d", &min, &max) != 2) {
          fprintf(stderr, "Failed to read result from file\n");
          fclose(file);
          return 1;
      }

      if (fclose(file) == EOF) {
          perror("fclose");
          return 1;
      }

      if (remove(filename) != 0) {
          perror("remove");
          return 1;
      }

    } else {
      struct MinMax received;

      ssize_t bytes_read = read(
          pipes[i][0],
          &received,
          sizeof(received)
      );

      close(pipes[i][0]);

      if (bytes_read != sizeof(received)) {
          fprintf(stderr, "Failed to read result from pipe\n");
          return 1;
      }

      min = received.min;
      max = received.max;
    }

    if (min < min_max.min) min_max.min = min;
    if (max > min_max.max) min_max.max = max;
  }

  struct timeval finish_time;
  gettimeofday(&finish_time, NULL);

  double elapsed_time = (finish_time.tv_sec - start_time.tv_sec) * 1000.0;
  elapsed_time += (finish_time.tv_usec - start_time.tv_usec) / 1000.0;

  free(array);

  printf("Min: %d\n", min_max.min);
  printf("Max: %d\n", min_max.max);
  printf("Elapsed time: %fms\n", elapsed_time);
  fflush(NULL);
  return 0;
}
