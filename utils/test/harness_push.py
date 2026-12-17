# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py push: the commits of main put on origin's main by a rebase, never by a merge or a force.

    `harness.py push`  main fetched, rebased onto origin/main, and pushed.

A rebase that stops on the source table utils/maint/who/who.tsv takes the table of origin. Then who_table.sh adds the
rows of the tree to it again, and the rebase goes on. A stop on any other file ends the rebase and leaves main as it
was. Where origin's main moves before the push lands, the command fetches and rebases again, PASSES times at most."""

import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_cli  # noqa: E402

ROOT = findroot.root()
TABLE = "utils/maint/who/who.tsv"
TABLE_WRITE = os.path.join(ROOT, "utils", "maint", "who", "who_table.sh")
TABLE_LOG = os.path.join(ROOT, "build", "who.log")
PASSES = 3


def git(*words, editor=False):
    """A git command run at the top of the tree. Its exit code and its output"""
    env = dict(os.environ, GIT_EDITOR="true") if editor else None
    done = subprocess.run(["git", *words], cwd=ROOT, capture_output=True, text=True, encoding="utf-8",
                          errors="replace", env=env)
    return done.returncode, (done.stdout or "") + (done.stderr or "")


def rebase_open():
    """Whether a rebase stopped and waits"""
    for name in ("rebase-merge", "rebase-apply"):
        _, path = git("rev-parse", "--git-path", name)
        if os.path.isdir(os.path.join(ROOT, path.strip())):
            return True
    return False


def conflicts():
    """The files that the stopped rebase could not join"""
    _, listed = git("diff", "--name-only", "--diff-filter=U")
    return [line for line in listed.splitlines() if line]


def table_joined():
    """The table of origin taken, and the rows of the tree added to it again. The exit code of who_table.sh"""
    git("checkout", "--ours", TABLE)
    os.makedirs(os.path.dirname(TABLE_LOG), exist_ok=True)
    with open(TABLE_LOG, "w", encoding="utf-8") as log:
        code = subprocess.run([harness_cli.bash(), TABLE_WRITE], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT).returncode
    git("add", TABLE)
    return code


def rebased():
    """main rebased onto origin/main, each stop on the source table joined. The exit code. Where it is not 0, the
    command ends the rebase and main is as it was"""
    code, said = git("rebase", "-q", "origin/main")
    while rebase_open():
        stopped = conflicts()
        if TABLE in stopped:
            if table_joined():
                print("push: who_table.sh failed, its output is in %s" % os.path.relpath(TABLE_LOG, ROOT), flush=True)
                git("rebase", "--abort")
                return 1
            stopped.remove(TABLE)
        if stopped:
            print("push: the rebase stops on %s. main is as it was" % ", ".join(stopped), flush=True)
            git("rebase", "--abort")
            return 1
        code, said = git("rebase", "--continue", editor=True)
        if code and not rebase_open():
            break
    if code:
        print("push: the rebase failed:\n%s" % said.rstrip(), flush=True)
    return code


def cmd_push(a):
    """main fetched, rebased onto origin/main and pushed, PASSES times at most"""
    _, branch = git("rev-parse", "--abbrev-ref", "HEAD")
    if branch.strip() != "main":
        print("push: the branch is %s, and the command pushes main alone" % branch.strip(), flush=True)
        return 1
    for attempt in range(1, PASSES + 1):
        code, said = git("fetch", "-q", "--no-recurse-submodules", "origin")
        if code:
            print("push: the fetch failed:\n%s" % said.rstrip(), flush=True)
            return code
        code = rebased()
        if code:
            return code
        code, said = git("push", "-q", "origin", "main")
        if code == 0:
            _, top = git("log", "--oneline", "-1")
            print("push: pushed on pass %d, %s" % (attempt, top.strip()), flush=True)
            return 0
        print("push: pass %d, the push failed:\n%s" % (attempt, said.rstrip()), flush=True)
    print("push: origin's main moved on each of %d passes" % PASSES, flush=True)
    return 1


def register(sub):
    """The push command added to harness.py's subparsers"""
    p = sub.add_parser("push", help="main fetched, rebased onto origin/main with the source table joined, and pushed")
    p.set_defaults(fn=cmd_push)
