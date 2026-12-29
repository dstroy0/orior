# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py arith: the Lean theory of includes/base/arith, built, and its model compared with the C bit for bit.

    harness.py arith fetch      the packages of theory/arith fetched, and Mathlib's built files with them.

    harness.py arith prove [NAME ...]  theory/arith built with lake, with no proof open and no axiom of its own. A name
                                       is a module of the theory, built alone with what it imports: `prove RootBound`.

    harness.py arith match      match_values.c and the Lean model on the same inputs, compared line by line.

The theory models a double as its 64 bits and each operation of the C as the rounding of IEEE 754 to the nearest,
ties to even. Each function of arith.c has a Lean definition of the same steps. The match arm compiles
utils/test/includes/base/arith/prove/match_values.c with arith.c at each level of optimization that a program uses.
Each program writes the bits of each answer on a fixed set of inputs. The Lean program ArithMatch writes the bits of
the model on the same inputs. The arm fails on the first line where the two differ."""

import glob
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_script  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
# the repository that has the theory: this one, or the dep that has it
OWNER = next((top for top in [ROOT, *sorted(glob.glob(os.path.join(ROOT, "deps", "*")))]
              if os.path.isdir(os.path.join(top, "theory", "arith"))), ROOT)
THEORY = os.path.join(OWNER, "theory", "arith")
MATCH_SOURCE = os.path.join(OWNER, "utils", "test", "includes", "base", "arith", "prove", "match_values.c")
ARITH_SOURCE = os.path.join(OWNER, "includes", "base", "arith", "arith.c")
OUT = os.path.join(ROOT, "build", "arith")
# the words of a build that change what a double operation gives: the levels of optimization and the vector
# unit. Each row compiles once
MATCH_ROWS = [("o2", ["-O2"]), ("o0", ["-O0"]), ("o2_avx2", ["-O2", "-mavx2"])]
MATCH_FLAGS = ["-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Wconversion", "-Wsign-conversion", "-Werror"]
# a proof that one of these closes is open, and an axiom of the theory's own is an assumption the C does not meet
OPEN_WORDS = re.compile(r"\b(sorry|admit|axiom|native_decide)\b")


def open_proofs():
    """Each line of the theory with a word of OPEN_WORDS outside a comment, as path:line."""
    places = []
    for path in sorted(glob.glob(os.path.join(THEORY, "**", "*.lean"), recursive=True)):
        if os.sep + ".lake" + os.sep in path:
            continue
        with open(path, encoding="utf-8") as handle:
            for number, line in enumerate(handle, start=1):
                code = line.split("--", 1)[0]
                if OPEN_WORDS.search(code):
                    places.append("%s:%d" % (os.path.relpath(path, ROOT).replace("\\", "/"), number))
    return places


def cmd_fetch(a):
    """The packages of theory/arith, fetched at the revisions of its lakefile. Mathlib's built files come with them."""
    # Mathlib's cache of built files stays in the repo's build directory.
    environment = dict(os.environ, MATHLIB_CACHE_DIR=os.path.join(ROOT, "build", "mathlib_cache"))
    updated = subprocess.run(["lake", "update"], cwd=THEORY, env=environment)
    if updated.returncode != 0:
        print("arith fetch: lake update failed")
        return 1
    cached = subprocess.run(["lake", "exe", "cache", "get"], cwd=THEORY, env=environment)
    if cached.returncode != 0:
        print("arith fetch: the cache of Mathlib did not come")
        return 1
    print("arith fetch: the packages are in place")
    return 0


def cmd_prove(a):
    """theory/arith built, or the modules of `a.names` alone, every proof closed, and no axiom of the theory's own."""
    built = subprocess.run(["lake", "build", *(["Arith." + name for name in a.names] or ["Arith"])], cwd=THEORY)
    if built.returncode != 0:
        print(f"arith prove: lake build failed with exit code {built.returncode:#x}")
        return 1
    places = open_proofs()
    for place in places:
        print("arith prove: a proof is open at %s" % place)
    if places:
        return 1
    print("arith prove: every proof is closed")
    return 0


def first_difference(c_lines, lean_lines):
    """The index of the first line where the two outputs differ, or None where they are the same."""
    for index in range(max(len(c_lines), len(lean_lines))):
        left = c_lines[index] if index < len(c_lines) else "<none>"
        right = lean_lines[index] if index < len(lean_lines) else "<none>"
        if left != right:
            return index
    return None


def cmd_match(a):
    """Each row's C program and the Lean program on the same inputs, compared line by line."""
    os.makedirs(OUT, exist_ok=True)
    built = subprocess.run(["lake", "build", "arith_match"], cwd=THEORY)
    if built.returncode != 0:
        print("arith match: the Lean program did not build")
        return 1
    target, suffix, libraries = harness_unity.host_target()
    # the C program writes through the platform's line, and links the platform from the library of the suites
    library = harness_script.suite_library_built(target, dict(os.environ))
    if library is None:
        return 1
    lean_program = os.path.join(THEORY, ".lake", "build", "bin", "arith_match" + suffix)
    lean_run = subprocess.run([lean_program], capture_output=True, text=True, check=False)
    if lean_run.returncode != 0:
        print("arith match: the Lean program failed:\n%s" % lean_run.stderr[-2000:])
        return 1
    lean_lines = lean_run.stdout.splitlines()
    with open(os.path.join(OUT, "match_lean.txt"), "w", encoding="utf-8", newline="\n") as handle:
        handle.write(lean_run.stdout)
    failed = 0
    for name, words in MATCH_ROWS:
        if "-mavx2" in words and not target.startswith("x86_64"):
            continue
        program = os.path.join(OUT, "match_" + name + suffix)
        # arith.c comes ahead of the library at the row's words, and the library's own copy stays out of the link
        command = [os.environ.get("CC", "clang"), "--target=" + target, *MATCH_FLAGS, *words,
                   *harness_unity.compile_words(ROOT), *harness_unity.link_words(ROOT), MATCH_SOURCE, ARITH_SOURCE,
                   library, *libraries, "-o", program]
        compiled = subprocess.run(command, capture_output=True, text=True, check=False)
        if compiled.returncode != 0:
            print("arith match: %s did not compile:\n%s" % (name, (compiled.stdout + compiled.stderr)[-3000:]))
            failed += 1
            continue
        c_run = subprocess.run([program], capture_output=True, text=True, check=False)
        if c_run.returncode != 0:
            print("arith match: %s exited with %d" % (name, c_run.returncode))
            failed += 1
            continue
        with open(os.path.join(OUT, "match_" + name + ".txt"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(c_run.stdout)
        c_lines = c_run.stdout.splitlines()
        index = first_difference(c_lines, lean_lines)
        if index is None:
            print("arith match: %s: %d lines, each the same" % (name, len(c_lines)))
            continue
        failed += 1
        differ = sum(1 for left, right in zip(c_lines, lean_lines) if left != right)
        print("arith match: %s: %d lines differ, the first at line %d" % (name, differ, index + 1))
        print("  C    %s" % (c_lines[index] if index < len(c_lines) else "<none>"))
        print("  Lean %s" % (lean_lines[index] if index < len(lean_lines) else "<none>"))
    return 1 if failed else 0


def register(sub):
    """The arith group's commands added to harness.py's subparsers."""
    group = sub.add_parser("arith", help="the Lean theory of includes/base/arith, built and held to the C")
    arith = group.add_subparsers(dest="command", required=True)
    p = arith.add_parser("fetch", help="the packages of theory/arith fetched, and Mathlib's built files with them")
    p.set_defaults(fn=cmd_fetch)
    p = arith.add_parser("prove", help="theory/arith built with lake, with no proof open and no axiom of its own")
    p.add_argument("names", nargs="*", help="modules of theory/arith/Arith, every one where none is named")
    p.set_defaults(fn=cmd_prove)
    p = arith.add_parser("match", help="match_values.c and the Lean model on the same inputs, compared line by line")
    p.set_defaults(fn=cmd_match)
