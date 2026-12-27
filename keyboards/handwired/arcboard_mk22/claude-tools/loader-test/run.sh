#!/bin/sh
# tests the fast loader (build-and-flash.md): rom_fast.c, built for this computer, flashes a pretend stm32f407 that runs
# the loader's own bytes (rom_loader/blob.h) in an emulator. it needs unicorn, which goes in a folder of its own the
# first time. arguments go to test.py: names of tests, or --image FILE.bin
set -eu
here=$(cd "$(dirname "$0")" && pwd)
src="$here/../../keymaps/christrotter"
out=${TMPDIR:-/tmp}/loader-test-$(id -u)
mkdir -p "$out"
[ -x "$out/venv/bin/python" ] || python3 -m venv "$out/venv"
"$out/venv/bin/python" -c 'import unicorn' 2>/dev/null || "$out/venv/bin/pip" -q install --disable-pip-version-check unicorn
python3 "$here/../../tools/rom-loader.py" --check
cc -std=gnu11 -O1 -g -Wall -Wextra -Werror -shared -fPIC "-I$src" -o "$out/rom_fast.dylib" "$src/rom_fast.c"
exec "$out/venv/bin/python" "$here/test.py" --library "$out/rom_fast.dylib" "$@"
