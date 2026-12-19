.PHONY: all clean

all: test_partial_write

test_partial_write: test_partial_write.c
	$(CC) -std=c11 -Wall -Wextra -O2 -static -o $@ $<

clean:
	$(RM) test_partial_write
