#!/bin/sh
# builds sleep_fade.c for this computer and tests it (keymaps/christrotter/sleep-mode.md, "falling asleep and waking").
# the pedals use the same file
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
out=${TMPDIR:-/tmp}/sleep-test-$(id -u)
mkdir -p "$out"
cc -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all "-I$src" -o "$out/test" "$here/test.c" "$src/sleep_fade.c"
exec "$out/test"
