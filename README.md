# mymalloc

A from-scratch `malloc` implementation in C, built on `sbrk`. I wrote it to learn how
allocators work and to get hands-on experience with systems programming. In this project I learned about block layout,
free-space search, splitting, coalescing, and the tradeoffs between them.

## Status

- [x] `my_malloc` with best-fit search and block splitting
- [x] `my_free` and coalescing of adjacent free blocks
- [x] Thread safety via a global mutex
- [x] Unit tests for `my_malloc` and `my_free`
- [ ] `calloc` / `realloc`
- [ ] Treap index for free blocks
- [ ] Benchmarks against glibc malloc


## Usage

```c
#include "mymalloc.h"

int *a = my_malloc(10 * sizeof *a);
my_free(a);
```

`my_malloc` returns `NULL` for a zero-size request or when the heap can't grow.
`my_free` returns `1` on success, `0` for `NULL`, and `-1` for a pointer that isn't a
live allocation (bad pointer or double free).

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
**best fit** (smallest block of memory that can hold the request). If nothing fits, it grows
the heap by enough pages to cover the request.

### Splitting

The chosen block is trimmed to the requested size and the leftover space becomes a new
free block, linked in after it.

### Freeing and coalescing

`my_free` checks the block's marker and `in_use` flag, which catches double frees and
pointers that didn't come from `my_malloc`. It then marks the block free and merges it
with its next and previous neighbors if they are free too. A merged-away header has its
marker cleared, so a stale pointer into it is rejected on a later free. Because the heap
is always contiguous, list neighbors are always physical neighbors, which is what makes
merging by list order safe.

### Thread safety

A single global mutex guards the whole heap. `my_malloc` and `my_free` each take it for
their full duration.

## Known limitations

- Search is O(n): every `my_malloc` walks the entire block list.    
- No alignment guarantee on returned pointers.
- Assumes it is the only user of `sbrk`.
-  The heap never shrinks. Freed memory stays in the heap and is not returned to the OS.

## Roadmap

**Treap free-block index.** Add a treap of free blocks keyed on (size, address), with
random priorities for balance. Best-fit lookup becomes an expected O(log n) lower-bound
query instead of a full list scan. The linked list stays as the address-ordered view
used for splitting and coalescing.