# mymalloc

A from-scratch `malloc` implementation in C, built on `sbrk`. I wrote it to learn how
allocators work: block layout, free-space search, splitting, and the tradeoffs between them.

## Status

- [x] `my_malloc` with best-fit search and block splitting
- [ ] `my_free` and coalescing of adjacent free blocks
- [ ] `calloc` / `realloc`
- [ ] Treap index for free blocks
- [ ] Benchmarks against glibc malloc


## Usage

```c
#include "mymalloc.h"

int *a = my_malloc(10 * sizeof *a);
```

## Design

### Heap layout

The heap is one contiguous region grown with `sbrk` in `PAGE_SIZE` steps. It starts with a
single `malloc_header` that holds heap-wide metadata (page count, block count, a lock flag,
and a magic marker). The rest of the heap is a doubly linked list of blocks in address order:

```
[ malloc_header ][ block_header | payload ][ block_header | payload ] ...
```

Each `block_header` holds a magic marker, `prev`/`next` pointers, the payload length,
and an `in_use` flag. Markers let the allocator detect corrupted headers and stop
walking the list when it hits garbage.

### Allocation

`my_malloc` initializes the heap on first use, then searches the whole list for the
**best fit**: the smallest free block that can hold the request plus a header for the
remainder. If nothing fits, it grows the heap by enough pages to cover the request.

### Splitting

The chosen block is trimmed to the requested size and the leftover space becomes a new
free block, linked in after it.

## Known limitations

- Search is O(n): every `my_malloc` walks the entire block list.
- Free blocks are never merged, so the heap fragments over time (`my_free` and coalescing are not written yet).
- No alignment guarantee on returned pointers.
- Not thread-safe. The lock flag is a placeholder and is not atomic.
- Assumes it is the only user of `sbrk`.

## Roadmap

**Treap free-block index.** Add a treap of free blocks keyed on (size, address), with
random priorities for balance. Best-fit lookup becomes an expected O(log n) lower-bound
query instead of a full list scan. The linked list stays as the address-ordered view
used for splitting and coalescing.