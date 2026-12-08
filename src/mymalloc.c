#include "mymalloc.h"
#include <pthread.h>
#include <unistd.h>
#include <stdio.h>

#define ALIGN 16
#define MIN_PAYLOAD 16

static malloc_header *heap;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;

// static function declarations
static size_t heap_size(void);
static void *heap_end(void);
static void *heap_start(void);
static int init_heap(void);
static block_header *init_block(void *addr, size_t size);
static void *grow(size_t size);
static void *add_block(size_t size);
static block_header *find_new_block(size_t size);
static block_header *coalesce(block_header *left, block_header *right);

void *my_malloc(size_t size) {
    if (size == 0 || size > SIZE_MAX - sizeof(block_header) - PAGE_SIZE - ALIGN) return NULL;
    
    size = (size + ALIGN - 1) & ~(size_t)(ALIGN - 1);

    pthread_mutex_lock(&mu);
    void *loc = init_heap() ? add_block(size) : NULL;
    pthread_mutex_unlock(&mu);

    return loc;
}

int my_free(void *ptr) {
    if (!ptr)return 0;

    pthread_mutex_lock(&mu);
    block_header *free_block = (block_header *)((char *) ptr - sizeof(block_header));
    if (free_block->marker != BLOCK_MARKER || !free_block->in_use) {
        pthread_mutex_unlock(&mu);
        return -1;
    }
    free_block->in_use = false;
    // coalesce forward
    if (free_block->next && !free_block->next->in_use) free_block = coalesce(free_block, free_block->next); 
    // coalesce backward
    if (free_block->prev && !free_block->prev->in_use) free_block = coalesce(free_block->prev, free_block);
    pthread_mutex_unlock(&mu);

    return 1;
}

static block_header *coalesce(block_header *left, block_header *right) {
    if ((left->marker != BLOCK_MARKER && !left->in_use) || (right->marker != BLOCK_MARKER && !right->in_use)) return NULL;
    

    left->length += right->length + sizeof(block_header);
    heap->numBlocks--;
    right->marker = 0;
    left->next = right->next;

    return left;
}

static size_t heap_size(void) {
    return (size_t)heap->numPages * PAGE_SIZE;
}

static void *heap_end(void) {
    return (char *)heap + heap_size();
}

static void *heap_start(void) {
    return (char *)heap + sizeof(malloc_header);
}

static int init_heap(void) {
    if (heap) return 1;

    char *start = sbrk(0);
    size_t padding = (ALIGN - (uintptr_t)start % ALIGN) % ALIGN;
    if (sbrk(padding + PAGE_SIZE) == (void *)-1) return 0;

    heap = (malloc_header *)(start + padding);
    heap->marker = HEADER_MARKER;
    heap->numBlocks = 1;
    heap->numPages = 1; 

    init_block(heap_start(), PAGE_SIZE - sizeof(block_header) - sizeof(malloc_header));

    return 1;
}

static block_header *init_block(void *addr, size_t size) {
    block_header *block = (block_header *) addr;
    
    block->marker = BLOCK_MARKER;
    block->prev = NULL;
    block->next = NULL;
    block->length = size;
    block->in_use = false;

    return block;
}

static void *grow(size_t size) {
    size_t grow_bytes = (size + sizeof(block_header) + PAGE_SIZE - 1) / PAGE_SIZE * PAGE_SIZE;
    void *end = heap_end();

    if (sbrk(0) != end || sbrk(grow_bytes) != end) return NULL;
    heap->numPages += grow_bytes / PAGE_SIZE;

    block_header *last = heap_start();
    while(last->next) last = last->next;

    if (!last->in_use) {
        last->length += grow_bytes;
        return last;
    }

    block_header *block = init_block(end, grow_bytes - sizeof(block_header));
    block->prev = last;
    last->next = block;
    heap->numBlocks += 1;
    return block;
}

static void *add_block(size_t size) {
    // get block
    block_header *block = (block_header *)find_new_block(size);

    // add pages to create block big enough
    if (!block && !(block = grow(size))) return NULL;

    if (block->length >= size + sizeof(block_header) + MIN_PAYLOAD) {
        block_header *rest = init_block(
            (char *)block + sizeof(block_header) + size,
            block->length - size - sizeof(block_header));
        rest->prev = block;
        rest->next = block->next;
        if (rest->next) rest->next->prev = rest;
        block->next = rest;
        block->length = size;
        heap->numBlocks++;
    }

    block->in_use = true;
    return (char *)block + sizeof(block_header);
}

static block_header *find_new_block(size_t size) {
    block_header *current = heap_start();
    block_header *smallest = NULL;

    while (current != NULL) {
        if (current->marker != BLOCK_MARKER) break;

        if (!current->in_use && current->length >= size &&
            (!smallest || current->length < smallest->length))
            smallest = current;

        current = current->next;
    }

    return smallest;
}