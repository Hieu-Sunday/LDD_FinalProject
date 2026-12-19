KDIR ?= $(HOME)/linux-5.15.163

.PHONY: all bundle

all:
	$(MAKE) -C ring_buffer test_ring_buffer
	$(MAKE) -C poll_signal test_poll_signal
	$(MAKE) -C error_handling test_efault
	$(MAKE) -C stress_test KDIR="$(KDIR)"
	$(MAKE) -C lock_fault KDIR="$(KDIR)"
	$(MAKE) -C final_suite

bundle: all
	tar -czf sbpipe-qemu.tar.gz \
		ring_buffer/test_ring_buffer blocking_io/test_blocking_io.sh \
		poll_signal/test_poll_signal error_handling/test_efault \
		error_handling/test_error_handling.sh stress_test/sbpipe.ko \
		stress_test/test_stress lock_fault/sbpipe.ko \
		lock_fault/test_blocking_io.sh final_suite/test_partial_write \
		final_suite/run_all.sh
