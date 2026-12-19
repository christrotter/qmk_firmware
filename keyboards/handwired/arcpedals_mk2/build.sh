#!/bin/bash
KB_PATH=handwired/arcpedals_mk2
HOME_DIR=/Users/christrotter/git/qmk_firmware
KB_DIR=$HOME_DIR/keyboards/$KB_PATH
USERSPACE_DIR=/Users/christrotter/git/keyboards/qmk_userspace

BUILD_CORES=12
KEYMAP='christrotter'
KEYBOARD='handwired/arcpedals_mk2'

# each half has its own firmware: EE_HANDS keeps the half in eeprom, EE_CLR erases it, and each half's build writes it
# back at boot (PEDAL_HAND in the keymap's rules.mk). so a build is a pair, and so is every archived firmware.
# qmk compile writes each half's .uf2 to the repo root and to the userspace folder.
UF2_BASE=handwired_arcpedals_mk2_christrotter
HANDS="left right"

# firmware history: every good build is archived as a pair so `revert` can step back.
# `current` names the archived pair that's in the root .uf2s right now.
# it lives outside the keyboard folder because qmk lint rejects .uf2 files in there, and in its own folder, apart from
# the mk22's (which lists only the .uf2s at the top of firmware-history).
HISTORY_DIR=$USERSPACE_DIR/firmware-history/arcpedals_mk2
CURRENT_FILE=$HISTORY_DIR/current
HISTORY_KEEP=20 # archived pairs kept; older ones are deleted
# known-good pairs are copied here by `keep` and never pruned; `restore` brings one back
KNOWN_GOOD_SUB=known-good
KNOWN_GOOD_DIR=$HISTORY_DIR/$KNOWN_GOOD_SUB

usage() {
    echo "usage: $0 build|flash left|right|revert|history|keep [label]|restore [name]"
    echo "  build    lint, compile both halves and archive the pair"
    echo "  flash    build and flash one half (left or right); after a revert or restore, flashes that pair's half without building"
    echo "  revert   put the previous archived pair in place (repeat to go further back)"
    echo "  history  list archived and known-good pairs; * marks the one flash will use"
    echo "  keep     copy the pair flash would use into known-good, which is never pruned"
    echo "  restore  put a known-good pair in place (newest if no name); flash then flashes it"
}

uf2_for() {
    echo "$HOME_DIR/${UF2_BASE}_$1.uf2"
}

# archived pairs by name, oldest first: a name is <stamp>_v<version>_<hash>, its files <name>_left.uf2 and <name>_right.uf2
pair_list() {
    ls -1 "$1" 2>/dev/null | sed -n 's/_left\.uf2$//p' | sort
}

history_list() {
    pair_list "$HISTORY_DIR"
}

known_good_list() {
    pair_list "$KNOWN_GOOD_DIR"
}

current_name() {
    cat "$CURRENT_FILE" 2>/dev/null
}

# true when the root .uf2s are byte-identical to the archived pair $1 (a path without the _<hand>.uf2)
same_pair() {
    local hand
    for hand in $HANDS; do
        cmp -s "$(uf2_for $hand)" "$1_$hand.uf2" || return 1
    done
}

# copies an archived pair into the root .uf2s (and the userspace copies) and marks it current
use_archived() {
    local hand
    for hand in $HANDS; do
        cp "$HISTORY_DIR/$1_$hand.uf2" "$(uf2_for $hand)" || exit 2
        if [ -d "$USERSPACE_DIR" ]; then
            cp "$HISTORY_DIR/$1_$hand.uf2" "$USERSPACE_DIR/${UF2_BASE}_$hand.uf2"
        fi
    done
    echo "$1" > "$CURRENT_FILE"
}

# archives the root .uf2 pair unless it's already the current archived pair
archive_pair() {
    local hand
    for hand in $HANDS; do
        [ -f "$(uf2_for $hand)" ] || return 0
    done
    local cur
    cur=$(current_name)
    if [ -n "$cur" ] && same_pair "$HISTORY_DIR/$cur"; then
        return 0
    fi
    # a rebuild with nothing changed is byte-identical to the newest; reuse it
    local newest
    newest=$(history_list | tail -n 1)
    if [ -n "$newest" ] && same_pair "$HISTORY_DIR/$newest"; then
        echo "$newest" > "$CURRENT_FILE"
        return 0
    fi
    mkdir -p "$HISTORY_DIR"
    # keep the folder out of git without touching the repo's .gitignore
    [ -f "$HISTORY_DIR/.gitignore" ] || echo '*' > "$HISTORY_DIR/.gitignore"
    local stamp version hash name
    stamp=$(date -r "$(uf2_for left)" +%Y%m%d-%H%M%S)
    version=$(tr -d '[:space:]' < "$KB_DIR/VERSION" 2>/dev/null)
    hash=$(git -C "$KB_DIR" rev-parse --short HEAD 2>/dev/null)
    if [ -n "$(git -C "$KB_DIR" status --porcelain -- . 2>/dev/null)" ]; then
        hash="$hash+dirty"
    fi
    name="${stamp}_v${version:-unknown}_${hash:-nogit}"
    for hand in $HANDS; do
        cp "$(uf2_for $hand)" "$HISTORY_DIR/${name}_$hand.uf2" || exit 2
    done
    echo "$name" > "$CURRENT_FILE"
    echo "INFO: Archived firmware pair as $name"
    # prune the oldest, never the current one
    local excess
    excess=$(( $(history_list | wc -l) - HISTORY_KEEP ))
    if [ "$excess" -gt 0 ]; then
        history_list | head -n "$excess" | while read -r old; do
            [ "$old" != "$name" ] && rm -f "$HISTORY_DIR/${old}_left.uf2" "$HISTORY_DIR/${old}_right.uf2"
        done
    fi
}

do_build() {
    # the layers come from the mk22's board template (board-templates/arcboard-mk22/template.json), through its
    # gen-layers.py, which writes keymaps/christrotter/layers.c and layers.h here as well as the mk22's own
    # (layers-on-pedals.md)
    if ! python3 "$KB_DIR/../arcboard_mk22/keymaps/christrotter/gen-layers.py"; then
        echo "ERROR: the mk22's board template is bad; firmware not built"
        exit 1
    fi
    echo "INFO: Linting code..."
    qmk lint -kb $KEYBOARD
    local hand
    for hand in $HANDS; do
        echo "INFO: Building the $hand half..."
        if ! qmk compile -kb $KEYBOARD -km $KEYMAP -j $BUILD_CORES -e PEDAL_HAND=$hand -e TARGET=${UF2_BASE}_$hand; then
            echo "ERROR: Compile failed for the $hand half; firmware not archived"
            exit 1
        fi
    done
    archive_pair
}

# true after a revert or restore: the current pair isn't the newest build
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
    echo "INFO: Running: $*"
fi

cd $HOME_DIR

if [ "$1" == "build" ];then
    do_build
elif [ "$1" == "flash" ];then
    hand=$2
    if [ "$hand" != "left" ] && [ "$hand" != "right" ]; then
        echo "ERROR: Say which half: $0 flash left|right"
        exit 1
    fi
    if is_reverted; then
        echo "WARN: Reverted; flashing $(current_name)'s $hand half without building (./build.sh build returns to the latest)"
    else
        do_build
    fi
    echo "INFO: Flashing ${UF2_BASE}_$hand.uf2; double-press the $hand half's boot button for its bootloader..."
    python3 "$HOME_DIR/util/uf2conv.py" --wait --deploy "$(uf2_for $hand)"
elif [ "$1" == "revert" ];then
    cur=$(current_name)
    if [ -z "$cur" ]; then
        echo "ERROR: No firmware history yet; it starts with the next build"
        exit 1
    fi
    if [[ "$cur" == "$KNOWN_GOOD_SUB/"* ]]; then
        echo "ERROR: $cur is a restored known-good pair; ./build.sh build returns to the latest"
        exit 1
    fi
    prev=$(history_list | awk -v cur="$cur" '$0 == cur { print last; exit } { last = $0 }')
    if [ -z "$prev" ]; then
        echo "ERROR: $cur is the oldest archived pair; nothing earlier to revert to"
        exit 1
    fi
    use_archived "$prev"
    echo "INFO: Reverted $cur -> $prev"
    echo "INFO: ./build.sh flash left|right will now flash $prev without building"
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
    if [ -z "$cur" ] || [ ! -f "$HISTORY_DIR/${cur}_left.uf2" ]; then
        echo "ERROR: No archived pair to keep; run ./build.sh build first"
        exit 1
    fi
    base=$(basename "$cur")
    # labels go in the filename, so keep them to safe characters
    label=$(echo "$2" | tr -c 'A-Za-z0-9._-' '-' | sed 's/-*$//')
    name="${base}${label:+_$label}"
    mkdir -p "$KNOWN_GOOD_DIR"
    for hand in $HANDS; do
        cp "$HISTORY_DIR/${cur}_$hand.uf2" "$KNOWN_GOOD_DIR/${name}_$hand.uf2" || exit 2
    done
    echo "INFO: Kept $cur as known-good $name"
elif [ "$1" == "restore" ];then
    name=$2
    [ -z "$name" ] && name=$(known_good_list | tail -n 1)
    if [ -z "$name" ] || [ ! -f "$KNOWN_GOOD_DIR/${name}_left.uf2" ]; then
        echo "ERROR: No known-good pair ${2:+named $2 }to restore; ./build.sh history lists them"
        exit 1
    fi
    use_archived "$KNOWN_GOOD_SUB/$name"
    echo "INFO: Restored known-good $name"
    echo "INFO: ./build.sh flash left|right will now flash it without building"
else
    usage
    exit 1
fi
