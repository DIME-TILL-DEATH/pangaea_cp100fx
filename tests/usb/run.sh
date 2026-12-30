#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tiny=src/libusb

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -Wall -Wextra -DCFG_TUSB_OS=OPT_OS_NONE \
    -I src/include -I "$tiny" tests/usb/test_descriptors.c \
    src/application/usb/descriptors.c -o "$tmp/descriptors"
"$tmp/descriptors"

"${CXX:-c++}" -std=gnu++14 -Wall -Wextra -DCFG_TUSB_OS=OPT_OS_NONE \
    -I tests/usb/mock -I src/include -I "$tiny" \
    -I src/application/usb tests/usb/test_sdk_libc.cc -o "$tmp/sdk_libc"
"$tmp/sdk_libc"
