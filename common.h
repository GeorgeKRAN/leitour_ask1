#ifndef COMMON_H
#define COMMON_H

#include <semaphore.h>
#include <sys/types.h>

#define MAX_TEXT 256

#define NUM_EDGES 4
#define EDGE_P1_ENC1   0
#define EDGE_ENC1_CHAN 1
#define EDGE_CHAN_ENC2 2
#define EDGE_ENC2_P2   3

#define SHM_KEY_BASE 0x4b220100

typedef enum { MSG_DATA, MSG_ACK, MSG_NACK, MSG_TERM, MSG_FAILED } msg_type;
//Necessary structs for communication
typedef struct {
    msg_type type;
    char text[MAX_TEXT];
    unsigned long checksum;
} message;

typedef struct {
    sem_t empty;
    sem_t full;
    message msg;
} buffer;

typedef struct {
    buffer to_right;
    buffer to_left;
} edge;

#endif
