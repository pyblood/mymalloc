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

int *my_malloc(size_t size) {
    if (!heap) {
        heap = sbrk(0);
        sbrk(PAGE_SIZE);
    }

    if (heap->marker != HEADER_MARKER) {
        printf("Initialization\n");
        heap->marker = HEADER_MARKER;
        heap->numBlocks = 1;
        heap->numPages = 1; 
        heap->lock = false;

        malloc_block *first_block = (malloc_block *)((char *)heap + sizeof(malloc_header));
        first_block->marker = BLOCK_MARKER;
        first_block->prev = NULL;
        first_block->next = NULL;
        first_block->length = PAGE_SIZE - sizeof(malloc_header) - sizeof(malloc_block);
        first_block->in_use = false;
    }
    printf("Marker: %d\n", heap->marker);

}