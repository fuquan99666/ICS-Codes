CC = gcc
CFLAGS = -Wall -Wextra -O0 -I../../include

CGI_SRCS := $(wildcard cgi-bin/*.c)
CGI_BINS := $(patsubst cgi-bin/%.c,cgi-bin/%,$(CGI_SRCS))

.PHONY: clean CGI test-cache test-cache-external

CGI: $(CGI_BINS)

cgi-bin/%: cgi-bin/%.c ../../help/csapp.c
	$(CC) $(CFLAGS) -o $@ $< ../../help/csapp.c

tiny: tiny.c ../../help/csapp.c $(CGI_BINS)
	$(CC) $(CFLAGS) -o tiny tiny.c ../../help/csapp.c

big: big.c ../../help/csapp.c $(CGI_BINS)
	$(CC) $(CFLAGS) -o big big.c ../../help/csapp.c

test-cache: big
	sh ./test-cache.sh

test-cache-external: big
	sh ./test-cache-external.sh

clean:
	rm -f *.o tiny big $(CGI_BINS)
