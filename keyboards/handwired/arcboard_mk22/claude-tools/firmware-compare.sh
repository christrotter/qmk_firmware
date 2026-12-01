#!/bin/bash
# rebuilds the firmware and compares it with the one saved by firmware-baseline.sh. run after editing.
# exit codes: 0 identical, 1 different, 2 failed (no baseline, or the build broke)
source "$(dirname "${BASH_SOURCE[0]}")/compare-lib.sh" || exit 2

if [ ! -f "$BASELINE" ] || [ ! -f "$BASELINE_INFO" ]; then
    echo "ERROR: no baseline, run firmware-baseline.sh before editing"
    exit 2
fi
# check this is the baseline you meant: it isn't tied to a commit
echo "INFO: baseline: $(cat "$BASELINE_INFO")"

CURRENT=$BUILD_DIR/$TARGET.current.bin
build_bin "$CURRENT" || exit 2

cmp -s "$BASELINE" "$CURRENT"
case $? in
    0) echo "IDENTICAL: $(wc -c < "$CURRENT" | tr -d ' ') bytes"; exit 0 ;;
    1) ;;
    *) echo "ERROR: couldn't compare the binaries"; exit 2 ;;
esac

BEFORE=$(wc -c < "$BASELINE" | tr -d ' ')
AFTER=$(wc -c < "$CURRENT" | tr -d ' ')
echo "DIFFERENT: $BEFORE -> $AFTER bytes, $(cmp -l "$BASELINE" "$CURRENT" 2>/dev/null | wc -l | tr -d ' ') bytes differ over the common length"
exit 1
