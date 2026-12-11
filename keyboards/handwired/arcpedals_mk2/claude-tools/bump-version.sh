#!/bin/bash
# bump-version.sh major|minor|patch: bumps the semver in the keyboard's VERSION file and prints the new one.
# release.md says which part to bump; add the release's entry there in the same change.
set -euo pipefail

FILE="$(cd "$(dirname "$0")/.." && pwd)/VERSION"

if [[ ! -f "$FILE" ]]; then
    echo "ERROR: no VERSION file at $FILE" >&2
    exit 2
fi

current="$(tr -d '[:space:]' < "$FILE")"
if [[ ! "$current" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then
    echo "ERROR: VERSION holds '$current', not major.minor.patch" >&2
    exit 2
fi
major=${BASH_REMATCH[1]}; minor=${BASH_REMATCH[2]}; patch=${BASH_REMATCH[3]}

case "${1:-}" in
    major) next="$((major + 1)).0.0" ;;
    minor) next="$major.$((minor + 1)).0" ;;
    patch) next="$major.$minor.$((patch + 1))" ;;
    *) echo "usage: $0 major|minor|patch" >&2; exit 1 ;;
esac

echo "$next" > "$FILE"
echo "$current -> $next"
