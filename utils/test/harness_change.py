# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""The checks of a change, which the source group of harness.py gains.

    `harness.py source cross FILE...`     each file compiled for Linux on x86_64 and aarch64 and for macOS on arm64.
    `harness.py source prose`             the comment check of utils/maint/prose, its findings in the changed files.
    `harness.py source names`             the lines that the change adds, searched for the names that the tree bans.
"""

import hashlib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

ROOT = findroot.root()
DOCS_CHECK = os.path.join(ROOT, "utils", "maint", "prose", "docs_check")
MACOS_SDK = os.path.join(ROOT, "build", "sdk", "MacOSX14.5.sdk")
CROSS_TARGETS = ("x86_64-linux-gnu", "aarch64-linux-gnu", "arm64-apple-macos14")
# The words of the house that a cross compile turns on, and the defines and folders of MMgr that a source reads
CROSS_WORDS = ["-std=c11", "-fsyntax-only", "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Wshorten-64-to-32",
               "-Wdouble-promotion", "-Wfloat-conversion", "-I", "deps/mmgr/include", "-I", "deps/mmgr/src",
               "-I", "deps/embedded_types/include", "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0",
               "-DMMGR_ALIGN_BYTES=32", "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1",
               "-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,1u)part_(WORDMARK_FLIGHT,1u)part_(WORDMARK_WORK,1u)"]
# A warning that the house style gives and keeps: a compound literal names the fields that it sets, and no others
CROSS_HOUSE = "missing field"
# The names that the tree bans, each as its length and the SHA-256 of its lower case. The file holds no name
BANNED_NAMES = ((6, "c857d09db23e6822e3600bc06ad8d58f92ed62bc8efd81c753f77048662cb97d"),
                (9, "c70eca6b0f88f44d81a41311647e50fda1ac454ec04ffd442b0eb4743a993131"))


def cross_folders():
    """The include folders of the tree and of each dep, and the file of the owners where the tree has one"""
    deps = os.path.join(ROOT, "deps")
    tops = ["includes"] + ["deps/%s/includes" % name for name in sorted(os.listdir(deps))]
    words = [word for top in tops if os.path.isdir(os.path.join(ROOT, top)) for word in ("-I", top)]
    owners = "ui/cli/src/cli_owners.h"
    return words + (["-include", owners] if os.path.isfile(os.path.join(ROOT, owners)) else [])


def cmd_cross(a):
    """Each file compiled for syntax alone on each cross target, with every warning of the house. The macOS target
    reads the SDK under build/sdk. Where the SDK is not there, the run leaves that target out and says so"""
    resources = subprocess.run(["clang", "-print-resource-dir"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout.strip()
    folders = cross_folders()
    found = 0
    for target in CROSS_TARGETS:
        if "apple" in target:
            if not os.path.isdir(MACOS_SDK):
                print("cross: %s left out, %s is not there" % (target, os.path.relpath(MACOS_SDK, ROOT)), flush=True)
                continue
            extra = ["-isysroot", MACOS_SDK]
        else:
            extra = ["-nostdinc", "-isystem", os.path.join(resources, "include")]
        for path in a.files:
            done = subprocess.run(["clang", "--target=" + target, *extra, *CROSS_WORDS, *folders, path], cwd=ROOT,
                                  capture_output=True, text=True, encoding="utf-8", errors="replace")
            for line in done.stderr.splitlines():
                if re.search(r"\b(error|warning):", line) and CROSS_HOUSE not in line:
                    print("%s %s" % (target, line), flush=True)
                    found += 1
    print("cross: %d files, %d findings" % (len(a.files), found), flush=True)
    return 1 if found else 0


def changed_files():
    """The files that the change touches, by their paths from the top. They are each file that differs from HEAD, and
    each new file that git does not ignore"""
    listed = subprocess.run(["git", "diff", "--name-only", "HEAD"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    new = subprocess.run(["git", "ls-files", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True,
                         text=True, encoding="utf-8", errors="replace").stdout
    return sorted(set(line for line in (listed + new).splitlines() if line))


def cmd_prose(a):
    """The comment check of utils/maint/prose run over the files that `files` names, or over the tree for the changed
    files. The run prints each finding in those files. A check that stops before its count is a failure"""
    files = a.files or changed_files()
    done = subprocess.run([sys.executable, DOCS_CHECK, *(os.path.join(ROOT, name) for name in a.files)], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if "file(s) checked" not in done.stdout + done.stderr:
        print("prose: the check stopped with exit %d\n%s" % (done.returncode, done.stderr[-2000:]), flush=True)
        return 1
    # a finding names its file and one line of it, and a block that the check leaves out has a range of lines
    ends = re.compile("/(?:" + "|".join(re.escape(name.replace("\\", "/")) for name in files) + r"):\d+: ")
    found = [line for line in (done.stdout + done.stderr).splitlines() if ends.search(line.replace("\\", "/"))]
    for line in found:
        print(line, flush=True)
    print("prose: %d files, %d findings" % (len(files), len(found)), flush=True)
    return 1 if found else 0


def banned_in(text):
    """Whether `text` holds a name that the tree bans, in any case"""
    lowered = text.lower()
    for length, digest in BANNED_NAMES:
        for start in range(0, len(lowered) - length + 1):
            if hashlib.sha256(lowered[start:start + length].encode("utf-8")).hexdigest() == digest:
                return True
    return False


def cmd_names(a):
    """The lines that the change adds, and the paths of its files, searched for the names that the tree bans. A new
    file counts whole"""
    found = 0
    added = subprocess.run(["git", "diff", "HEAD", "--unified=0"], cwd=ROOT, capture_output=True, text=True,
                           encoding="utf-8", errors="replace").stdout
    for line in added.splitlines():
        if line.startswith("+") and not line.startswith("+++") and banned_in(line):
            print("names: %s" % line, flush=True)
            found += 1
    new = subprocess.run(["git", "ls-files", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True,
                         text=True, encoding="utf-8", errors="replace").stdout.splitlines()
    for name in changed_files():
        if banned_in(name):
            print("names: the path %s" % name, flush=True)
            found += 1
    for name in new:
        path = os.path.join(ROOT, name)
        if not os.path.isfile(path):
            continue
        with open(path, encoding="utf-8", errors="replace") as handle:
            for number, line in enumerate(handle, 1):
                if banned_in(line):
                    print("names: %s:%d" % (name, number), flush=True)
                    found += 1
    print("names: %d findings" % found, flush=True)
    return 1 if found else 0


def register_source(source):
    """The checks of a change added to the source group's subparsers"""
    p = source.add_parser("cross", help="each file compiled for syntax alone for Linux on x86_64 and aarch64 and for "
                          "macOS on arm64, every warning of the house on")
    p.add_argument("files", nargs="+", help="C files, from the top of the tree")
    p.set_defaults(fn=cmd_cross)
    p = source.add_parser("prose", help="the comment check of utils/maint/prose, its findings in the changed files")
    p.add_argument("files", nargs="*", help="files from the top of the tree; the changed files where none is named")
    p.set_defaults(fn=cmd_prose)
    p = source.add_parser("names", help="the lines that the change adds, searched for the names that the tree bans")
    p.set_defaults(fn=cmd_names)
