CC = gcc
CFLAGS = -Wall -Wextra -O0 -I../../include

CGI_SRCS := $(wildcard cgi-bin/*.c)
CGI_BINS := $(patsubst cgi-bin/%.c,cgi-bin/%,$(CGI_SRCS))

.PHONY: clean CGI

CGI: $(CGI_BINS)

cgi-bin/%: cgi-bin/%.c ../../help/csapp.c
	$(CC) $(CFLAGS) -o $@ $< ../../help/csapp.c

tiny: tiny.c ../../help/csapp.c $(CGI_BINS)
	$(CC) $(CFLAGS) -o tiny tiny.c ../../help/csapp.c

clean:
	rm -f *.o tiny $(CGI_BINS)
