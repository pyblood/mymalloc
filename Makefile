CFLAGS = -Wall -Wextra -g -Isrc -pthread
LIB = src/mymalloc.c
BIN = bin
TEST_BIN = tests/bin

.PHONY: test test_malloc test_free clean

main: src/main.c $(LIB) src/mymalloc.h
	mkdir -p $(BIN)
	gcc $(CFLAGS) src/main.c $(LIB) -o $(BIN)/$@

test: test_malloc test_free

test_malloc: tests/test_my_malloc.c $(LIB) src/mymalloc.h
	mkdir -p $(TEST_BIN)
	gcc $(CFLAGS) tests/test_my_malloc.c $(LIB) -o $(TEST_BIN)/$@
	./$(TEST_BIN)/$@

test_free: tests/test_my_free.c $(LIB) src/mymalloc.h
	mkdir -p $(TEST_BIN)
	gcc $(CFLAGS) tests/test_my_free.c $(LIB) -o $(TEST_BIN)/$@
	./$(TEST_BIN)/$@

clean:
	rm -rf main $(BIN)