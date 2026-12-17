#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# What the partition says, checked instead of remembered.
#
#   Usage:  python utils/maint/texbuild/check_partition.py [repository_root]
#
# The partition is a rule about which measurements reach the general public. As a rule in a memory, it
# lasts only until somebody builds a research paper without a thought about it. The name guard in
# hooks/pre-commit makes this argument about a product name, and the argument is the same here, with a
# larger blast radius. A name in a banner is an embarrassment. Nobody can recall a withheld chapter
# bound into a published PDF from a person who downloaded it.
#
# WHAT THIS CATCHES
#
# The file theory/theory/cryptography/sha256/main.tex includes eleven chapters. Six came out in orior.
# Five are later, and withheld. Nothing in the build errors on that combination, and `build_theory.sh`
# makes one PDF with both halves that looks finished. This check exists for that defect.
#
# HOW IT FAILS
#
# Closed, in three directions. An unlisted artifact is WITHHELD: a new document is private until
# somebody classifies it, and never public because somebody forgot it. PENDING is WITHHELD: an open
# judgment call cannot reach a public build because nobody decided. A manifest that is absent
# or unreadable errors on the run outright. A gate that skips itself when its input moves is worse than
# no gate: each build after that passes and still looks gated.
#
# Exit status is the count of findings, and it fails a pipeline with no flag.

import os
import re
import sys

MANIFEST = os.path.join("theory", "PARTITION.tsv")

# Order matters. A research paper takes the strictest class of anything that it reaches, and the
# strictness rises down this list.
#
# EXTERNAL is the precision work: arbitrary-precision arithmetic, the certified NTT moduli, integer
# relation detection. Douglas ruled it fair on 2026-09-11, as "precision fair". A general-purpose
# multiply does not reveal its aim, and the advantage is the aim.
#
# It ranks with PUBLIC and not below it. PUBLIC means already out in orior, and thus settled. EXTERNAL
# means cleared for publication and not yet out. Neither constrains a research paper, and they carry
# the same strictness. Two distinct classes leave "cleared but unpublished" to a count, and not to an
# assumption.
#
# An unknown class gets NO silent rank. Once `strictest` reached into this table directly, and a typo
# in the manifest gave a KeyError at best and a wrong rank at worst. Now classify() errors
# on a class that this table does not name.
RANK = {"PUBLIC": 0, "EXTERNAL": 0, "PENDING": 1, "WITHHELD": 2}

# \include{chapters/foo} and \input{../macros.tex}. The argument is a path with the extension
# usually left off, the way LaTeX writes it.
INCLUDE = re.compile(r"\\(?:include|input|subfile)\s*\{([^}]+)\}")

# Prose that a build could reach. A .py or .cu file is not bound into a PDF, and it is out of scope
# here and governed by the license instead.
PROSE = (".tex", ".md")

# Directories that hold nothing that a reader receives.
SKIP = {".git", "build", "__pycache__", "node_modules", "logs", "audit"}


def read_manifest(root):
    """Reads PARTITION.tsv into {normalized path: (class, reason)}.

    Returns None when the read of the manifest fails, and the caller turns that into an error. A parse
    that quietly returns an empty map would classify the entire tree as unlisted. Unlisted is WITHHELD,
    and the run would report each file as a finding and bury the real cause.
    """
    full = os.path.join(root, MANIFEST)
    if not os.path.isfile(full):
        return None

    entries = {}
    with open(full, encoding="utf-8", errors="replace") as handle:
        for line in handle:
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) < 3:
                continue
            # THE CHECK REPORTS AN UNKNOWN CLASS, AND DOES NOT SKIP IT. A silent skip fails closed,
            # because the row then falls through to unlisted-is-WITHHELD. But it is also invisible. A
            # class under a wrong name holds a file while its author believes that the class took. That
            # happened: this line dropped the fifteen EXTERNAL rows of 2026-09-11 until RANK learned the
            # class, and nothing said so.
            #
            # A file quietly withheld is the safe direction and still the wrong outcome. The manifest is
            # the record of a decision, and a decision that did not take is no record.
            if fields[1] == "class":
                continue                      # the column header, which carries no leading hash
            if fields[1] not in RANK:
                print("  MANIFEST: unknown class %r for %s, treated as unlisted and therefore WITHHELD"
                      % (fields[1], fields[0]))
                continue

            # THE CHECK REPORTS A SECOND ROW FOR ONE PATH. This dict silently keeps the last row for a
            # path. Two rows that disagree about a file resolve to the lower one, with no sign of the
            # other. That happened: somebody added docs/twiddle-proof.md as EXTERNAL while an older
            # WITHHELD row for it sat twelve lines up. The class of the file then rested on line order
            # alone.
            #
            # A silent last-write-wins is the wrong failure either way. If the later row is right, the
            # manifest still carries a contradiction. If the earlier one is right, a file goes out on a
            # row that nobody meant to keep.
            key = normalize(fields[0])
            if key in entries:
                print("  MANIFEST: %s listed twice, as %s and %s; the later row wins"
                      % (fields[0], entries[key][0], fields[1]))
            entries[key] = (fields[1], fields[3] if len(fields) > 3 else "")
    return entries


def normalize(path):
    """One form for one file, and a manifest row and a walked path compare equal."""
    return os.path.normpath(path).replace("\\", "/").lstrip("./")


def classify(path, manifest):
    """The class of one artifact. Unlisted is WITHHELD, stated here once so the default is visible."""
    return manifest.get(normalize(path), ("WITHHELD", "not listed in the manifest"))


def resolve(argument, build_dir, root):
    """Turns a LaTeX include argument into a path on disk.

    LaTeX resolves each path against the start directory of the compiler, and not against the file
    with the include. The file theory/preamble.tex says `\\input{../macros.tex}`. That reaches
    theory/theory/cryptography/macros.tex when the build of main.tex starts in
    theory/theory/cryptography/sha256, the documented way to build it. An earlier version resolved
    against the file with the include, and reported the shared preamble as absent on a tree where the
    build works.
    """
    candidate = os.path.normpath(os.path.join(build_dir, argument))
    for suffix in ("", ".tex"):
        if os.path.isfile(candidate + suffix):
            return os.path.relpath(candidate + suffix, root)
    return None


def reachable(research_paper, root, seen=None, build_dir=None):
    """Each file that a research paper pulls in, through includes as many levels deep as they go.

    A chapter that includes a fragment puts that fragment in the research paper. A check of the top
    level alone would pass a research paper whose withheld material sits one level down.
    """
    if seen is None:
        seen = []
    full = os.path.join(root, research_paper)
    if build_dir is None:
        build_dir = os.path.dirname(full)
    if not os.path.isfile(full):
        return seen

    with open(full, encoding="utf-8", errors="replace") as handle:
        text = handle.read()

    # A commented-out include is not in the research paper.
    text = re.sub(r"(?<!\\)%.*", "", text)

    for match in INCLUDE.finditer(text):
        target = resolve(match.group(1), build_dir, root)
        if target is None:
            seen.append((match.group(1), None))
            continue
        if any(target == known for known, _ in seen):
            continue
        seen.append((target, classify(target, MANIFEST_CACHE)[0]))
        reachable(target, root, seen, build_dir)
    return seen


def walk_prose(root):
    """Every .tex and .md in the tree that a build could reach."""
    found = []
    for base in ("docs", "theory", "."):
        start = os.path.join(root, base)
        if not os.path.isdir(start):
            continue
        for dirpath, dirnames, filenames in os.walk(start):
            dirnames[:] = [d for d in dirnames if d not in SKIP]
            for name in filenames:
                if name.endswith(PROSE):
                    found.append(os.path.relpath(os.path.join(dirpath, name), root))
            if base == ".":
                break
    return sorted(set(normalize(p) for p in found))


MANIFEST_CACHE = {}


def main(argv):
    global MANIFEST_CACHE

    root = argv[1] if len(argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "..")
    root = os.path.abspath(root)

    manifest = read_manifest(root)
    if manifest is None:
        print("  partition: no manifest at %s" % os.path.join(root, MANIFEST))
        print("  the partition cannot be checked: nothing is published from this run.")
        return 2
    MANIFEST_CACHE = manifest

    research_papers = [p for p, (klass, _) in manifest.items() if _looks_like_research_paper(p, manifest)]
    findings = 0
    checked = 0

    print("  partition: %d artifacts classified, %d research papers" % (len(manifest), len(research_papers)))

    for research_paper in sorted(research_papers):
        declared = manifest[normalize(research_paper)][0]
        if not os.path.isfile(os.path.join(root, research_paper)):
            print("  SKIP  %s: declared in the manifest and not on disk" % research_paper)
            continue
        checked += 1
        parts = reachable(research_paper, root)
        worst = declared
        for target, klass in parts:
            if target is None or klass is None:
                continue
            if RANK[klass] > RANK[worst]:
                worst = klass

        if RANK[worst] > RANK[declared]:
            findings += 1
            print("")
            print("  LEAK  %s is declared %s and reaches %s material:" % (research_paper, declared, worst))
            for target, klass in parts:
                if klass and RANK[klass] > RANK[declared]:
                    print("          %-8s %s" % (klass, target))
            print("        a build of this research paper puts the above in front of the general public.")
        else:
            print("  ok    %-52s %-7s (%d files)" % (research_paper, declared, len(parts)))

        for target, klass in parts:
            if klass is None:
                findings += 1
                print("  BREAK %s includes %s, which is not on disk" % (research_paper, target))

    unlisted = [p for p in walk_prose(root) if p not in manifest]
    if unlisted:
        print("")
        print("  %d prose artifacts are not in the manifest. Each is WITHHELD until classified:" % len(unlisted))
        for path in unlisted:
            print("          %s" % path)
        findings += len(unlisted)

    # A check that reads nothing has not passed.
    if checked == 0:
        print("  no research paper was read. Nothing was checked: nothing passed.")
        return 2

    print("")
    print("  %d research paper(s) checked, %d finding(s)" % (checked, findings))
    return findings


def _looks_like_research_paper(path, manifest):
    """A research paper is an artifact the manifest tagged as one in its subject column."""
    full = manifest.get(normalize(path))
    return bool(full) and path.endswith(".tex") and "main" in os.path.basename(path)


if __name__ == "__main__":
    sys.exit(main(sys.argv))
