#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Drive the XP reference VM (VirtualBox, VM "xp"): screenshots, keys, mouse.

    vm.py screendump out.png     what the VM's screen shows right now
    vm.py type 'E:\\uxdump.exe'   type text (US layout, as XP is set up)
    vm.py key meta_l-r           press a key combination (names: see _KEYS)
    vm.py run 'E:\\go.cmd'        Win+R, type, Enter
    vm.py click X Y              left click (dclick, rclick; move)
    vm.py drag X1 Y1 X2 Y2       press at one point, release at the other
    vm.py restore [SNAPSHOT]     back to a snapshot ("clean": Luna; "classic")
    vm.py powerdown              ACPI power button (XP shuts down cleanly)
    vm.py wait                   until XP's screen is lit and has settled

Through VirtualBox's own API (vboxapi, which VirtualBox installs for the
system's Python). The pointer is a USB tablet, so positions are absolute
screen pixels without Guest Additions. Test runs start from a live snapshot
(refharness/vm.sh) and nothing they do is kept.
"""
from __future__ import annotations

import hashlib
import os
import sys
import time

NAME = os.environ.get("XPVM", "xp")

# Key names -> PS/2 set 1 make codes (break is make | 0x80; 0xE0-prefixed
# keys are (0xE0, code)).
_KEYS: dict[str, tuple[int, ...]] = {
    "esc": (0x01,), "ret": (0x1C,), "spc": (0x39,), "tab": (0x0F,), "backspace": (0x0E,),
    "shift": (0x2A,), "ctrl": (0x1D,), "alt": (0x38,), "meta_l": (0xE0, 0x5B),
    "up": (0xE0, 0x48), "down": (0xE0, 0x50), "left": (0xE0, 0x4B), "right": (0xE0, 0x4D),
    "home": (0xE0, 0x47), "end": (0xE0, 0x4F), "delete": (0xE0, 0x53),
    "minus": (0x0C,), "equal": (0x0D,), "bracket_left": (0x1A,), "bracket_right": (0x1B,),
    "semicolon": (0x27,), "apostrophe": (0x28,), "grave_accent": (0x29,), "backslash": (0x2B,),
    "comma": (0x33,), "dot": (0x34,), "slash": (0x35,),
}
for i, c in enumerate("1234567890"):
    _KEYS[c] = (0x02 + i,)
for row, start in (("qwertyuiop", 0x10), ("asdfghjkl", 0x1E), ("zxcvbnm", 0x2C)):
    for i, c in enumerate(row):
        _KEYS[c] = (start + i,)
for i in range(1, 11):
    _KEYS[f"f{i}"] = (0x3A + i,)
_KEYS["f11"], _KEYS["f12"] = (0x57,), (0x58,)

# US-layout text -> key names. Shifted characters carry "shift".
_PLAIN = {c: c for c in "abcdefghijklmnopqrstuvwxyz0123456789"}
_PLAIN.update({" ": "spc", "\\": "backslash", "/": "slash", ".": "dot", ",": "comma", "-": "minus",
               "=": "equal", ";": "semicolon", "'": "apostrophe", "[": "bracket_left",
               "]": "bracket_right", "`": "grave_accent", "\n": "ret", "\t": "tab"})
_SHIFTED = {":": "semicolon", "_": "minus", '"': "apostrophe", "!": "1", "@": "2", "#": "3", "$": "4",
            "%": "5", "^": "6", "&": "7", "*": "8", "(": "9", ")": "0", "+": "equal", "?": "slash",
            "<": "comma", ">": "dot", "{": "bracket_left", "}": "bracket_right", "|": "backslash",
            "~": "grave_accent"}


class VM:
    """A shared lock on the running VM: its keyboard, mouse, display and drives.
    Close it (or use `with`) when done."""

    def __init__(self, name: str = NAME) -> None:
        from vboxapi import VirtualBoxManager
        self.mgr = VirtualBoxManager(None, None)
        self.const = self.mgr.constants
        self.machine = self.mgr.getVirtualBox().findMachine(name)
        self.session = self.mgr.getSessionObject()
        self.machine.lockMachine(self.session, self.const.LockType_Shared)
        self.console = self.session.console

    def close(self) -> None:
        self.session.unlockMachine()

    def __enter__(self) -> "VM":
        return self

    def __exit__(self, *_exc) -> None:
        self.close()

    # --- keyboard --------------------------------------------------------------
    def keys(self, *names: str, hold_ms: int = 60) -> None:
        """Press the keys together (in order), then release them (in reverse)."""
        codes = [_KEYS[n] for n in names]
        down = [b for c in codes for b in c]
        up = [b for c in reversed(codes) for b in (c[:-1] + (c[-1] | 0x80,))]
        self.console.keyboard.putScancodes(down)
        time.sleep(hold_ms / 1000)
        self.console.keyboard.putScancodes(up)

    def type(self, text: str) -> None:
        for ch in text:
            if ch in _PLAIN:
                self.keys(_PLAIN[ch], hold_ms=20)
            elif ch.lower() in _PLAIN and ch.isupper():
                self.keys("shift", _PLAIN[ch.lower()], hold_ms=20)
            elif ch in _SHIFTED:
                self.keys("shift", _SHIFTED[ch], hold_ms=20)
            else:
                raise ValueError(f"can't type {ch!r}")
            time.sleep(0.02)

    def run(self, command: str) -> None:
        """Start a program through XP's Run dialog."""
        self.keys("meta_l", "r")
        time.sleep(1.0)
        self.type(command)
        time.sleep(0.2)
        self.keys("ret")

    # --- mouse -----------------------------------------------------------------
    def point(self, x: int, y: int, buttons: int = 0) -> None:
        # (Absolute positions are 1-based.)
        self.console.mouse.putMouseEventAbsolute(x + 1, y + 1, 0, 0, buttons)

    def click(self, x: int, y: int, button: int = 1, times: int = 1) -> None:
        self.point(x, y)
        time.sleep(0.15)
        for _ in range(times):
            self.point(x, y, button)
            time.sleep(0.08)
            self.point(x, y)
            time.sleep(0.08)

    def drag(self, x1: int, y1: int, x2: int, y2: int, steps: int = 20) -> None:
        self.point(x1, y1)
        time.sleep(0.2)
        self.point(x1, y1, 1)
        time.sleep(0.2)
        for i in range(1, steps + 1):
            self.point(x1 + (x2 - x1) * i // steps, y1 + (y2 - y1) * i // steps, 1)
            time.sleep(0.03)
        time.sleep(0.2)
        self.point(x2, y2)

    # --- screen ----------------------------------------------------------------
    def size(self) -> tuple[int, int]:
        w, h, *_ = self.console.display.getScreenResolution(0)
        return w, h

    def screen_png(self) -> bytes:
        w, h = self.size()
        return bytes(self.console.display.takeScreenShotToArray(0, w, h, self.const.BitmapFormat_PNG))

    def screendump(self, png: str) -> str:
        with open(png, "wb") as fh:
            fh.write(self.screen_png())
        return png

    # --- drives and power ------------------------------------------------------
    def _dvd(self) -> tuple[str, int, int]:
        for a in self.mgr.getArray(self.machine, "mediumAttachments"):
            if a.type == self.const.DeviceType_DVD:
                return a.controller, a.port, a.device
        raise RuntimeError("the VM has no CD drive")

    def insert(self, iso: str) -> None:
        """Put a disc image in the CD drive (XP autoruns it)."""
        medium = self.mgr.getVirtualBox().openMedium(iso, self.const.DeviceType_DVD,
                                                     self.const.AccessMode_ReadOnly, False)
        self.session.machine.mountMedium(*self._dvd(), medium, True)

    def eject(self) -> None:
        controller, port, device = self._dvd()
        medium = self.machine.getMedium(controller, port, device)
        self.session.machine.mountMedium(controller, port, device, None, True)
        if medium:
            medium.close()

    def powerdown(self) -> None:
        self.console.powerButton()


def wait_for_desktop(vm: VM, timeout: float = 180.0) -> float:
    """Block until XP's screen is lit and has stopped changing (the desktop
    after boot or a restore). Returns the seconds it took."""
    start, last, stable = time.time(), None, 0
    while time.time() - start < timeout:
        time.sleep(3)
        w, h = vm.size()
        rgba = bytes(vm.console.display.takeScreenShotToArray(0, w, h, vm.const.BitmapFormat_RGBA))
        digest = hashlib.md5(rgba).hexdigest()
        lit = sum(rgba[i] for i in range(0, len(rgba), 4 * 97)) / (len(rgba) / (4 * 97))
        stable = stable + 1 if digest == last else 0
        last = digest
        if lit > 40 and stable >= 3:
            return time.time() - start
    raise TimeoutError(f"no settled desktop after {timeout:.0f}s")


def restore(snapshot: str = "clean", name: str = NAME) -> None:
    """Power the VM off (if on), restore SNAPSHOT and start it again: a live
    snapshot comes back running, at the desktop it was taken at."""
    from vboxapi import VirtualBoxManager
    mgr = VirtualBoxManager(None, None)
    const = mgr.constants
    machine = mgr.getVirtualBox().findMachine(name)
    session = mgr.getSessionObject()
    if machine.state == const.MachineState_Running:
        machine.lockMachine(session, const.LockType_Shared)
        session.console.powerDown().waitForCompletion(-1)
        session.unlockMachine()
        while machine.sessionState != const.SessionState_Unlocked:
            time.sleep(0.2)
    machine.lockMachine(session, const.LockType_Write)
    session.machine.restoreSnapshot(machine.findSnapshot(snapshot)).waitForCompletion(-1)
    session.unlockMachine()
    machine.launchVMProcess(session, os.environ.get("XPVM_FRONTEND", "gui"), []).waitForCompletion(-1)
    session.unlockMachine()


def main(argv: list[str]) -> int:
    if len(argv) < 2:
        print(__doc__)
        return 2
    verb, rest = argv[1], argv[2:]
    if verb == "restore":
        restore(rest[0] if rest else "clean")
        return 0
    with VM() as vm:
        if verb == "screendump":
            print(vm.screendump(rest[0]))
        elif verb == "type":
            vm.type(rest[0])
        elif verb == "key":
            vm.keys(*rest[0].split("-"))
        elif verb == "run":
            vm.run(rest[0])
        elif verb in ("click", "dclick", "rclick", "move"):
            x, y = int(rest[0]), int(rest[1])
            if verb == "move":
                vm.point(x, y)
            else:
                vm.click(x, y, button=2 if verb == "rclick" else 1, times=2 if verb == "dclick" else 1)
        elif verb == "drag":
            vm.drag(*(int(v) for v in rest[:4]))
        elif verb == "powerdown":
            vm.powerdown()
        elif verb == "wait":
            print(f"desktop after {wait_for_desktop(vm):.0f}s")
        else:
            print(__doc__)
            return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
