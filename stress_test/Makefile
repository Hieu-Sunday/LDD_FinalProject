obj-m := sbpipe.o
KDIR ?= /lib/modules/$(shell uname -r)/build

.PHONY: all module clean
all: module test_stress

module:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" modules

test_stress: test_stress.c
	$(CC) -std=c11 -Wall -Wextra -O2 -static -pthread -o $@ $<

clean:
	$(MAKE) -C "$(KDIR)" M="$(CURDIR)" clean
	$(RM) test_stress
