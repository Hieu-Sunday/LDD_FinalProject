obj-m := sbpipe.o
KDIR ?= /lib/modules/$(shell uname -r)/build

.PHONY: all module clean
all: module test_ring_buffer

module:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

test_ring_buffer: test_ring_buffer.c
	$(CC) -std=c11 -Wall -Wextra -O2 -static -o $@ $<

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) test_ring_buffer
