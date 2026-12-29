#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
#
# Compute the digests under a priority anchor. Keyless, and safe to run with nobody there.
#
#   Usage:  python utils/maint/signing/build_manifest.py [--root DIR] [--also DIR] [--out FILE]
#
# WHY THIS EXISTS
#
# Section 3 of docs/provenance.md argues for a priority anchor. A commit timestamp is no evidence of
# date: section 3 rules it out by name. The own clock of the committer writes a commit date, exactly as
# it writes the date field of a signature.
#
# THE PROPERTY THAT MAKES THIS SAFE WHILE THE WORK STAYS WITHHELD
#
# An anchor goes over a DIGEST. A digest discloses nothing: it is the same size for a sentence or a
# corpus, nobody can invert it, and it names no file. Thus an anchor over the withheld material can go
# in today, with the material out at any later time. The anchor still proves that the bytes existed on
# its day.
#
# That resolves the tension that would otherwise stall this. To hold the research back and to fix
# priority over it are not in conflict. A wait for publication before the anchor is the expensive
# mistake. Each day with no anchor is a day for a rival claim to come first.
#
# Keep manifest.tsv itself private while the work stays withheld. Its publication later converts the
# anchor from "these bytes existed" into "these bytes, and here they are".
#
# WHAT IS KEYLESS AND WHAT IS NOT
#
# All of it here. The digests, the queue, and the check that each listed file is present and unchanged
# need no secret. They run on any machine at any time. The signature is one command over one small
# file, run by the holder of the key, and it is in sign.ps1 for him.

import hashlib
import os
import subprocess
import sys

# Directories with nothing that needs a date. Build output comes from other files.
#
# This is the failure mode that an audit of the skip list has to look FOR. A file skipped in error
# stays undated forever, and nothing downstream ever reports it. The manifest cannot miss what it
# never looked at. An over-broad skip is silent in exactly the direction that costs the claim.
SKIP = {"build", "__pycache__", "node_modules", "logs", "obj", "bin"}

# A directory whose name opens with a dot holds a tool's own state: version control, an editor's
# settings, a linter's cache. The walk skips each, except these, which hold authored files. It prints
# each skip, and thus a wrong skip is never silent.
RETAINED_DOT = {".github", ".githooks", ".cargo"}

# Artifacts that a build makes again, and that nobody writes. A digest over one of these dates a
# build and not the work. It changes on each run, and the manifest would churn for no gain.
SKIP_SUFFIX = (
    ".exe", ".o", ".obj", ".pdb", ".ilk", ".exp", ".lib", ".pyc",
    ".log", ".err", ".wav", ".ptx", ".pid",
)


def digest_of(path):
    """SHA-256 of one file, read in chunks, and thus a large artifact need not fit in memory."""
    accumulator = hashlib.sha256()
    with open(path, "rb") as handle:
        while True:
            block = handle.read(1 << 20)
            if not block:
                break
            accumulator.update(block)
    return accumulator.hexdigest()


def tracked_under(root):
    """The path of each file that git tracks under the root, with the files of each dep.

    The manifest is a public file, and it names paths. A file that git does not track is the state of
    one machine, and its name must not go into the manifest. Returns None where git gives no list.
    """
    try:
        done = subprocess.run(["git", "ls-files", "-z", "--recurse-submodules"], cwd=root,
                              capture_output=True, check=False)
    except OSError:
        return None
    if done.returncode != 0:
        return None
    return {one for one in done.stdout.decode("utf-8", "surrogateescape").split("\0") if one}


def walk(root, label, exclude=(), passed_over=None, untracked=None):
    """Each authored file under one root, as (label, relative path, size, digest).

    The value `exclude` holds the absolute paths to leave out. The manifest and its signature belong
    there: a manifest cannot contain its own digest. A list of itself makes it report CHANGED on each
    run forever. That type of defect trains a reader to ignore the one line that the check exists for.

    The value `passed_over`, where the caller gives it, takes the path of each skipped dot-directory.
    The value `untracked`, where the caller gives it, takes the path of each file that git does not track.
    """
    rows = []
    tracked = tracked_under(root)
    excluded = {os.path.normcase(os.path.abspath(p)) for p in exclude}
    for dirpath, dirnames, filenames in os.walk(root):
        retained = []
        for one in dirnames:
            if one in SKIP:
                continue
            if one.startswith(".") and one not in RETAINED_DOT:
                if passed_over is not None:
                    passed_over.append(os.path.relpath(os.path.join(dirpath, one), root).replace("\\", "/"))
                continue
            retained.append(one)
        dirnames[:] = retained
        for name in sorted(filenames):
            if name.endswith(SKIP_SUFFIX):
                continue
            full = os.path.join(dirpath, name)
            if os.path.normcase(os.path.abspath(full)) in excluded:
                continue
            relative = os.path.relpath(full, root).replace("\\", "/")
            if tracked is not None and relative not in tracked:
                if untracked is not None:
                    untracked.append(relative)
                continue
            # A directory lists a broken symlink, and nothing can read it. Record it as broken, and
            # do not stop.
            if not os.path.isfile(full):
                rows.append((label, os.path.relpath(full, root).replace("\\", "/"), -1, "UNREADABLE"))
                continue
            try:
                rows.append((label, os.path.relpath(full, root).replace("\\", "/"),
                             os.path.getsize(full), digest_of(full)))
            except OSError as error:
                rows.append((label, os.path.relpath(full, root).replace("\\", "/"), -1,
                             "UNREADABLE: %s" % error))
    return rows


def label_for(root):
    """The name of a tree in the manifest, FROM ITS CONFIG AND NOT FROM ITS DIRECTORY NAME.

    A name from the filesystem is not the name of the project. It is where somebody put it. With a
    read from repotools.toml, the manifest carries the project's own name for itself, and a directory
    renamed tomorrow changes nothing in the record.

    Falls back to the basename when there is no config. A tree with no repotools.toml is still worth a
    date, and an absent name is no reason for an error in place of a build.
    """
    config = os.path.join(root, "repotools.toml")
    if os.path.isfile(config):
        with open(config, "r", encoding="utf-8", errors="replace") as handle:
            for line in handle:
                stripped = line.strip()
                if stripped.startswith("name") and "=" in stripped:
                    value = stripped.split("=", 1)[1].strip().strip('"').strip("'")
                    if value:
                        return value
    return os.path.basename(root)


def main(argv):
    root = os.path.abspath(argv[argv.index("--root") + 1]) if "--root" in argv else os.path.abspath(".")
    also = os.path.abspath(argv[argv.index("--also") + 1]) if "--also" in argv else None
    out = argv[argv.index("--out") + 1] if "--out" in argv else os.path.join("utils", "maint", "signing", "manifest.tsv")

    # The manifest, its signature and BOTH proofs carry the claim, and are not part of what it
    # covers. Two anchors go in, one over the manifest and one over the signature. A proof inside the
    # own coverage of the manifest makes verify report CHANGED on it on each run.
    itself = (out, out + ".ots", out + ".asc", out + ".asc.ots")

    passed_over = []
    untracked = []
    rows = walk(root, label_for(root), exclude=itself, passed_over=passed_over, untracked=untracked)
    if also:
        rows += walk(also, label_for(also), exclude=itself, passed_over=passed_over, untracked=untracked)

    unreadable = [r for r in rows if r[3].startswith("UNREADABLE")]
    total = sum(r[2] for r in rows if r[2] >= 0)

    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("# MANIFEST. One row per authored file: which tree, path, bytes, SHA-256.\n")
        handle.write("#\n")
        handle.write("# SIGN THIS FILE INSTEAD OF THE CORPUS. One signature over a list of digests covers\n")
        handle.write("# every byte the list names, and it stays one deliberate act by a person.\n")
        handle.write("# Signing every file separately multiplies attestations without adding\n")
        handle.write("# information, and turns a human attestation into a build step.\n")
        handle.write("#\n")
        handle.write("# Then anchor the signature: `ots stamp manifest.tsv.asc`. The signature says\n")
        handle.write("# who and the anchor says when, and neither answers the other's question.\n")
        handle.write("#\n")
        handle.write("# RETAIN THIS FILE PRIVATE WHILE THE WORK IS WITHHELD. The anchor is over a digest and\n")
        handle.write("# discloses nothing; this file names paths and therefore does.\n")
        handle.write("#\n")
        handle.write("# tree\tpath\tbytes\tsha256\n")
        for label, path, size, sha in sorted(rows):
            handle.write("%s\t%s\t%d\t%s\n" % (label, path, size, sha))

    print("  %d files, %.1f MB" % (len(rows), total / 1048576.0))
    print("  written to %s" % out)
    print("  %d dot-directories passed over as a tool's own state:" % len(passed_over))
    for one in sorted(passed_over):
        print("      %s" % one)
    print("  %d files passed over, which git does not track" % len(untracked))
    if unreadable:
        print("  %d UNREADABLE, listed in the manifest so they cannot pass silently:" % len(unreadable))
        for label, path, _, why in unreadable:
            print("      %s/%s  %s" % (label, path, why))
    print("")
    print("  Next, and only the first needs the key:")
    print("      gpg --detach-sign --armor --local-user E603975E472D00FE %s" % out)
    print("      ots stamp %s.asc" % out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
