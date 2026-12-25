#!/bin/sh
set -eu
cd "$(dirname "$0")"
dsp=${SHARC_SOURCE:-../../../cp100fx-SHARC/sharc-cces/source}
mcu=../../src/application/dsp_control
cmp "$dsp/control/wire.h" "$mcu/wire.h"
build=$(mktemp -d)
trap 'rm -f "$build"/*.o "$build/test"; rmdir "$build"' EXIT
flags="-DDSP_SPI_CONTROL=1 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
for src in audio/audio audio/meters control/registers control/transport; do
    "${CC:-cc}" -std=c99 $flags -Wno-unknown-pragmas -c "$dsp/$src.c" -o "$build/${src##*/}.o"
done
"${CXX:-c++}" -std=c++11 $flags -I"$dsp" -I"$mcu" paired.cc "$mcu/master.cc" "$mcu/service.cc" "$build"/*.o -o "$build/test"
"$build/test"
# DEV_BOARD inherits the MONO UI. Its LED code must never drive DSP CS.
periphery=../../src/application/periphery
"${CXX:-c++}" -std=c++14 $flags -D__DEV_BOARD__ -D__MONO_MOD__ -Imock -I"$mcu" -I"$periphery" \
    test_bus.cc "$mcu/bus.cc" "$mcu/master.cc" "$periphery/led.cc" -o "$build/test"
"$build/test"
