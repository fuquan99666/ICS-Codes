.PHONY: select clean

select: select.c echo.c
	gcc -I ../include/ -o select select.c echo.c ../help/csapp.c

echoservers: echoservers.c 
	gcc -I ../include/ -o echoservers echoservers.c ../help/csapp.c

echoservert: echoservert.c echo.c
	gcc -I ../include/ -o echoservert echoservert.c echo.c ../help/csapp.c

clean:
	rm -rf select echoservers echoservert
