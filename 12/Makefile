CC := gcc
CFLAGS := -Wall -Wextra -g -O2
CPPFLAGS := -I../include/

CSAPP := ../help/csapp.c

.PHONY: all clean

all: select echoservers echoservert volatile.o badcnt pvcnt

select: select.c echo.c $(CSAPP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $^

echoservers: echoservers.c $(CSAPP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $^

echoservert: echoservert.c echo.c $(CSAPP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread -o $@ $^

volatile.o: volatile.c
	$(CC) $(CFLAGS) -c -o $@ $<

badcnt: badcnt.c $(CSAPP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ $^

pvcnt: pvcnt.c $(CSAPP)
	$(CC) $(CPPFLAGS) $(CFLAGS) -pthread -o $@ $^

clean:
	rm -f select echoservers echoservert volatile.o badcnt pvcnt
