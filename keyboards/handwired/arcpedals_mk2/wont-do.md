# Won't do

Changes that look worthwhile but that we've decided against, and why. Check here before suggesting or retrying one.

- Add an entry when a change is tried and rejected, or ruled out for a reason that isn't obvious from the code.
- Include what it was, why it looked worth doing, what happened, the reasoning, and what would justify another look.
- Keep what was observed separately from what's guessed.
- If it came from `issues.md`, put that ID in the heading here, then delete the issue's row there.

## Per-device app profile pushes

- **Change:** qmk-hid-host pushes each device its own profile, with its own slot table, acks and custom keycode list, instead of one broadcast push that both boards read.
- **Why it looked worth doing:** each board would ack for itself, so the host would know the pedals got their part, and the pedals could have custom keycodes of their own in profiles.
- **What happened:** not tried. Chosen against on 2026-12-11, when the pedals took on app profiles.
- **Why we won't:** the host sends every packet to every device, and the pusher, its ack wait and the editor all assume one keyboard. Pedal slots in their own range (`0xE0`–`0xE7`) needed about 8 rows in the host and no protocol change. The cost is that the pedals can't ack and can't use custom keycodes.
- **Look again if:** a pedal slot needs one of the pedals' own keycodes, a pedal push is seen to go missing while the mk22's arrives, or a third device takes profiles.

## Use the free trackball flick (up)

- **Change:** give the trackball's unused flick up a job (the mk22's drag-scroll or automouse, or stepping through the profile's pedal slots). It was an idea in `improvements.md` from 2026-12-11.
- **Why it looked worth doing:** a spare gesture on a control that was already there.
- **What happened:** not tried.
- **Why we won't:** the trackball and its ring are retired (2026-12-16, the user): an early prototype, no longer used.
- **Look again if:** a trackball comes back on a pedal build.
