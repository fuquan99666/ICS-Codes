#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define HEAP_SIZE (4096u)
#define ALIGNMENT (sizeof(uintptr_t))

typedef struct Block {
    size_t size;             /* payload size, in bytes */
    unsigned allocated;
    unsigned marked;
    unsigned reserved;
} Block;

static unsigned char heap[HEAP_SIZE] __attribute__((aligned(ALIGNMENT)));
static Block *heap_start;
static Block *heap_end;

#define MAX_ROOTS 32
static void **roots[MAX_ROOTS];
static size_t root_count;

static void gc_add_root(void **root) {
    if (root_count < MAX_ROOTS)
        roots[root_count++] = root;
}

static size_t align_up(size_t n) {
    return (n + ALIGNMENT - 1u) & ~(ALIGNMENT - 1u);
}

static void gc_init(void) {
    heap_start = (Block *)heap;
    heap_end = (Block *)(heap + HEAP_SIZE);

    heap_start->size = HEAP_SIZE - sizeof(Block);
    heap_start->allocated = 0;
    heap_start->marked = 0;
    heap_start->reserved = 0;
}

static Block *next_block(Block *b) {
    unsigned char *next = (unsigned char *)b + sizeof(Block) + b->size;
    if (next > (unsigned char *)heap_end)
        return heap_end;
    return (Block *)next;
}

static Block *is_ptr(void *p) {
    uintptr_t address = (uintptr_t)p;

    if (address < (uintptr_t)heap || address >= (uintptr_t)heap_end)
        return NULL;

    for (Block *b = heap_start; b < heap_end; b = next_block(b)) {
        uintptr_t payload = (uintptr_t)(b + 1);
        if (address >= payload && address < payload + b->size)
            return b;
    }
    return NULL;
}

static void mark(void *p) {
    Block *b = is_ptr(p); // 检查 p 是否指向堆中的有效块
    if (b == NULL || b->allocated == 0 || b->marked)
        return;

    b->marked = 1;

    /* 递归扫描：payload 中每个机器字都可能是指针。 */
    uintptr_t *word = (uintptr_t *)(b + 1);
    size_t word_count = b->size / ALIGNMENT;
    for (size_t i = 0; i < word_count; i++)
        mark((void *)word[i]); // 递归标记 payload 中的指针
}

static void sweep(void) {
    Block *b = heap_start;

    while (b < heap_end) {
        if (b->marked)
            b->marked = 0;
        else if (b->allocated)
            b->allocated = 0;

        Block *next = next_block(b);

        /* 回收后合并相邻空闲块，减小堆碎片。 */
        if (!b->allocated && next < heap_end && !next->allocated) {
            b->size += sizeof(Block) + next->size;
            continue;
        }

        b = next;
    }
}

void *gc_alloc(size_t size) {
    if (size == 0)
        return NULL;

    size = align_up(size);

    for (Block *b = heap_start; b < heap_end; b = next_block(b)) {
        if (b->allocated)
            continue;

        if (b->size >= size) {
            size_t remaining = b->size - size;

            if (remaining >= sizeof(Block) + ALIGNMENT) {
                Block *new_block = (Block *)((unsigned char *)(b + 1) + size);
                new_block->size = remaining - sizeof(Block);
                new_block->allocated = 0;
                new_block->marked = 0;
                new_block->reserved = 0;
                b->size = size;
            }

            b->allocated = 1;
            b->marked = 0;
            return b + 1;
        }
    }

    fprintf(stderr, "gc_alloc: heap is full\n");
    return NULL;
}

static void scan_stack(void *stack_marker) {
    void *stack_current = __builtin_frame_address(0);
    uintptr_t low = (uintptr_t)stack_current;
    uintptr_t high = (uintptr_t)stack_marker;

    if (low > high) {
        uintptr_t temp = low;
        low = high;
        high = temp;
    }

    low &= ~(ALIGNMENT - 1u); // 由于指针是8字节对齐，所以将低地址向下对齐到8字节边界

    for (uintptr_t p = low; p + ALIGNMENT <= high; p += ALIGNMENT)
        mark(*(void **)p);
}

static void gc_print_status(const char *title) {
    size_t allocated_bytes = 0;
    size_t free_bytes = 0;
    size_t block_count = 0;

    printf("%s\n", title);
    for (Block *b = heap_start; b < heap_end; b = next_block(b)) {
        printf("  block %zu: payload=%zu bytes, %s, marked=%u\n",
               block_count++, b->size,
               b->allocated ? "allocated" : "free", b->marked);
        if (b->allocated)
            allocated_bytes += b->size;
        else
            free_bytes += b->size;
    }
    printf("  allocated payload: %zu bytes; free payload: %zu bytes\n",
           allocated_bytes, free_bytes);
}


void gc_collect(void *stack_marker) {
    scan_stack(stack_marker);
	// 扫描我们初始注册的根，一般是一些一直存在的全局变量
    for (size_t i = 0; i < root_count; i++)
        mark(*roots[i]);
	gc_print_status("标记后：");
    sweep();
}

int main(void) {
    gc_init();

	// the root node : 1. Global variable 2. Stack variable ...
    void *stack_marker = __builtin_frame_address(0);

    void *a = gc_alloc(64);
    void *b = gc_alloc(64);
    void *c = gc_alloc(64);

    if (a == NULL || b == NULL || c == NULL) {
        fprintf(stderr, "initial allocation failed\n");
        return 1;
    }

    memset(a, 0, 64);
    memset(b, 0, 64);
    memset(c, 0, 64);

    /* a 指向 b：执行垃圾回收后，a 和 b 都应保留。 */
    // ((uintptr_t *)a)[0] = (uintptr_t)b;

    /* c 不再被引用*/
    c = NULL;

    /* 手动注册起始根*/
    // gc_add_root(&a);
    // gc_add_root(&b);

    gc_print_status("收集前：");
    gc_collect(stack_marker);
    gc_print_status("收集后：");

    return 0;
}
