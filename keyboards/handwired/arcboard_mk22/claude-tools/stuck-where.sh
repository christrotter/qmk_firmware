#!/bin/bash
# stuck-where.sh ELF ADDRESS...: the functions (the builds have no line numbers) at the addresses of a "stuck:" line in arc host's log. ELF is
# the build's own, from firmware-history (build.sh), as another build has its functions elsewhere
set -euo pipefail
[ $# -ge 2 ] || { echo "usage: $0 firmware-history/<build>.elf 0x08012345 ..." >&2; exit 1; }
elf="$1"; shift
tool="$HOME/Library/Application Support/qmk/bin/arm-none-eabi-addr2line"
[ -x "$tool" ] || { echo "ERROR: no $tool (building.md)" >&2; exit 2; }
# the first is where it was, the rest are where it returns to, which is the instruction after the call
first=1
for at in "$@"; do
    [ $first = 1 ] && place=$((at)) || place=$((at - 2))
    first=0
    echo "$at"
    "$tool" -e "$elf" -f -p -i "$(printf '0x%x' $place)" | sed 's/^/    /'
done
