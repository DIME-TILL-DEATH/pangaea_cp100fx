#!/bin/sh
set -eu
cd "$(dirname "$0")"
sh test_image.sh
dsp=${SHARC_SOURCE:-../../../cp100fx-SHARC/sharc-cces/source}
mcu=../../src/application/dsp_control
cmp "$dsp/control/wire.h" "$mcu/wire.h"
build=$(mktemp -d)
trap 'rm -f "$build"/*.o "$build/test"; rmdir "$build"' EXIT
flags="-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
for src in audio/audio audio/meters control/registers control/transport; do
    "${CC:-cc}" -std=c99 $flags -Wno-unknown-pragmas -c "$dsp/$src.c" -o "$build/${src##*/}.o"
done
periphery=../../src/application/periphery
"${CXX:-c++}" -std=c++11 $flags -I"$periphery" test_keys.cc -o "$build/test"
"$build/test"
for defs in "-D__MONO_MOD__ -D__DEV_BOARD__" "-D__MONO_MOD__"; do
    echo "Testing $defs"
    "${CXX:-c++}" -std=c++11 $flags $defs -Imock -I"$periphery" test_boot.cc -o "$build/test"
    "$build/test"
    # codec.h uses the target compiler's anonymous-struct extension.
    "${CXX:-c++}" -std=c++11 $flags -Wno-pedantic $defs -I../codec \
        -c "$periphery/codec.cc" -o "$build/codec.o"
    "${CXX:-c++}" -std=c++11 $flags $defs -I"$dsp" -I"$mcu" \
        -I../codec -isystem "$periphery" paired.cc "$mcu/master.cc" "$mcu/service.cc" \
        "$build"/*.o -o "$build/test"
    "$build/test"
    "$build/test" dsp-first
    # DEV_BOARD inherits the MONO UI. Its LED code must never drive DSP CS.
    "${CXX:-c++}" -std=c++14 $flags $defs -Imock -I"$mcu" -I"$periphery" \
        test_bus.cc "$mcu/bus.cc" "$mcu/master.cc" "$periphery/led.cc" -o "$build/test"
    "$build/test"
done
