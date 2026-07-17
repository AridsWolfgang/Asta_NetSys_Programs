#include "mymalloc.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name)                                         \
    do                                                     \
    {                                                      \
        printf("  TEST: %s ... ", name);                   \
        if (1)                                             \
        {                                                  \
            tests_passed++;                                \
            printf("PASSED\n");                            \
        }                                                  \
    } while (0)

#define ASSERT(cond)                                       \
    do                                                     \
    {                                                      \
        if (!(cond))                                       \
        {                                                  \
            printf("FAILED at %s:%d: %s\n",                \
                   __FILE__, __LINE__, #cond);             \
            tests_passed--;                                \
            tests_failed++;                                \
            return;                                        \
        }                                                  \
    } while (0)

static void test_malloc_free_basic(void)
{
    int *p = (int *)mymalloc(10 * sizeof(int));
    ASSERT(p != NULL);
    for (int i = 0; i < 10; i++)
        p[i] = i * 2;
    for (int i = 0; i < 10; i++)
        ASSERT(p[i] == i * 2);
    myfree(p);
    TEST("basic malloc/free");
}

static void test_malloc_null_size(void)
{
    void *p = mymalloc(0);
    ASSERT(p == NULL);
    TEST("malloc(0) returns NULL");
}

static void test_free_null(void)
{
    myfree(NULL);
    TEST("free(NULL) does not crash");
}

static void test_calloc(void)
{
    int *p = (int *)mycalloc(100, sizeof(int));
    ASSERT(p != NULL);
    for (int i = 0; i < 100; i++)
        ASSERT(p[i] == 0);
    myfree(p);
    TEST("calloc zero-initializes");
}

static void test_realloc_larger(void)
{
    int *p = (int *)mymalloc(5 * sizeof(int));
    ASSERT(p != NULL);
    for (int i = 0; i < 5; i++)
        p[i] = 42;
    int *q = (int *)myrealloc(p, 20 * sizeof(int));
    ASSERT(q != NULL);
    for (int i = 0; i < 5; i++)
        ASSERT(q[i] == 42);
    myfree(q);
    TEST("realloc to larger size");
}

static void test_realloc_smaller(void)
{
    int *p = (int *)mymalloc(100 * sizeof(int));
    ASSERT(p != NULL);
    p[0] = 99;
    int *q = (int *)myrealloc(p, 10 * sizeof(int));
    ASSERT(q != NULL);
    ASSERT(q[0] == 99);
    myfree(q);
    TEST("realloc to smaller size (same pointer)");
}

static void test_realloc_null(void)
{
    int *p = (int *)myrealloc(NULL, 50 * sizeof(int));
    ASSERT(p != NULL);
    myfree(p);
    TEST("realloc(NULL, size) acts like malloc");
}

static void test_many_allocations(void)
{
    void *ptrs[100];
    for (int i = 0; i < 100; i++)
    {
        ptrs[i] = mymalloc(64);
        ASSERT(ptrs[i] != NULL);
        memset(ptrs[i], i, 64);
    }
    for (int i = 0; i < 100; i++)
    {
        unsigned char *buf = (unsigned char *)ptrs[i];
        for (int j = 0; j < 64; j++)
            ASSERT(buf[j] == (unsigned char)i);
    }
    for (int i = 0; i < 100; i++)
        myfree(ptrs[i]);
    TEST("many small allocations");
}

static void test_interleaved_alloc_free(void)
{
    void *a = mymalloc(128);
    void *b = mymalloc(256);
    void *c = mymalloc(64);
    ASSERT(a && b && c);
    myfree(b);
    void *d = mymalloc(128);
    ASSERT(d != NULL);
    myfree(a);
    myfree(c);
    myfree(d);
    TEST("interleaved alloc/free with coalescing");
}

int main(void)
{
    printf("=== mymalloc Test Suite ===\n\n");
    test_malloc_free_basic();
    test_malloc_null_size();
    test_free_null();
    test_calloc();
    test_realloc_larger();
    test_realloc_smaller();
    test_realloc_null();
    test_many_allocations();
    test_interleaved_alloc_free();
    printf("\n=== Results: %d passed, %d failed ===\n",
           tests_passed - tests_failed, tests_failed);
    return tests_failed > 0 ? 1 : 0;
}
