#!/bin/sh
set -eu
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
menu=../../src/application/gui/menus/modulesmenu
for header in paramlistmenu customparam sharc_task; do
    echo '#include "a2full_fx_menu_mock.h"' > "$build/$header.h"
done
"${CXX:-c++}" -std=c++11 -Wall -Wextra -Werror -pedantic \
    -fsanitize=undefined -fno-sanitize-recover=all -D__MONO_MOD__ \
    -I"$build" -Icontrol_mock -I"$menu" \
    test_a2full_fx_menu.cc "$menu/a2fullfxmenu.cc" -o "$build/test"
"$build/test"
