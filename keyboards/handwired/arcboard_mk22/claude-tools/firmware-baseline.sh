#!/bin/bash
# builds the firmware and saves it for firmware-compare.sh. run before editing.
# exit codes: 0 saved, 2 failed
source "$(dirname "${BASH_SOURCE[0]}")/compare-lib.sh" || exit 2

# an old baseline must not outlive a failed attempt to replace it
rm -f "$BASELINE" "$BASELINE_INFO"
build_bin "$BASELINE" || exit 2
echo "$(date '+%Y-%m-%d %H:%M:%S'), HEAD $(git -C "$REPO_DIR" rev-parse --short HEAD)" > "$BASELINE_INFO"
echo "INFO: baseline saved: $(cat "$BASELINE_INFO")"
