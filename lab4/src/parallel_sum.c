
#include <errno.h>
#include <getopt.h>
#include <inttypes.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sum.h"
#include "utils.h"

struct SumArgs {
    int *array;
    size_t begin;
    size_t end;
    int64_t sum;
};

static int ParsePositive(const char *text) {
    char *endptr;
    errno = 0;

    long value = strtol(text, &endptr, 10);

    if (errno != 0 || endptr == text ||
        *endptr != '\0' || value <= 0 || value > INT_MAX) {
        return -1;
    }

    return (int)value;
}

void *ThreadSum(void *args) {
    struct SumArgs *sum_args = (struct SumArgs *)args;
    sum_args->sum = Sum(sum_args->array,
                        sum_args->begin,
                        sum_args->end);
    return NULL;
}

int main(int argc, char **argv) {
    int threads_num = 0;
    int array_size = 0;
    int seed = 0;

    static struct option options[] = {
        {"threads_num", required_argument, 0, 't'},
        {"seed", required_argument, 0, 's'},
        {"array_size", required_argument, 0, 'a'},
        {0, 0, 0, 0}
    };

    int c;
    while ((c = getopt_long(argc, argv, "", options, NULL)) != -1) {
        switch (c) {
            case 't':
                threads_num = ParsePositive(optarg);
                break;
            case 's':
                seed = ParsePositive(optarg);
                break;
            case 'a':
                array_size = ParsePositive(optarg);
                break;
            default:
                return 1;
        }
    }

    if (threads_num <= 0 || array_size <= 0 || seed <= 0 ||
        threads_num > array_size || optind != argc) {
        fprintf(stderr,
            "Usage: %s --threads_num N --seed N --array_size N\n",
            argv[0]);
        return 1;
    }

    // Generate array BEFORE starting time measurement
    int *array = malloc((size_t)array_size * sizeof(*array));
    if (array == NULL) {
        perror("malloc");
        return 1;
    }

    GenerateArray(array, (unsigned int)array_size,
                  (unsigned int)seed);

    pthread_t *threads = calloc((size_t)threads_num,
                                sizeof(*threads));
    struct SumArgs *args = calloc((size_t)threads_num,
                                  sizeof(*args));

    if (threads == NULL || args == NULL) {
        perror("calloc");
        free(threads);
        free(args);
        free(array);
        return 1;
    }

    struct timespec start_time, finish_time;

    if (clock_gettime(CLOCK_MONOTONIC, &start_time) != 0) {
        perror("clock_gettime");
        free(threads);
        free(args);
        free(array);
        return 1;
    }

    // Create threads
    int created = 0;
    for (int i = 0; i < threads_num; i++) {
        args[i].array = array;
        args[i].begin = (size_t)i * array_size / threads_num;
        args[i].end = (size_t)(i + 1) * array_size / threads_num;
        args[i].sum = 0;

        int rc = pthread_create(&threads[i], NULL,
                                ThreadSum, &args[i]);

        if (rc != 0) {
            fprintf(stderr, "pthread_create: %s\n", strerror(rc));
            break;
        }

        created++;
    }

    // Wait for threads and collect results
    int64_t total_sum = 0;
    int failed = (created != threads_num);

    for (int i = 0; i < created; i++) {
        int rc = pthread_join(threads[i], NULL);

        if (rc != 0) {
            fprintf(stderr, "pthread_join: %s\n", strerror(rc));
            failed = 1;
        } else {
            total_sum += args[i].sum;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &finish_time) != 0) {
        perror("clock_gettime");
        failed = 1;
    }

    if (!failed) {
        double elapsed_ms =
            (finish_time.tv_sec - start_time.tv_sec) * 1000.0 +
            (finish_time.tv_nsec - start_time.tv_nsec) / 1000000.0;

        printf("Total: %" PRId64 "\n", total_sum);
        printf("Elapsed time: %.3f ms\n", elapsed_ms);
    }

    free(threads);
    free(args);
    free(array);

    return failed ? 1 : 0;
}
