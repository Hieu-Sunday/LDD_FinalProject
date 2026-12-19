#!/usr/bin/env bash
set -eu

fail() {
    printf 'FAIL  %s\n' "$1" >&2
    exit 1
}

./test_efault

# Keep a device file open while trying to remove the module.
exec 3</dev/sbpipe0

if rmmod sbpipe 2>/dev/null; then
    fail "rmmod thanh cong khi thiet bi van dang mo"
fi

[ -d /sys/module/sbpipe ] || fail "Module bien mat khi thiet bi dang mo"
echo "PASS  rmmod bi tu choi khi /dev/sbpipe0 dang mo"

exec 3<&-
rmmod sbpipe

for path in /dev/sbpipe0 /dev/sbpipe1 /sys/class/sbpipe /sys/module/sbpipe; do
    [ ! -e "$path" ] || fail "Con sot $path sau khi go module"
done

if grep -Eq '^[[:space:]]*[0-9]+[[:space:]]+sbpipe[[:space:]]*$' /proc/devices; then
    fail "Con sot sbpipe trong /proc/devices"
fi

echo "PASS  Dong file, go module va don sach dang ky thiet bi"
