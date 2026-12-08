#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "mymalloc.h"

#define HDR(p) ((block_header *)((char *)(p) - sizeof(block_header)))

static size_t between(void *g1, void *g2) {
    size_t n = 0;
    for (block_header *b = HDR(g1)->next; b && b != HDR(g2); b = b->next) n++;
    return n;
}

static void assert_unlocked(void) {
    void *p = my_malloc(8);
    assert(p);
    assert(my_free(p) == 1);
}

static void test_free_null(void) {
    assert(my_free(NULL) == 0);
    assert_unlocked();
}

static void test_free_marks_not_in_use(void) {
    void *g1 = my_malloc(32), *p = my_malloc(64), *g2 = my_malloc(32);
    assert(HDR(p)->in_use);
    assert(my_free(p) == 1);
    assert(!HDR(p)->in_use);
    (void)g1; (void)g2;
}

static void test_double_free(void) {
    void *g1 = my_malloc(32), *p = my_malloc(64), *g2 = my_malloc(32);
    assert(my_free(p) == 1);
    assert(my_free(p) == -1);
    assert_unlocked();
    (void)g1; (void)g2;
}

static void test_double_free_after_merge(void) {
    void *g1 = my_malloc(32), *a = my_malloc(64), *b = my_malloc(64), *g2 = my_malloc(32);
    my_free(a);
    my_free(b);
    assert(my_free(b) == -1);
    assert_unlocked();
    (void)g1; (void)g2;
}

static void test_free_interior_pointer(void) {
    char *g1 = my_malloc(64), *g2 = my_malloc(32);
    assert(my_free(g1 + 16) == -1);
    assert_unlocked();
    assert(HDR(g1)->in_use);
    (void)g2;
}

static void test_free_corrupt_marker(void) {
    void *g1 = my_malloc(32), *p = my_malloc(32), *g2 = my_malloc(32);
    HDR(p)->marker = 0xDEADBEEF;
    assert(my_free(p) == -1);
    assert_unlocked();
    assert(HDR(p)->in_use);
    (void)g1; (void)g2;
}

static void test_coalesce_forward(void) {
    void *g1 = my_malloc(32), *a = my_malloc(64), *b = my_malloc(64), *g2 = my_malloc(32);
    assert(between(g1, g2) == 2);
    size_t len = HDR(a)->length + HDR(b)->length + sizeof(block_header);
    my_free(b);
    my_free(a);
    assert(between(g1, g2) == 1);
    assert(HDR(a)->length == len);
    assert(HDR(a)->next == HDR(g2));
    assert(HDR(g2)->prev == HDR(a));
}

static void test_coalesce_backward(void) {
    void *g1 = my_malloc(32), *a = my_malloc(64), *b = my_malloc(64), *g2 = my_malloc(32);
    size_t len = HDR(a)->length + HDR(b)->length + sizeof(block_header);
    my_free(a);
    my_free(b);
    assert(between(g1, g2) == 1);
    assert(HDR(a)->length == len);
    assert(HDR(g2)->prev == HDR(a));
    assert(HDR(b)->marker != BLOCK_MARKER);
}

static void test_coalesce_both(void) {
    void *g1 = my_malloc(32), *a = my_malloc(64), *b = my_malloc(64), *c = my_malloc(64), *g2 = my_malloc(32);
    assert(between(g1, g2) == 3);
    size_t len = HDR(a)->length + HDR(b)->length + HDR(c)->length + 2 * sizeof(block_header);
    my_free(a);
    my_free(c);
    my_free(b);
    assert(between(g1, g2) == 1);
    assert(HDR(a)->length == len);
    assert(!HDR(a)->in_use);
    assert(HDR(a)->prev == HDR(g1));
    assert(HDR(a)->next == HDR(g2) && HDR(g2)->prev == HDR(a));
}

static void test_no_merge_with_used_neighbors(void) {
    void *g1 = my_malloc(32), *a = my_malloc(64), *g2 = my_malloc(32);
    my_free(a);
    assert(between(g1, g2) == 1);
    assert(HDR(g1)->in_use && HDR(g2)->in_use);
}


static void test_neighbors_data_intact(void) {
    unsigned char *a = my_malloc(64), *b = my_malloc(64), *c = my_malloc(64);
    memset(a, 0xAA, 64); memset(b, 0xBB, 64); memset(c, 0xCC, 64);
    my_free(b);
    for (int i = 0; i < 64; i++) assert(a[i] == 0xAA && c[i] == 0xCC);
    my_free(a);
    for (int i = 0; i < 64; i++) assert(c[i] == 0xCC);
}

static void test_free_all_invariants(void) {
    enum { N = 500 };
    static void *p[N];
    srand(1);
    for (int i = 0; i < N; i++) { p[i] = my_malloc(1 + rand() % 512); assert(p[i]); }
    block_header *head = HDR(p[0]);
    while (head->prev) head = head->prev;
    for (int i = N - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        void *t = p[i]; p[i] = p[j]; p[j] = t;
    }
    for (int i = 0; i < N; i++) assert(my_free(p[i]) == 1);
    for (block_header *b = head; b; b = b->next) {
        assert(b->marker == BLOCK_MARKER);
        assert(!b->in_use);
        if (b->next) {
            assert(b->next->prev == b);
            assert((char *)(b + 1) + b->length != (char *)b->next);
        }
    }
}

static void *worker(void *arg) {
    (void)arg;
    for (int i = 0; i < 10000; i++) {
        void *p = my_malloc(16 + (i % 7) * 24);
        assert(p);
        assert(my_free(p) == 1);
    }
    return NULL;
}

static void test_threads(void) {
    pthread_t t[4];
    for (int i = 0; i < 4; i++) pthread_create(&t[i], NULL, worker, NULL);
    for (int i = 0; i < 4; i++) pthread_join(t[i], NULL);
    assert_unlocked();
}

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
    RUN(test_free_null);
    RUN(test_free_marks_not_in_use);
    RUN(test_double_free);
    RUN(test_double_free_after_merge);
    RUN(test_free_interior_pointer);
    RUN(test_free_corrupt_marker);
    RUN(test_coalesce_forward);
    RUN(test_coalesce_backward);
    RUN(test_coalesce_both);
    RUN(test_no_merge_with_used_neighbors);
    RUN(test_neighbors_data_intact);
    RUN(test_free_all_invariants);
    RUN(test_threads);
    return failed;
}