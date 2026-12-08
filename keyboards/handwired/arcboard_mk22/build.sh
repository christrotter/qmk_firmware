#!/bin/bash
KB_PATH=handwired/arcboard_mk22
HOME_DIR=/Users/christrotter/git/qmk_firmware
KB_DIR=$HOME_DIR/keyboards/$KB_PATH
USER_DIR=$HOME_DIR/users/christrotter
USERSPACE_DIR=/Users/christrotter/git/keyboards/qmk_userspace

BUILD_CORES=12
KEYMAP='christrotter'
KEYBOARD='handwired/arcboard_mk22'

# firmware history: every good build is archived here so `revert` can step back.
# `current` names the archived file that's in the root .uf2 right now.
# it lives outside the keyboard folder because qmk lint rejects .uf2 files in there.
UF2_NAME=handwired_arcboard_mk22_christrotter.uf2
UF2=$HOME_DIR/$UF2_NAME
HISTORY_DIR=$USERSPACE_DIR/firmware-history
CURRENT_FILE=$HISTORY_DIR/current
HISTORY_KEEP=20 # archived builds kept; older ones are deleted

usage() {
    echo "usage: $0 build|flash|revert|history"
    echo "  build    lint, compile and archive the firmware"
    echo "  flash    build and flash; after a revert, flashes the reverted file without building"
    echo "  revert   put the previous archived firmware in place (repeat to go further back)"
    echo "  history  list archived firmware; * marks the one flash will use"
}

history_list() {
    ls -1 "$HISTORY_DIR" 2>/dev/null | grep '\.uf2$' | sort
}

current_name() {
    cat "$CURRENT_FILE" 2>/dev/null
}

# copies an archived file into the root .uf2 (and the userspace copy) and marks it current
use_archived() {
    cp "$HISTORY_DIR/$1" "$UF2" || exit 2
    if [ -d "$USERSPACE_DIR" ]; then
        cp "$HISTORY_DIR/$1" "$USERSPACE_DIR/$UF2_NAME"
    fi
    echo "$1" > "$CURRENT_FILE"
}

# archives the root .uf2 unless it's already the current archived file.
# $1 = "found" for a uf2 this script didn't build, so it isn't labelled with today's version and commit
archive_uf2() {
    [ -f "$UF2" ] || return 0
    local cur
    cur=$(current_name)
    if [ -n "$cur" ] && cmp -s "$UF2" "$HISTORY_DIR/$cur"; then
        return 0
    fi
    # a rebuild with nothing changed is byte-identical to the newest; reuse it
    local newest
    newest=$(history_list | tail -n 1)
    if [ "$1" != "found" ] && [ -n "$newest" ] && cmp -s "$UF2" "$HISTORY_DIR/$newest"; then
        echo "$newest" > "$CURRENT_FILE"
        return 0
    fi
    mkdir -p "$HISTORY_DIR"
    # keep the folder out of git without touching the repo's .gitignore
    [ -f "$HISTORY_DIR/.gitignore" ] || echo '*' > "$HISTORY_DIR/.gitignore"
    local stamp version hash name
    stamp=$(date -r "$UF2" +%Y%m%d-%H%M%S)
    version=$(tr -d '[:space:]' < "$KB_DIR/VERSION" 2>/dev/null)
    hash=$(git -C "$KB_DIR" rev-parse --short HEAD 2>/dev/null)
    if [ -n "$(git -C "$KB_DIR" status --porcelain -- . 2>/dev/null)" ]; then
        hash="$hash+dirty"
    fi
    if [ "$1" == "found" ]; then
        name="${stamp}_found.uf2"
    else
        name="${stamp}_v${version:-unknown}_${hash:-nogit}.uf2"
    fi
    cp "$UF2" "$HISTORY_DIR/$name" || exit 2
    echo "$name" > "$CURRENT_FILE"
    echo "INFO: Archived firmware as $name"
    # prune the oldest, never the current one
    local excess
    excess=$(( $(history_list | wc -l) - HISTORY_KEEP ))
    if [ "$excess" -gt 0 ]; then
        history_list | head -n "$excess" | while read -r old; do
            [ "$old" != "$name" ] && rm -f "$HISTORY_DIR/$old"
        done
    fi
}

do_build() {
    # a uf2 built outside this script (e.g. plain qmk compile) gets archived before it's overwritten
    archive_uf2 found
    echo "INFO: Linting code..."
    qmk lint -kb $KEYBOARD
    echo "INFO: Just doing a build..."
    if ! qmk compile -kb $KEYBOARD -km $KEYMAP -j $BUILD_CORES; then
        echo "ERROR: Compile failed; firmware not archived"
        exit 1
    fi
    archive_uf2
}

is_reverted() {
    local cur newest
    cur=$(current_name)
    newest=$(history_list | tail -n 1)
    [ -n "$cur" ] && [ -n "$newest" ] && [ "$cur" != "$newest" ]
}

if [ -z "$1" ];then
    usage
    exit 1
else
    echo "INFO: Running: $1"
fi

cd $HOME_DIR

if [ "$1" == "build" ];then
    do_build
elif [ "$1" == "flash" ];then
    if is_reverted; then
        echo "WARN: Reverted; flashing $(current_name) without building (./build.sh build returns to the latest)"
    else
        do_build
    fi
    echo "INFO: Flashing $UF2_NAME; put the board in its bootloader..."
    python3 "$HOME_DIR/util/uf2conv.py" --wait --deploy "$UF2"
elif [ "$1" == "revert" ];then
    cur=$(current_name)
    if [ -z "$cur" ]; then
        echo "ERROR: No firmware history yet; it starts with the next build"
        exit 1
    fi
    prev=$(history_list | awk -v cur="$cur" '$0 == cur { print last; exit } { last = $0 }')
    if [ -z "$prev" ]; then
        echo "ERROR: $cur is the oldest archived firmware; nothing earlier to revert to"
        exit 1
    fi
    use_archived "$prev"
    echo "INFO: Reverted $cur -> $prev"
    echo "INFO: ./build.sh flash will now flash $prev without building"
elif [ "$1" == "history" ];then
    cur=$(current_name)
    history_list | while read -r f; do
        if [ "$f" == "$cur" ]; then echo "* $f"; else echo "  $f"; fi
    done
else
    usage
    exit 1
fi
