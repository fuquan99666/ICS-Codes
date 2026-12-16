/*
 * info.c - report basic CGI request information
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void)
{
    const char *query = getenv("QUERY_STRING");
    char content[4096];
    int length;

    if (query == NULL)
        query = "";
    length = snprintf(content, sizeof(content),
                      "Big Web Server CGI service\nQUERY_STRING=%s\n", query);
    if (length < 0 || (size_t)length >= sizeof(content))
        return 1;

    printf("Content-type: text/plain\r\n");
    printf("Content-length: %d\r\n\r\n", length);
    printf("%s", content);
    return 0;
}
