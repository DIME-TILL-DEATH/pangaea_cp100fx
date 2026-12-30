#!/bin/sh
set -eu
cd "$(dirname "$0")"
sh test_image.sh
python3 -B test_effect_icons.py
sh run_fx_menu.sh
dsp=${SHARC_SOURCE:-../../../cp100fx-SHARC/sharc-cces/source}
mcu=../../src/application/dsp_control
cmp "$dsp/control/wire.h" "$mcu/wire.h"
build=$(mktemp -d)
trap 'rm -f "$build"/*.o "$build"/*.h "$build"/*.bin "$build/test"; rmdir "$build"' EXIT
export NAM_FIRST="$build/first.bin" NAM_SECOND="$build/second.bin" NAM_UNSAFE="$build/unsafe.bin"
export NAM_JSON="$build/json.bin" NAM_CONTAINER="$build/container.bin" NAM_LITE="$build/lite.bin"
PYTHONPATH="$dsp/../../tools:$dsp/../tests/nam" python3 -B - <<'PYTHON'
import os, json
from test_nam_a2_convert import make_container, make_model
import nam_a2_full_pack as pack
for target, scale in (("NAM_FIRST", 0.00031), ("NAM_SECOND", 0.00027), ("NAM_UNSAFE", 0.00019)):
    weights = [((i % 251) - 125) * scale for i in range(12146)]
    if target == "NAM_FIRST":
        container = make_container()
        model = container["config"]["submodels"][1]["model"]
        model["weights"] = weights
        for key, data in [("NAM_JSON", model), ("NAM_CONTAINER", container), ("NAM_LITE", make_model(3))]:
            with open(os.environ[key], "w") as stream:
                json.dump(data, stream)
    segments, rings = pack.place(weights, 8, pack.MODEL_BASE)
    if target == "NAM_UNSAFE":
        segments[0] = (0x1234, segments[0][1])
    with open(os.environ[target], "wb") as stream:
        stream.write(pack.encode_image(segments, rings, pack.MODEL_BASE))
PYTHON
flags="-O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all"
for src in audio/audio audio/meters control/registers control/transport control/system_registers control/master_registers control/nam_registers control/ir_registers control/gate_registers dsp/dsp_chain memory/fx_pool modules/nam/nam_update modules/ir/ir modules/gate/gate ../tests/mock/nam_backend ../tests/mock/fira_backend; do
    "${CC:-cc}" -std=c99 $flags -Wno-unknown-pragmas -Ddm= -c "$dsp/$src.c" -o "$build/${src##*/}.o"
done
for effect in eq chorus flanger phaser tremolo resonance_filter; do
    "${CC:-cc}" -std=c99 $flags -Wno-unknown-pragmas -Ddm= -c "$dsp/modules/$effect/$effect.c" -o "$build/adapter_$effect.o"
    "${CC:-cc}" -std=c99 $flags -c "$dsp/../../effect-library/fx_$effect.c" -o "$build/fx_$effect.o"
    "${CC:-cc}" -std=c99 $flags -c "$dsp/../../effect-library/kernels/legacy_$effect.c" -o "$build/legacy_$effect.o"
done
"${CC:-cc}" -std=c99 $flags -c "$dsp/../../effect-library/kernels/legacy_dsp_utils.c" -o "$build/legacy_dsp_utils.o"
app=../../src/application
periphery=$app/periphery
# SDK header replacements share declarations in control_mock/platform.h.
for header in preset sharc modules console_helpers system eeprom display_task supc++ supstl format ui_task; do
    echo '#include "platform.h"' > "$build/$header.h"
done
"${CXX:-c++}" -std=c++11 $flags -I"$periphery" test_keys.cc -o "$build/test"
"$build/test"
menu=$app/gui/menus/modulesmenu
for header in abstractmenu sdtest_task filesystem_task; do
    echo '#include "menu.h"' > "$build/$header.h"
done
# Compile the actual menu separately from the DSP task's display double.
echo '#include "menu.h"' > "$build/display_task.h"
"${CXX:-c++}" -std=c++11 $flags -D__MONO_MOD__ -I../codec -I"$build" -Icontrol_mock \
    -I"$app" -I"$menu" test_nam_menu.cc "$menu/nambrowsermenu.cc" -o "$build/test"
"$build/test"
# The IR panel path must never use a blocking FileSystem response.
irMock="$build/ir_menu"
mkdir "$irMock"
for header in abstractmenu fs_browser system preset bitmaps display_task filesystem_task sdtest_task ui_task sharc_task; do
    echo '#include "ir_menu_mock.h"' > "$irMock/$header.h"
done
"${CXX:-c++}" -std=c++14 $flags -D__MONO_MOD__ -I"$irMock" -Icontrol_mock \
    -I"$menu" test_ir_menu.cc "$menu/cabbrowsermenu.cpp" -o "$build/test"
"$build/test"
rm -r "$irMock"
echo '#include "platform.h"' > "$build/display_task.h"
for defs in "-D__MONO_MOD__ -D__DEV_BOARD__" "-D__MONO_MOD__"; do
    echo "Testing $defs"
    "${CXX:-c++}" -std=c++11 $flags $defs -Imock -I"$periphery" test_boot.cc -o "$build/test"
    "$build/test"
    # codec.h uses the target compiler's anonymous-struct extension.
    "${CXX:-c++}" -std=c++11 $flags -Wno-pedantic $defs -I../codec \
        -c "$periphery/codec.cc" -o "$build/codec.o"
    "${CXX:-c++}" -std=gnu++14 $flags -Wno-pedantic $defs -I../codec -I"$build" -Icontrol_mock \
        -I"$app" -include control_mock/platform.h -c "$app/console/translator.cc" -o "$build/translator.o"
    for src in tasks/sharc_task accessors/master_setters accessors/gate_setters accessors/slot_parameters accessors/module_catalogue accessors/parameter_setter storage/nam_library; do
        "${CXX:-c++}" -std=c++20 $flags $defs -I../codec -I"$build" -Icontrol_mock -I"$app/console" -I"$app" \
            -I"$app/tasks" -include control_mock/platform.h -c "$app/$src.cc" -o "$build/${src##*/}.o"
    done
    "${CXX:-c++}" -std=c++11 $flags $defs -I"$dsp" -I"$mcu" \
        -I"$build" -Icontrol_mock -I"$app/console" -I"$app" -I"$app/tasks" -I"$app/accessors" test_accessors.cc test_nam.cc \
        -I../codec -isystem "$periphery" paired.cc "$mcu/nam_transfer.cc" "$mcu/bulk_transfer.cc" "$mcu/ir_transfer.cc" "$app/storage/ir_wav.cc" "$app/nam/full_image.cc" "$mcu/frame.cc" "$mcu/parameters.cc" "$mcu/telemetry.cc" "$mcu/session.cc" \
        "$build"/*.o -lm -o "$build/test"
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
