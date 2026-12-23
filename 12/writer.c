int readcnt = 0;   // 当前正在读的读者数量
int writecnt = 0;  // 正在写或等待写的写者数量

sem_t rmutex;      // 保护 readcnt
sem_t wmutex;      // 保护 writecnt
sem_t resource;    // 控制共享资源的访问
sem_t readtry;     // 控制新读者的进入

// 上述四个信号量均初始化为 1

void *reader(void *vargp) {
    while (1) {
        P(&readtry);
        P(&rmutex);
        if (++readcnt == 1)
            P(&resource);
        V(&rmutex);
        V(&readtry);

        /* Reading */

        P(&rmutex);
        if (--readcnt == 0)
            V(&resource);
        V(&rmutex);
    }
}

void *writer(void *vargp) {
    while (1) {
        P(&wmutex);
        if (++writecnt == 1)
            P(&readtry);
        V(&wmutex);

        P(&resource);
        /* Writing */
        V(&resource);

        P(&wmutex);
        if (--writecnt == 0)
            V(&readtry);
        V(&wmutex);
    }
}
