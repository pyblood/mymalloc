#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "mymalloc.h"

#define HDR(p) ((block_header *)((char *)(p) - sizeof(block_header)))
#define CAP (PAGE_SIZE - sizeof(malloc_header) - sizeof(block_header))

/* ---------- size edge cases ---------- */

static void test_zero_size(void) {
    assert(my_malloc(0) == NULL);
}

static void test_one_byte(void) {
    char *p = my_malloc(1);
    assert(p);
    *p = 0x7F;
    assert(HDR(p)->marker == BLOCK_MARKER);
}

static void test_overflow_size(void) {
    assert(my_malloc((size_t)-1) == NULL);
    assert(my_malloc(SIZE_MAX - sizeof(block_header) + 1) == NULL);
}

static void test_huge_size(void) {
    assert(my_malloc((size_t)1 << 40) == NULL);
}

/* ---------- page boundary edge cases ---------- */

static void check_size(size_t n) {
    char *p = my_malloc(n);
    assert(p);
    memset(p, 0x5A, n);                     
    assert(HDR(p)->length >= n);            
    assert(HDR(p)->marker == BLOCK_MARKER);
}
#define SIZE_TEST(name, n) static void name(void) { check_size(n); }
SIZE_TEST(test_cap_minus_one, CAP - 1)
SIZE_TEST(test_cap_exact,     CAP)
SIZE_TEST(test_cap_plus_one,  CAP + 1)
SIZE_TEST(test_page_minus_one, PAGE_SIZE - 1)
SIZE_TEST(test_page_exact,     PAGE_SIZE)
SIZE_TEST(test_page_plus_one,  PAGE_SIZE + 1)

static void test_exact_fit_then_grow(void) {
    char *a = my_malloc(CAP);
    char *b = my_malloc(1);                 
    assert(a && b && a != b);
    memset(a, 0xAA, CAP);
    memset(b, 0xBB, 1);
    assert((unsigned char)a[CAP - 1] == 0xAA);
}

/* ---------- heap integrity ---------- */

static void test_patterns_survive(void) {
    enum { N = 100 };
    unsigned char *p[N];
    for (int i = 0; i < N; i++) {
        p[i] = my_malloc(40 + i);
        assert(p[i]);
        memset(p[i], i, 40 + i);
    }
    for (int i = 0; i < N; i++)
        for (int j = 0; j < 40 + i; j++)
            assert(p[i][j] == i);
}

static void test_block_list_valid(void) {
    void *first = my_malloc(32);
    for (int i = 0; i < 200; i++) assert(my_malloc(10 + i));
    int count = 0;
    for (block_header *b = HDR(first); b; b = b->next) {
        assert(b->marker == BLOCK_MARKER);
        if (b->next) {
            assert(b->next->prev == b);
            assert((char *)b->next >= (char *)(b + 1) + b->length);
        }
        count++;
    }
    assert(count >= 201);
}

typedef struct { char *p; size_t n; } alloc;
static int cmp_alloc(const void *a, const void *b) {
    const alloc *x = a, *y = b;
    return (x->p > y->p) - (x->p < y->p);
}

static void test_random_stress(void) {
    enum { N = 2000 };
    static alloc a[N];
    srand(1);
    for (int i = 0; i < N; i++) {
        a[i].n = 1 + rand() % 512;
        a[i].p = my_malloc(a[i].n);
        assert(a[i].p);
        memset(a[i].p, i & 0xFF, a[i].n);
    }
    for (int i = 0; i < N; i++)
        assert((unsigned char)a[i].p[0] == (i & 0xFF));
    qsort(a, N, sizeof a[0], cmp_alloc);
    for (int i = 0; i + 1 < N; i++)
        assert(a[i].p + a[i].n <= a[i + 1].p);
}

static void test_alternating_tiny_huge(void) {
    for (int i = 0; i < 20; i++) {
        char *s = my_malloc(1);
        char *l = my_malloc(2 * PAGE_SIZE);
        assert(s && l);
        *s = 1;
        memset(l, 2, 2 * PAGE_SIZE);
        assert(*s == 1);
    }
}

/* ---------- hostile environment ---------- */

static void test_foreign_sbrk(void) {
    char *a = my_malloc(64);
    memset(a, 0x11, 64);
    assert(sbrk(100) != (void *)-1);
    assert(my_malloc(3 * PAGE_SIZE) == NULL);    
    assert((unsigned char)a[63] == 0x11);
    char *c = my_malloc(64);
    assert(c && c != a);
    memset(c, 0x22, 64);
    assert((unsigned char)a[63] == 0x11);
}

static void test_corrupt_marker(void) {
    char *a = my_malloc(32);
    char *b = my_malloc(32);
    assert(a && b);
    HDR(b)->marker = 0xDEADBEEF;
    char *c = my_malloc(32);
    if (c) memset(c, 0, 32);
}

static void *worker(void *arg) {
    void **out = arg;
    for (int i = 0; i < 500; i++) out[i] = my_malloc(16);
    return NULL;
}

static void test_threads(void) {
    static void *out[1000];
    pthread_t t1, t2;
    pthread_create(&t1, NULL, worker, out);
    pthread_create(&t2, NULL, worker, out + 500);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    for (int i = 0; i < 1000; i++) assert(out[i]);
    for (int i = 0; i < 1000; i++)
        for (int j = i + 1; j < 1000; j++)
            assert(out[i] != out[j]);
}

/* ---------- runner: each test in a forked child = fresh heap ---------- */

static int failed;

static void run(const char *name, void (*fn)(void)) {
    pid_t pid = fork();
    if (pid == 0) { alarm(10); fn(); _exit(0); }
    int status;
    waitpid(pid, &status, 0);
    int ok = WIFEXITED(status) && WEXITSTATUS(status) == 0;
    printf("%s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) failed = 1;
}
#define RUN(t) run(#t, t)

int main(void) {
    RUN(test_zero_size);
    RUN(test_one_byte);
    RUN(test_overflow_size);
    RUN(test_huge_size);
    RUN(test_cap_minus_one);
    RUN(test_cap_exact);
    RUN(test_cap_plus_one);
    RUN(test_page_minus_one);
    RUN(test_page_exact);
    RUN(test_page_plus_one);
    RUN(test_exact_fit_then_grow);
    RUN(test_patterns_survive);
    RUN(test_block_list_valid);
    RUN(test_random_stress);
    RUN(test_alternating_tiny_huge);
    RUN(test_foreign_sbrk);
    RUN(test_corrupt_marker);
    RUN(test_threads);
    return failed;
}