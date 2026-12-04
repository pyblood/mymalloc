#include "mymalloc.h"
#include <pthread.h>
#include <unistd.h>
#include <stdio.h>

#define ALIGN 16

static malloc_header *heap;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;


static inline size_t heap_size() {
    return (size_t)heap->numPages * PAGE_SIZE;
}

static inline char *heap_end() {
    return (char *)heap + heap_size();
}

static int init_heap() {
    if (heap) return 1;

    char *start = sbrk(0);
    size_t padding = (ALIGN - (uintptr_t)start % ALIGN) % ALIGN;
    if (sbrk(padding + PAGE_SIZE)) return 0;

    heap = (malloc_header *)(start + padding);
    heap->marker = HEADER_MARKER;
    heap->numBlocks = 1;
    heap->numPages = 1; 

    uint32_t length = PAGE_SIZE - sizeof(block_header) - sizeof(malloc_header);
    init_block(heap + sizeof(malloc_header), length);

    return 1;
}

block_header *init_block(void *addr, size_t size) {
    block_header *block = (block_header *) addr;
    
    block->marker = BLOCK_MARKER;
    block->prev = NULL;
    block->next = NULL;
    block->length = size;
    block->in_use = false;

    return block;
}

void *my_malloc(size_t size) {
    if (size <= 0 || size > SIZE_MAX - sizeof(block_header)) return NULL;
    
    if (!heap) {
        heap = sbrk(0);
        sbrk(PAGE_SIZE);
    }

    pthread_mutex_lock(&mu);
    void *loc = init_heap() ? add_block(size) : NULL;
    pthread_mutex_unlock(&mu);

    return loc;
}

void *add_block(size_t size) {
    // get block
    block_header *block = (block_header *)find_new_block(size);

    // add pages to create block big enough

    // check if there is a free block at the end of the heap
    if (block == NULL) {
        char *end = heap_end();
        uint32_t p_len = 0;
        while (p_len < size + sizeof(block_header)) {
            sbrk(PAGE_SIZE);
            p_len += PAGE_SIZE;
        }

        block = init_block(end, p_len - sizeof(block_header));
    }

    // set the block as used
    uint32_t old_length = block->length;
    block->in_use = true;
    block->length = size;

    // create new block header 
    block_header *next_block = init_block((char *)block + sizeof(block_header) + block->length, old_length - size);
    next_block->next = block->next;
    next_block->prev = block;
    block->next = next_block;
    if (next_block->next != NULL) {
        next_block->next->prev = next_block;
    }

    return block + sizeof(block_header);
}

block_header *find_new_block(size_t size) {
    block_header *current = (block_header *)((char *)heap + sizeof(malloc_header));
    block_header *smallest = NULL;

    while (current != NULL) {
        if (current->marker != BLOCK_MARKER) {
            break;
        }

        if (!current->in_use && size + sizeof(block_header) <= current->length &&
            (!smallest || current->length < smallest->length))
            smallest = current;

        current = current->next;
    }

    return smallest;
}