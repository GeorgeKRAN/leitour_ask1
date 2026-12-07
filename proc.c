#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "common.h"
#include "ipc.h"

static int id;
static buffer *send_buf, *recv_buf;
//Reads lines from the user and sends them to ENC
 void *input(void *arg)
{
    (void)arg;
    message m;
    char line[MAX_TEXT];

    while (1) {
        memset(&m, 0, sizeof(m));

        if (fgets(line, sizeof(line), stdin) == NULL) {
            m.type = MSG_TERM;
            buf_write(send_buf, &m);
            exit(0);
        }

        line[strcspn(line, "\n")] = '\0';
        if (line[0] == '\0')
            continue;

        if (strcmp(line, "TERM") == 0) {
            m.type = MSG_TERM;
            buf_write(send_buf, &m);
            exit(0);
        }

        m.type = MSG_DATA;
        strcpy(m.text, line);
        buf_write(send_buf, &m);
    }
    return NULL;
}
//Function for receiving messages from the other process after passing through the channel, also prints the not delivered notices
 void *receive(void *arg)
{
    (void)arg;
    message m;

    while (1) {
        buf_read(recv_buf, &m);

        if (m.type == MSG_TERM)
            exit(0);

        if (m.type == MSG_DATA)
            printf("P%d received: %s\n", id, m.text);
        else if (m.type == MSG_FAILED)
            printf("P%d: message not delivered: %s\n", id, m.text);
    }
    return NULL;
}
int main(int argc, char *argv[])
{
    if (argc != 2 || (strcmp(argv[1], "1") != 0 && strcmp(argv[1], "2") != 0)) {
        fprintf(stderr, "Usage: %s <1|2>\n", argv[0]);
        return 1;
    }

    id = argv[1][0] - '0';
    //Attaching to the shared memory segment of this process
    edge *e = ipc_attach(id == 1 ? EDGE_P1_ENC1 : EDGE_ENC2_P2);
    if (e == NULL) {
        fprintf(stderr, "run ./start first\n");
        return 1;
    }

    if (id == 1) {
        send_buf = &e->to_right;
        recv_buf = &e->to_left;
    } else {
        send_buf = &e->to_left;
        recv_buf = &e->to_right;
    }
    //Creating the threads for the process
    pthread_t in_tid, recv_tid;
    if (pthread_create(&in_tid, NULL, input, NULL) != 0 ||
        pthread_create(&recv_tid, NULL, receive, NULL) != 0) {
        fprintf(stderr, "P%d: pthread_create failed\n", id);
        return 1;
    }

    pthread_join(in_tid, NULL);
    pthread_join(recv_tid, NULL);

    return 0;
}
