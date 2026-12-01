# Won't do

Changes that look worthwhile but that we've decided against, and why. Check here before suggesting or retrying one.

- Add an entry when a change is tried and rejected, or ruled out for a reason that isn't obvious from the code.
- Include what it was, why it looked worth doing, what happened, the reasoning, and what would justify another look.
- Keep what was observed separate from what's guessed.
- If it came from `issues.md`, use that ID and mark the issue `wontfix` there.

## Lower the trackball SPI clock to within spec (issue 4)

- **Change:** `PMW33XX_SPI_DIVISOR` 16 → 64 in `config.h` (5.25 MHz → 1.3125 MHz).
- **Why it looked worth doing:** the PMW3360's maximum is 2 MHz (per QMK's driver and `performance.md`; datasheet not rechecked). 64 is also QMK's default, and the fastest divisor within spec: only powers of two are available, and 32 gives 2.625 MHz.
- **What happened (2026-12-01):** flashed to one half, and that half's trackball stopped working completely. It worked again after going back to 16. Tried once each way. The display wasn't checked.
- **Why we won't:** 16 works and has caused no known problem, so being in spec isn't worth losing the trackball.
- **Cause:** unknown. A slower, in-spec clock shouldn't stop the sensor, and a one-off bad sensor init hasn't been ruled out.
- **Not tried:** 32, 64 on the other half, a repeat after a full power-cycle, or looking at the SPI signals.
- **Look again if:** the shared SPI bus (display + sensor) gets flaky, or someone can put a logic analyser on it. Test on the board before keeping any change.
