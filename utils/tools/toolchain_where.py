#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The path of a toolchain's program, for the scripts under utils/.

The call looks on the PATH first, then in the folders of toolchain_folders.tsv. The shell has the same call in
utils/tools/toolchain_where.sh, and it reads the same table.

    from utils.tools import toolchain_where

    toolchain_where.where("cuda")               # nvcc's path, or None
    toolchain_where.where("cuda", "nvdisasm")   # a program beside it
    toolchain_where.where("docker", quiet=True) # no line printed

Where neither has the program, `where` says so and returns None. With `quiet`, it prints nothing.
"""

import glob
import os
import platform
import re
import shutil
import sys

from utils.tools import findroot

TABLE = findroot.at("utils", "tools", "toolchain_folders.tsv")


def system_named():
    """The system of this machine, as the table names it."""
    if platform.system() == "Windows" or sys.platform == "cygwin":
        return "windows"
    return "macos" if platform.system() == "Darwin" else "linux"


def git_bash():
    """Git's bash on Windows, in Git's own folder beside the git on the PATH, or None. The bash of System32 opens WSL,
    and a search of the PATH can find that one."""
    git = shutil.which("git")
    # Git's shell puts the git of mingw64\bin on the PATH, and a terminal of Windows puts the git of cmd there. Each is
    # a folder or two below Git's own. The search therefore climbs from the folder of git to the root
    folder = os.path.dirname(os.path.realpath(git)) if git is not None else None
    while folder is not None:
        for inside in (("bin", "bash.exe"), ("usr", "bin", "bash.exe")):
            path = os.path.join(folder, *inside)
            if os.path.isfile(path):
                return path
        parent = os.path.dirname(folder)
        folder = parent if parent != folder else None
    return None


def version_of(path):
    """The numbers of a path, which put its versions in order."""
    return [int(number) for number in re.findall(r"\d+", path)]


def rows(tool, system):
    """(program, folder) of each row of the table for the tool on the system."""
    with open(TABLE, encoding="utf-8") as table:
        for line in table:
            fields = line.rstrip("\r\n").split("\t")
            if len(fields) == 4 and fields[0] == tool and fields[1] == system:
                yield fields[2], fields[3]


def found_at(tool, program):
    """The path of the tool's program, or of `program` beside it, else None."""
    system = system_named()
    folders = list(rows(tool, system))
    program = program or (folders[0][0] if folders else tool)
    path = git_bash() if (program == "bash" and system == "windows") else shutil.which(program)
    if path is not None:
        return path
    for _, folder in folders:
        if folder.startswith("$"):
            name, _, rest = folder[1:].partition("/")
            if not os.environ.get(name):
                continue
            folder = os.environ[name] + "/" + rest
        paths = glob.glob(folder + "/" + program + (".exe" if system == "windows" else ""))
        if paths:
            return max(paths, key=version_of)
    return None


def where(tool, program=None, quiet=False):
    """The path of `tool`'s program, or of `program` beside it, else None."""
    path = found_at(tool, program)
    if path is None and not quiet:
        print("  no %s of %s is on the PATH, or in a folder of utils/tools/toolchain_folders.tsv"
              % (program or "program", tool), file=sys.stderr)
        print("  harness.py doctor names each toolchain that is missing, and how to get it", file=sys.stderr)
    return path


if __name__ == "__main__":
    print(where(*sys.argv[1:3]) or "")
