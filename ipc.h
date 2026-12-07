#ifndef IPC_H
#define IPC_H

#include "common.h"

int ipc_create(edge *edges[NUM_EDGES], int shmids[NUM_EDGES]);
void ipc_remove(edge *edges[NUM_EDGES], int shmids[NUM_EDGES], int count);
edge *ipc_attach(int index);

void buf_write(buffer *b, const message *m);
void buf_read(buffer *b, message *m);

#endif
