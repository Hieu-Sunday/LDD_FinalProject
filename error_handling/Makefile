obj-m := sbpipe.o
KDIR ?= /lib/modules/$(shell uname -r)/build

.PHONY: all module clean
all: module test_efault

module:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

test_efault: test_efault.c
	$(CC) -std=c11 -Wall -Wextra -O2 -static -o $@ $<

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) test_efault
