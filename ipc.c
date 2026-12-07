#include <stdio.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include "ipc.h"
//Function to remove the shared memory segments
void ipc_remove(edge *edges[NUM_EDGES], int shmids[NUM_EDGES], int count)
{
    for (int i = 0; i < count; i++) {
        shmdt(edges[i]);
        shmctl(shmids[i], IPC_RMID, NULL);
    }
}
//Function to create the shared memory segments
int ipc_create(edge *edges[NUM_EDGES], int shmids[NUM_EDGES])
{
    for (int i = 0; i < NUM_EDGES; i++) {
        shmids[i] = shmget(SHM_KEY_BASE + i, sizeof(edge), IPC_CREAT | IPC_EXCL | 0666);
        if (shmids[i] == -1) {
            perror("shmget");
            ipc_remove(edges, shmids, i);
            return -1;
        }

        edges[i] = shmat(shmids[i], NULL, 0);
        if (edges[i] == (void *)-1) {
            perror("shmat");
            shmctl(shmids[i], IPC_RMID, NULL);
            ipc_remove(edges, shmids, i);
            return -1;
        }

        sem_init(&edges[i]->to_right.empty, 1, 1);
        sem_init(&edges[i]->to_right.full, 1, 0);
        sem_init(&edges[i]->to_left.empty, 1, 1);
        sem_init(&edges[i]->to_left.full, 1, 0);
    }
    return 0;
}
//Function to attach the shared memory segment
edge *ipc_attach(int index)
{
    int id = shmget(SHM_KEY_BASE + index, sizeof(edge), 0666);
    if (id == -1)
        return NULL;

    edge *e = shmat(id, NULL, 0);
    if (e == (void *)-1)
        return NULL;

    return e;
}
//Non busy wait write and read functions
void buf_write(buffer *b, const message *m)
{
    sem_wait(&b->empty);
    b->msg = *m;
    sem_post(&b->full);
}

void buf_read(buffer *b, message *m)
{
    sem_wait(&b->full);
    *m = b->msg;
    sem_post(&b->empty);
}
