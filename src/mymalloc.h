#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define PAGE_SIZE 4096
#define BLOCK_MARKER 0xA110CA7Eu
#define HEADER_MARKER 0xA110C8EDu

typedef struct {
    uint32_t marker;
    uint32_t numBlocks;
    uint16_t numPages;
    bool lock;
} malloc_header;

typedef struct { 
    uint32_t marker;
    struct malloc_block *prev;
    struct malloc_block *next;
    uint32_t length;
    bool in_use;
} malloc_block;

static inline size_t heap_size();
static inline char *heap_end();
int *my_malloc(size_t size);