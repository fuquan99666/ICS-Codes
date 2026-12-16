/*
 * hello.c - a minimal CGI service
 */
#include <stdio.h>
#include <string.h>

int main(void)
{
    const char content[] = "Hello from cgi-bin/hello.\n";

    printf("Content-type: text/plain\r\n");
    printf("Content-length: %zu\r\n\r\n", strlen(content));
    printf("%s", content);
    return 0;
}
