#!/bin/sh
# builds layer_store.c and layers_split.c for this computer and tests them (../../layer-files.md, "Tests").
#   run.sh                     the tests
#   run.sh cells FILE NUMBER   checks a layer file as the firmware does, and prints the cells it gives, in hex
#   run.sh name LAYER          the name of the file that a layer is kept in
#   run.sh setup FILE NAME     what a setup file has for a file
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
out=${LAYERS_TEST_OUT:-${TMPDIR:-/tmp}/layers-test-$(id -u)}
mkdir -p "$out"
flags="-std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -I$src"
newest=$(ls -t "$src"/layer_store.[ch] "$src"/layers_split.[ch] "$src"/layer_fields.h "$here"/test.c "$here"/run.sh | head -1)
if [ ! -x "$out/test" ] || [ "$newest" -nt "$out/test" ]; then
    # each half is its own copy of the code, with its own memory
    cc $flags -shared -fPIC -o "$out/half-a.so" "$src/layers_split.c" "$src/layer_store.c"
    cp "$out/half-a.so" "$out/half-b.so"
    cc $flags -fsanitize=address,undefined -fno-sanitize-recover=all -o "$out/test" "$here/test.c" "$src/layer_store.c"
fi
exec "$out/test" "$out" "$@"
