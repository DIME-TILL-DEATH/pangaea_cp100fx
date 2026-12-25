#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/test"; rmdir "$tmp"' EXIT
for board in __DEV_BOARD__ __MONO_MOD__ __STEREO_MOD__; do
    defs="-D$board"
    if [ "$board" = __DEV_BOARD__ ]; then defs="$defs -D__MONO_MOD__"; fi
    "${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror $defs -I. -I../../src/application/periphery \
        test.cc ../../src/application/periphery/codec.cc -o "$tmp/test"
    "$tmp/test"
    echo "$board codec PASS"
done
