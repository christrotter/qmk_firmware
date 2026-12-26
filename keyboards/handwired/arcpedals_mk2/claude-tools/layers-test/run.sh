#!/bin/sh
# builds pedal_layers.c for this computer and tests it, as two feet. what it shares with the keyboard is tested by the
# mk22's claude-tools/layers-test/run.sh
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
shared="$here/../../../arcboard_mk22/keymaps/christrotter"
out=${LAYERS_TEST_OUT:-${TMPDIR:-/tmp}/layers-test-$(id -u)}/feet
rm -f "$out"/foot-*.so
mkdir -p "$out"
set -- -std=gnu11 -O1 -g -Wall -Werror "-I$here/stubs" "-I$here" "-I$src" "-I$here/../../../../../quantum" \
    '-DLAYER_PARTS="pedal_parts.h"' '-DQMK_KEYBOARD_H="quantum.h"' -DRAW_ENABLE -DEECONFIG_USER_DATA_SIZE=2048
cc "$@" -shared -fPIC -o "$out/foot.so" "$here/foot.c" "$src/pedal_layers.c" "$shared/layer_store.c" "$shared/layers_slots.c" "$shared/layers_split.c"
cc "$@" -fsanitize=address,undefined -fno-sanitize-recover=all -o "$out/test" "$here/test.c" "$shared/layer_store.c"
exec "$out/test" "$out"
