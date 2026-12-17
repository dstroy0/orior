#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The files that the check reads, the files that it walks past, and how it walks a tree.
#

import os

from .verbatim import verbatim_root


# Prose lives in pages, in comments, in the research papers and in the build, and the same voice writes all
# four.
#
# The extension .tex belongs here: the research papers are the longest continuous prose in
# the tree, and the only part for a read straight through. Without the extension, nothing
# reads them.
#
# BUILD FILES BELONG HERE FOR THE SAME REASON. A comment in a CMakeLists.txt makes the same claim as a
# comment in a header, in the same voice, to the same reader. An extension that this tuple cannot
# open reports "0 file(s) checked" and exits 2, which reads like a pass.
#
# AN EXTENSION AND A PATTERN HIDE A SITE TWICE, and that is the trap to watch for. The extension list
# hides once a form that the locale stage already names. The extension list AND a narrow pattern hide
# twice a form that no pattern reaches. The extension alone makes the first type fire, which reads as
# coverage, and leaves the second type invisible further down the same file. Both halves are
# necessary to see either, and thus they are one pass.
BUILD_SUFFIXES = (".sh", ".ps1", ".cmake", ".yml", ".yaml")

# A name, and not only a suffix. A build file is as likely to have a name as an extension, and an extension
# list cannot express `CMakeLists.txt`.
BUILD_NAMES = ("CMakeLists.txt", "Makefile", "GNUmakefile", "Dockerfile")

# A git hook has no extension at all, and no extension list can ever select it. A sweep by
# extension drops a hook and takes the gate with it. The tree keeps its own hooks in .githooks/, and
# each one of them is a shell script full of comments.
HOOK_NAMES = (
    "pre-commit",
    "commit-msg",
    "prepare-commit-msg",
    "pre-push",
    "pre-rebase",
    "post-merge",
    "post-checkout",
)

# The C family as this tree writes it. A list of .c and .h alone names the two extensions that the
# tree barely uses, and omits the two that it uses most. Against 3 .c and 9 .h there are 205 .cu and
# 3 .cpp, and each one of them carries argued note blocks in the same voice as a header. The function
# prose_only needs no more for them. It falls through to the C comment branch for any extension
# that it does not name, and that branch is already right for CUDA.
#
# The extension .html is here for the same reason. The view templates carry
# their argument in the `//` and `/* */` comments of their script blocks. The check does NOT read a
# `<!-- -->` comment, and this tree writes none. Nor does it read the visible text of a page, which
# needs a tag stripper.
SOURCE_SUFFIXES = (".c", ".h", ".cpp", ".cu", ".html")

CHECKED = (".md", ".py", ".tex") + SOURCE_SUFFIXES + BUILD_SUFFIXES


def build_file(path):
    """Whether this path is a build file, by extension or by its name.

    One question, and not two. A caller cannot answer half of it. The script submission_check.py
    imports CHECKED, and would otherwise select a .cmake and hand it to the C extractor.
    """
    name = os.path.basename(path)
    return name in BUILD_NAMES or name in HOOK_NAMES or path.endswith(BUILD_SUFFIXES)


# The other files of the tree that carry comments of this project. They are not in CHECKED, because
# submission_check.py and prose_distance.py read CHECKED as their own list. Each group names the
# reader that prose_only gives it.
#
# The `#` reader of the build files reads the config files and the R scripts.
HASH_SUFFIXES = (".toml", ".cfg", ".R", ".properties", ".service", ".socket", ".cff")
HASH_NAMES = (".gitignore", ".gitattributes", ".gitmodules", ".clang-format", ".clangd")
# The C reader reads JavaScript, CSS, OpenQASM, Java and the resource script of the window, which
# write `//` and `/* */` comments. CSS writes only the second form.
C_STYLE_SUFFIXES = (".js", ".css", ".qasm", ".java", ".rc")
# Lean and VHDL write a `--` comment, and Lean also writes nested `/- -/` blocks. MATLAB writes `%`
# and `%{ %}` blocks. A module definition file writes `;`. Each form has a reader of its own.
DASH_SUFFIXES = (".lean", ".vhd")
MATLAB_SUFFIXES = (".m",)
SEMICOLON_SUFFIXES = (".def",)
# The tables, the word lists and the text record formats of the project are data. The reader takes
# only a line that starts with `#`, which is a comment in each of them. A cell of data and the text of
# a license are never prose of this project. The signed and the binary records (.ksg, .kqr) are not
# text, and the walk does not read them.
HEADER_SUFFIXES = (".tsv", ".txt", ".krs", ".ksc", ".kdm", ".khw", ".klm", ".klq", ".gsm", ".krf")
COMMENTED = (
    HASH_SUFFIXES + C_STYLE_SUFFIXES + DASH_SUFFIXES + MATLAB_SUFFIXES + SEMICOLON_SUFFIXES + HEADER_SUFFIXES
)


def hash_file(path):
    """Whether this path is a config file or an R script that the `#` reader takes."""
    return os.path.basename(path) in HASH_NAMES or path.endswith(HASH_SUFFIXES)


def checked_file(path):
    """Whether this tool reads this path at all."""
    return path.endswith(CHECKED) or build_file(path) or hash_file(path) or path.endswith(COMMENTED)

# Fetched or generated, and none of it authored here. The folder target is where cargo writes for ui.
# The folder fixtures holds the positive control for machine_distance.py, in the register under
# detection by design. A repair of it deletes the only sample of the thing.
#
# A directory with its own `.git` is the root of another checkout. That is a linked worktree, a full
# copy of this tree, or a repository nested in it. The check reads neither. A repository with N
# linked worktrees inside it would report each finding N+1 times, at a ratio set by the count of
# worktrees. The copies would bury the real site of each finding among them.

SKIP_DIRS = (
    ".git",
    "build",
    "site",
    "deps",
    "__pycache__",
    ".vscode",
    "fixtures",
    "target",
)


def retained_dirs(here, dirs):
    """The directories under `here` a walk goes into: none in SKIP_DIRS and none that is another checkout."""
    return [
        one for one in dirs if one not in SKIP_DIRS and not os.path.exists(os.path.join(here, one, ".git"))
    ]


# The gate checks the markdown and skips the chapters built from it. A verbatim text takes its
# exemptions (a quoted span, a quiet block, a .verbatim marker) from the .md, and the conversion
# loses them. Thus the same quote passes in the .md and fails in its chapter. The cost of the rule is
# that this check does not catch markdown that the converter leaves in a chapter.
#
# The chapters carry no comment line that marks them as generated, and the theory research papers
# hold no TeX comments. The script theory_tex.py manages each research paper with a README.md under workbooks/ or
# thought_experiments/. Each file in the chapters/ of such a paper is its output.
def generated_chapter(path):
    """Whether theory_tex.py wrote a .tex from a markdown source."""
    if not path.endswith(".tex"):
        return False
    chapters = os.path.dirname(os.path.abspath(path))
    research_paper = os.path.dirname(chapters)
    return (
        os.path.basename(chapters) == "chapters"
        and os.path.basename(os.path.dirname(research_paper)) in ("workbooks", "thought_experiments")
        and os.path.isfile(os.path.join(research_paper, "README.md"))
    )


# What a built page carries where its template carries a placeholder. A builder replaces the marker
# with the data. Thus a tool wrote a page that holds the assignment and not the marker.
BUILT_PAGE = "var DATA = {"
PAGE_MARKER = "_DATA*/null"

# How far into a page to look. The assignment sits near the top of the script. A built page runs
# to hundreds of kilobytes, almost all of it one line of data.
PAGE_HEAD = 400000


def generated_page(path):
    """Whether a builder wrote an .html file, and not a person.

    The prose of a built page is the prose of its template. A report of both counts one defect twice
    and points the writer at the copy, which the next build overwrites. The template is the file to fix.
    """
    if not path.endswith(".html"):
        return False
    try:
        with open(path, encoding="utf-8", errors="replace") as handle:
            head = handle.read(PAGE_HEAD)
    except OSError:
        return False
    return BUILT_PAGE in head and PAGE_MARKER not in head


def walk_markdown(roots, ledger=None):
    """Each prose file under the given roots, with a file argument as itself.

    The source files are in because a comment makes the same claims as a page, in the same voice, to
    the same reader. A check of the pages alone leaves the register unchecked everywhere that people
    actually write it.

    The walk skips directories that hold fetched or generated material. A published page under `site`
    is a copy of one that this check already reads. A report of it twice trains a reader to skip the
    output.

    The selection goes through checked_file, which answers for a named file as well as an extension. A
    git hook has no extension, and a CMakeLists.txt is a name. An endswith test on extensions alone
    sees neither.

    The walk declines a file with text from a third party, and names it in the ledger. It is the only
    exclusion in this file that stops the read and does not shape it. A finding inside the document of
    somebody else is a finding against its author. A reader of this report has nothing to decide
    about it.
    """
    found = []
    for root in roots:
        if os.path.isfile(root):
            if checked_file(root):
                found.append(root)
            continue
        for here, dirs, names in os.walk(root):
            dirs[:] = retained_dirs(here, dirs)
            found.extend(
                os.path.join(here, name)
                for name in names
                if checked_file(os.path.join(here, name))
            )
    # The walk reads this package and its tests as it reads every other file. Their comments are
    # prose of the project, and a check that skips its own comments cannot hold them. The ratchet
    # holds the banned phrases in them, as it holds the findings of every other file.
    retained = []
    for one in found:
        held = verbatim_root(one)
        if held:
            if ledger is not None:
                ledger.note("verbatim third-party", held[1], one.replace("\\", "/"))
            continue
        if generated_chapter(one):
            if ledger is not None:
                ledger.note(
                    "generated chapter",
                    "written by theory_tex.py from a markdown file, and the markdown is checked",
                    one.replace("\\", "/"),
                )
            continue
        if generated_page(one):
            if ledger is not None:
                ledger.note(
                    "generated page",
                    "written by a builder from a template, and the template is checked",
                    one.replace("\\", "/"),
                )
            continue
        retained.append(one)
    return retained
