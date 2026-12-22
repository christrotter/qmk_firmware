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
ELF=$HOME_DIR/.build/handwired_arcboard_mk22_christrotter.elf
# the build's checks (keymaps/christrotter/build-checks.py, build-and-flash.md): PASS / INFO / WARN / FAIL lines, like a
# pre-commit hook. a FAIL stops the build and nothing is archived. each archived build keeps its .elf and a sidecar
# (<name>.json: version, image crc, settings schema, the checks) beside its .uf2, for the menu-bar app's flash
# (and <name>.layers.json / <name>.layer-names.json: the layers it was built from, layers-on-keyboard.md)
CHECKS="$KB_DIR/keymaps/$KEYMAP/build-checks.py"
HISTORY_DIR=$USERSPACE_DIR/firmware-history
CURRENT_FILE=$HISTORY_DIR/current
HISTORY_KEEP=20 # archived builds kept; older ones are deleted
# known-good builds are copied here by `keep` and never pruned; `restore` brings one back
KNOWN_GOOD_SUB=known-good
KNOWN_GOOD_DIR=$HISTORY_DIR/$KNOWN_GOOD_SUB

usage() {
    echo "usage: $0 build|flash|revert|history|keep [label]|restore [name]"
    echo "  build    lint, compile and archive the firmware"
    echo "  flash    build and flash; after a revert, flashes the reverted file without building"
    echo "  revert   put the previous archived firmware in place (repeat to go further back)"
    echo "  history  list archived and known-good firmware; * marks the one flash will use"
    echo "  keep     copy the firmware flash would use into known-good, which is never pruned"
    echo "  restore  put a known-good firmware in place (newest if no name); flash then flashes it"
    echo "  checks   the checks of the build flash would use, again"
}

history_list() {
    ls -1 "$HISTORY_DIR" 2>/dev/null | grep '\.uf2$' | sort
}

known_good_list() {
    ls -1 "$KNOWN_GOOD_DIR" 2>/dev/null | grep '\.uf2$' | sort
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
            [ "$old" != "$name" ] && rm -f "$HISTORY_DIR/$old" "$HISTORY_DIR/${old%.uf2}".{json,elf,layers.json,layer-names.json}
        done
    fi
}

do_build() {
    # a uf2 built outside this script (e.g. plain qmk compile) gets archived before it's overwritten
    archive_uf2 found
    # the layers come from the board template, board-templates/arcboard-mk22/template.json (board-templates.md;
    # keymaps/christrotter/gen-layers.py); layers.c is generated from it
    if ! python3 "$KB_DIR/keymaps/$KEYMAP/gen-layers.py"; then
        echo "ERROR: the board template is bad; firmware not built"
        exit 1
    fi
    local pre post lint
    pre=$(mktemp -t build-checks-pre)
    post=$(mktemp -t build-checks-post)
    echo "INFO: Checks before the build..."
    if ! python3 "$CHECKS" pre --out "$pre" --history "$HISTORY_DIR"; then
        echo "ERROR: A check failed; firmware not built"
        exit 1
    fi
    echo "INFO: Linting code..."
    # lint's result used to be ignored; now a lint failure stops the build
    if qmk lint -kb $KEYBOARD; then lint=PASS; else lint=FAIL; fi
    if [ "$lint" == "FAIL" ]; then
        echo "FAIL  lint: qmk lint failed"
        echo "ERROR: A check failed; firmware not built"
        exit 1
    fi
    echo "INFO: Just doing a build..."
    rm -f "$ELF" # so a failed build can't leave an old .elf to be checked
    if ! qmk compile -kb $KEYBOARD -km $KEYMAP -j $BUILD_CORES; then
        echo "ERROR: Compile failed; firmware not archived"
        exit 1
    fi
    echo "INFO: Checks after the build..."
    if ! python3 "$CHECKS" post --pre "$pre" --elf "$ELF" --uf2 "$UF2" --history "$HISTORY_DIR" --out "$post" --lint $lint; then
        # the compile has overwritten the root .uf2; put back the one flash would have used, so a failed build can't be flashed
        local cur
        cur=$(current_name)
        [ -n "$cur" ] && [ -f "$HISTORY_DIR/$cur" ] && use_archived "$cur"
        echo "ERROR: A check failed; firmware not archived"
        exit 1
    fi
    archive_uf2
    local name
    name=$(current_name)
    cp "$post" "$HISTORY_DIR/${name%.uf2}.json"
    cp "$ELF" "$HISTORY_DIR/${name%.uf2}.elf"
    # the layers it was built from (the template as a board holds it, the image's layers-factory.json) and their
    # names, for a host that needs the factory layers of the build on the keyboard rather than the repo's
    # (layers-on-keyboard.md, board-templates.md)
    python3 "$KB_DIR/keymaps/$KEYMAP/gen-layers.py" --factory > "$HISTORY_DIR/${name%.uf2}.layers.json"
    cp "$KB_DIR/keymaps/$KEYMAP/layer-names.json" "$HISTORY_DIR/${name%.uf2}.layer-names.json"
    rm -f "$pre" "$post"
    echo "INFO: Built $name (checks: ./build.sh checks)"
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
    echo "INFO: Flashing $UF2_NAME"
    echo ">>> Press reset twice now, on the half plugged into USB. Waiting for its bootloader drive (Ctrl-C to stop)..."
    python3 "$HOME_DIR/util/uf2conv.py" --wait --deploy "$UF2"
elif [ "$1" == "revert" ];then
    cur=$(current_name)
    if [ -z "$cur" ]; then
        echo "ERROR: No firmware history yet; it starts with the next build"
        exit 1
    fi
    if [[ "$cur" == "$KNOWN_GOOD_SUB/"* ]]; then
        echo "ERROR: $cur is a restored known-good firmware; ./build.sh build returns to the latest"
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
elif [ "$1" == "checks" ];then
    cur=$(current_name)
    side="$HISTORY_DIR/${cur%.uf2}.json"
    if [ -z "$cur" ] || [ ! -f "$side" ]; then
        echo "ERROR: No checks recorded for ${cur:-the current build}; builds archived before the checks have none"
        exit 1
    fi
    python3 "$CHECKS" show "$side"
elif [ "$1" == "history" ];then
    cur=$(current_name)
    history_list | while read -r f; do
        if [ "$f" == "$cur" ]; then echo "* $f"; else echo "  $f"; fi
    done
    if [ -n "$(known_good_list)" ]; then
        echo "known-good:"
        known_good_list | while read -r f; do
            if [ "$KNOWN_GOOD_SUB/$f" == "$cur" ]; then echo "* $f"; else echo "  $f"; fi
        done
    fi
elif [ "$1" == "keep" ];then
    cur=$(current_name)
    if [ -z "$cur" ] || [ ! -f "$HISTORY_DIR/$cur" ]; then
        echo "ERROR: No archived firmware to keep; run ./build.sh build first"
        exit 1
    fi
    base=$(basename "$cur" .uf2)
    # labels go in the filename, so keep them to safe characters
    label=$(echo "$2" | tr -c 'A-Za-z0-9._-' '-' | sed 's/-*$//')
    name="${base}${label:+_$label}.uf2"
    mkdir -p "$KNOWN_GOOD_DIR"
    cp "$HISTORY_DIR/$cur" "$KNOWN_GOOD_DIR/$name" || exit 2
    for ext in json elf layers.json layer-names.json; do
        [ -f "$HISTORY_DIR/${cur%.uf2}.$ext" ] && cp "$HISTORY_DIR/${cur%.uf2}.$ext" "$KNOWN_GOOD_DIR/${name%.uf2}.$ext"
    done
    echo "INFO: Kept $cur as known-good $name"
elif [ "$1" == "restore" ];then
    name=$2
    [ -z "$name" ] && name=$(known_good_list | tail -n 1)
    if [ -z "$name" ] || [ ! -f "$KNOWN_GOOD_DIR/$name" ]; then
        echo "ERROR: No known-good firmware ${2:+named $2 }to restore; ./build.sh history lists them"
        exit 1
    fi
    use_archived "$KNOWN_GOOD_SUB/$name"
    echo "INFO: Restored known-good $name"
    echo "INFO: ./build.sh flash will now flash it without building"
else
    usage
    exit 1
fi
