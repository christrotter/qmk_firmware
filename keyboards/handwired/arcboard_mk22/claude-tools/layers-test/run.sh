#!/bin/sh
# builds layer_store.c, layers_slots.c and layers_split.c for this computer and tests them (../../layer-files.md,
# "Tests"), with the keyboard's parts and then with the pedals'.
#   run.sh                     the tests
#   run.sh cells FILE NUMBER   checks a layer file as the firmware does, and prints the cells it gives, in hex
#   run.sh pedal-cells FILE NUMBER   the same with the pedals' parts, for a file with theirs
#   run.sh name LAYER          the name of the file that a layer is kept in
#   run.sh setup FILE NAME     what a setup file has for a file
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
pedals="$here/../../../arcpedals_mk2/keymaps/christrotter"
out=${LAYERS_TEST_OUT:-${TMPDIR:-/tmp}/layers-test-$(id -u)}
newest=$(ls -t "$src"/layer_store.[ch] "$src"/layers_slots.[ch] "$src"/layers_split.[ch] "$src"/layer_fields.h "$pedals"/pedal_parts.h "$here"/test.c "$here"/run.sh | head -1)

build() { # a folder, then flags
    dir=$1
    shift
    if [ -x "$dir/test" ] && ! [ "$newest" -nt "$dir/test" ]; then return; fi
    mkdir -p "$dir"
    set -- -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -Wno-type-limits "-I$src" "$@"
    # each half is its own copy of the code, with its own memory
    cc "$@" -shared -fPIC -o "$dir/half-a.so" "$src/layers_split.c" "$src/layer_store.c"
    cp "$dir/half-a.so" "$dir/half-b.so"
    cc "$@" -fsanitize=address,undefined -fno-sanitize-recover=all -o "$dir/test" "$here/test.c" "$src/layer_store.c" "$src/layers_slots.c"
}

build "$out"
if [ $# -gt 0 ] && [ "$1" != pedal-cells ]; then exec "$out/test" "$out" "$@"; fi
build "$out/pedals" "-I$pedals" '-DLAYER_PARTS="pedal_parts.h"'
if [ $# -gt 0 ]; then
    shift
    exec "$out/pedals/test" "$out/pedals" cells "$@"
fi
echo "the keyboard:"
"$out/test" "$out"
echo "the pedals:"
"$out/pedals/test" "$out/pedals"
