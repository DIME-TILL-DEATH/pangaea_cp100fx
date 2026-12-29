#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
tiny=third_party/tinyusb/src
if [ ! -f "$tiny/tusb.h" ]; then
    echo "Initialize TinyUSB: git submodule update --init third_party/tinyusb" >&2
    exit 1
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
"${CC:-cc}" -std=gnu11 -Wall -Wextra -DCFG_TUSB_OS=OPT_OS_NONE \
    -I src/include -I "$tiny" tests/usb/test_descriptors.c \
    src/application/usb/descriptors.c -o "$tmp/descriptors"
"$tmp/descriptors"
