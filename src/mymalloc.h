#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define PAGE_SIZE 4096
#define BLOCK_MARKER 0xA110CA7Eu
#define HEADER_MARKER 0xA110C8EDu

typedef struct {
    uint32_t marker;
    size_t numBlocks;
    size_t numPages;
} malloc_header;

typedef struct block_header{ 
    uint32_t marker;
    struct block_header *prev;
    struct block_header *next;
    size_t length;
    bool in_use;
} block_header;

void *my_malloc(size_t size);
int my_free(void *ptr);