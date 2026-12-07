#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <semaphore.h>
#include "common.h"
#include "ipc.h"
#include "hash.h"

buffer *enc_from_p, *enc_to_p, *enc_to_chan, *enc_from_chan;
long enc_n;
sem_t reply_ready;
msg_type reply;
//Sends an ACK or NACK to the channel
void send_control(msg_type type)
{
    message m;
    memset(&m, 0, sizeof(m));
    m.type = type;
    buf_write(enc_to_chan, &m);
}
//Function that connects the process's communication with the channel
void *outgoing(void *arg)
{
    (void)arg;
    message m;
    //Loop that reads the processes message and sends them to the channel
    while (1) {
        buf_read(enc_from_p, &m);

        if (m.type == MSG_TERM) {
            buf_write(enc_to_chan, &m);
            exit(0);
        }

        m.text[MAX_TEXT - 1] = '\0';
        m.checksum = hash(m.text);
        //Loop that sends the message until success or n failures
        int delivered = 0;
        for (long attempt = 0; attempt < enc_n && !delivered; attempt++) {
            buf_write(enc_to_chan, &m);
            sem_wait(&reply_ready);
            if (reply == MSG_ACK)
                delivered = 1;
        }

        if (!delivered) {
            m.type = MSG_FAILED;
            m.checksum = 0;
            buf_write(enc_to_p, &m);
        }
    }
    return NULL;
}
//Function that connects the channel's communication with the process
void *incoming(void *arg)
{
    (void)arg;
    message m;
    //Loop that reads messages from the channel 
    while (1) {
        buf_read(enc_from_chan, &m);

        if (m.type == MSG_TERM) {
            buf_write(enc_to_p, &m);
            exit(0);
        }

        if (m.type == MSG_ACK || m.type == MSG_NACK) {
            reply = m.type;
            sem_post(&reply_ready);
            continue;
        }
        //Calculates the messages checksum and sends the corresponding message back
        m.text[MAX_TEXT - 1] = '\0';
        if (hash(m.text) == m.checksum) {
            m.checksum = 0;
            buf_write(enc_to_p, &m);
            send_control(MSG_ACK);
        } else {
            send_control(MSG_NACK);
        }
    }
    return NULL;
}
//Stores the buffers and starts the two threads
void enc_run(long n, buffer *from_p, buffer *to_p, buffer *to_chan, buffer *from_chan)
{
    enc_n = n;
    enc_from_p = from_p;
    enc_to_p = to_p;
    enc_to_chan = to_chan;
    enc_from_chan = from_chan;

    sem_init(&reply_ready, 0, 0);

    pthread_t out_tid, in_tid;
    if (pthread_create(&out_tid, NULL, outgoing, NULL) != 0 ||
        pthread_create(&in_tid, NULL, incoming, NULL) != 0) {
        fprintf(stderr, "ENC: pthread_create failed\n");
        exit(1);
    }

    pthread_join(out_tid, NULL);
    pthread_join(in_tid, NULL);
}
int main(int argc, char *argv[])
{
    //Reading arguments from exec
    if (argc != 3 || (strcmp(argv[1], "1") != 0 && strcmp(argv[1], "2") != 0)) {
        fprintf(stderr, "Usage: %s <1|2> <n>\n", argv[0]);
        return 1;
    }

    int id = atoi(argv[1]);
    char *end;
    long n = strtol(argv[2], &end, 10);
    if (*end != '\0' || end == argv[2] || n < 1) {
        fprintf(stderr, "Usage: %s <1|2> <n>\n", argv[0]);
        return 1;
    }
    //Attaching to the shared memory segments
    edge *pe = ipc_attach(id == 1 ? EDGE_P1_ENC1 : EDGE_ENC2_P2);
    edge *ce = ipc_attach(id == 1 ? EDGE_ENC1_CHAN : EDGE_CHAN_ENC2);
    if (pe == NULL || ce == NULL) {
        fprintf(stderr, "ENC%d: ipc_attach failed\n", id);
        return 1;
    }

    if (id == 1)
        enc_run(n, &pe->to_right, &pe->to_left, &ce->to_right, &ce->to_left);
    else
        enc_run(n, &pe->to_left, &pe->to_right, &ce->to_left, &ce->to_right);

    return 0;
}
