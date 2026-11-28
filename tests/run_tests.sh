#!/usr/bin/env bash
#
# The tests that run on the host. They need nothing but a C compiler.
#
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"

compiler="${CC:-cc}"
output="$root/build/tests"

mkdir -p "$output"

status=0

for test in "$root"/tests/test_*.c; do
    name="$(basename "$test" .c)"

    "$compiler" -std=c11 -Wall -Wextra -Werror -O1 \
        -I"$root/components/emv/include" \
        -I"$root/components/pn5180_fwu/include" \
        -I"$root/components/readerdata/include" \
        -I"$root/tests" \
        "$test" \
        "$root/components/emv/src/emv.c" \
        "$root/components/emv/src/emv_tags.c" \
        "$root/components/emv/src/emv_tlv.c" \
        "$root/components/pn5180_fwu/src/pn5180_fwu_protocol.c" \
        "$root/components/readerdata/src/readerdata.c" \
        -o "$output/$name"

    if ! "$output/$name"; then
        status=1
    fi
done

if [ "$status" -eq 0 ]; then
    echo "all tests passed"
fi

exit "$status"
