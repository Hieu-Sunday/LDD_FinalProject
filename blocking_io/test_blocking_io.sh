#!/usr/bin/env bash
set -eu
export LC_ALL=C

device=/dev/sbpipe0
job=

fail() {
    printf 'FAIL  %s\n' "$1" >&2
    exit 1
}

[ "$(cat /sys/module/sbpipe/parameters/capacity 2>/dev/null)" = 64 ] ||
    fail "Nap sbpipe voi capacity=64"

tmp=$(mktemp -d)
cleanup() {
    if [ -n "$job" ]; then
        kill "$job" 2>/dev/null || true
        wait "$job" 2>/dev/null || true
    fi
    rm -f -- "$tmp/out" "$tmp/error" "$tmp/yz" "$tmp/q"
    rmdir -- "$tmp"
}
trap cleanup EXIT

check_waiting() {
    sleep 0.2
    kill -0 "$job" 2>/dev/null || fail "$1"
}

expect_eagain() {
    if "$@" 2>"$tmp/error"; then
        fail "Thao tac O_NONBLOCK phai tra EAGAIN"
    fi
    grep -qF 'Resource temporarily unavailable' "$tmp/error" ||
        fail "$(cat "$tmp/error")"
}

exec 3<"$device" 4>"$device"

# Buffer rong va van con mot ben ghi.
expect_eagain dd if="$device" iflag=nonblock of=/dev/null \
    bs=1 count=1 status=none

dd bs=5 count=1 iflag=fullblock status=none <&3 >"$tmp/out" &
job=$!
check_waiting "read ket thuc khi buffer con rong"
printf HELLO >&4
wait "$job"
job=
[ "$(cat "$tmp/out")" = HELLO ] || fail "Doc sai HELLO"
echo "PASS  Doc cho va thuc day khi co HELLO"

# Ghi YZ phai doi du hai cho. Mot byte Q van ghi duoc khi chi con mot cho.
printf '%064d' 0 >&4
printf YZ >"$tmp/yz"
printf Q >"$tmp/q"

expect_eagain dd if="$tmp/yz" of="$device" oflag=nonblock \
    bs=2 count=1 status=none

dd if="$tmp/yz" bs=2 count=1 status=none >&4 &
job=$!
check_waiting "write ket thuc khi buffer con day"

dd bs=1 count=1 status=none <&3 >/dev/null
check_waiting "write 2 byte ket thuc khi chi co 1 cho"

expect_eagain dd if="$tmp/yz" of="$device" oflag=nonblock \
    bs=2 count=1 status=none
dd if="$tmp/q" of="$device" oflag=nonblock bs=1 count=1 status=none ||
    fail "Lan ghi YZ da chiem cho khi chua du 2 byte"

dd bs=2 count=1 iflag=fullblock status=none <&3 >/dev/null
wait "$job"
job=

data=$(dd bs=64 count=1 iflag=fullblock status=none <&3)
[ "$data" = "$(printf '%061dQYZ' 0)" ] || fail "Sai thu tu FIFO"
echo "PASS  Ghi 2 byte cho den khi du ca 2 cho"

# Dong fd ghi trong tien trinh con, sau do dong ben ghi cuoi o shell cha.
dd bs=1 count=1 status=none <&3 4>&- >"$tmp/out" &
job=$!
check_waiting "read tra EOF khi ben ghi van mo"
exec 4>&-
wait "$job"
job=
[ ! -s "$tmp/out" ] || fail "read phai tra EOF"
exec 3<&-

echo "PASS  Ben ghi cuoi dong, ben doc nhan EOF"
echo "PASS  O_NONBLOCK tra EAGAIN khi khong the doc hoac ghi ngay"
