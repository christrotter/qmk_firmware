# Fixed issues

Issues moved here from `issues.md` once fixed. Entries keep their ID, and their text describes the problem as it was found.

- The status gives the date or commit, and what was done if it isn't obvious.
- Hardware and behaviour fixes only move here after the user confirms them on the pedals.
- If a problem comes back, add a new entry to `issues.md` that refers to the old ID.

| ID | Found | Type | Where | Issue | Confidence | Status |
|---|---|---|---|---|---|---|
| 1 | 2026-12-11 | bug | `keyboard.json` | the firmware didn't build: QMK's schema rejects an empty `url`, so it dropped the whole of `keyboard.json` ("Not including data from file") and the build stopped at "No bootloader specified". Lint also flagged the split bootmagic row (issue 9) and two options repeating QMK's defaults | confirmed | fixed 2026-12-11 (1.1.0): `url` set to this folder on GitHub, the repeated defaults removed; lint passes and both halves build. A build problem, so a clean build is the confirmation |
