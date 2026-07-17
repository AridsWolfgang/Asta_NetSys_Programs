#define _DEFAULT_SOURCE
#include "mymalloc.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <pthread.h>

#define ALIGNMENT 16
#define MIN_BLOCK_SIZE (sizeof(block_header_t) + ALIGNMENT)
#define HEAP_EXTEND_SIZE (1024 * 1024)

typedef struct block_header
{
    size_t size;
    int free;
    struct block_header *next;
} block_header_t;

static block_header_t *free_list = NULL;
static pthread_mutex_t alloc_mutex = PTHREAD_MUTEX_INITIALIZER;

static size_t align_up(size_t size)
{
    return (size + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
}

static block_header_t *find_free_block(block_header_t **prev, size_t size)
{
    block_header_t *curr = free_list;
    *prev = NULL;
    while (curr)
    {
        if (curr->free && curr->size >= size)
            return curr;
        *prev = curr;
        curr = curr->next;
    }
    return NULL;
}

static block_header_t *extend_heap(size_t size)
{
    size_t alloc_size = (size > HEAP_EXTEND_SIZE) ? size : HEAP_EXTEND_SIZE;
    alloc_size = align_up(alloc_size);
    void *ptr = mmap(NULL, alloc_size, PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED)
        return NULL;
    block_header_t *block = (block_header_t *)ptr;
    block->size = alloc_size - sizeof(block_header_t);
    block->free = 1;
    block->next = NULL;
    return block;
}

static void split_block(block_header_t *block, size_t size)
{
    size_t remaining = block->size - size;
    if (remaining <= MIN_BLOCK_SIZE)
        return;
    block_header_t *new_block = (block_header_t *)((char *)block + sizeof(block_header_t) + size);
    new_block->size = remaining - sizeof(block_header_t);
    new_block->free = 1;
    new_block->next = block->next;
    block->size = size;
    block->next = new_block;
}

static void coalesce_free_list(void)
{
    block_header_t *curr = free_list;
    while (curr && curr->next)
    {
        char *curr_end = (char *)curr + sizeof(block_header_t) + curr->size;
        if (curr->free && curr->next->free && curr_end == (char *)curr->next)
        {
            curr->size += sizeof(block_header_t) + curr->next->size;
            curr->next = curr->next->next;
            continue;
        }
        curr = curr->next;
    }
}

void *mymalloc(size_t size)
{
    if (size == 0)
        return NULL;
    pthread_mutex_lock(&alloc_mutex);
    size_t aligned_size = align_up(size);
    block_header_t *prev = NULL;
    block_header_t *block = find_free_block(&prev, aligned_size);
    if (block)
    {
        block->free = 0;
        split_block(block, aligned_size);
        pthread_mutex_unlock(&alloc_mutex);
        return (void *)((char *)block + sizeof(block_header_t));
    }
    block = extend_heap(aligned_size);
    if (!block)
    {
        pthread_mutex_unlock(&alloc_mutex);
        return NULL;
    }
    if (!free_list)
    {
        free_list = block;
    }
    else
    {
        block_header_t *tail = free_list;
        while (tail->next)
            tail = tail->next;
        tail->next = block;
    }
    block->free = 0;
    split_block(block, aligned_size);
    pthread_mutex_unlock(&alloc_mutex);
    return (void *)((char *)block + sizeof(block_header_t));
}

void myfree(void *ptr)
{
    if (!ptr)
        return;
    pthread_mutex_lock(&alloc_mutex);
    block_header_t *block = (block_header_t *)((char *)ptr - sizeof(block_header_t));
    block->free = 1;
    coalesce_free_list();
    pthread_mutex_unlock(&alloc_mutex);
}

void *mycalloc(size_t nmemb, size_t size)
{
    size_t total = nmemb * size;
    void *ptr = mymalloc(total);
    if (ptr)
        memset(ptr, 0, total);
    return ptr;
}

void *myrealloc(void *ptr, size_t size)
{
    if (!ptr)
        return mymalloc(size);
    if (size == 0)
    {
        myfree(ptr);
        return NULL;
    }
    block_header_t *block = (block_header_t *)((char *)ptr - sizeof(block_header_t));
    size_t old_size = block->size;
    if (old_size >= size)
        return ptr;
    void *new_ptr = mymalloc(size);
    if (!new_ptr)
        return NULL;
    memcpy(new_ptr, ptr, old_size < size ? old_size : size);
    myfree(ptr);
    return new_ptr;
}

void mymalloc_debug(void)
{
    pthread_mutex_lock(&alloc_mutex);
    printf("=== Free List ===\n");
    block_header_t *curr = free_list;
    int i = 0;
    while (curr)
    {
        printf("block %d: addr=%p size=%zu free=%d next=%p\n",
               i++, (void *)curr, curr->size, curr->free, (void *)curr->next);
        curr = curr->next;
    }
    printf("=================\n");
    pthread_mutex_unlock(&alloc_mutex);
}
