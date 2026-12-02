#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The path of a toolchain's program as this tree's imp finds it, for the scripts under utils/.

imp finds a tool by the folder that the reader chose for it, the PATH, then the folders that ui/cli/toolchains.json
names (`imp file toolchains where`). The shell has the same call in ui/cli/toolchain_where.sh.

    from utils.tools import toolchain_where

    toolchain_where.where("cuda")               # nvcc's path, or None
    toolchain_where.where("cuda", "nvdisasm")   # a program beside it
    toolchain_where.where("docker", quiet=True) # no line printed

Where imp finds none, or this tree has no imp built, `where` prints how to give the folder or build imp, and returns
None. With `quiet`, it prints nothing.
"""

import os
import platform
import subprocess
import sys

from utils.tools import findroot


def imp():
    """The imp of this tree, built for this machine, as ui/cli/build.sh names it."""
    system = platform.system()
    if system == "Windows" or sys.platform == "cygwin":
        host, suffix = "x86_64-pc-windows-msvc", ".exe"
    elif system == "Darwin":
        host, suffix = "%s-apple-darwin" % platform.machine(), ""
    else:
        host, suffix = "%s-unknown-linux-gnu" % platform.machine(), ""
    name = "imp"
    with open(findroot.at("bin_names.tsv"), encoding="utf-8") as names:
        for line in names:
            fields = line.rstrip("\n").split("\t")
            if len(fields) > 1 and fields[0] == "cli":
                name = fields[1]
    return findroot.at("build", "cli", host, name + suffix)


def where(tool, program=None, quiet=False):
    """The path of `tool`'s program, or of `program` beside it, as imp finds it, else None."""
    found = imp()
    if not os.path.isfile(found):
        if not quiet:
            print("  no %s is looked up: this tree has no imp built (harness.py build cli)" % tool, file=sys.stderr)
        return None
    words = [found, "file", "toolchains", "where", tool] + ([program] if program else [])
    answer = subprocess.run(words, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace",
                            check=False)
    if answer.returncode == 0 and answer.stdout.strip():
        return answer.stdout.strip().splitlines()[0]
    if not quiet:
        print(answer.stderr.strip(), file=sys.stderr)
        print("  harness.py doctor names each toolchain that is missing, and how to get it", file=sys.stderr)
    return None


if __name__ == "__main__":
    print(where(*sys.argv[1:3]) or "")
