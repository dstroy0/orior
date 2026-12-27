# Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Each name that an object of includes takes from an object of a program.

    harness.py source reaches [--program NAME]

No source of includes calls a program: a program gives includes what it needs through a call. The command builds the
archive of impero and the archive of the window, and reads their symbols. It lists each name that a source of
includes takes from a source of ui, and exits 1 where it finds one. The archives have the platform's sources of this
system alone.

The data that comes with a program is no source of ui. The bundler writes it for each program, and includes reads it by
one name in all of them.

With --program, it lists each source of ui that the program takes from the archives, with the name that brings it in.
The program is one whose build leaves the list of its objects, as r2d.
"""

import os
import re
import subprocess

import harness_cli
import harness_window
from utils.tools import toolchain_where  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SYMBOL = re.compile(r"^(?P<file>.+?): +\S* *(?P<kind>[A-Za-z]) (?P<name>\S+)$")


def symbols(files, which):
    """Each external symbol of the files: the archive's member or the object that has it, and its name."""
    reader = toolchain_where.where("llvm", "llvm-nm")
    if reader is None:
        raise SystemExit("source reaches: llvm-nm is not found, and it reads the symbols")
    answered = subprocess.run([reader, "-A", "--extern-only", which, *files], cwd=ROOT, stdin=subprocess.DEVNULL,
                              capture_output=True, text=True)
    for line in answered.stdout.splitlines():
        found = SYMBOL.match(line)
        # the name of a string that Windows shares between objects is no call
        if found and not found.group("name").startswith("??_C"):
            yield found.group("file"), found.group("name")


def source_of(member):
    """The source of a member, whose name has the path with each separator as two underscores."""
    return member.replace("\\", "/").split(".a:")[-1].rsplit("/", 1)[-1].replace("__", "/").removesuffix(".o")


def names_of_programs():
    with open(os.path.join(ROOT, "bin_names.tsv"), encoding="utf-8") as handle:
        rows = [line.rstrip("\n").split("\t") for line in handle if not line.startswith("#")]
    return {row[0]: row[1] for row in rows if len(row) > 1}


def cmd_source_reaches(a):
    names = names_of_programs()
    folder = os.path.dirname(harness_window.program())
    archives = [os.path.join(folder, "lib%s.a" % names[one]) for one in ("gui", "cli")]
    for part in ("library", "window-library"):
        code = harness_cli.streamed([harness_cli.bash(), harness_cli.CLI_BUILD, part])
        if code != 0:
            print("source reaches: the build of the %s ended with %d" % (part, code))
            return 1
    home, needs = {}, {}
    for archive in archives:
        for member, name in symbols([archive], "--defined-only"):
            home.setdefault(name, member)
        for member, name in symbols([archive], "--undefined-only"):
            needs.setdefault(member, set()).add(name)
    if a.program:
        return program_reaches(a.program, folder, home, needs)
    found = []
    for member, wanted in needs.items():
        if source_of(member).startswith("includes/"):
            found += [(source_of(member), name, source_of(home[name])) for name in wanted
                      if name in home and source_of(home[name]).startswith("ui/")]
    for source, name, owner in sorted(found):
        print("%s: %s is in %s" % (source, name, owner))
    print("source reaches: %d objects, %d names of a program in includes" % (len(needs), len(found)))
    return 1 if found else 0


def program_reaches(name, folder, home, needs):
    """The sources of ui that the program takes from the archives, walked from the names that its own objects need."""
    listed = os.path.join(folder, name + ".objects")
    if not os.path.isfile(listed):
        print("no %s: the build of %s writes it" % (os.path.relpath(listed, ROOT), name))
        return 1
    with open(listed, encoding="utf-8") as handle:
        own = [line.strip() for line in handle if line.strip()]
    have = {one for _, one in symbols(own, "--defined-only")}
    waits = [(one, name) for one in sorted({one for _, one in symbols(own, "--undefined-only")} - have)]
    taken = {}
    while waits:
        wanted, by = waits.pop()
        member = home.get(wanted)
        if wanted in have or member is None or member in taken:
            continue
        taken[member] = (wanted, by)
        waits += [(one, source_of(member)) for one in needs.get(member, ())]
    ours = sorted((source_of(member), *why) for member, why in taken.items() if source_of(member).startswith("ui/"))
    for source, wanted, by in ours:
        print("%s: %s takes %s" % (source, by, wanted))
    print("source reaches: %s takes %d objects of the archives, %d of ui" % (name, len(taken), len(ours)))
    return 0


def register(source):
    p = source.add_parser("reaches", help="each name that a source of includes takes from a program, from the two archives, which it builds")
    p.add_argument("--program", help="the sources of ui that this program takes, in place of the check")
    p.set_defaults(fn=cmd_source_reaches)
