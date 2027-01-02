#!/usr/bin/env python3
"""Copies what a player has in the Android app org.belthasar.ct into Chrono Trigger Definitive Edition's own app.

    python3 tools/device/move_to_new_app.py SERIAL --show    # says what it would do, and changes nothing
    python3 tools/device/move_to_new_app.py SERIAL

SERIAL is the device as `adb devices` names it. ADB names another adb. Both apps have to be installed and closed, and the
new one opened once before, so that Android has made its folder.

Each file is made writable for all (chmod): a file that adb wrote is the shell's, and the game says NOT SAVED to one it
cannot write.

Copied, each file checked by SHA-256 and with its time: the battery save, the save states, the settings, the game's data
and everything else in the app's folder (the repair's copies of the battery, art packs). Left out: logs, crash reports and
half-written files. The old app keeps all of its own: nothing of it is deleted, changed or uninstalled.

A save that the new app has already and that differs stops the script before it changes anything. Another file of the new
app that differs (settings, say) goes to before-move/ in its folder. Running it again copies only what is not there yet.
"""
import argparse
import fnmatch
import os
import shlex
import subprocess
import sys

OLD = "org.belthasar.ct"
NEW = "dev.solivan.chronotriggerdefinitive"
FILES = "/sdcard/Android/data/%s/files"
KEPT = "before-move"
SRAM = "ct_sram.srm"
SAVES = (SRAM, "ct_state_auto.sav", "ct_state[1-5].sav")
LEFT = ("latest.log", "ct_debug*", "ct_crash*", "ct_state.tmp", "*.new", "*.part", "*.sync", "*.moving",
        KEPT + "/*")
q = shlex.quote


def stop(why):
    sys.exit(f"STOPPED: {why}")


class Device:
    def __init__(self, serial):
        self.command = [os.environ.get("ADB", "adb"), "-s", serial]

    def run(self, line):
        """The exit status and the output of a line of shell on the device."""
        # The status on a line of its own: adb of an old device gives none.
        done = subprocess.run([*self.command, "shell", f"{{ {line}\n}} 2>&1; s=$?; echo; echo status=$s"],
                              stdin=subprocess.DEVNULL, capture_output=True)
        text = done.stdout.decode("utf-8", "replace").replace("\r\n", "\n")
        head, mark, status = text.rpartition("\nstatus=")
        if not mark:
            stop(f"the device does not answer: {(text + done.stderr.decode('utf-8', 'replace')).strip()}")
        return int(status), head.rstrip("\n")

    def ask(self, line):
        status, text = self.run(line)
        if status:
            stop(f"the device answered: {text}\n  to: {line}")
        return text

    def has(self, path):
        return self.run(f"[ -e {q(path)} ]")[0] == 0

    def sha256(self, path):
        return self.ask(f"sha256sum < {q(path)}").split()[0]


def is_save(name):
    return any(fnmatch.fnmatchcase(name, pattern) for pattern in SAVES)


def plan(device, old, new):
    """What to do: the files to copy as (name in the old folder, name in the new one, the new one's differs)."""
    if device.ask(f"find {q(old)} -type l"):
        stop(f"{old} has a link in it")
    names = sorted(path[len(old) + 1:] for path in device.ask(f"find {q(old)} -type f").split("\n") if path)
    parts = [(name, name) for name in names if not any(fnmatch.fnmatchcase(name, pattern) for pattern in LEFT)]
    # A battery that the game wrote whole and did not get to rename: its next start would take it (src/save_repair.c).
    if SRAM not in names and f"{SRAM}.new" in names and device.ask(f"stat -c %s {q(f'{old}/{SRAM}.new')}") == "8192":
        parts.append((f"{SRAM}.new", SRAM))
    wanted = []
    for source, target in parts:
        there = f"{new}/{target}"
        differs = device.has(there)
        if differs:
            if device.sha256(there) == device.sha256(f"{old}/{source}"):
                continue
            if is_save(target):
                stop(f"the new app has another {target} than the old one. Nothing was changed")
        wanted.append((source, target, differs))
    return wanted


def make_folder(device, new, folder):
    """A folder of the new app's, and one that it can write into: a folder that adb made is the shell's."""
    if folder == new or device.has(folder):
        return
    make_folder(device, new, os.path.dirname(folder))
    device.ask(f"mkdir -p {q(folder)} && chmod 777 {q(folder)}")


def copy(device, new, source, target):
    """One file, under its name only when it is whole."""
    want = device.sha256(source)
    part = target + ".moving"
    make_folder(device, new, os.path.dirname(target))
    device.ask(f"cp {q(source)} {q(part)} && touch -r {q(source)} {q(part)} && chmod 666 {q(part)}")
    got = device.sha256(part)
    if got != want:
        stop(f"the copy of {source} differs from it ({got}, not {want})")
    device.ask(f"mv {q(part)} {q(target)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("serial")
    parser.add_argument("--show", action="store_true")
    arguments = parser.parse_args()
    device = Device(arguments.serial)
    installed = device.ask("pm list packages").split()
    for app in (OLD, NEW):
        if f"package:{app}" not in installed:
            stop(f"{app} is not installed on {arguments.serial}")
    names = device.ask("ps -A -o NAME").split()
    running = sorted({name for name in names if name.split(":")[0] in (OLD, NEW)})
    if running:
        stop(f"{', '.join(running)} runs. Close both apps (Settings > Apps > the app > Force stop) and start this again")
    old, new = FILES % OLD, FILES % NEW
    if not device.has(old):
        stop("the old app has no files")
    if not device.has(new):
        stop(f"{new} is not there: open the new app once, close it, and start this again")
    wanted = plan(device, old, new)
    if not wanted:
        print("Nothing to copy: the new app has it all")
        return
    for source, target, differs in wanted:
        print(f"  {target}" + (f" (the new app's own goes to {KEPT}/)" if differs else ""))
    if arguments.show:
        return
    number = 1
    while device.has(f"{new}/{KEPT}/{number}"):
        number += 1
    for source, target, differs in wanted:
        if differs:
            kept = f"{new}/{KEPT}/{number}/{target}"
            make_folder(device, new, os.path.dirname(kept))
            device.ask(f"mv {q(f'{new}/{target}')} {q(kept)}")
        copy(device, new, f"{old}/{source}", f"{new}/{target}")
    device.ask("sync")
    print(f"Done: {len(wanted)} files copied and checked. The old app keeps its own. Open the new app and play")


if __name__ == "__main__":
    main()
