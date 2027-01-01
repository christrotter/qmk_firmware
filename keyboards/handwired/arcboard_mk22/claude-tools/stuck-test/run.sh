#!/bin/bash
# builds stuck_places.c for the Mac and tests it: which words of a stack are places in the program. exit 0 passed
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="$(mktemp -d "${TMPDIR:-/tmp}/stuck-test.XXXXXX")"
trap 'rm -rf "$out"' EXIT
cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -I"$here/../.." "$here/test.c" "$here/../../stuck_places.c" -o "$out/test"
"$out/test"
