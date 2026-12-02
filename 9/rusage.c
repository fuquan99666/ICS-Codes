#include "csapp.h"
#include <sys/resource.h>

/*
 * getrusage 教学示例：
 * ru_minflt — minor page fault，不需要从磁盘读取。
 * ru_majflt — major page fault，需要磁盘 I/O。
 * ru_utime  — 用户态 CPU 时间。
 * ru_stime  — 内核态 CPU 时间。
 */

static double timeval_to_seconds(struct timeval tv)
{
    return tv.tv_sec + tv.tv_usec / 1000000.0;
}

static void print_usage(const char *title, const struct rusage *usage,
                        struct timeval wall_time)
{
    printf("\n%s\n", title);
    printf("经过时间： %.6f 秒\n", timeval_to_seconds(wall_time));
    printf("用户 CPU： %.6f 秒\n", timeval_to_seconds(usage->ru_utime));
    printf("系统 CPU： %.6f 秒\n", timeval_to_seconds(usage->ru_stime));
    printf("Minor page faults：%ld\n", usage->ru_minflt);
    printf("Major page faults：%ld\n", usage->ru_majflt);
    printf("最大驻留集：%ld KB\n", usage->ru_maxrss);
    printf("非自然上下文切换：%ld\n", usage->ru_nvcsw);
    printf("自然上下文切换：%ld\n", usage->ru_nivcsw);
}

int main(void)
{
    struct rusage usage;
    struct timeval start, finish, wall_time;

    /* 读取开始状态。 */
    if (gettimeofday(&start, NULL) < 0)
        unix_error("gettimeofday");
    if (getrusage(RUSAGE_SELF, &usage) < 0)
        unix_error("getrusage");

    print_usage("getrusage(RUSAGE_SELF) 开始状态", &usage,
                (struct timeval){0, 0});

    /* 做一段普通计算，让程序产生可观察的 CPU 时间。 */
    volatile double sum = 0.0;
    for (long i = 1; i <= 1000000000; i++){
        sum += 1.0 / i;
    }

    /* 读取结束状态。 */
    if (gettimeofday(&finish, NULL) < 0)
        unix_error("gettimeofday");
    if (getrusage(RUSAGE_SELF, &usage) < 0)
        unix_error("getrusage");

    wall_time.tv_sec = finish.tv_sec - start.tv_sec;
    wall_time.tv_usec = finish.tv_usec - start.tv_usec;

    // 借位
    if (wall_time.tv_usec < 0) {
        wall_time.tv_sec--;
        wall_time.tv_usec += 1000000;
    }

    print_usage("getrusage(RUSAGE_SELF) 结束状态", &usage, wall_time);

    printf("\n普通计算结果：%g\n", sum);
    return 0;
}
