CC = gcc
CFLAGS = -Wall -Wextra -O0 -std=c11

.PHONY: all run clean

all: gc

gc: gc.c
	$(CC) $(CFLAGS) -o gc gc.c

run: gc
	./gc

clean:
	rm -f gc
