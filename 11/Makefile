.PHONY: all echo clean

hostinfo: hostinfo.c
	gcc -I ../include/ -o hostinfo hostinfo.c ../help/csapp.c

echoclient: echoclient.c
	gcc -I ../include/ -o echoclient echoclient.c ../help/csapp.c

echoserver: echoserveri.c echo.c
	gcc -I ../include/ -o echoserver echoserveri.c echo.c ../help/csapp.c 

echoserver1: echoserver.c echo.c 
	gcc -I ../include/ -o echoserver1 echoserver.c echo.c ../help/csapp.c

echo: echoclient echoserver

echo1: echoclient echoserver1

clean:
	rm -rf echoclient echoserver echoserver1 hostinfo
