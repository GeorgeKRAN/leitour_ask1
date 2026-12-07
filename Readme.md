# Assignment 1

### Author

Georgios Kranidiotis sdi2300092

## File descriptions

### common.h

This file contains all the necessary structs and definitions that the other files use in their implementation.

Firstly, it has the id numbers for the edges between the processes, the encoders and the channel. It also has the key of the first shared memory segment; the other segments use the keys that follow it (key + 1, key + 2, key + 3). Then there is an enumeration with all the possible message types (`MSG_DATA`, `MSG_ACK`, `MSG_NACK`, `MSG_TERM` and `MSG_FAILED`, which is only used by an encoder to tell its own process that a message was not delivered). After that come the structs. The `message` struct carries the message's type, its text and its checksum. The `buffer` struct can hold one message and two semaphores for the empty and full states. Finally, the `edge` struct is basically two buffers: since one buffer offers one-directional communication, we need two so that two processes can communicate in both directions.

The number of edges in my implementation is 4 (process 1 and its encoder, process 2 and its encoder, process 1's encoder and the channel, and process 2's encoder and the channel).

I chose the maximum text size to be 256, which means that each message can hold up to 255 characters plus the null character. If a line is longer, it gets split into multiple messages by `fgets`.

### hash.c

This file has the implementation for the hash function to calculate the checksum.

The hash function I use is djb2, which is fast and simple. It starts with the value 5381 and for every character of the string it does ```h = h * 33 + c;```, so every character changes the final value and its position also matters. Two changes in neighbouring characters can cancel each other out, so a corrupted message can very rarely get through, however this is very unlikely to happen.

There is also a corresponding `hash.h` file which contains the function declaration.

### ipc.c

This file implements all the functions that have to do with the shared memory segments and the communication.

The function `ipc_create` creates the 4 shared memory segments, one for each edge. For every edge it calls `shmget` with the key `SHM_KEY_BASE + i` and the size of an edge, using the flags ```IPC_CREAT | IPC_EXCL | 0666``` so that the call fails if a segment with the same key already exists. Then it attaches the segment and initializes the four semaphores of the edge with ```sem_init(&sem, 1, value)``` for each semaphore. The second argument being 1 means that the semaphore is shared between processes. The `empty` semaphores start at 1 and the `full` semaphores start at 0, because every buffer is empty at the beginning. If `shmget` or `shmat` fails, it prints the error, removes all the segments that were created up to that point and returns -1.

The function `ipc_remove` first detaches each segment from `start` with `shmdt` and then removes it with ```shmctl(shmids[i], IPC_RMID, NULL);```. It is used by `start` at the end of the program and also when something fails during the creation. The `IPC_RMID` command does not destroy the segment immediately, instead it marks it for deletion and the kernel removes it only after the last process that is attached to it has detached. For this reason, a segment is never removed while another process is still using it, and after it is marked its key can no longer be used to find it with `shmget`.

The function `ipc_attach` is used by the other programs to find an already created segment from its index. It calls `shmget` with the same key but without `IPC_CREAT`, so it can only find an existing segment, and then attaches to it. If the segment does not exist or the attach fails, it returns NULL.

Finally, there are the `buf_write` and `buf_read` functions that are used for all the communication. `buf_write` waits on the `empty` semaphore, copies the message into the buffer and then posts the `full` semaphore. `buf_read` does the opposite: it waits on `full`, copies the message out of the buffer and posts `empty`. With the proper uses of the semaphores busy waiting is avoided.

There is also a corresponding `ipc.h` file containing the declarations of the functions.

### start.c

The main file of the program that creates the shared memory and starts the encoders and the channel.

Initially, it checks the arguments, which have to be given in the form `-p <p> -n <n>`. It finds the value of p and n and makes sure that p is a number from 0 to 1 and that n is within an acceptable range. If not, it prints the usage message and exits.

Then, it calls `ipc_create` to create the 4 edges.

Also it converts n and p back into strings so they can be passed to the other programs.

Next, it calls `fork` three times and each child calls `execl` to become a different program: the first one runs `./enc 1 <n>`, the second `./enc 2 <n>` and the third `./chan <p>`. If `execl` fails, the child prints the error and exits. If a `fork` fails, the parent kills the children, waits for them, removes the shared memory and exits.

Finally, it waits for the three children with `waitpid`, and when all of them have finished it removes the shared memory segments with `ipc_remove`.

### proc.c

This file implements the processes P1 and P2 where the user types the messages.

The program takes one argument, 1 or 2, which is the id of the process. Then it attaches to the edge between the process and its encoder (the shared memory for process 1 or 2 depending on the argument). P1 sends through the `to_right` buffer and receives from the `to_left` buffer and P2 does the opposite, since P1 is on the left side and P2 on the right side of the chain.

After that, it creates two threads so that the process can send and receive messages at the same time.

The `input` thread reads lines from the user with `fgets`, removes the newline at the end and skips the empty lines. Every other line is put into a message of type `MSG_DATA` and is written to the encoder's buffer. If the user types `TERM`, or the input ends (`fgets` returns NULL, for example with Ctrl+D), it sends a message of type `MSG_TERM` and calls `exit`, which terminates the whole process including the other thread.

The `receive` thread reads the messages that come from the encoder. If the message is of type `MSG_DATA` it prints it. If it is of type `MSG_FAILED`, which means that a message this process sent could not be delivered after n attempts, it prints a failure message. If it is of type `MSG_TERM`, which means that the other process has terminated, it exits.

### enc.c

This file implements the encoders ENC1 and ENC2 that sit between each process and the channel. The encoder is responsible for adding the checksum to the messages that are sent, checking the checksum of the messages that arrive, and sending a message again when it arrives corrupted.

Initially, the program reads its two arguments from `execl`, the id of the encoder (1 or 2) and the number of attempts `n`. Then it attaches to two edges, the one with its process and the one with the channel. Next, it calls `enc_run` with the four buffers it is going to use (from the process, to the process, to the channel and from the channel), which are picked the opposite way for ENC2 since it is on the right side.

The `enc_run` function stores the buffers and `n` in global variables so the threads can use them, initializes the semaphore `reply_ready` and creates the two threads `outgoing` and `incoming`. The semaphore is initialized with ```sem_init(&reply_ready, 0, 0);``` where the 0 as the second argument means that it is only shared between the threads of this process. It is used by `incoming` to tell `outgoing` that an answer from the other encoder has arrived.

The `outgoing` thread reads the messages of the process. If the message is `MSG_TERM` it passes it to the channel and exits. Otherwise, it calculates the checksum of the text with the `hash` function and starts sending it. For each of the `n` attempts it writes the message to the channel and then waits on `reply_ready` until an answer arrives. If the answer is `MSG_ACK` the message was delivered and it stops, and if it is `MSG_NACK` it sends the message again. If all `n` attempts fail, it changes the type of the message to `MSG_FAILED` and sends it back to its own process, so that the process can print that the message was not delivered.

The `incoming` thread reads the messages that come from the channel. If it is `MSG_TERM` it passes it to the process and exits. If it is `MSG_ACK` or `MSG_NACK`, it is an answer for a message that this encoder sent, so it stores the type in the global variable `reply` and posts `reply_ready` to wake up the `outgoing` thread. If it is a `MSG_DATA` message, it calculates the hash of the text again and compares it with the checksum that came with the message. If they are the same, the message is passed to the process and an ACK is sent back to the channel, otherwise only a NACK is sent.

Before using the text, both threads also do ```m.text[MAX_TEXT - 1] = '\0';``` which ensures that the text always ends with a null character before `hash` goes through it.

A helper function `send_control` is also used to create and send an ACK or NACK message to the channel. Both threads write to the same buffer towards the channel, however since `buf_write` waits on the `empty` semaphore only one message can be in the buffer at a time, so the messages of the two threads do not overwrite each other.

### chan.c

This file implements the channel that connects the two encoders and simulates the noise by randomly corrupting the messages that pass through it.

It uses the `direction` struct for one direction of the communication, which stores the buffer it reads from, the buffer it writes to, the seed for the random number generator and the probability `p`.

Initially, the program reads the probability `p` from its argument, checks that it is between 0 and 1 and attaches to the two edges with the encoders. Then it calls `chan_run`, which creates two `direction` structs, one from ENC1 to ENC2 and one from ENC2 to ENC1, and starts a thread for each one. The seed is made from ```time(NULL) ^ getpid()``` so every run is different, and the second direction uses the same seed with one added in it so that the two directions do not produce the same random numbers. `rand_r` is used instead of `rand` because each thread has its own seed, so the threads do not share the state of the generator.

The `forward` function is what each thread runs. It reads a message from the input buffer, corrupts it if it is of type `MSG_DATA` and writes it to the output buffer. The ACK, NACK and TERM messages are passed through without any change. After it passes a `MSG_TERM` message it exits, which ends the channel.

The `corrupt` function goes through every character of the text and, with probability `p`, replaces it with a different random printable character. For this reason, when the character is printable (from 32 to 126) the following lines are used: ```r = 32 + rand_r(&d->seed) % 94; if (r >= c) r++;``` which pick one of the other 94 printable characters, so the new character is never the same as the old one. After the text, it also goes through each byte of the checksum and, again with probability `p`, XORs it with a random number from 1 to 255, which always changes the byte. This way the checksum can be corrupted too, and the receiving encoder will find that it does not match the text.

A helper function `chance` is also used that returns true with probability `p`, by dividing a random number with ```RAND_MAX + 1.0``` to get a value from 0 to 1 and comparing it with `p`.

### Compilation

To compile the program, use the following command:

```
make
```

One note about running the program: `./start -p <p> -n <n>` has to be running before the two processes are started with `./proc 1` and `./proc 2` in two other terminals.
