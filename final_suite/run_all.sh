#!/usr/bin/env bash
set -eu
export LC_ALL=C

cd "$(dirname "$0")"
root=$(cd .. && pwd)
good="$root/stress_test/sbpipe.ko"
fault="$root/lock_fault/sbpipe.ko"

fail() {
    printf 'FAIL  %s\n' "$1" >&2
    exit 1
}

[ "$(nproc)" -ge 2 ] || fail "Can it nhat 2 vCPU"
[ ! -d /sys/module/sbpipe ] || fail "Go sbpipe dang nap truoc khi chay"

marker="sbpipe_suite_$(date +%s)_$$"

unload() {
    if [ -d /sys/module/sbpipe ]; then
        rmmod sbpipe
    fi
}

finish() {
    local status=$?
    trap - EXIT

    unload || status=1
    dmesg -r > dmesg_full.log || status=1
    awk -v mark="$marker" 'index($0, mark) { show = 1 } show' \
        dmesg_full.log > dmesg_suite.log || status=1

    if [ ! -s dmesg_suite.log ]; then
        echo "FAIL  Khong tim thay moc bat dau trong dmesg"
        status=1
    elif grep -Ei '(^<[0-4]>|(^|[^[:alnum:]_])(Oops|BUG|WARNING)([^[:alnum:]_]|$)|kernel panic)' \
        dmesg_suite.log; then
        echo "FAIL  dmesg co loi hoac canh bao trong luc test"
        status=1
    fi

    if [ "$status" -eq 0 ]; then
        echo "PASS  dmesg khong co Oops, BUG hay WARNING"
        echo "PASS  ALL TESTS"
    else
        printf 'FAIL  Bo test ket thuc voi ma %s\n' "$status"
    fi
    exit "$status"
}

run_case() {
    local name=$1 capacity=$2 limit=$3 directory=$4
    shift 4

    printf '\n=== %s ===\n' "$name"
    insmod "$good" capacity="$capacity"
    (cd "$directory" && timeout -k 3s "$limit" "$@")
    unload
}

printf 'QEMU: kernel=%s, arch=%s, vCPU=%s\n' \
    "$(uname -r)" "$(uname -m)" "$(nproc)"
printf '<6>%s\n' "$marker" > /dev/kmsg
trap finish EXIT

run_case ring_buffer    64 15s "$root/ring_buffer"    ./test_ring_buffer
run_case blocking_io    64 15s "$root/blocking_io"    bash ./test_blocking_io.sh
run_case poll_signal    64 15s "$root/poll_signal"    ./test_poll_signal
run_case error_handling 64 15s "$root/error_handling" bash ./test_error_handling.sh
run_case partial_write  64 15s "$PWD"                ./test_partial_write
run_case stress_test  4096 100s "$root/stress_test"   ./test_stress

printf '\n=== lock_fault ===\n'
insmod "$fault" capacity=64

fault_status=0
(cd "$root/lock_fault" && timeout -k 3s 10s bash ./test_blocking_io.sh) \
    > lock_fault.log 2>&1 || fault_status=$?

cat lock_fault.log
[ "$fault_status" -eq 1 ] || fail "Ma thoat cua ban lock_fault khong dung"
grep -qF 'Connection timed out' lock_fault.log ||
    fail "Chua bat duoc loi doc cho khi giu mutex"

echo "PASS  Bo test phat hien ban driver giu mutex khi cho"
unload
