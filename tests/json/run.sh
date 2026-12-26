#!/bin/sh
set -eu
tests=$(cd "$(dirname "$0")" && pwd)
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
source_dir="$tests/../../src/application/json"
sharc_root=$(cd "$tests/../../.." && pwd)/cp100fx-SHARC
# CXXFLAGS can enable sanitizers on supported hosts.
"${CXX:-c++}" -std=c++11 -Os -Wall -Wextra -Werror -pedantic -fno-exceptions \
    -fno-rtti ${CXXFLAGS:-} -UNDEBUG -I"$source_dir" "$tests/test_reader.cc" -o "$build/test_reader"
python3 -B "$tests/fixtures.py" "$build" "${SHARC_SOURCE:-$sharc_root/sharc-cces/source}" "$@"
