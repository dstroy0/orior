# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
# The copies of a text whose bytes are the text's own length, each one kept to the room of the place it goes to.
#
# A copy here is memor.cpy, and its bytes count the text with cellul.len up to its terminator. The cap of that count is
# POOL_BYTES, the pool's whole size, or PLATFORM_TEXT_TO_TERMINATOR. Such a count has no bound but the text's own end.
# Thus such a copy is sound only where the place holds the text. The length counts either in the copy's bytes or in a
# name that the function sets to it before.
#
# A call has two forms: a record as &(MemoriaCfg){...}, and the words after MemoriaCfg in EMBED_CALL. SAMPLE holds one
# copy in each form with each cap. Each run reads it first, and ends where it does not find every one of them.
#
# The run reads the .c and the .cu sources. A copy in a header has no row and no check here. The
# types come from the .c sources alone, thus each copy of a .cu source needs a row.
#
# clang's own reading of each file gives the type of the place and of the text. An array that goes into an array no
# smaller passes. A literal that its place holds passes too. Every other copy needs a row of bounds_read.tsv. The row
# says why a person who read the copy found it sound, or puts it among the copies that no one read yet. The unread rows
# may not pass the ceiling that the file states.
#
# Each row names the file, the function, the place and the text. A bounded row also holds a digest of the function's
# text up to the copy's end, its white space left out. A check that bounds a copy comes before it. Thus a change to that
# text asks for a new read, as a change to the names does.
#
# A reason rests on a buffer, a constant, a contract of a header or a check before the copy. Other repositories call the
# functions of this one, and a reason about the callers in this tree says nothing of them. Thus a reason can name a
# caller only where the function is static, and where it names no other file. A static function can get its arguments from
# a public one. Its reason then names the file of the caller, and the second condition refuses it.
#
# The run ends with 1 in six cases. A copy has no row, or a bounded copy changed since its read. A row matches no copy,
# or the unread pass their ceiling. A reason rests on callers that it cannot know. Or clang reads a file with an error.
# --rows prints a row for each copy that has none, to fill in and add.
#
# The compile commands come from utils/maint/engine/clangd_database.py, which needs no build. clang's library comes from
# the libclang package where pip put it. Else it comes from the newest LLVM of the system.
import argparse
import glob
import hashlib
import json
import multiprocessing
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
while (ROOT != os.path.dirname(ROOT)) and not os.path.isdir(os.path.join(ROOT, "src", "cu", "engine")):
    ROOT = os.path.dirname(ROOT)

TREES = ("includes", "src")
READ = os.path.join(ROOT, "utils", "maint", "source", "bounds_read.tsv")
DATABASE = os.path.join(ROOT, "build", "bounds", "compile_commands.json")
START = re.compile(r"memor\.cpy(?:\(\s*&\(MemoriaCfg\)\s*\{|\s*,\s*MemoriaCfg\s*,)")
FIELD = re.compile(r"\.(dst|src|bytes)\s*=\s*")
UNBOUNDED = re.compile(r"cellul\.len(?:\(\s*&\(CatenaFinitaCfg\)\s*\{|\s*,\s*CatenaFinitaCfg\s*,)[^{};]*"
                       r"\.cap\s*=\s*(?:POOL_BYTES|PLATFORM_TEXT_TO_TERMINATOR)")
# the head of a function up to the brace of its body, on one line or on more
HEAD = re.compile(r"^(?:static |EMBED_INLINE )*(?:const )?[A-Za-z_][\w ]*?\**\s*\**(\w+)\([^;{}]*\)\s*\{", re.M)
CEILING = re.compile(r"^# unread ceiling: (\d+)$")
# a body that is one return alone. A function of that shape gives a name to the count that it holds. A copy that takes
# its bytes from a call of it counts the text the same way.
RETURNS = re.compile(r"\A\s*return\s+(.*?);\s*\Z", re.S)

# One copy in each form with each cap, its count in the copy or in a name before it. The last copy has a bound.
SAMPLE = "\n".join((
    "static void sample(const Args *args)",
    "{",
    "    memor.cpy(&(MemoriaCfg){.dst = args->one, .src = args->text,",
    "                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1u});",
    "    const embed_word two = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = PLATFORM_TEXT_TO_TERMINATOR});",
    "    memor.cpy(&(MemoriaCfg){.dst = args->two, .src = args->text, .bytes = two});",
    "    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->three, .src = args->text,",
    "               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = POOL_BYTES));",
    "    const embed_word four =",
    "        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = PLATFORM_TEXT_TO_TERMINATOR);",
    "    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->four, .src = args->text, .bytes = four + 1u);",
    "    const embed_word five = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = args->room);",
    "    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->five, .src = args->text, .bytes = five);",
    "}",
    "",
))
SAMPLE_FOUND = ["args->one", "args->two", "args->three", "args->four"]
CALLER = re.compile(r"\bcall(?:er|ers|s)\b", re.I)
SOURCE = re.compile(r"\b(\w+\.cu?)\b")


def squash(text):
    """a text with its runs of white space removed, for a compare that a reflow leaves alone"""
    return re.sub(r"\s+", "", text)


def balanced(text, at):
    """the text from `at`, just past the opening of a record, to the bracket that closes it"""
    depth = 1
    for end in range(at, len(text)):
        if text[end] in "({[":
            depth += 1
        elif text[end] in ")}]":
            depth -= 1
            if depth == 0:
                return text[at:end]
    return text[at:]


def fields(body):
    """the dst, src and bytes of a record, each at the record's own depth"""
    found = {}
    marks = []
    depth = 0
    for at, byte in enumerate(body):
        if byte in "({[":
            depth += 1
        elif byte in ")}]":
            depth -= 1
        elif (byte == ".") and (depth == 0):
            match = FIELD.match(body, at)
            if match:
                marks.append((match.group(1), match.end(), at))
    for index, (name, start, _) in enumerate(marks):
        stop = marks[index + 1][2] if index + 1 < len(marks) else len(body)
        found[name] = " ".join(body[start:stop].split()).rstrip(", ")
    return found


def function_of(text, offset):
    """the name of the function whose head comes last before `offset`, where its body starts, and whether it is static"""
    name, start, static = "", 0, False
    for match in HEAD.finditer(text, 0, offset):
        # EMBED_INLINE is static inline
        name, start, static = match.group(1), match.end(), match.group(0).startswith(("static ", "EMBED_INLINE "))
    return name, start, static


def outside(copy, reason):
    """whether the reason of a copy rests on callers that the tree does not know"""
    others = set(SOURCE.findall(reason)) - {os.path.basename(copy["path"])}
    return bool(CALLER.search(reason)) and ((not copy["static"]) or bool(others))


def len_wrappers(text):
    """the names of the file's own functions that give back the length of a text with no bound"""
    names = set()
    for match in HEAD.finditer(text):
        body = RETURNS.match(balanced(text, match.end()))
        if body and UNBOUNDED.search(body.group(1)):
            names.add(match.group(1))
    return names


def calls(text, wrappers):
    """whether `text` calls one of the functions that `wrappers` names"""
    return any(re.search(r"(?<![\w.>])" + re.escape(name) + r"\s*\(", text) for name in wrappers)


def unbounded(bytes_text, body, wrappers):
    """whether the bytes count a text under the pool's whole size, in the copy or through the names that the body sets

    A name takes its value from another name, which takes it from a third. The walk below follows that chain to its
    end, since a count with no bound is the same count however many names carry it."""
    seen = set()
    pending = [bytes_text]
    while pending:
        text = pending.pop()
        if UNBOUNDED.search(text) or calls(text, wrappers):
            return True
        for name in set(re.findall(r"[A-Za-z_]\w*", text)) - seen:
            seen.add(name)
            # a name set as a variable, not a field of a record that a call takes, `.name =` or `->name =`
            for match in re.finditer(r"(?<![\w.>])" + re.escape(name) + r"\s*=(?!=)", body):
                pending.append(body[match.end():body.find(";", match.end())])
    return False


def copies_in(path, text):
    """each copy of one file whose bytes count a text without bound: its line, function, place, text and order in it"""
    found = []
    seen = {}
    wrappers = len_wrappers(text)
    for match in START.finditer(text):
        copy = fields(balanced(text, match.end()))
        if not {"dst", "src", "bytes"} <= set(copy):
            continue
        function, start, static = function_of(text, match.start())
        if not unbounded(copy["bytes"], text[start:match.start()], wrappers):
            continue
        key = (function, squash(copy["dst"]), squash(copy["src"]))
        seen[key] = seen.get(key, 0) + 1
        # The function's text from its head to the copy's end, its white space left out. A read of the copy rests on it,
        # since a check that bounds the copy comes before it
        end = text.find(";", match.end())
        digest = hashlib.sha256(squash(text[start:end]).encode("utf-8")).hexdigest()[:16]
        found.append({"path": path, "line": text.count("\n", 0, match.start()) + 1, "function": function,
                      "dst": copy["dst"], "src": copy["src"], "order": seen[key], "digest": digest, "static": static})
    return found


def candidates():
    """each such copy of every source under TREES"""
    found = []
    for tree in TREES:
        for folder, folders, names in os.walk(os.path.join(ROOT, tree)):
            folders.sort()
            for name in sorted(names):
                if not name.endswith((".c", ".cu")):
                    continue
                path = os.path.relpath(os.path.join(folder, name), ROOT).replace(os.sep, "/")
                text = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()
                found += copies_in(path, text)
    return found


def library():
    """clang's library, from pip's libclang package where it is there, else from the newest LLVM of the system"""
    import clang.cindex as cindex
    try:
        cindex.Index.create()
        return cindex
    except cindex.LibclangError:
        pass
    # Debian and Ubuntu put it under each LLVM's own folder, as libclang-N.so.1 or libclang.so.1
    found = sorted(set(glob.glob("/usr/lib/llvm-*/lib/libclang-*.so.1") +
                       glob.glob("/usr/lib/llvm-*/lib/libclang.so.1")),
                   key=lambda path: int(re.search(r"llvm-(\d+)", path).group(1)))
    if not found:
        raise SystemExit("bounds_check: no libclang: pip install libclang")
    cindex.Config.set_library_file(found[-1])
    return cindex


def database():
    """the compile commands of every source, written by clangd_database.py: each file's flags"""
    os.makedirs(os.path.dirname(DATABASE), exist_ok=True)
    words = [sys.executable, "-I", os.path.join(ROOT, "utils", "maint", "engine", "clangd_database.py"), "--out",
             DATABASE, "--no-toolchain"]
    for tree in TREES:
        words += ["--under", tree]
    subprocess.run(words, check=True, stdout=subprocess.DEVNULL)
    flags = {}
    for entry in json.load(open(DATABASE, encoding="utf-8")):
        words = entry.get("arguments") or entry["command"].split()
        path = os.path.normpath(os.path.join(entry["directory"], entry["file"]))
        name = os.path.relpath(path, ROOT).replace(os.sep, "/")
        flags[name] = [word for word in words[1:] if not word.endswith((".c", ".o")) and word not in ("-c", "-o")]
    return flags


def kind(cindex, cursor):
    """the type of an expression: an array's bytes, `literal N` for a string literal's, or `ptr`"""
    if cursor.kind == cindex.CursorKind.STRING_LITERAL:
        return "literal " + str(cursor.type.get_canonical().get_size())
    canonical = cursor.type.get_canonical()
    if canonical.kind == cindex.TypeKind.CONSTANTARRAY:
        return str(canonical.get_size())
    return "ptr"


def typed(job):
    """the types of each copy's place and text in one file, from clang's reading of it"""
    path, words, copies = job
    if path.endswith(".cu"):
        return copies
    cindex = library()
    unit = cindex.Index.create().parse(os.path.join(ROOT, path), args=words + ["-ferror-limit=0"])
    # a file that clang reads with an error gives types that no one can rest on, as where clang lacks its headers
    for diagnostic in unit.diagnostics:
        if diagnostic.severity >= cindex.Diagnostic.Error:
            for copy in copies:
                copy["error"] = "%s:%d: %s" % (path, diagnostic.location.line, diagnostic.spelling)
            break
    text = open(os.path.join(ROOT, path), encoding="utf-8", errors="replace").read()
    lines = {copy["line"]: copy for copy in copies}
    done = set()
    for cursor in unit.cursor.walk_preorder():
        start = cursor.extent.start
        if (start.file is None) or (os.path.normpath(start.file.name) != os.path.normpath(os.path.join(ROOT, path))):
            continue
        copy = lines.get(start.line)
        if (copy is None) or (cursor.kind != cindex.CursorKind.CALL_EXPR) or (start.line in done):
            continue
        done.add(start.line)
        for inner in cursor.walk_preorder():
            begin, end = inner.extent.start, inner.extent.end
            if (begin.file is None) or (end.file is None) or not inner.kind.is_expression():
                continue
            spelled = squash(text[begin.offset:end.offset])
            for name in ("dst", "src"):
                if spelled == squash(copy[name]):
                    got = kind(cindex, inner)
                    # The outer match is the pointer that the array decays to, and the inner one keeps the array's
                    # type. A type that is no pointer wins
                    if (name + "_type" not in copy) or (got != "ptr"):
                        copy[name + "_type"] = got
    return copies


def fits(copy):
    """whether clang's types alone show that the place holds the text"""
    dst, src = copy.get("dst_type", "?"), copy.get("src_type", "?")
    if not dst.isdigit():
        return False
    if src.isdigit():
        return int(src) <= int(dst)
    return src.startswith("literal ") and int(src.split()[1]) <= int(dst)


def key(copy):
    """what a row of bounds_read.tsv names: the file, the function, the place, the text and its order among the same"""
    return (copy["path"], copy["function"], squash(copy["dst"]), squash(copy["src"]), str(copy["order"]))


def rows():
    """the rows of bounds_read.tsv by what each names, with each one's verdict, digest and reason, and the ceiling"""
    read, ceiling = {}, None
    for line in open(READ, encoding="utf-8"):
        line = line.rstrip("\n")
        stated = CEILING.match(line)
        if stated:
            ceiling = int(stated.group(1))
        if (not line) or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) != 8 or parts[5] not in ("bounded", "unread"):
            raise SystemExit("bounds_check: a row of bounds_read.tsv is not path, function, dst, src, order, "
                             "bounded or unread, digest, reason: " + line[:120])
        read[(parts[0], parts[1], squash(parts[2]), squash(parts[3]), parts[4])] = (parts[5], parts[6], parts[7])
    if ceiling is None:
        raise SystemExit("bounds_check: bounds_read.tsv states no unread ceiling")
    return read, ceiling


def main():
    parser = argparse.ArgumentParser(description="each copy of a text by its own length held to its place's room")
    parser.add_argument("--rows", action="store_true", help="print a row for each copy that has none")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1, help="the files read at once")
    args = parser.parse_args()
    sampled = [copy["dst"] for copy in copies_in("the sample", SAMPLE)]
    if sampled != SAMPLE_FOUND:
        print("bounds_check: the check does not see every form of a copy: it found %s of %s in its sample"
              % (sampled, SAMPLE_FOUND))
        return 1
    found = candidates()
    flags = database()
    by_file = {}
    for copy in found:
        by_file.setdefault(copy["path"], []).append(copy)
    jobs = [(path, flags.get(path, []), copies) for path, copies in sorted(by_file.items())]
    with multiprocessing.Pool(max(1, args.jobs)) as pool:
        typed_copies = [copy for copies in pool.map(typed, jobs) for copy in copies]
    errors = sorted({copy["error"] for copy in typed_copies if "error" in copy})
    for error in errors:
        print("bounds_check: clang read a file with an error: " + error)
    if errors:
        return 1
    read, ceiling = rows()
    unlisted, changed, resting, matched = [], [], [], set()
    for copy in typed_copies:
        if fits(copy):
            continue
        if key(copy) not in read:
            unlisted.append(copy)
            continue
        matched.add(key(copy))
        verdict, digest, reason = read[key(copy)]
        if (verdict == "bounded") and outside(copy, reason):
            resting.append(copy)
        # a bounded row rests on the text before the copy, and a change to that text asks for a new read
        if (verdict == "bounded") and (digest != copy["digest"]):
            changed.append(copy)
    stale = sorted(set(read) - matched)
    unread = sum(1 for verdict, _, _ in read.values() if verdict == "unread")
    bounded = sum(1 for row in matched if read[row][0] == "bounded")
    passing = sum(1 for copy in typed_copies if fits(copy))
    print("bounds_check: %d copies by a text's own length, %d fit by their types, %d read and bounded, %d unread "
          "of a ceiling of %d" % (len(typed_copies), passing, bounded, unread, ceiling))
    for copy in unlisted + changed:
        print("  %s: %s:%d %s, %s into %s (%s into %s)" % (
            "no row" if copy in unlisted else "changed since its read", copy["path"], copy["line"], copy["function"],
            copy["src"], copy["dst"], copy.get("src_type", "?"), copy.get("dst_type", "?")))
        if args.rows:
            print("\t".join([copy["path"], copy["function"], copy["dst"], copy["src"], str(copy["order"]),
                             "bounded", copy["digest"], "WHY"]))
    for copy in resting:
        print("  a reason that rests on callers: %s:%d %s, %s into %s" % (copy["path"], copy["line"], copy["function"],
                                                                         copy["src"], copy["dst"]))
    for row in stale:
        print("  stale row, no copy matches it: %s %s %s into %s" % (row[0], row[1], row[3], row[2]))
    if unread > ceiling:
        print("  the unread rows number %d, past their ceiling of %d" % (unread, ceiling))
    elif unread < ceiling:
        print("  the unread rows number %d: lower the ceiling to that" % unread)
    return 1 if (unlisted or changed or resting or stale or (unread > ceiling)) else 0


if __name__ == "__main__":
    sys.exit(main())
