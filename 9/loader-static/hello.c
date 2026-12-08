#include<stdio.h>
#include<unistd.h>

int main() {
	write(1, "Hello World!", 13);
	// printf("Hello World!\n");
	return 0;
}
