#!/usr/bin/env bash
set -eu

cpus=$(nproc)
if [ "$cpus" -lt 2 ]; then
    echo "FAIL  Can it nhat 2 vCPU de chay stress test"
    exit 1
fi

if grep -q '^sbpipe ' /proc/modules; then
    echo "FAIL  Go ban sbpipe dang nap truoc khi chay"
    exit 1
fi

printf 'QEMU: kernel=%s, arch=%s, vCPU=%s\n' "$(uname -r)" "$(uname -m)" "$cpus"

marker="sbpipe_CONC01_start_$(date +%s)_$$"
printf '<6>%s\n' "$marker" > /dev/kmsg

status=0
if insmod ./sbpipe.ko; then
    printf 'Ring buffer capacity: %s byte\n' \
        "$(cat /sys/module/sbpipe/parameters/capacity)"
    timeout -k 3s 100s ./test_stress || status=$?
    rmmod sbpipe || status=1
else
    status=1
fi

dmesg -r > dmesg_full.log
awk -v mark="$marker" 'index($0, mark) { show = 1 } show' \
    dmesg_full.log > dmesg_stress.log

if [ ! -s dmesg_stress.log ]; then
    echo "FAIL  Khong tim thay moc bat dau trong dmesg"
    exit 1
fi

if grep -Ei '(^<[0-4]>|(^|[^[:alnum:]_])(Oops|BUG|WARNING)([^[:alnum:]_]|$)|kernel panic)' \
    dmesg_stress.log; then
    echo "FAIL  dmesg co loi hoac canh bao trong luc test"
    exit 1
fi

if [ "$status" -ne 0 ]; then
    printf 'FAIL  Lan chay ket thuc voi ma %s\n' "$status"
    exit "$status"
fi

echo "PASS  dmesg khong co Oops, BUG hay WARNING"
