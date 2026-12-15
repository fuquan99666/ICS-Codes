.PHONY: all echo clean

hostinfo: hostinfo.c
	gcc -I ../include/ -o hostinfo hostinfo.c ../help/csapp.c

echoclient: echoclient.c
	gcc -I ../include/ -o echoclient echoclient.c ../help/csapp.c

echoserver: echoserveri.c echo.c
	gcc -I ../include/ -o echoserver echoserveri.c echo.c ../help/csapp.c 

echo: echoclient echoserver

clean:
	rm -rf echoclient echoserver 
