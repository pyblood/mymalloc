CFLAGS = -Wall -Wextra -g -Isrc -pthread
LIB = src/mymalloc.c

.PHONY: test test_malloc test_free clean

main: src/main.c $(LIB) src/mymalloc.h
	gcc $(CFLAGS) src/main.c $(LIB) -o $@

test: test_malloc test_free

test_malloc: tests/test_my_malloc.c $(LIB) src/mymalloc.h
	gcc $(CFLAGS) tests/test_my_malloc.c $(LIB) -o $@
	./$@

test_free: tests/test_my_free.c $(LIB) src/mymalloc.h
	gcc $(CFLAGS) tests/test_my_free.c $(LIB) -o $@
	./$@

clean:
	rm -f main test_malloc test_free