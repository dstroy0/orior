# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py seal: the seal of a table file, as deps/base/includes/file_defs/ksg/ksg.c writes it.

    harness.py seal FILE...            seal each file into its .ksg beside it, then check each one against it.

    harness.py seal --check FILE...    check each file against its seal, and write nothing.

`harness.py run ksg` builds the program."""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()


def cmd_seal(a):
    program = os.path.join(ROOT, "build", "ksg", "ksg" + (".exe" if os.name == "nt" else ""))
    if not os.path.isfile(program):
        print("%s is not built: harness.py run ksg" % program)
        return 1
    code = 0
    for verb in ("check",) if a.check else ("seal", "check"):
        if code == 0:
            code = subprocess.run([program, verb, *a.files], cwd=ROOT, stdin=subprocess.DEVNULL).returncode
    return code


def register(sub):
    p = sub.add_parser("seal", help="seal table files and check their seals", description=__doc__)
    p.add_argument("files", nargs="+", metavar="FILE")
    p.add_argument("--check", action="store_true", help="check each file against its seal, and write nothing")
    p.set_defaults(fn=cmd_seal)
