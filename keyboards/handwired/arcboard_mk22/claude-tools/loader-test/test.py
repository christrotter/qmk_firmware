#!/usr/bin/env python3
# Copyright 2026 Chris Trotter (@christrotter)
# SPDX-License-Identifier: GPL-2.0-or-later
"""The fast loader on a pretend chip: run.sh starts it.

The chip is unicorn's cortex-m4 with the clocks, usart1 and the flash as st's reference manual (rm0090) has them, as far
as the loader uses them. The flash only takes a write when it's unlocked and set to it, and only turns bits from 1 to 0.
Both sides share a pretend clock, so the times it prints are the wire's and the flash's typical ones, not this
computer's. What a real chip does beyond that (its rom bootloader's state, the cable) isn't tested here.
"""

import argparse
import ctypes as c
import os
import random
import re
import struct
import subprocess
import sys
import threading
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import unicorn
from unicorn import arm_const as arm

KEYMAP = Path(__file__).resolve().parents[2] / "keymaps/christrotter"
BLOB = bytes(int(b, 16) for b in re.findall(r"0x([0-9A-F]{2}),", (KEYMAP / "rom_loader/blob.h").read_text()))
RAM, FLASH, APP = 0x20010000, 0x08000000, 0x08010000
FLASH_SIZE = 0x80000
SLOW, FAST = 115200, 1_000_000
RESULTS = "OK NO_HELLO OTHER_LOADER LOST ERASE WRITE READ_BACK CRC".split()
ERASE_US = {4: 550_000, 5: 1_000_000, 6: 1_000_000, 7: 1_000_000}
WORD_US = 16


class Stopped(Exception):
    pass


class Chip:
    """runs in a thread of its own, up to the time it's let to"""

    def __init__(self, line, crystal=True, exact=False):
        self.line, self.crystal = line, crystal
        self.t, self.limit = 0.0, 0.0
        first = random.Random(1).randbytes(FLASH_SIZE)
        self.before = first[: APP - FLASH]
        self.stuck = None  # an address whose bits don't turn to 0
        self.regs = {}
        self.cr, self.sr, self.unlock = 1 << 31, 0, 0
        self.busy_until = 0.0
        self.coming = []  # bytes on their way to it: (when, byte, damaged)
        self.byte, self.errors, self.has = 0, 0, False
        self.free_at = 0.0  # its sender
        self.overruns = 0
        self.reset_at = None
        self.violations = []
        self.cond = threading.Condition()
        self.closing = False
        uc = self.uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_THUMB | unicorn.UC_MODE_MCLASS)
        uc.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M4)
        uc.mem_map(0x20000000, 0x20000)
        uc.mem_write(0x20000000, random.Random(2).randbytes(0x20000))
        uc.mem_write(RAM, BLOB)
        uc.mem_map(FLASH, FLASH_SIZE)
        uc.mem_write(FLASH, first)
        # what a write leaves there is put right once the chip looks whether it's done, as it always has to
        self.written = None
        uc.hook_add(unicorn.UC_HOOK_MEM_WRITE, self.flash_write, None, FLASH, FLASH + FLASH_SIZE - 1)
        for at, size in ((0x40000000, 0x30000), (0xE0000000, 0x100000)):
            uc.mmio_map(at, size, lambda _, o, n, at: self.guard(self.read, at + o), at, lambda _, o, n, v, at: self.guard(self.write, at + o, v), at)
        if exact:  # a pretend cycle and a half for each instruction. otherwise only what's outside the cpu takes time
            uc.hook_add(unicorn.UC_HOOK_CODE, self.instruction)
            uc.hook_add(unicorn.UC_HOOK_MEM_READ, self.flash_read, None, FLASH, FLASH + FLASH_SIZE - 1)
        self.exact = exact
        self.thread = threading.Thread(target=self.run, daemon=True)
        self.thread.start()

    @property
    def flash(self):
        return bytes(self.uc.mem_read(FLASH, FLASH_SIZE))

    def run(self):
        try:
            stack, entry = struct.unpack_from("<II", BLOB)
            self.uc.reg_write(arm.UC_ARM_REG_SP, stack)
            self.uc.emu_start(entry, 0xFFFFFFFE)
        except unicorn.UcError as e:
            self.violations.append(f"it crashed: {e} at 0x{self.uc.reg_read(arm.UC_ARM_REG_PC):08x}")
        except Stopped:
            pass
        with self.cond:
            self.closing = True
            self.cond.notify_all()

    def guard(self, what, *args):
        if self.closing:
            self.uc.emu_stop()
            return 0
        return what(*args) or 0

    def instruction(self, *_):
        self.t += 1.5e6 / self.hz()

    def hz(self):
        return 42e6 if self.regs.get(0x40023808, 0) & 3 == 2 else 16e6

    def baud(self):
        return self.hz() / max(1, self.regs.get(0x40011008, 0))

    def advance(self, to):
        """time goes by. it waits for the other side if that isn't there yet"""
        self.t = max(self.t, to)
        with self.cond:
            while self.t >= self.limit and not self.closing:
                self.cond.notify_all()
                self.cond.wait()

    def until(self, limit):
        """the other side lets it run up to here"""
        with self.cond:
            self.limit = max(self.limit, limit)
            self.cond.notify_all()
            while not self.closing and self.t < self.limit:
                self.cond.wait()

    def close(self):
        with self.cond:
            self.closing = True
            self.cond.notify_all()
        self.thread.join(5)

    def arrive(self):
        while self.coming and self.coming[0][0] <= self.t:
            _, byte, damaged = self.coming.pop(0)
            if self.has:
                self.errors |= 8
                self.overruns += 1
                continue
            self.byte, self.has = byte, True
            self.errors |= 1 if damaged else 0

    def read(self, at):
        if not self.exact:
            self.t += 0.2
        if at == 0x40011000:
            self.arrive()
            if not self.has and not self.errors:
                # nothing to do but send, or nothing at all: then it's far less than anything that it waits for
                step = self.free_at if self.t < self.free_at else self.t + 200
                self.advance(min(step, self.coming[0][0]) if self.coming else step)
                self.arrive()
            return self.errors | self.has << 5 | (self.t >= self.free_at) << 6 | 1 << 7
        if at == 0x40011004:
            byte, self.has, self.errors = self.byte, False, 0
            return byte
        if at == 0x40023800:
            cr = self.regs.get(at, 0x83)
            ready = lambda on, bit: bit if cr & on else 0
            return cr & ~(1 << 1 | 1 << 17 | 1 << 25) | ready(1, 1 << 1) | (ready(1 << 16, 1 << 17) if self.crystal else 0) | ready(1 << 24, 1 << 25)
        if at == 0x40023808:
            cfgr = self.regs.get(at, 0)
            return cfgr & ~0xC | (cfgr & 3) << 2
        if at == 0x40023C0C:
            if self.written:
                self.uc.mem_write(*self.written)
                self.written = None
            if self.t < self.busy_until:
                self.advance(min(self.busy_until, self.t + 1000))
            return self.sr | (self.t < self.busy_until) << 16
        if at == 0x40023C10:
            return self.cr
        if at == 0xE0001004:
            self.advance(self.t + (0 if self.exact else 0.1))
            return int(self.t * self.hz() / 1e6) & 0xFFFFFFFF
        if at == 0xE0042000:
            return 0x10076413
        return self.regs.get(at, 0)

    def write(self, at, value):
        if at == 0x40011004:
            start = max(self.t, self.free_at)
            if start - self.t > 11e6 / self.baud():
                self.advance(start)
            self.free_at = start + 11e6 / self.baud()
            self.line.to_master(self.free_at, value & 0xFF, self.baud())
        elif at == 0x40023C04:
            self.unlock = 1 if value == 0x45670123 else 2 if self.unlock == 1 and value == 0xCDEF89AB else 0
            if self.unlock == 2:
                self.cr &= ~(1 << 31)
        elif at == 0x40023C0C:
            self.sr &= ~value
        elif at == 0x40023C10:
            if self.t < self.busy_until:
                self.violations.append("the flash's settings changed while it was busy")
            if self.cr >> 31 and not value >> 31:
                self.violations.append("the flash's settings changed while it was locked")
                return
            self.cr = value & ~(1 << 16)
            if value >> 16 & 1:
                self.erase(value >> 3 & 15)
        elif at == 0xE000ED0C and value == 0x05FA0004:
            self.reset_at = self.t
            self.closing = True
            self.uc.emu_stop()
        else:
            self.regs[at] = value

    def erase(self, sector):
        if not 4 <= sector <= 7 or self.cr >> 8 & 3 != 2:
            self.violations.append(f"sector {sector} was erased")
            return
        at = 0x10000 if sector == 4 else 0x20000 * (sector - 4)
        size = 0x10000 if sector == 4 else 0x20000
        self.uc.mem_write(FLASH + at, b"\xff" * size)
        self.busy_until = self.t + ERASE_US[sector]

    def flash_read(self, *_):
        if self.t < self.busy_until:
            self.violations.append("the flash was read while it was busy")

    def flash_write(self, _, __, at, size, value, ___):
        if self.cr & 0x80000301 != 0x201 or size != 4 or at % 4 or self.t < self.busy_until or self.written:
            self.violations.append(f"a write to the flash that it doesn't take: 0x{at:x}, {size} bytes")
            return
        old = int.from_bytes(self.uc.mem_read(at, 4), "little")
        new = old if self.stuck == at else old & value & 0xFFFFFFFF
        self.written = (at, new.to_bytes(4, "little"))
        self.busy_until = self.t + WORD_US


class Line:
    """both directions, and what goes wrong on them. damage(way, when, baud) says "" (fine), "lost", "bit" (parity sees it)
    or "bits" (it doesn't)"""

    def __init__(self, damage=lambda *_: ""):
        self.damage = damage
        self.random = random.Random(3)
        self.master_baud = SLOW
        self.inbox = []

    def carry(self, way, when, byte, from_baud, to_baud):
        what = self.damage(way, when, max(from_baud, to_baud))
        if what == "lost":
            return None
        if abs(from_baud / to_baud - 1) > 0.03:
            return self.random.randrange(256), self.random.random() < 0.7
        if what:
            byte ^= 1 << self.random.randrange(8)
            if what == "bits":
                byte ^= 1 << self.random.randrange(8)
        return byte, what == "bit"

    def to_master(self, when, byte, baud):
        got = self.carry("back", when, byte, baud, self.master_baud)
        if got:  # as chibios does, a damaged byte is passed on like any other
            self.inbox.append((when, got[0]))


class Event(c.Structure):
    _fields_ = [("kind", c.c_uint8), ("command", c.c_uint8), ("status", c.c_uint8), ("argument", c.c_uint32), ("ms", c.c_uint16)]


class Stats(c.Structure):
    _fields_ = [(n, c.c_uint8) for n in ("phase", "status")] + [("value", c.c_uint32)] + [(n, c.c_uint8) for n in ("flags", "sectors")] + [("has_erased", c.c_bool), ("fell_back", c.c_bool), ("baud", c.c_uint32)]
    _fields_ += [(n, c.c_uint16) for n in ("retries", "silent", "uart_errors", "bad_frames", "hello_ms", "erase_ms", "write_ms", "check_ms", "slowest_ms")] + [("done", c.c_uint32)]

    def __repr__(self):
        return " ".join(f"{n}={getattr(self, n)}" for n, _ in self._fields_)


SEND, RECEIVE = c.CFUNCTYPE(c.c_bool, c.POINTER(c.c_uint8), c.c_uint16), c.CFUNCTYPE(c.c_int, c.c_uint32)
SET_BAUD, NOW = c.CFUNCTYPE(None, c.c_uint32), c.CFUNCTYPE(c.c_uint32)
PROGRESS, EVENT = c.CFUNCTYPE(None, c.c_int, c.c_uint32, c.c_uint32), c.CFUNCTYPE(None, c.POINTER(Event))


class Io(c.Structure):
    _fields_ = [("send", SEND), ("receive", RECEIVE), ("set_baud", SET_BAUD), ("now", NOW), ("progress", PROGRESS), ("event", EVENT), ("fast_baud", c.c_uint32)]


class Master:
    """the half with usb: the real rom_fast.c"""

    def __init__(self, library, chip, line, fast=FAST):
        self.library, self.chip, self.line = library, chip, line
        self.t, self.free_at = 0.0, 0.0
        self.events, self.progress = [], []
        self.io = Io(SEND(self.send), RECEIVE(self.receive), SET_BAUD(self.set_baud), NOW(lambda: int(self.t / 1000)), PROGRESS(lambda *a: self.progress.append(a)), EVENT(self.event), fast)

    def event(self, event):
        e = event.contents
        self.events.append((e.kind, e.command, e.status, e.argument, e.ms))

    def send(self, data, count):
        if self.chip:  # which can be a little ahead
            self.t = max(self.t, self.chip.t)
        for i in range(count):
            self.free_at = max(self.t, self.free_at) + 11e6 / self.line.master_baud
            if self.chip:
                got = self.line.carry("there", self.free_at, data[i], self.line.master_baud, self.chip.baud())
                if got:
                    self.chip.coming.append((self.free_at, *got))
        self.t = self.free_at  # near enough: chibios keeps the last 128 bytes and returns before they're out
        return True

    def receive(self, ms):
        end = self.t + ms * 1000
        while True:
            if self.line.inbox and self.line.inbox[0][0] <= max(self.t, end):
                when, byte = self.line.inbox.pop(0)
                self.t = max(self.t, when)
                return byte
            if self.chip is None or self.chip.closing or self.chip.t >= end:
                self.t = max(self.t, end)
                return -1
            self.chip.until(min(end, max(self.chip.t, self.t) + 200))

    def set_baud(self, baud):
        self.line.master_baud = baud
        self.line.inbox.clear()

    def flash(self, image):
        stats = Stats()
        self.set_baud(SLOW)
        start = self.t
        result = self.library.rom_fast_flash(c.byref(self.io), image, len(image), c.byref(stats))
        self.took = (self.t - start) / 1e6
        return RESULTS[result], stats

    def is_there(self):
        self.set_baud(SLOW)
        return self.library.rom_fast_is_there(c.byref(self.io))


def image_of(size, seed=7):
    return random.Random(seed).randbytes(size)


TESTS = {}


def test(f):
    TESTS[f.__name__] = f
    return f


def setup(library, damage=lambda *_: "", fast=FAST, **chip):
    line = Line(damage)
    chip = Chip(line, **chip)
    master = Master(library, chip, line, fast)
    chip.until(20_000 if chip.crystal else 120_000)  # it has started by the time that rom_link.c says something
    master.t = chip.t
    return master, chip


def is_on(chip, image, resets=True):
    at = APP - FLASH
    assert chip.flash[at : at + len(image)] == image, "the image isn't there"
    after = (at + len(image) + 3) // 4 * 4
    end = next(e for e in (0x20000, 0x40000, 0x60000, 0x80000) if e >= after)
    assert set(chip.flash[after:end]) <= {0xFF}, "there's something after it"
    is_safe(chip)
    if resets:
        chip.until(chip.t + 5_000)
        chip.thread.join(5)
        assert chip.reset_at is not None, "it wasn't reset"


def is_safe(chip):
    assert chip.flash[: APP - FLASH] == chip.before, "the bootloader's part was touched"
    assert not chip.violations, chip.violations


@test
def a_whole_image(library, image):
    """at full size, with nothing wrong"""
    image = image or image_of(264_403)
    master, chip = setup(library)
    result, stats = master.flash(image)
    assert result == "OK", (result, stats)
    is_on(chip, image)
    assert stats.baud == FAST and stats.retries == 0 and stats.uart_errors == 0 and stats.done == len(image), stats
    assert [e[0] for e in master.events] == [1, 2, 2, 2], master.events
    seen = [p for p, *_ in master.progress]
    assert seen == sorted(seen), "the progress goes back"
    return f"{len(image)} bytes in {master.took:.1f} s: {stats}"


@test
def the_cpu_keeps_up(library, _):
    """each instruction takes its time, on either clock"""
    times = []
    for crystal in (True, False):
        image = image_of(9_001)
        master, chip = setup(library, crystal=crystal, exact=True)
        result, stats = master.flash(image)
        assert result == "OK" and stats.retries == 0 and chip.overruns == 0, (result, stats, chip.overruns)
        assert stats.flags & 1 == crystal and stats.baud == (FAST if crystal else SLOW), stats
        is_on(chip, image)
        times.append(f"{stats.write_ms} ms")
    return f"9 blocks in {' and '.join(times)}"


@test
def small_and_odd_sizes(library, _):
    for size in (1, 400, 1024, 1025, 0x10000, 0x10001):
        image = image_of(size)
        master, chip = setup(library)
        result, stats = master.flash(image)
        assert result == "OK", (size, result, stats)
        is_on(chip, image)


@test
def noise(library, _):
    """bytes get lost or damaged now and then, both ways, also in ways that parity doesn't see"""
    said = []
    for seed in range(6):
        rng = random.Random(seed)
        damage = lambda *_: rng.choice(["lost", "bit", "bits"]) if rng.random() < 2e-4 else ""
        image = image_of(100_000, seed)
        master, chip = setup(library, damage)
        result, stats = master.flash(image)
        assert result == "OK", (seed, result, stats)
        is_on(chip, image, resets=not any(e[0] == 3 for e in master.events))
        chip.close()
        said.append(stats.retries)
    assert sum(said) > 20, said
    return f"retries: {said}"


@test
def the_fast_rate_doesnt_work(library, _):
    master, chip = setup(library, lambda way, t, baud: "bit" if baud > 200_000 and int(t) % 9 == 0 else "")
    image = image_of(20_000)
    result, stats = master.flash(image)
    assert result == "OK" and stats.fell_back and stats.baud == SLOW, (result, stats)
    is_on(chip, image)
    return f"{stats}"


@test
def the_fast_rate_stops_working_halfway(library, _):
    breaks = [None]
    master, chip = setup(library, lambda way, t, baud: "lost" if breaks[0] and baud > 200_000 else "")
    show = master.io.progress

    def progress(phase, done, total):
        if done > 30_000:
            breaks[0] = True

    master.io.progress = PROGRESS(progress)
    image = image_of(60_000)
    result, stats = master.flash(image)
    assert result == "OK" and stats.fell_back and stats.baud == SLOW, (result, stats)
    is_on(chip, image)
    del show
    return f"{stats}"


@test
def the_line_dies_and_its_tried_again(library, _):
    """whenever that is, the half never has a vector table without the rest, and the loader is still there"""
    for after in (0, 1_000, 50_000, 69_000):
        dead = [False]
        master, chip = setup(library, lambda *_: "lost" if dead[0] else "")

        def progress(phase, done, total):
            dead[0] = dead[0] or (done >= after if after else phase == 2)

        master.io.progress = PROGRESS(progress)
        image = image_of(71_000)
        result, stats = master.flash(image)
        assert result == "LOST" and stats.has_erased, (after, result, stats)
        assert chip.flash[0x10000:0x10400] == b"\xff" * 1024 or not after, "it has its vector table already"
        is_safe(chip)
        master.receive(3000)
        dead[0] = False
        master.io.progress = PROGRESS(lambda *_: None)
        assert master.is_there()
        # another image, as after a change
        image = image_of(75_000, 9)
        result, stats = master.flash(image)
        assert result == "OK", (after, result, stats)
        is_on(chip, image)


@test
def qmk_talks_to_it_meanwhile(library, _):
    """after a flash that failed the half with usb goes back to its scans, at another rate"""
    master, chip = setup(library)
    assert master.is_there()
    master.line.master_baud = 1_200_000
    noise = (c.c_uint8 * 40)(*(random.Random(5).randbytes(38) + b"AR"))
    for _ in range(200):
        master.send(noise, 40)
        master.receive(15)
    master.line.inbox.clear()
    master.receive(50)
    assert master.is_there()
    image = image_of(5_000)
    assert master.flash(image)[0] == "OK"
    is_on(chip, image)


@test
def nothing_is_there(library, _):
    master = Master(library, None, Line())
    assert not master.is_there()
    result, stats = master.flash(image_of(3_000))
    assert result == "NO_HELLO" and not stats.has_erased, (result, stats)
    assert master.took < 1, master.took


@test
def a_worn_flash(library, _):
    master, chip = setup(library)
    chip.stuck = APP + 5_000 // 4 * 4
    result, stats = master.flash(image_of(20_000))
    assert result == "READ_BACK" and stats.value == chip.stuck and stats.status == 7, (result, stats)
    assert chip.flash[0x10000:0x10400] == b"\xff" * 1024
    is_safe(chip)


@test
def what_it_refuses(library, _):
    """the bootloader's part of the flash, whoever asks"""
    master, chip = setup(library)
    assert master.is_there()

    def raw(command, argument, data=b""):
        body = struct.pack("<BBIH", command, 200, argument, len(data)) + data
        frame = b"AR" + body + struct.pack("<I", zlib.crc32(body))
        master.send((c.c_uint8 * len(frame))(*frame), len(frame))
        got = bytes(master.receive(100) for _ in range(20))
        return got[4]

    for sector in (0, 3, 8, 11, 0xFFFFFFFF):
        assert raw(3, sector) == 2
    for at in (0x08000000, 0x0800FFFC, 0x0807FFFC, 0x08080000, 0x20010000, 0x08010002, 0xFFFFFFFC):
        assert raw(4, at, b"\0" * 8) == 2, hex(at)
    assert raw(4, APP, b"\0" * 7) == 2
    assert raw(5, APP, struct.pack("<I", 0x70001)) == 2
    assert raw(5, 0x08000000, struct.pack("<I", 16)) == 2
    assert raw(6, 0) == 2
    is_safe(chip)


@test
def a_crash_starts_it_again(library, _):
    """the frame that its fault handler leaves for the chip to go on with. the jump itself needs a real chip"""
    uc = unicorn.Uc(unicorn.UC_ARCH_ARM, unicorn.UC_MODE_THUMB | unicorn.UC_MODE_MCLASS)
    uc.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M4)
    uc.mem_map(0x20000000, 0x20000)
    uc.mem_write(RAM, BLOB)
    fault = struct.unpack_from("<I", BLOB, 12)[0]
    end = RAM + BLOB.index(b"\x70\x47", (fault & ~1) - RAM)  # bx lr
    uc.reg_write(arm.UC_ARM_REG_SP, 0x20013000)
    uc.emu_start(fault, end)
    sp = uc.reg_read(arm.UC_ARM_REG_MSP)
    frame = struct.unpack("<8I", uc.mem_read(sp, 32))
    assert uc.reg_read(arm.UC_ARM_REG_LR) == 0xFFFFFFF9 and sp == 0x20014000 - 32
    assert RAM < frame[6] < RAM + len(BLOB) and frame[6] % 2 == 0 and frame[7] == 0x01000000, frame


def main():
    options = argparse.ArgumentParser()
    options.add_argument("--library", required=True)
    options.add_argument("--image", type=Path, help="a build's .bin for the first test")
    options.add_argument("names", nargs="*")
    args = options.parse_args()
    library = c.CDLL(args.library)
    library.rom_fast_flash.argtypes = [c.POINTER(Io), c.c_char_p, c.c_uint32, c.POINTER(Stats)]
    library.rom_fast_is_there.argtypes = [c.POINTER(Io)]
    library.rom_fast_is_there.restype = c.c_bool
    if len(args.names) == 1:
        try:
            said = TESTS[args.names[0]](library, args.image.read_bytes() if args.image else None)
        except AssertionError as e:
            print(f"FAIL  {args.names[0]}, line {e.__traceback__.tb_next.tb_lineno}: {e}")
            return 1
        print(f"ok    {args.names[0]}" + (f": {said}" if said else ""))
        return 0

    # each in a process of its own, a few at a time
    def one(name):
        image = ["--image", str(args.image)] if args.image else []
        done = subprocess.run([sys.executable, __file__, "--library", args.library, *image, name], capture_output=True, text=True)
        print((done.stdout or f"FAIL  {name}\n") + done.stderr, end="", flush=True)
        return done.returncode

    with ThreadPoolExecutor(max(1, min(6, (os.cpu_count() or 2) // 2))) as pool:
        return 1 if any(pool.map(one, args.names or TESTS)) else 0


if __name__ == "__main__":
    sys.exit(main())
