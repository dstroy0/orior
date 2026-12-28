# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py exact_types: the Lean theory of deps/base/includes/base/exact_types, built.

    harness.py exact_types prove    theory/exact_types built with lake, with no proof open and no axiom of its own.

The theory models a limb as its 32 bits and each accumulator of the C as its 64 bits. Each function of the C has a
Lean definition of the same steps, and each theorem holds the definition to the integer that it computes."""

import glob
import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()
# the repository that has the theory: this one, or the dep that has it
OWNER = next((top for top in [ROOT, *sorted(glob.glob(os.path.join(ROOT, "deps", "*")))]
              if os.path.isdir(os.path.join(top, "theory", "exact_types"))), ROOT)
THEORY = os.path.join(OWNER, "theory", "exact_types")
# a proof that one of these closes is open, and an axiom of the theory's own is an assumption the C does not meet
OPEN_WORDS = re.compile(r"\b(sorry|admit|axiom|native_decide)\b")


def open_proofs():
    """Each line of the theory with a word of OPEN_WORDS outside a comment, as path:line."""
    places = []
    for path in sorted(glob.glob(os.path.join(THEORY, "**", "*.lean"), recursive=True)):
        if os.sep + ".lake" + os.sep in path:
            continue
        with open(path, encoding="utf-8") as handle:
            for number, line in enumerate(handle, start=1):
                code = line.split("--", 1)[0]
                if OPEN_WORDS.search(code):
                    places.append("%s:%d" % (os.path.relpath(path, ROOT).replace("\\", "/"), number))
    return places


def cmd_prove(a):
    """theory/exact_types built, every proof closed, and no axiom of the theory's own."""
    built = subprocess.run(["lake", "build", "ExactTypes"], cwd=THEORY)
    if built.returncode != 0:
        print(f"exact_types prove: lake build failed with exit code {built.returncode:#x}")
        return 1
    places = open_proofs()
    for place in places:
        print("exact_types prove: a proof is open at %s" % place)
    if places:
        return 1
    print("exact_types prove: every proof is closed")
    return 0


def register(sub):
    """The exact_types group's commands added to harness.py's subparsers."""
    group = sub.add_parser("exact_types", help="the Lean theory of deps/base/includes/base/exact_types, built")
    exact = group.add_subparsers(dest="command", required=True)
    p = exact.add_parser("prove", help="theory/exact_types built with lake, with no proof open and no axiom of its own")
    p.set_defaults(fn=cmd_prove)
