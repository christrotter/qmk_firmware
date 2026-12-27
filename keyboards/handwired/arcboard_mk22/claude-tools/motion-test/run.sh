#!/bin/sh
# builds motion_packets.c for this computer and tests it (keymaps/christrotter/motion_packets.h)
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
out=${TMPDIR:-/tmp}/motion-test-$(id -u)
mkdir -p "$out"
cc -std=gnu11 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined -fno-sanitize-recover=all "-I$src" -o "$out/test" "$here/test.c" "$src/motion_packets.c"
exec "$out/test"
