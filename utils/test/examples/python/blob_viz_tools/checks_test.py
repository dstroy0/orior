# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The checks that the scripts of the blob viewers hold for themselves, each run as `script.py --check`.

    checks_test.py [script...]      the scripts to check, or each one that needs the library of Python alone

A script has checks where it reads the word --check. A script that needs a package that this Python does not have
takes no part, and its line says which one. A script passes where its checks exit 0 inside the limit of time.
"""

import ast
import importlib.util
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = HERE
for _ in range(5):
    ROOT = os.path.dirname(ROOT)
TOOLS = os.path.join(ROOT, "examples", "00_blob_viz_tools")
sys.path.insert(0, os.path.dirname(HERE))

from tally import Tally  # noqa: E402

LIMIT_SECONDS = 120
# A Python with -I leaves the folder of a script out of its path, and the scripts import each other from there
RUN = "import runpy, sys; sys.path.insert(0, sys.argv[1]); sys.argv = sys.argv[2:]; runpy.run_path(sys.argv[0], run_name='__main__')"
# each script of the examples and the tools by its name. A script adds the folder of the ones that it imports to its path
OWN = {name[:-3]: os.path.join(top, name)
       for tree in ("examples", "utils") for top, _, names in os.walk(os.path.join(ROOT, tree))
       for name in names if name.endswith(".py")}
# The scripts whose checks read what a run left behind: the totals of the miner, and the built pages. Then those whose
# checks measure a device, or need a browser or the engine of a page
APART = (
    "miner_return.py",  # reads the totals that a mining run leaves in miner_totals.txt
    "data_check.py",    # grades the pages that a build leaves in build/view
    "o2_boundary.py",   # measures where a winner meets the target field over real headers, a reading and no invariant
    "gpu_pack.py",      # measures the device
    "parity_check.py",  # builds a page for a browser
    "script_check.py",  # builds a page for a browser
)


def imported(path):
    """The first word of each module that the script at `path` needs. An import inside a try is one that it can miss."""
    with open(path, encoding="utf-8") as handle:
        tree = ast.parse(handle.read())
    tried = {inner for node in ast.walk(tree) if isinstance(node, ast.Try) for one in node.body for inner in ast.walk(one)}
    names = set()
    for node in ast.walk(tree):
        if node in tried:
            continue
        if isinstance(node, ast.Import):
            names.update(one.name.split(".")[0] for one in node.names)
        elif isinstance(node, ast.ImportFrom) and node.module:
            names.add(node.module.split(".")[0])
    return names


def missing(path, seen=None):
    """The packages that the script at `path`, or a script of the tree that it imports, needs and this Python lacks."""
    seen = {path} if seen is None else seen
    lacks = set()
    for name in imported(path):
        beside = os.path.join(os.path.dirname(path), name + ".py")
        own = beside if os.path.isfile(beside) else OWN.get(name)
        if name in sys.stdlib_module_names:
            continue
        if own is None:
            lacks |= set() if importlib.util.find_spec(name) else {name}
        elif own not in seen:
            seen.add(own)
            lacks |= missing(own, seen)
    return lacks


def scripts():
    """Each script of the folder that has checks of its own."""
    found = []
    for name in sorted(os.listdir(TOOLS)):
        if name.endswith(".py") and name not in APART:
            with open(os.path.join(TOOLS, name), encoding="utf-8") as handle:
                if '"--check"' in handle.read():
                    found.append(name)
    return found


def main():
    tally = Tally()
    for script in sys.argv[1:] or scripts():
        lacks = missing(os.path.join(TOOLS, script))
        if lacks:
            print("  apart: %s needs %s" % (script, ", ".join(sorted(lacks))))
            continue
        try:
            ran = subprocess.run([sys.executable, "-I", "-c", RUN, TOOLS, os.path.join(TOOLS, script), "--check"],
                                 cwd=TOOLS, stdin=subprocess.DEVNULL, capture_output=True, timeout=LIMIT_SECONDS, check=False)
            code, tail = ran.returncode, (ran.stdout + ran.stderr).decode("utf-8", "replace").strip().splitlines()[-3:]
        except subprocess.TimeoutExpired:
            code, tail = "no end in %d s" % LIMIT_SECONDS, []
        tally.checked(script, code, 0)
        if code != 0:
            print("\n".join("      " + line for line in tail))
    print("  the checks of the blob viewers' scripts: %d checks, %d failed" % (tally.checks, tally.failures))
    return 1 if tally.failures else 0


if __name__ == "__main__":
    sys.exit(main())
