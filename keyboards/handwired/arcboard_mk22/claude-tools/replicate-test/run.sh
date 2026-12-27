#!/bin/sh
# builds storage_files.c and storage_replicate.c with littlefs for this computer and tests them: two halves, each on a
# flash chip in ram (../../keyboard-files.md, "Copy to the other half"). REPLICATE_SRC takes them from another folder
set -eu
here=$(cd "$(dirname "$0")" && pwd)
kb="$here/../.."
src=${REPLICATE_SRC:-$kb}
out=${TMPDIR:-/tmp}/replicate-test-$(id -u)
mkdir -p "$out"
set -- -std=gnu11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=all \
    -DLFS_NO_MALLOC -DLFS_NO_DEBUG -DLFS_NO_WARN "-I$here/stubs" "-I$src" "-I$kb" "-I$kb/littlefs" \
    -DSTORAGE_FS_CACHE_SIZE=256 -DSTORAGE_FILES_IDLE_TIMEOUT_MS=10000
# each half is its own copy of the code, with its own memory. littlefs's checks (LFS_ASSERT) are on here
cc "$@" -shared -fPIC -o "$out/half-a.so" "$here/half.c" "$src/storage_files.c" "$src/storage_replicate.c" "$kb/littlefs/lfs.c" "$kb/littlefs/lfs_util.c"
cp "$out/half-a.so" "$out/half-b.so"
cc "$@" -o "$out/test" "$here/test.c" "$kb/littlefs/lfs_util.c"
exec "$out/test" "$out"
