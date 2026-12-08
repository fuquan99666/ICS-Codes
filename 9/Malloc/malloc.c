#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>

#include "mm.h"
#include "memlib.h"

#define MAX_SLOTS 1024
#define LINE_BUF 512

typedef struct {
    void *ptr;
    size_t size;
} slot_t;

static slot_t slots[MAX_SLOTS];

static int find_free_slot(void)
{
    int i;

    for (i = 0; i < MAX_SLOTS; i++) {
        if (slots[i].ptr == NULL) {
            return i;
        }
    }
    return -1;
}

static int parse_size(const char *s, size_t *out)
{
    unsigned long long v;
    char *end;

    if (s == NULL || out == NULL) {
        return 0;
    }

    errno = 0;
    v = strtoull(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0') {
        return 0;
    }
    if (v > (unsigned long long)SIZE_MAX) {
        return 0;
    }

    *out = (size_t)v;
    return 1;
}

static void print_help(void)
{
    printf("Commands:\n");
    printf("  malloc <size>           allocate block\n");
    printf("  calloc <nmemb> <size>   allocate zeroed block\n");
    printf("  realloc <id> <size>     resize block\n");
    printf("  free <id>               free block\n");
    printf("  list                    list active blocks\n");
    printf("  check [verbose]         run mm_checkheap(0/1), default 1\n");
    printf("  help                    show this help\n");
    printf("  quit                    exit\n");
}

int main(void)
{
    char line[LINE_BUF];

    mem_init();
    if (mm_init() < 0) {
        fprintf(stderr, "mm_init failed\n");
        return 1;
    }

    memset(slots, 0, sizeof(slots));

    printf("malloc shell started. Type 'help' for commands.\n");

    while (1) {
        char *cmd;
        char *arg1;
        char *arg2;
        char *arg3;

        printf("malloc> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            printf("\n");
            break;
        }

        cmd = strtok(line, " \t\r\n");
        if (cmd == NULL) {
            continue;
        }

        if (!strcmp(cmd, "help")) {
            print_help();
        }
        else if (!strcmp(cmd, "quit") || !strcmp(cmd, "exit")) {
            printf("bye\n");
            break;
        }
        else if (!strcmp(cmd, "malloc")) {
            size_t size;
            int id;
            void *p;

            arg1 = strtok(NULL, " \t\r\n");
            if (!parse_size(arg1, &size)) {
                printf("bad size\n");
                continue;
            }

            id = find_free_slot();
            if (id < 0) {
                printf("slot full (max=%d)\n", MAX_SLOTS);
                continue;
            }

            p = mm_malloc(size);
            if (p == NULL) {
                printf("malloc failed\n");
                continue;
            }

            slots[id].ptr = p;
            slots[id].size = size;
            printf("malloc ok: id=%d ptr=%p size=%zu\n", id, p, size);
        }
        else if (!strcmp(cmd, "calloc")) {
            size_t nmemb, size, bytes;
            int id;
            void *p;

            arg1 = strtok(NULL, " \t\r\n");
            arg2 = strtok(NULL, " \t\r\n");
            if (!parse_size(arg1, &nmemb) || !parse_size(arg2, &size)) {
                printf("bad nmemb/size\n");
                continue;
            }
            if (nmemb != 0 && size > SIZE_MAX / nmemb) {
                printf("overflow\n");
                continue;
            }
            bytes = nmemb * size;

            id = find_free_slot();
            if (id < 0) {
                printf("slot full (max=%d)\n", MAX_SLOTS);
                continue;
            }

            p = mm_calloc(nmemb, size);
            if (p == NULL) {
                printf("calloc failed\n");
                continue;
            }

            slots[id].ptr = p;
            slots[id].size = bytes;
            printf("calloc ok: id=%d ptr=%p bytes=%zu\n", id, p, bytes);
        }
        else if (!strcmp(cmd, "free")) {
            size_t idv;
            int id;

            arg1 = strtok(NULL, " \t\r\n");
            if (!parse_size(arg1, &idv) || idv >= MAX_SLOTS) {
                printf("bad id\n");
                continue;
            }
            id = (int)idv;

            if (slots[id].ptr == NULL) {
                printf("id=%d already empty\n", id);
                continue;
            }

            mm_free(slots[id].ptr);
            printf("free ok: id=%d ptr=%p\n", id, slots[id].ptr);
            slots[id].ptr = NULL;
            slots[id].size = 0;
        }
        else if (!strcmp(cmd, "realloc")) {
            size_t idv, size;
            int id;
            void *oldptr;
            void *newptr;

            arg1 = strtok(NULL, " \t\r\n");
            arg2 = strtok(NULL, " \t\r\n");
            if (!parse_size(arg1, &idv) || idv >= MAX_SLOTS || !parse_size(arg2, &size)) {
                printf("bad id/size\n");
                continue;
            }
            id = (int)idv;

            if (slots[id].ptr == NULL) {
                printf("id=%d is empty\n", id);
                continue;
            }

            oldptr = slots[id].ptr;
            newptr = mm_realloc(oldptr, size);

            if (size != 0 && newptr == NULL) {
                printf("realloc failed\n");
                continue;
            }

            if (size == 0) {
                slots[id].ptr = NULL;
                slots[id].size = 0;
                printf("realloc -> free: id=%d\n", id);
            }
            else {
                slots[id].ptr = newptr;
                slots[id].size = size;
                printf("realloc ok: id=%d old=%p new=%p size=%zu\n", id, oldptr, newptr, size);
            }
        }
        else if (!strcmp(cmd, "list")) {
            int i;
            int cnt = 0;

            for (i = 0; i < MAX_SLOTS; i++) {
                if (slots[i].ptr != NULL) {
                    printf("id=%d ptr=%p size=%zu\n", i, slots[i].ptr, slots[i].size);
                    cnt++;
                }
            }
            if (cnt == 0) {
                printf("no active blocks\n");
            }
        }
        else if (!strcmp(cmd, "check")) {
            size_t verbose = 1;

            arg1 = strtok(NULL, " \t\r\n");
            if (arg1 != NULL && !parse_size(arg1, &verbose)) {
                printf("bad verbose, use 0 or 1\n");
                continue;
            }

            mm_checkheap(verbose ? 1 : 0);
            printf("heap checked\n");
        }
        else {
            printf("unknown command: %s\n", cmd);
        }
    }

    mem_deinit();
    return 0;
}
