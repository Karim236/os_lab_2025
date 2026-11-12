#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void) {
    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        printf("Child: PID = %ld\n", (long)getpid());
        fflush(stdout);
        _exit(0);
    }

    printf("Parent: PID = %ld\n", (long)getpid());
    printf("Child PID = %ld\n", (long)pid);
    printf("Parent is sleeping for 10 seconds...\n");
    fflush(stdout);

    sleep(10);

    if (waitpid(pid, NULL, 0) == -1) {
        perror("waitpid");
        return 1;
    }

    printf("Parent: child reaped, zombie removed.\n");

    return 0;
}