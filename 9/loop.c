#include "csapp.h"

static sigjmp_buf env;

void handler(int sig)
{
    siglongjmp(env, 1); // 页面不存在时跳过
}

int main()
{
    signal(SIGSEGV, handler);

    unsigned long pageSize = 4096;
    unsigned long pageNum = 1UL << 20;

    for (unsigned long vpn = 0; vpn < pageNum; vpn++) {
        if (sigsetjmp(env, 1) == 0) {
            // 尝试读该页第一个字节，volatile 防止编译器优化未使用的变量
            volatile char c = *(volatile char *)(vpn * pageSize);
            printf("%lx\n", vpn);
        }
    }
    return 0;
}
