# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py mirror: the suites under utils/test, one for each source of src, includes, ui, examples and evidence.

Each suite is at its source's own path.

    harness.py mirror list [--under ui/cli] [--astray]

    harness.py mirror write PATH...

    harness.py mirror write --all [--under ui/cli]

The command `list` gives each folder's sources with a suite and without one. With --astray, it also gives each suite
that is at no source's path. The command `write` writes the suite of each source named where it has none, with its
Unity runner. With --all, it writes the suite of each source that has none.

The suite of the source ui/cli/src/editor/cli_pages.c is utils/test/ui/cli/src/editor/test_cli_pages/test_cli_pages.c,
as the suites of MMgr's test/unit are at the paths of its sources. A suite of ui/gui links the window's archive ahead of the
library (harness_unity.py). A .cu source has a suite in a .cu that nvcc compiles. The
call writes a suite only where none is. A suite that it writes holds one case that Unity ignores and names the source.
Thus the run counts each source that has no case yet, and no ignored case passes for a test.

MMgr and embedded_types have their own suites and scans, and they have no suite here. The test folders of an example
are tests, and they have no suite here either."""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import harness_unity  # noqa: E402

TOPS = ("src", "includes", "ui", "examples", "evidence")
SUITES = os.path.join("utils", "test")
SOURCES = (".c", ".cu", ".cpp")
# the folders that are not sources of the scan, as sonar-project.properties sets them
OUTSIDE = ("includes/mmgr/", "includes/embedded_types/", "ui/test/", "ui/docs/", "build/")
HEAD = ("// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>\n"
        "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational\n")
# the support of the CLI's suites, which sets up MMgr's cells before each case
CLI_SUPPORT = "utils/test/src/ui/cli/unit/support/cli_unity.h"


def outside(path):
    """Whether the source at `path` is no source of the scan. That is a source in a submodule, in a folder that the
    scan leaves out, or in a test folder of an example."""
    parts = path.split("/")
    return path.startswith(OUTSIDE) or (parts[0] == "examples" and "test" in parts[2:-1])


def sources(root, under):
    """Every source that git tracks under the tops, or under the folder `under` alone, sorted."""
    tops = [under] if under else list(TOPS)
    listed = subprocess.run(["git", "ls-files", "--", *tops], capture_output=True, text=True, check=True, cwd=root).stdout
    return sorted(path for path in listed.split("\n") if path.endswith(SOURCES) and not outside(path))


def suite_of(path):
    """The suite of the source at `path`, from the top of the tree. Its folder test_<name> is at the source's place
    under utils/test. In that folder, the suite is test_<name> with the source's suffix."""
    folder, name = os.path.split(path)
    stem, suffix = os.path.splitext(name)
    return "/".join(part for part in (SUITES.replace(os.sep, "/"), folder, "test_" + stem, "test_" + stem + suffix) if part)


def suites(root):
    """Every suite under utils/test: each source test_<name>.<suffix> in a folder test_<name>, from the top of the tree."""
    found = []
    for top, folders, files in os.walk(os.path.join(root, SUITES)):
        folders[:] = sorted(name for name in folders if name not in ("__pycache__", "build"))
        leaf = os.path.basename(top)
        for suffix in SOURCES:
            if leaf.startswith("test_") and (leaf + suffix) in files:
                found.append(os.path.relpath(os.path.join(top, leaf + suffix), root).replace(os.sep, "/"))
    return sorted(found)


def header_of(root, path):
    """The header beside the source at `path` with its name, from the top of the tree, or None where it has none."""
    header = os.path.splitext(path)[0] + (".cuh" if path.endswith(".cu") else ".h")
    if path.endswith(".cu") and not os.path.isfile(os.path.join(root, header)):
        header = os.path.splitext(path)[0] + ".h"
    return header if os.path.isfile(os.path.join(root, header)) else None


def skeleton(root, path):
    """The text of a new suite for the source at `path`: its head, its includes and one case that Unity ignores."""
    name = os.path.basename(suite_of(path))
    stem = os.path.splitext(os.path.basename(path))[0]
    # the window's sources take their cells from the pool of the CLI's, as the CLI's do
    cli = path.startswith(("ui/cli/", "ui/gui/"))
    header = header_of(root, path)
    lines = [HEAD + "// %s: the cases of one source, named below.\n"
             "// Each function of the source gets a case that shows what it does. The source:\n// %s\n" % (name, path)]
    if header:
        lines.append('#include "%s"\n' % header)
    lines.append('#include "%s"\n' % CLI_SUPPORT if cli else '#include "unity.h"\n')
    lines.append("\nvoid setUp(void)\n{\n%s}\n" % ("    cli_unity_begun();\n" if cli else ""))
    lines.append("\nvoid tearDown(void)\n{\n}\n")
    lines.append('\n// the source has no case yet, and the run counts it as ignored\nvoid test_%s_has_no_case_yet(void)\n{\n'
                 '    TEST_IGNORE_MESSAGE("no case yet");\n}\n' % stem)
    return "".join(lines)


def written(root, path, unity):
    """The suite of the source at `path` written where it has none, and its runner generated. Answers the suite's path,
    or None where a suite is there already."""
    suite = suite_of(path)
    target = os.path.join(root, suite)
    if os.path.exists(target):
        return None
    os.makedirs(os.path.dirname(target), exist_ok=True)
    with open(target, "w", encoding="utf-8", newline="\n") as out:
        out.write(skeleton(root, path))
    harness_unity.generate_runner(root, os.path.dirname(target), unity, os.path.splitext(target)[1])
    return suite


def cmd_list(a):
    root = findroot.root()
    every = sources(root, a.under)
    have = set(suites(root))
    by_top = {}
    for path in every:
        top = "/".join(path.split("/")[:2])
        by_top.setdefault(top, [0, 0])[0 if suite_of(path) in have else 1] += 1
    for top in sorted(by_top):
        print("  %-40s %5d with a suite, %5d without" % (top, by_top[top][0], by_top[top][1]))
    mirrored = {suite_of(path) for path in sources(root, None)}
    astray = [suite for suite in sorted(have) if suite not in mirrored]
    print("mirror: %d sources, %d with a suite; %d suites at no source's path" %
          (len(every), sum(count[0] for count in by_top.values()), len(astray)))
    if a.astray:
        for suite in astray:
            print("  " + suite)
    return 0


def cmd_write(a):
    root = findroot.root()
    unity = harness_unity.unity_folder(root)
    every = set(sources(root, None))
    if a.all:
        named = [path for path in sources(root, a.under) if not os.path.exists(os.path.join(root, suite_of(path)))]
    else:
        named = [path.replace("\\", "/") for path in a.paths]
        unknown = [path for path in named if path not in every]
        if unknown:
            print("mirror: no source of the scan at %s" % ", ".join(unknown))
            return 1
    # a suite runs by its folder's name among the suites of its suffix, and the harness refuses two of one name. The call
    # writes no suite whose name another suite of its suffix holds at another place
    def name_of(suite):
        return (os.path.basename(os.path.dirname(suite)), os.path.splitext(suite)[1])

    held = {}
    for suite in suites(root):
        held.setdefault(name_of(suite), suite)
    clashes = []
    for path in named:
        suite = suite_of(path)
        other = held.get(name_of(suite))
        if (other is not None) and (other != suite):
            clashes.append(path)
            print("mirror: %s is the name of %s already; no suite written for %s" % (name_of(suite)[0], other, path))
        else:
            held[name_of(suite)] = suite
    made = [suite for suite in (written(root, path, unity) for path in named if path not in clashes) if suite]
    for suite in made:
        print("  " + suite)
    print("mirror: %d suites written, %d were there already, %d share a name" %
          (len(made), len(named) - len(made) - len(clashes), len(clashes)))
    return 1 if clashes else 0


def register(sub):
    group = sub.add_parser("mirror", help="one suite under utils/test for each source, at the source's own path")
    mirror = group.add_subparsers(dest="cmd", required=True)
    p = mirror.add_parser("list", help="the sources with a suite and without one, by folder")
    p.add_argument("--under", default=None, help="a folder from the top of the tree, such as ui/cli")
    p.add_argument("--astray", action="store_true", help="also print each suite that is at no source's path")
    p.set_defaults(fn=cmd_list)
    p = mirror.add_parser("write", help="the suite of each source named, or of each source with none, written")
    p.add_argument("paths", nargs="*", help="sources from the top of the tree")
    p.add_argument("--all", action="store_true", help="every source with no suite")
    p.add_argument("--under", default=None, help="with --all, a folder from the top of the tree")
    p.set_defaults(fn=cmd_write)
