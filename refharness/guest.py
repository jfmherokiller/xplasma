#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run a program in the XP reference VM and bring its output directory back.

    guest.py OUTDIR FILE... -- COMMAND [COMMAND ...]

FILEs are host paths carried into the VM; COMMANDs run in the VM from the
carried directory, with `{in}` and `{out}` standing for the guest's input and
output directories. Whatever lands in `{out}` comes back to OUTDIR.

This is reference.py's transport without uxdump: an ISO goes in (XP autoruns it),
a receiver on 10.0.2.2:8765 collects what xput.exe sends, and the disc comes
out. A probe writes its report into `{out}`.
"""
from __future__ import annotations

import os
import sys
import tempfile
import threading
import time
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from reference import PORT, Receiver, _iso  # noqa: E402
from vm import VM  # noqa: E402


def run(files: list[str], commands: list[str], outdir: str, timeout: float = 120.0,
        vm: VM | None = None, progress=print) -> str:
    run_id = uuid.uuid4().hex[:8]
    guest = f"C:\\xpl\\{run_id}"
    carried: dict[str, bytes] = {}
    for path in files:
        with open(path, "rb") as fh:
            carried[os.path.basename(path)] = fh.read()
    carried["xput.exe"] = open(os.path.join(HERE, "build", "xput.exe"), "rb").read()
    lines = [
        "@echo off",
        f"mkdir {guest}\\in",
        f"mkdir {guest}\\out",
        f"xcopy /q /y %~d0\\*.* {guest}\\in\\ >nul",
        f"{guest}\\in\\xput.exe -started 10.0.2.2 {PORT}",
        f"cd /d {guest}\\in",
    ]
    for command in commands:
        lines.append(command.replace("{in}", f"{guest}\\in").replace("{out}", f"{guest}\\out"))
    lines.append(f"{guest}\\in\\xput.exe {guest}\\out 10.0.2.2 {PORT}")
    carried["go.cmd"] = ("\r\n".join(lines) + "\r\n").encode("ascii")
    carried["autorun.inf"] = b"[autorun]\r\nopen=cmd.exe /c go.cmd\r\n"

    os.makedirs(outdir, exist_ok=True)
    receiver = Receiver(outdir)
    threading.Thread(target=receiver.serve_forever, daemon=True).start()
    own = vm is None
    vm = vm or VM()
    iso_path = None
    try:
        with tempfile.NamedTemporaryFile(suffix=".iso", delete=False) as fh:
            fh.write(_iso(carried))
            iso_path = fh.name
        progress(f"run {run_id}: putting the disc in")
        vm.insert(iso_path)
        started = time.time()
        if not receiver.started.wait(20) and not receiver.done.is_set():
            progress("  autorun didn't start in 20s; starting it from the Run dialog")
            vm.run("cmd.exe /c D:\\go.cmd")
        if not receiver.done.wait(max(1.0, timeout - (time.time() - started))):
            vm.screendump(os.path.join(outdir, "timeout.png"))
            raise TimeoutError(f"no results after {timeout:.0f}s; see {outdir}/timeout.png")
        progress(f"  {receiver.summary.split()[0]} files back in {time.time() - started:.1f}s")
    finally:
        receiver.shutdown()
        receiver.server_close()
        try:
            vm.eject()
        finally:
            if own:
                vm.close()
            if iso_path:
                os.unlink(iso_path)
    return outdir


def main(argv: list[str]) -> int:
    if len(argv) < 5 or "--" not in argv:
        print(__doc__)
        return 2
    split = argv.index("--")
    outdir, files, commands = argv[1], argv[2:split], argv[split + 1:]
    run(files, commands, outdir)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
