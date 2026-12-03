#include "mymalloc.h"
#include <unistd.h>
#include <stdio.h>

static malloc_header *heap;

static inline size_t heap_size() {
    return (size_t)heap->numPages * PAGE_SIZE;
}

static inline char *heap_end() {
    return (char *)heap + heap_size();
}

block_header *init_block(char *idx, size_t size) {
    block_header *block = (block_header *) idx;
    
    block->marker = BLOCK_MARKER;
    block->prev = NULL;
    block->next = NULL;
    block->length = size;
    block->in_use = false;

    return block;
}

void *my_malloc(size_t size) {
    if (!heap) {
        heap = sbrk(0);
        sbrk(PAGE_SIZE);
    }

    if (heap->marker != HEADER_MARKER) {
        // initialize malloc header
        heap->marker = HEADER_MARKER;
        heap->numBlocks = 1;
        heap->numPages = 1; 
        heap->lock = false;

        // initialize the first block
        uint32_t length = PAGE_SIZE - sizeof(block_header) - sizeof(malloc_header);
        init_block((char *)heap + sizeof(malloc_header), length);
    }
    
    return add_block(size);
}

void *add_block(size_t size) {
    // check lock
    while (heap->lock) {
        sleep(1);
    }

    // set lock
    heap->lock = true;

    // get block
    block_header *block = (block_header *)find_new_block(size);

    // add pages to create block big enough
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

    // remove lock
    heap->lock = false;

    return (char *)block + sizeof(block_header);
}

block_header *find_new_block(size_t size) {
    block_header *current = (block_header *)((char *)heap + sizeof(malloc_header));
    block_header *smallest = NULL;

    while (current != NULL) {
        if (current->marker != BLOCK_MARKER) {
            break;
        }

        if (!current->in_use && size + sizeof(block_header) < current->length &&
            (!smallest || current->length < smallest->length))
            smallest = current;

        current = current->next;
    }

    return smallest;
}