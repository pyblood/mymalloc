#include "mymalloc.h"

#define CAP (PAGE_SIZE - sizeof(malloc_header) - sizeof(block_header))

int main() {
    int *hello = my_malloc(1);

    return 0;   

}