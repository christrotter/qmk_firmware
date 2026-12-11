# shared by firmware-baseline.sh and firmware-compare.sh; sourced, not run.
# everything stays in .build under its own target name, so the normal build and the .uf2 outputs aren't touched.
# it builds with no PEDAL_HAND, so neither half's handedness write is in it; the rest is the same as both halves' firmware.

KEYBOARD=handwired/arcpedals_mk2
KEYMAP=christrotter
TARGET=arcpedals_mk2_compare
BUILD_CORES=12

REPO_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)
BUILD_DIR=$REPO_DIR/.build
BASELINE=$BUILD_DIR/$TARGET.baseline.bin
BASELINE_INFO=$BUILD_DIR/$TARGET.baseline.txt
LOG=$BUILD_DIR/$TARGET.log
PATH="$PATH:$HOME/Library/Application Support/qmk/bin"

# build_bin <output.bin>: skips the version info, which holds a build timestamp that would make every build differ
build_bin() {
    local elf=$BUILD_DIR/$TARGET.elf
    # so a failed build can't leave an old .elf to be picked up
    rm -f "$elf" "$1"
    mkdir -p "$BUILD_DIR"
    if ! (cd "$REPO_DIR" && qmk compile -kb $KEYBOARD -km $KEYMAP -j $BUILD_CORES -t elf -e TARGET=$TARGET -e SKIP_VERSION=yes) > "$LOG" 2>&1; then
        tail -30 "$LOG"
        echo "ERROR: build failed, full log: $LOG"
        return 1
    fi
    arm-none-eabi-objcopy -O binary "$elf" "$1" || { echo "ERROR: no binary from $elf"; return 1; }
}
