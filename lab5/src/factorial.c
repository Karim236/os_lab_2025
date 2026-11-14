
#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    long long start;
    long long end;
    int mod;
} ThreadData;

long long result = 1;
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

void *calculate_factorial(void *arg) {
    ThreadData *data = (ThreadData *)arg;
    long long local_result = 1;

    for (long long i = data->start; i <= data->end; i++) {
        local_result = (local_result * i) % data->mod;
    }

    pthread_mutex_lock(&mutex);
    result = (result * local_result) % data->mod;
    pthread_mutex_unlock(&mutex);

    return NULL;
}

int parse_number(const char *text, int min, int *value) {
    char *end;
    errno = 0;
    long number = strtol(text, &end, 10);

    if (errno != 0 || end == text || *end != '\0' ||
        number < min || number > INT_MAX) {
        return 0;
    }

    *value = (int)number;
    return 1;
}

int main(int argc, char *argv[]) {
    int k, pnum, mod;

    if (argc != 5 ||
        strcmp(argv[1], "-k") != 0 ||
        strncmp(argv[3], "--pnum=", 7) != 0 ||
        strncmp(argv[4], "--mod=", 6) != 0 ||
        !parse_number(argv[2], 0, &k) ||
        !parse_number(argv[3] + 7, 1, &pnum) ||
        !parse_number(argv[4] + 6, 1, &mod)) {
        fprintf(stderr,
                "Usage: %s -k N --pnum=N --mod=N\n", argv[0]);
        return 1;
    }

    pthread_t *threads = malloc(pnum * sizeof(*threads));
    ThreadData *data = malloc(pnum * sizeof(*data));

    if (threads == NULL || data == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        free(threads);
        free(data);
        return 1;
    }

    result = 1 % mod;

    int created = 0;

    for (int i = 0; i < pnum; i++) {
        data[i].start = 1 + (long long)i * k / pnum;
        data[i].end = (long long)(i + 1) * k / pnum;
        data[i].mod = mod;

        int error = pthread_create(
            &threads[i], NULL, calculate_factorial, &data[i]);

        if (error != 0) {
            fprintf(stderr, "pthread_create: %s\n",
                    strerror(error));
            break;
        }

        created++;
    }

    for (int i = 0; i < created; i++) {
        pthread_join(threads[i], NULL);
    }

    if (created == pnum) {
        printf("%d! %% %d = %lld\n", k, mod, result);
    }

    pthread_mutex_destroy(&mutex);
    free(threads);
    free(data);

    return created == pnum ? 0 : 1;
}
