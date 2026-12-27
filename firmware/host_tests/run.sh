#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT

set --
for include in components/*/include; do
    set -- "$@" "-I$include"
done

for test in host_tests/test_*.c components/*/host_test/test_*.c; do
    [ -f "$test" ] || continue
    echo "Running $test"
    cc -std=c11 -Wall -Wextra "$@" "$test" -lmbedtls -lmbedx509 -lmbedcrypto -o "$build/test"
    "$build/test"
done
