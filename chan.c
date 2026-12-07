#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include "common.h"
#include "ipc.h"
//One direction of the channel's communication
typedef struct {
    buffer *in;
    buffer *out;
    unsigned int seed;
    double p;
} direction;

//Calculates the chance of a character's corruption
int chance(direction *d)
{
    return (double)rand_r(&d->seed) / ((double)RAND_MAX + 1.0) < d->p;
}

//Function that simulates possible corruption
void corrupt(direction *d, message *m)
{
    size_t len = strnlen(m->text, MAX_TEXT);
    for (size_t i = 0; i < len; i++) {
        if (chance(d)) {
            unsigned char c = m->text[i];
            unsigned char r;
            if (c >= 32 && c <= 126) {
                r = 32 + rand_r(&d->seed) % 94;
                if (r >= c)
                    r++;
            } else {
                r = 32 + rand_r(&d->seed) % 95;
            }
            m->text[i] = r;
        }
    }

    unsigned char *b = (unsigned char *)&m->checksum;
    for (size_t i = 0; i < sizeof(m->checksum); i++)
        if (chance(d))
            b[i] ^= 1 + rand_r(&d->seed) % 255;
}

//Function that acts as a one-way channel that also corrupts between the encs
void *forward(void *arg)
{
    direction *d = arg;
    message m;

    while (1) {
        buf_read(d->in, &m);
        if (m.type == MSG_DATA)
            corrupt(d, &m);
        buf_write(d->out, &m);
        if (m.type == MSG_TERM)
            exit(0);
    }
    return NULL;
}

//Creates the threads for both directions of the channel
void chan_run(edge *left, edge *right, double p)
{
    direction l2r, r2l;
    unsigned int seed = time(NULL) ^ getpid();

    l2r = (direction){ &left->to_right, &right->to_right, seed, p };
    r2l = (direction){ &right->to_left, &left->to_left, seed + 1, p };

    pthread_t l2r_tid, r2l_tid;
    if (pthread_create(&l2r_tid, NULL, forward, &l2r) != 0 ||
        pthread_create(&r2l_tid, NULL, forward, &r2l) != 0) {
        fprintf(stderr, "CHAN: pthread_create failed\n");
        exit(1);
    }

    pthread_join(l2r_tid, NULL);
    pthread_join(r2l_tid, NULL);
}

int main(int argc, char *argv[])
{
    //Reading arguments from exec
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <p>\n", argv[0]);
        return 1;
    }

    char *end;
    double p = strtod(argv[1], &end);
    if (*end != '\0' || end == argv[1] || !(p >= 0.0 && p <= 1.0)) {
        fprintf(stderr, "Usage: %s <p>\n", argv[0]);
        return 1;
    }
    //Attaching to the shared memory segments
    edge *left = ipc_attach(EDGE_ENC1_CHAN);
    edge *right = ipc_attach(EDGE_CHAN_ENC2);
    if (left == NULL || right == NULL) {
        fprintf(stderr, "CHAN: ipc_attach failed\n");
        return 1;
    }

    chan_run(left, right, p);
    return 0;
}
