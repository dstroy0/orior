#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The per-file ceilings a count may fall under and never rise above.
#

import os

from .files import SKIP_DIRS
from .repository import REPOSITORY, git_say



# The ratchet of this repository, for a reading that does not name a ratchet file. The file is
# beside the package and not in it. The ceilings are the record of this repository. The checker is
# a tool, and a tool does not carry the numbers of one repository.
DEFAULT_RATCHET = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "prose_ratchet.tsv"
)


RATCHET_HEADER = (
    "# Prose findings per file, the max each file may carry. docs_check --ratchet reads it.\n"
    "# A count may fall and never rise. The hook stops a commit that raises one, and a commit that\n"
    "# lowers one writes the lower number here. Regenerate by hand with --ratchet-write only when a\n"
    "# file moves, since a moved file starts again at zero under its new name.\n"
)


def ratchet_read(path):
    """The per-file ceilings in a ratchet file, or None where the file is absent."""
    if not os.path.isfile(path):
        return None
    ceilings = {}
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            if not line.strip() or line.startswith("#"):
                continue
            name, count = line.rstrip("\n").rsplit("\t", 1)
            ceilings[name] = int(count)
    return ceilings


def ratchet_write(path, ceilings):
    """Write the ceilings in the order of their paths. A file with a ceiling of 0 has no line."""
    with open(path, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(RATCHET_HEADER)
        for name in sorted(ceilings):
            if ceilings[name]:
                handle.write("%s\t%d\n" % (name, ceilings[name]))


def ratchet_slack(ceilings, counts):
    """Each ceiling above the count of its file, the widest gap first.

    A ceiling above the count does not stop a rise up to it. A file with three findings under a
    ceiling of forty can take thirty-seven more and pass. The gap measures how much of the file
    the ratchet does not hold. The fix for a wide gap is a lower entry.

    A row is (slack, ceiling, carries, name). The rows do not include an entry for a file that is
    not in the tree. The fix for that entry is to delete it, and that is a different repair.
    """
    rows = []
    for name in ceilings:
        ceiling = ceilings[name]
        here = counts.get(name, 0)
        if here < ceiling and os.path.exists(os.path.join(REPOSITORY, name)):
            rows.append((ceiling - here, ceiling, here, name))
    rows.sort(reverse=True)
    return rows


def staged_paths():
    """The paths, relative to the repository, that the next commit adds, copies, changes or moves."""
    said = git_say(REPOSITORY, ("diff", "--cached", "--name-only", "--diff-filter=ACMR"))
    return set(one.strip() for one in (said or "").splitlines() if one.strip())


def staged_under(roots):
    """The absolute path of every staged file that sits under one of the given roots.

    A pre-commit hook holds what the commit carries. Thus the read takes the staged files and not
    the whole tree. A staged file outside each root has no ceiling here, and this gate does not
    hold it. The list does not include it. A root is a folder or one file, and the test answers both.

    The list also does not include a staged file under a folder that the walk skips. A move of a
    fixture stages it, and the gate holds the commit to what the walk reads.
    """
    here = []
    bounds = [os.path.abspath(root) for root in roots]
    for name in staged_paths():
        if any(part in SKIP_DIRS for part in name.split("/")[:-1]):
            continue
        path = os.path.abspath(os.path.join(REPOSITORY, name))
        for root in bounds:
            if path == root or path.startswith(root + os.sep):
                here.append(path)
                break
    return here
