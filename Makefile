CC      = gcc
CFLAGS  = -Wall -Wextra -g
LDFLAGS = -pthread

all: start proc enc chan

start: start.c ipc.c common.h ipc.h
	$(CC) $(CFLAGS) -o $@ start.c ipc.c $(LDFLAGS)

enc: enc.c ipc.c hash.c common.h ipc.h hash.h
	$(CC) $(CFLAGS) -o $@ enc.c ipc.c hash.c $(LDFLAGS)

chan: chan.c ipc.c common.h ipc.h
	$(CC) $(CFLAGS) -o $@ chan.c ipc.c $(LDFLAGS)

proc: proc.c ipc.c common.h ipc.h
	$(CC) $(CFLAGS) -o $@ proc.c ipc.c $(LDFLAGS)

clean:
	rm -f start proc enc chan

