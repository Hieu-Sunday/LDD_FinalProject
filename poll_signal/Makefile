obj-m := sbpipe.o
KDIR ?= /lib/modules/$(shell uname -r)/build

.PHONY: all module clean
all: module test_poll_signal

module:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

test_poll_signal: test_poll_signal.c
	$(CC) -std=c11 -Wall -Wextra -O2 -static -o $@ $<

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) test_poll_signal
