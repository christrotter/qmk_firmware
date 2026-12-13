# The capabilities packet

One reply on connect that says which firmware the keyboard runs and which host features it has, each with a version number, so qmk-hid-host and the menu-bar app know at once what it can do instead of each part finding out by asking and timing out.

Status: designed 2026-12-13 (the user picked one byte per feature, and keeping each part's own check as the fallback). Not built. The firmware side would be 5.15.0; the host side is qmk-hid-host's (`src/keyboard/requests.rs` and the clients on it). From the Argos review (`improvements.md`, Host and WLED).

## Why

Each part of the host finds out on its own whether the firmware supports it: it sends its first request and, if nothing answers within its retries, calls itself unsupported. `_FIRMWARE` gives up after 300 ms × 3, `_LAYERS` the same, the profile pusher's keycode request and the file client on their own timeouts. So:

- an old firmware costs several timeouts on every connect, one per part;
- nobody can say "update the firmware for X", only that X didn't answer;
- a feature that grew in steps (profiles' encoder colours in 5.9.0, key colours in 5.10.0; files' `SYNC_BEGIN` in 3.6.0) can't be told apart at all: those are sent and the old firmware ignores what it doesn't know;
- nothing says which device answers which request, so every request goes to every connected device, the pedals too, which never answer (qmk-hid-host `requests.rs`).

## The packet: `_CAPS` (`0x12`)

The next free type in `hid_functionality.h`. (`0x01` is unused too, but `0x12` keeps clear of anything left from upstream's packets.)

Host to keyboard, zero-padded to 32 bytes:

```
BA CE 12 01 <id hi> <id lo>
```

Keyboard to host:

| Bytes | What |
|---|---|
| 0-1 | `PRODUCT_ID` (`0xF022`), as every packet from the keyboard: says which device answered |
| 2 | `0x12` |
| 3 | `0x01` (the reply to the request) |
| 4-5 | the request's id, echoed, as `_FIRMWARE` and `_LAYERS` do |
| 6 | this packet's format: 1 |
| 7-9 | the firmware version, major, minor, patch (`VERSION`) |
| 10 | flags: `0x01` this half is the master, `0x02` this half is the left one |
| 11 | how many feature bytes follow (`n`) |
| 12 to 12 + n − 1 | one byte per feature, in the order below: that feature's version, 0 if this firmware doesn't have it |

The reply describes the half the host is connected to. The other half's firmware is still `_FIRMWARE`'s `INFO 1`; a mismatch is still `_FIRMWARE`'s to report.

A feature byte past `n` reads as 0, so a newer host reading an older firmware's reply sees the features it doesn't list as absent. Up to 20 features fit (bytes 12-31).

### Features

| Byte | Feature | Versions |
|---|---|---|
| 0 | app profiles (`_PROFILE`, `0x0A`), with the custom keycode request | 1 = 3.0.0 base; 2 = encoder colours (5.9.0); 3 = key and thumb colours (5.10.0) |
| 1 | keyboard files (`_FILES`, `0x0C`) | 1 = 3.4.0 base; 2 = `SYNC_BEGIN` / `SYNC_END` (3.6.0) |
| 2 | the layers overlay (`_LAYERS`, `0x10`) | 1 = 5.11.0 |
| 3 | build & flash: info, settings, reboot, bootloader (`_FIRMWARE`, `0x11`) | 1 = 5.12.0 (`FW_INFO_FORMAT` 1) |
| 4 | flashing the other half over the split link (`_FIRMWARE` `0x07` / `0x08`) | 1 = 5.14.0 |
| 5 | meeting keys (`_MEETING`, `0x0E`) | 1 = 5.4.0 |
| 6 | the keyboard palette (`_PALETTE`, `0x0F`) | 1 = 5.6.0 |
| 7 | the clock (`_CLOCK`, `0x09`) | 1 = 2.4.0 |
| 8 | WLED layer, mouse and dragscroll (`_WLED`, `_WLED_MOUSE`, `_WLED_DRAGSCROLL`) | 1 = 5.1.0 (dragscroll; layer and mouse are older) |
| 9 | WLED sleep (`_WLED_SLEEP`, `0x0B`) | 1 = 3.1.0 |

Every firmware that answers `_CAPS` (5.15.0 and later) has all of these at the highest version listed; the "first in" versions are there so the host's fallback (below) and the app can say which firmware a feature needs.

### Rules

- A feature's number only grows. A change to a feature that the host has to know about (a new subtype, a new field it must send or may read) bumps it, in the same change as the firmware's `VERSION`, and adds a line to the table above. A change the host can't see doesn't.
- A new feature takes the next free byte and starts at 1. Bytes are never reused or reordered; a feature taken out is sent as 0.
- The table lives in one place in the firmware (`caps.c`, a `static const uint8_t` array in byte order) and one in the host (`src/caps.rs`), each pointing here.
- A firmware that changes `_CAPS`'s own layout bumps byte 6. A host that doesn't know the format treats the reply as no reply (the fallback).

## The host

- **When:** first thing on every connect, before the custom keycode request, the first sync pass and `_FIRMWARE`'s info request. Through `request()` with 300 ms × 3, as `_FIRMWARE` and `_LAYERS`.
- **Kept per device:** the parsed reply (version, flags, features) in a shared map by device name, filled on connect and cleared on disconnect, so each client reads it rather than asking. A reflash reconnects, so it's asked again.
- **Each client:** if the device answered, the client's feature byte decides. 0 means unsupported at once, saying which firmware it needs ("layers overlay: needs firmware 5.11.0, keyboard has 5.10.2"), with no request of its own. Otherwise the version says what it may send: the pusher sends key colours only at profiles 3 or more, the file client wraps a pass in `SYNC_BEGIN` only at files 2.
- **Fallback, kept for now:** if nothing answers (firmware older than 5.15.0, which Build & Flash can put back from the archive), each client checks for itself exactly as it does today. Logged once per connect: `<name>: no capabilities reply (firmware older than 5.15.0)`.
- **Log line:** `<name>: capabilities 5.15.0 master right profiles 3 files 2 layers 1 firmware 1 flash-other 1 meeting 1 palette 1 clock 1 wled 1 wled-sleep 1`. Don't reword `<name>: connected` / `disconnected`, which `pipeline.sh status` and the menu-bar app parse.
- **Addressing, the next change after this one:** a device that doesn't answer `_CAPS` (the pedals) answers nothing, so a request for a feature goes only to the devices whose reply has it. Until the fallback goes, a device that didn't answer still gets requests, as now. No pedal firmware change is needed; if the pedals ever answer requests, they'd answer `_CAPS` too.
- **The menu-bar app:** `firmware-status.json` gets `this.capabilities` (`{"format": 1, "features": {"profiles": 3, ...}}`, absent with no reply), so a tab can say "update the firmware for X" instead of only "unsupported".

## The firmware

- `keymaps/christrotter/caps.c` / `.h`: the feature table and `caps_receive(data)`, which fills the reply as above and sends it with `raw_hid_send`.
- `hid_functionality.h`: `_CAPS = 0x12`. `hid_functionality.c`'s `raw_hid_receive`: `case _CAPS: caps_receive(data);`.
- Answered by whichever half has USB; no split traffic. A minor version: 5.15.0 (`release.md`).

## Testing

- qmk-hid-host `cargo test`: parsing a reply (all features, `n` short of the table, an unknown format), and each client's choice from a feature byte, including no reply.
- On the board, with 5.15.0 flashed through the menu-bar app's Flash Keyboard (its first real use on the board, `build-and-flash.md`): connecting logs the capabilities line; `pipeline.sh status` and `verify` pass; profiles, the layers overlay, sync and Build & Flash work as before.
- The fallback: put 5.14.2 back from the archive. The host logs no capabilities reply and everything works as today. Then 5.15.0 again.
- Wrong if: a client still sends its own probe when the keyboard answered, a connect takes longer than before with 5.15.0, or anything stops working with 5.14.2.

## Open questions

- When to drop the fallback: once no build older than 5.15.0 is worth flashing back, or never, given the archive.
- Whether the pedals should answer `_CAPS` (their own feature list: pedal slots, `_CYCLE_PEDAL_LAYERS`) so the app can show their firmware too.
