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

typedef struct block_header{ 
    uint32_t marker;
    struct block_header *prev;
    struct block_header *next;
    uint32_t length;
    bool in_use;
} block_header;

block_header *init_block(char *idx, size_t size);
void *my_malloc(size_t size);
void *add_block(size_t size);
block_header *find_new_block(size_t size);