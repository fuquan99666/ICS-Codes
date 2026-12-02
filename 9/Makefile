CC = gcc
CFLAGS = -Wall -Wextra -O0 -I../include

rusage: rusage.c
	$(CC) $(CFLAGS) -o rusage rusage.c ../help/csapp.c

malloc: malloc.c
	$(CC) $(CFLAGS) -o malloc malloc.c ../help/csapp.c

.PHONY: clean
clean:
	rm -f rusage malloc
