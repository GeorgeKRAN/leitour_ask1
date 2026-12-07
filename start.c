#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "common.h"
#include "ipc.h"

int main(int argc, char *argv[])
{
    //Argument parsing
    if (argc != 5 || strcmp(argv[1], "-p") != 0 || strcmp(argv[3], "-n") != 0) {
        fprintf(stderr, "Usage: %s -p <prob in [0,1]> -n <attempts >= 1>\n", argv[0]);
        return 1;
    }

    char *end1, *end2;
    double p = strtod(argv[2], &end1);
    errno = 0;
    long n = strtol(argv[4], &end2, 10);

    if (*end1 != '\0' || end1 == argv[2] || !(p >= 0.0 && p <= 1.0) ||
        *end2 != '\0' || end2 == argv[4] || errno == ERANGE || n < 1) {
        fprintf(stderr, "Usage: %s -p <prob in [0,1]> -n <attempts >= 1>\n", argv[0]);
        return 1;
    }
    //Edges and shared memory creation
    edge *edges[NUM_EDGES];
    int shmids[NUM_EDGES];

    if (ipc_create(edges, shmids) < 0)
        return 1;

    char n_str[32], p_str[32];
    snprintf(n_str, sizeof(n_str), "%ld", n);
    snprintf(p_str, sizeof(p_str), "%.17g", p);
    //Using fork and exec to start ENC1, ENC2 and CHAN
    pid_t pids[3];
    for (int i = 0; i < 3; i++) {
        pids[i] = fork();
        if (pids[i] == -1) {
            perror("fork");
            for (int j = 0; j < i; j++)
                kill(pids[j], SIGKILL);
            for (int j = 0; j < i; j++)
                waitpid(pids[j], NULL, 0);
            ipc_remove(edges, shmids, NUM_EDGES);
            return 1;
        }
        if (pids[i] == 0) {
            if (i == 0)
                execl("./enc", "enc", "1", n_str, (char *)NULL);
            else if (i == 1)
                execl("./enc", "enc", "2", n_str, (char *)NULL);
            else
                execl("./chan", "chan", p_str, (char *)NULL);
            perror("execl");
            return 1;
        }
    }
    //Waiting for the children to finish
    for (int i = 0; i < 3; i++)
        waitpid(pids[i], NULL, 0);

    ipc_remove(edges, shmids, NUM_EDGES);

    return 0;
}
