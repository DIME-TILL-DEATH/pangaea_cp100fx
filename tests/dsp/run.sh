#!/bin/sh
set -eu
cd "$(dirname "$0")"
sh test_image.sh
dsp=${SHARC_SOURCE:-../../../cp100fx-SHARC/sharc-cces/source}
mcu=../../src/application/dsp_control
cmp "$dsp/control/wire.h" "$mcu/wire.h"
build=$(mktemp -d)
trap 'rm -f "$build"/*.o "$build"/*.h "$build/test"; rmdir "$build"' EXIT
flags="-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
for src in audio/audio audio/meters control/registers control/transport; do
    "${CC:-cc}" -std=c99 $flags -Wno-unknown-pragmas -c "$dsp/$src.c" -o "$build/${src##*/}.o"
done
app=../../src/application
periphery=$app/periphery
# SDK header replacements share declarations in control_mock/platform.h.
for header in preset sharc modules console_helpers system eeprom display_task supc++ supstl format ui_task; do
    echo '#include "platform.h"' > "$build/$header.h"
done
"${CXX:-c++}" -std=c++11 $flags -I"$periphery" test_keys.cc -o "$build/test"
"$build/test"
for defs in "-D__MONO_MOD__ -D__DEV_BOARD__" "-D__MONO_MOD__"; do
    echo "Testing $defs"
    "${CXX:-c++}" -std=c++11 $flags $defs -Imock -I"$periphery" test_boot.cc -o "$build/test"
    "$build/test"
    # codec.h uses the target compiler's anonymous-struct extension.
    "${CXX:-c++}" -std=c++11 $flags -Wno-pedantic $defs -I../codec \
        -c "$periphery/codec.cc" -o "$build/codec.o"
    "${CXX:-c++}" -std=gnu++14 $flags -Wno-pedantic $defs -I../codec -I"$build" -Icontrol_mock \
        -I"$app" -include control_mock/platform.h -c "$app/console/translator.cc" -o "$build/translator.o"
    for src in tasks/sharc_task accessors/master_setters accessors/gate_setters accessors/parameter_setter; do
        "${CXX:-c++}" -std=c++20 $flags $defs -I../codec -I"$build" -Icontrol_mock -I"$app/console" -I"$app" \
            -I"$app/tasks" -include control_mock/platform.h -c "$app/$src.cc" -o "$build/${src##*/}.o"
    done
    "${CXX:-c++}" -std=c++11 $flags $defs -I"$dsp" -I"$mcu" \
        -I"$build" -Icontrol_mock -I"$app/console" -I"$app" -I"$app/tasks" -I"$app/accessors" test_accessors.cc \
        -I../codec -isystem "$periphery" paired.cc "$mcu/frame.cc" "$mcu/parameters.cc" "$mcu/telemetry.cc" "$mcu/session.cc" \
        "$build"/*.o -o "$build/test"
    "$build/test"
    "$build/test" dsp-first
    # DEV_BOARD inherits the MONO UI. Its LED code must never drive DSP CS.
    "${CXX:-c++}" -std=c++14 $flags $defs -Imock -I"$mcu" -I"$periphery" \
        test_bus.cc "$mcu/bus.cc" "$mcu/frame.cc" "$mcu/telemetry.cc" "$periphery/led.cc" -o "$build/test"
    "$build/test"
done
echo "Checking STEREO task and accessors"
"${CXX:-c++}" -std=c++20 $flags -D__STEREO_MOD__ -I../codec -I"$build" -Icontrol_mock -I"$app/console" \
    -I"$app" -I"$app/tasks" -include control_mock/platform.h -fsyntax-only \
    "$app/tasks/sharc_task.cc" "$app/accessors/master_setters.cc" "$app/accessors/parameter_setter.cc"
