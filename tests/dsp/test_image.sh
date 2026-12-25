#!/bin/sh
# Check the actual hardware defines and GNU linker symbols without needing
# the SDK, a real DSP image or any placeholder files in src/application.
set -eu
cd "$(dirname "$0")"
obj=$(mktemp)
trap 'rm -f "$obj"' EXIT
check_image() {
    variant=$1
    image=$2
    defs=$(make --no-print-directory -s -C ../../src -f - MODIFICATION="$variant" flags <<'MAKE'
include options.mk
flags:
	@echo $(HARDWARE_DEFS)
MAKE
)
    "${CXX:-c++}" -std=c++11 -O2 $defs -I../../src/application/periphery -x c++ -c -o "$obj" - <<'CPP'
#include "dsp_image.h"
DspBoot::Image getImage() { return DspBoot::selectedImage; }
CPP
    symbols=$(nm -u "$obj" | awk '/_binary_/ {print $NF}' | LC_ALL=C sort)
    expected=$(printf '_binary_%s_ldr_%s\n' "$image" end "$image" start)
    if [ "$symbols" != "$expected" ]; then
        echo "$variant expected $expected, found $symbols" >&2
        exit 1
    fi
    echo "$variant selects $image.ldr PASS"
}
check_image DEV_BOARD Pangaea_CP100FX_NAM_DEV
check_image MONO Pangaea_CP100FX_NAM_MONO
check_image STEREO Pangaea_CP100FX_stereo
