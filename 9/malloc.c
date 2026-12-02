#include <csapp.h>

int main(void) {
    const size_t G = 1024UL * 1024 * 1024;
    for (int n = 0; ; n++) {
        char *p = malloc(G);
        if (p == NULL) {
            fprintf(stderr, "failed at n=%d (> %g GiB)\n", n, n / 1024.0);
            return 1;
        }
        //if (n % 1000 == 0) {
            //fprintf(stderr, "n = %d (%.1f TiB)\n", n, n / 1024.0);
            //fflush(stderr);
        //}
    }
}