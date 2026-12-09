#!/usr/bin/env bash
# sync-conflict-test.sh: checks qmk-hid-host's sync conflict handling (keyboard files phase 4a, keyboard-files.md).
# Changes one profile's label differently on this Mac and on the keyboard (as if another Mac had), waits for the host to
# report the conflict, answers it through sync-decision.json, and checks that the chosen side ends up on both.
#
#   claude-tools/sync-conflict-test.sh [--keep keyboard|local|manual] [--profile NAME] [--dir DIR]
#
#   --keep     which side the decision keeps (default keyboard). manual: answer in the menu-bar app's dialog instead;
#              the script only checks that the side picked there lands on both
#   --profile  the profile whose label is changed (default Discord); it must exist in profiles.json
#   --dir      the host's config folder (default ~/Documents/qmk-hid-host)
#
# Stop the host before running this (Ctrl-C on `cargo run`, or Stop Host in the menu-bar app's menu): it would otherwise back up the
# local edit before the keyboard's copy is changed, and there'd be no conflict. The script tells you when to start it.
# The profile's label is put back at the end (that change then syncs like any edit).
#
# exit codes: 0 passed, 1 bad arguments or setup, 2 the host never reported the conflict, 3 the decision wasn't applied
# as expected

set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
FILES_TOOL="$HERE/keyboard-files.swift"
DIR="$HOME/Documents/qmk-hid-host"
PROFILE="Discord"
KEEP="keyboard"
WAIT_CONFLICT=60 # seconds to wait for the host to report the conflict after you start it
WAIT_APPLY=15    # seconds to wait for the decision to be applied
WAIT_MANUAL=180  # seconds to wait for an answer in the menu-bar app's dialog

while [ $# -gt 0 ]; do
    case "$1" in
        --keep) KEEP="${2:-}"; shift 2 ;;
        --profile) PROFILE="${2:-}"; shift 2 ;;
        --dir) DIR="${2:-}"; shift 2 ;;
        *) echo "unknown option $1" >&2; exit 1 ;;
    esac
done
[ "$KEEP" = keyboard ] || [ "$KEEP" = local ] || [ "$KEEP" = manual ] || { echo "--keep takes keyboard, local or manual" >&2; exit 1; }

PROFILES="$DIR/profiles.json"
BASE="$DIR/sync/base/profiles.json"
STATUS="$DIR/sync-status.json"
DECISION="$DIR/sync-decision.json"
OTHER="$(mktemp -t sync-conflict-other)"
FETCHED="$(mktemp -t sync-conflict-fetched)"
trap 'rm -f "$OTHER" "$FETCHED"' EXIT

command -v jq >/dev/null || { echo "needs jq" >&2; exit 1; }
[ -f "$PROFILES" ] || { echo "no $PROFILES" >&2; exit 1; }
[ -f "$BASE" ] || { echo "no $BASE: let the host sync once first" >&2; exit 1; }
if pgrep -x qmk-hid-host >/dev/null; then
    echo "qmk-hid-host is running: stop it first (Ctrl-C on cargo run, or Stop Host in the menu-bar app)" >&2
    exit 1
fi
ORIGINAL="$(jq -r --arg p "$PROFILE" '.profiles[$p].label // empty' "$PROFILES")"
[ -n "$ORIGINAL" ] || { echo "no profile \"$PROFILE\" with a label in $PROFILES" >&2; exit 1; }

set_label() { # file label
    jq --arg p "$PROFILE" --arg l "$2" '.profiles[$p].label = $l' "$1" > "$1.tmp" && mv "$1.tmp" "$1"
}
label_of() { jq -r --arg p "$PROFILE" '.profiles[$p].label' "$1"; }

echo "1. $PROFILE's label: \"$ORIGINAL\" -> \"TEST_A\" here, \"TEST_B\" on the keyboard (written as OtherMac)"
set_label "$PROFILES" TEST_A
cp "$BASE" "$OTHER"
set_label "$OTHER" TEST_B
swift "$FILES_TOOL" put "$OTHER" profiles.json --writer OtherMac
rm -f "$DECISION"

echo
echo "2. Start the host now (cargo run, or Start Host in the menu-bar app). Waiting up to ${WAIT_CONFLICT}s for it to report the conflict..."
deadline=$((SECONDS + WAIT_CONFLICT))
until [ -f "$STATUS" ] && [ "$(jq -r '.state' "$STATUS")" = conflict ] \
        && jq -e --arg p "$PROFILE" '.conflicts | any(.name == $p)' "$STATUS" >/dev/null; do
    if [ $SECONDS -ge $deadline ]; then
        echo "FAIL: no conflict for $PROFILE in $STATUS:" >&2
        cat "$STATUS" >&2 2>/dev/null || true
        exit 2
    fi
    sleep 1
done
echo "   conflict reported: $(jq -c '.conflicts' "$STATUS")"

if [ "$KEEP" = keyboard ]; then
    EXPECT=TEST_B
    echo "{\"file\":\"profiles.json\",\"keep_keyboard\":[\"$PROFILE\"]}" > "$DECISION"
    echo
    echo "3. Decided: keep the keyboard's side ($EXPECT). Waiting up to ${WAIT_APPLY}s for it to land on both sides..."
elif [ "$KEEP" = local ]; then
    EXPECT=TEST_A
    echo '{"file":"profiles.json","keep_keyboard":[]}' > "$DECISION"
    echo
    echo "3. Decided: keep this Mac's side ($EXPECT). Waiting up to ${WAIT_APPLY}s for it to land on both sides..."
else
    EXPECT=""
    WAIT_APPLY=$WAIT_MANUAL
    echo
    echo "3. Answer the menu-bar app's dialog (TEST_A is this Mac's, TEST_B OtherMac's). Waiting up to ${WAIT_APPLY}s..."
fi
deadline=$((SECONDS + WAIT_APPLY))
until [ "$(jq -r '.state' "$STATUS")" = synced ] && { [ -n "$EXPECT" ] && [ "$(label_of "$PROFILES")" = "$EXPECT" ] \
        || [ -z "$EXPECT" ] && { [ "$(label_of "$PROFILES")" = TEST_A ] || [ "$(label_of "$PROFILES")" = TEST_B ]; }; }; do
    if [ $SECONDS -ge $deadline ]; then
        echo "FAIL: here \"$(label_of "$PROFILES")\", status $(jq -r '.state' "$STATUS"); expected \"${EXPECT:-TEST_A or TEST_B}\" and synced" >&2
        exit 3
    fi
    sleep 1
done
[ -n "$EXPECT" ] || EXPECT="$(label_of "$PROFILES")"
echo "   here: \"$EXPECT\""
swift "$FILES_TOOL" get profiles.json "$FETCHED" >/dev/null
ON_KEYBOARD="$(label_of "$FETCHED")"
echo "   on the keyboard: \"$ON_KEYBOARD\""
if [ "$ON_KEYBOARD" != "$EXPECT" ]; then
    echo "FAIL: the keyboard has \"$ON_KEYBOARD\"" >&2
    exit 3
fi
[ -f "$DECISION" ] && { echo "FAIL: $DECISION wasn't taken" >&2; exit 3; }
echo "   snapshots: $(ls "$DIR/sync/snapshots/profiles.json" 2>/dev/null | tail -1)"

echo
echo "4. Putting the label back to \"$ORIGINAL\" (the host backs that up in a few seconds)"
set_label "$PROFILES" "$ORIGINAL"
echo
echo "PASS"
