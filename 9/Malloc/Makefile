CC = gcc
CFLAGS = -Wall -Wextra -O0 -I../../include

# 当前目录下的分配器源码
OBJS = mm.o memlib.o

.PHONY: all clean run

all: malloc

malloc: malloc.c $(OBJS) ../../help/csapp.c
	$(CC) $(CFLAGS) -o malloc malloc.c $(OBJS) ../../help/csapp.c

mm.o: mm.c mm.h memlib.h
	$(CC) $(CFLAGS) -c mm.c

memlib.o: memlib.c memlib.h
	$(CC) $(CFLAGS) -c memlib.c

run: malloc
	./malloc

# 可选：如果后面有测试主程序，可按下面形式链接
# test: test.c $(OBJS)
# 	$(CC) $(CFLAGS) -o test test.c $(OBJS) ../../help/csapp.c

clean:
	rm -f *.o malloc
