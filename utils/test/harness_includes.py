# Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Each include that a C file does not need, found by the compiler.

    harness.py source includes FILE... [--trim]

Each FILE compiles with the flags that build/compile_commands.json gives it, and a new file takes the flags of a file
of its folder. The command lists the errors, a call of an undeclared function and a variable that nothing uses among
them. With --trim, each include that the file compiles without goes out of the file.

Three kinds of include stay. The header of the file itself stays, and so does a header that declares a function that
the file defines. In a file that asks for the system it compiles on, every include stays, as the compiler here sees one
system alone.
"""

import json
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
COMMANDS = os.path.join(ROOT, "build", "compile_commands.json")
WORKERS = 8
INCLUDE = re.compile(r'^#include "([^"]+)"\n', re.M)
DEFINED = re.compile(r"^(?!static\b|EMBED_INLINE\b)[A-Za-z][^\n;={}]*?\b(\w+)\([^;{}]*?\)\n\{", re.M)
DECLARED = re.compile(r"^[A-Za-z][^\n;={}#]*?\b(\w+)\([^;{}]*?\);", re.M)
SYSTEMS = re.compile(r"\b(?:_WIN32|__linux__|__APPLE__)\b")


def place(path):
    return os.path.abspath(os.path.join(ROOT, path)).replace("\\", "/").lower()


def entries_read():
    with open(COMMANDS, encoding="utf-8") as handle:
        return {place(os.path.join(one.get("directory", ROOT), one["file"])): one for one in json.load(handle)}


def flags_of(path, entries):
    """The flags of `path`, each path among them absolute, or None where no file of its folder has flags."""
    full = place(path)
    entry = entries.get(full)
    if entry is None:
        beside = os.path.dirname(full) + "/"
        entry = next((one for name, one in entries.items() if name.startswith(beside)), None)
    if entry is None:
        return None
    base = entry.get("directory", ROOT)
    kept, last = [], ""
    for one in entry["arguments"][1:]:
        if one == "-c" or (one.lower().endswith(".c") and last not in ("-include", "-I")):
            last = one
            continue
        if one.startswith("-I") and len(one) > 2 and not os.path.isabs(one[2:]):
            one = "-I" + os.path.join(base, one[2:])
        elif last in ("-I", "-include", "-isystem") and not os.path.isabs(one):
            one = os.path.join(base, one)
        kept.append(one)
        last = one
    return kept


def errors(path, text, flags):
    asks = ["-fsyntax-only", "-ferror-limit=0", "-Werror=implicit-function-declaration", "-Wunused", "-x", "c", "-"]
    done = subprocess.run(["clang"] + flags + asks, input=text, capture_output=True, text=True, encoding="utf-8",
                          cwd=os.path.dirname(os.path.join(ROOT, path)))
    return [line for line in done.stderr.split("\n") if "error:" in line or "warning: unused" in line]


def stays(path, text, quoted):
    """Whether the include of `quoted` stays: the header of the file, or one that declares what the file defines."""
    if os.path.basename(quoted)[:-2] == os.path.basename(path)[:-2]:
        return True
    header = os.path.join(ROOT, os.path.dirname(path), quoted)
    if not os.path.isfile(header):
        return False
    with open(header, encoding="utf-8", errors="replace") as handle:
        declared = set(DECLARED.findall(handle.read()))
    return bool(declared & set(DEFINED.findall(text)))


def without(text, lines):
    for one in lines:
        text = text.replace(one, "", 1)
    return text


def trimmed(path, text, lines, flags):
    """`text` with as many of `lines` out as go together. Two that can each go alone can need one another."""
    if not lines or not errors(path, without(text, lines), flags):
        return without(text, lines)
    if len(lines) == 1:
        return text
    half = len(lines) // 2
    return trimmed(path, trimmed(path, text, lines[:half], flags), lines[half:], flags)


def cmd_source_includes(a):
    if not os.path.isfile(COMMANDS):
        print("no %s: a build writes it (harness.py build gui)" % os.path.relpath(COMMANDS, ROOT))
        return 1
    entries = entries_read()
    wrong = 0
    texts, flags = {}, {}
    for path in a.files:
        with open(os.path.join(ROOT, path), encoding="utf-8", newline="") as handle:
            texts[path] = handle.read()
        flags[path] = flags_of(path, entries)
    with ThreadPoolExecutor(WORKERS) as pool:
        ready = [path for path in a.files if flags[path] is not None]
        for path in set(a.files) - set(ready):
            print("%s: no flags for its folder" % path)
            wrong += 1
        found = dict(zip(ready, pool.map(lambda one: errors(one, texts[one], flags[one]), ready)))
        for path in ready:
            print("%s: %d errors" % (path, len(found[path])), flush=True)
            for line in found[path]:
                print("    " + line[:200])
            wrong += len(found[path])
            if not a.trim or found[path]:
                continue
            text = texts[path]
            if SYSTEMS.search(text):
                print("    it asks for its system, and every include stays")
                continue
            lines = [one.group(0) for one in INCLUDE.finditer(text) if not stays(path, text, one.group(1))]
            alone = pool.map(lambda one: not errors(path, text.replace(one, "", 1), flags[path]), lines)
            written = trimmed(path, text, [one for one, goes in zip(lines, alone) if goes], flags[path])
            if written != text:
                with open(os.path.join(ROOT, path), "w", encoding="utf-8", newline="") as handle:
                    handle.write(written)
            print("    %d of %d includes out" % (len(INCLUDE.findall(text)) - len(INCLUDE.findall(written)),
                                                 len(INCLUDE.findall(text))), flush=True)
    return 1 if wrong else 0


def register(source):
    p = source.add_parser("includes", help="each file compiled alone, and with --trim the includes that it does not need go")
    p.add_argument("files", nargs="+")
    p.add_argument("--trim", action="store_true", help="the includes that a file compiles without go out of it")
    p.set_defaults(fn=cmd_source_includes)
