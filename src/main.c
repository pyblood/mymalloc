#include "mymalloc.h"

#define CAP (PAGE_SIZE - sizeof(malloc_header) - sizeof(block_header))

int main() {
    my_malloc(CAP + PAGE_SIZE);
}