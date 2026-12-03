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

imp is the plain build of the tree for this machine. Where the tree has none yet, the lookup builds it first. Where imp finds none, `where` prints how to give the folder, and returns None. With `quiet`, it
prints nothing.
"""

import os
import platform
import shutil
import subprocess
import sys
import threading
import time

from utils.tools import findroot


# one build of imp at a time, for the suites that look up tools from threads of their own
BUILT = threading.Lock()


def host_named():
    """(target, program suffix, imp's name) of this machine, as ui/cli/build.sh names them."""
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
    return host, suffix, name


def bootstrap_bash():
    """The bash that builds imp before imp is there to find one. On Windows it is Git's, which Git keeps in its own
    folder beside the git on the PATH, since the bash of System32 opens WSL. Elsewhere it is the bash on the PATH."""
    if os.name != "nt":
        return "bash"
    git = shutil.which("git")
    if git is not None:
        home = os.path.dirname(os.path.dirname(os.path.realpath(git)))
        for inside in (("bin", "bash.exe"), ("usr", "bin", "bash.exe")):
            path = os.path.join(home, *inside)
            if os.path.isfile(path):
                return path
    raise SystemExit("Git's bash was not found beside the git on the PATH, and imp is not built to find one")


def built():
    """The plain build's imp of this tree for this machine, or None where the tree has none. The lookup takes no imp
    of a coverage or a sanitizer build. Such a build can be older than the tree, and its imp can lack a word that the
    lookup asks."""
    host, suffix, name = host_named()
    plain = findroot.at("build", "cli", host, name + suffix)
    return plain if os.path.isfile(plain) else None


def imp():
    """The imp of this tree for this machine, built by ui/cli/build.sh where the tree has none yet. Its output goes to
    stderr, which leaves stdout to the path a caller reads."""
    with BUILT:
        found = built()
        if found is None:
            # Processes that start together share one build. The first to make the folder holds the lock, which
            # ui/cli/toolchain_where.sh makes the same way. A process that waited finds the imp that the first built
            lock = findroot.at("build", "cli", "imp_building")
            os.makedirs(os.path.dirname(lock), exist_ok=True)
            while True:
                try:
                    os.mkdir(lock)
                    break
                except FileExistsError:
                    time.sleep(1)
            try:
                if built() is None:
                    subprocess.run([bootstrap_bash(), "ui/cli/build.sh"], cwd=findroot.root(), stdin=subprocess.DEVNULL,
                                   stdout=sys.stderr, check=False)
            finally:
                os.rmdir(lock)
            found = built()
    if found is None:
        raise SystemExit("ui/cli/build.sh built no imp for this machine")
    return found


def where(tool, program=None, quiet=False):
    """The path of `tool`'s program, or of `program` beside it, as imp finds it, else None."""
    words = [imp(), "file", "toolchains", "where", tool] + ([program] if program else [])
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
