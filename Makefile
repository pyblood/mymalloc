CFLAGS = -Wall -Wextra -g -Isrc -pthread
LIB = src/mymalloc.c

main: src/main.c $(LIB) src/mymalloc.h
	gcc $(CFLAGS) src/main.c $(LIB) -o $@

test: tests/test_mymalloc.c $(LIB) src/mymalloc.h
	gcc $(CFLAGS) tests/test_mymalloc.c $(LIB) -o $@
	./$@

clean:
	rm -f main test