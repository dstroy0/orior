# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
# The compilation database that clangd reads, at build/compile_commands.json. The .clangd file at the root of the
# repository points clangd at it. The engine, its sims and its tests build through nvcc. clangd cannot read the
# command lines of nvcc. Thus this script gives each source as clang parses it.
#
# A .cu goes as CUDA for the GPU of this machine, and a .c goes as C11. A header goes as C where a .c file reaches it
# through its includes. It goes as CUDA where only .cu files reach it.
#
# Each folder of the trees below that holds a header is on the include path. This path holds more than run.sh and
# CMakeLists.txt name. For a source of an example, the folders of the example come first. For a source in a version
# folder of an example, such as v2, the folders of that version come before them. Each program of ui, such as ui/cli,
# is a scope of its own in the same way.
#
# Two headers of one program can have one name where each include of that name finds its header from its own folder.
# The script refuses a bare include of a shared name. Thus the union finds each include as the builds find it. Run the
# script again after you add or move a source or a header.
#
# The scanner of the sonarcloud workflow reads the same entries. It gives --under for src, includes, ui, examples and
# evidence, so that the sources of those folders get an entry. A folder in --under does not give an entry to MMgr or
# embedded_types, because each one has its own repository and scan. The workflow also gives --merge with the database
# of the build wrapper, and --out with the file that the scanner reads. The bounds check of utils/maint/source reads C
# alone and gives --no-toolchain, which asks imp for no toolkit, and thus builds no imp.
import argparse
import json
import os
import re
import shlex
import subprocess
import sys

ROOT = os.path.dirname(os.path.abspath(__file__))
while (ROOT != os.path.dirname(ROOT)) and not os.path.isdir(os.path.join(ROOT, "src", "cu", "engine")):
    ROOT = os.path.dirname(ROOT)
sys.path.insert(0, ROOT)

from utils.tools import toolchain_where  # noqa: E402
TREES = ("src", "includes", "deps", os.path.join("utils", "test"), os.path.join("utils", "bench"), "examples", "ui", "evidence")
SKIPPED = {"python", "build", "node_modules", ".git"}
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.MULTILINE)
OUT = os.path.join(ROOT, "build", "compile_commands.json")
# MMgr and the embedded types under it keep the layout of a library. Each include names its header from their include
# and src folders, and two headers there can share a name. Their headers stay outside the union, and clang reads them
# as C. Every entry takes the folders and settings that file_defs.sh gives a program that links MMgr
# (FILE_DEFS_MMGR_FLAGS)
LIBRARIES = tuple(os.path.join(ROOT, "deps", name) for name in ("mmgr", "embedded_types"))
# The script is in base: this repository, or a dep of it
FILE_DEFS = next((path for path in (os.path.join(ROOT, *folder, "includes", "file_defs", "file_defs.sh") for folder in ((), ("deps", "base")))
                  if os.path.isfile(path)), None)
ASSIGNED = re.compile(r'^([A-Z_]+)="([^"]*)"$', re.MULTILINE)
MMGR_FLAGS = re.compile(r"^FILE_DEFS_MMGR_FLAGS=\(([^)]*)\)", re.MULTILINE)


def slashed(path):
    return os.path.abspath(path).replace("\\", "/")


def sources():
    found = []
    for tree in TREES:
        for top, directories, files in os.walk(os.path.join(ROOT, tree)):
            directories[:] = sorted(name for name in directories if name not in SKIPPED)
            for name in sorted(files):
                if name.endswith((".c", ".cu", ".cpp", ".h")):
                    found.append(slashed(os.path.join(top, name)))
    return found


def in_library(path):
    return any(slashed(path).startswith(slashed(library) + "/") for library in LIBRARIES)


# The include folders that a program gives file_defs.sh: its own includes, then those of each dep
def own_folders():
    deps = os.path.join(ROOT, "deps")
    tops = [ROOT] + [os.path.join(deps, name) for name in (sorted(os.listdir(deps)) if os.path.isdir(deps) else [])]
    return [os.path.join(top, "includes") for top in tops if os.path.isdir(os.path.join(top, "includes"))]


# FILE_DEFS_MMGR_FLAGS as file_defs.sh writes it, with each variable as that file assigns it. FILE_DEFS_SOURCE is the
# folder of the script, and PLATFORM_DEPS is the folder of the deps
def library_flags():
    if FILE_DEFS is None:
        return []
    with open(FILE_DEFS, encoding="utf-8") as script:
        text = script.read()
    known = {"FILE_DEFS_SOURCE": os.path.dirname(FILE_DEFS), "PLATFORM_DEPS": os.path.join(ROOT, "deps")}
    for name, value in ASSIGNED.findall(text):
        known.setdefault(name, value)
    words = MMGR_FLAGS.search(text)
    if words is None:
        return []
    flags = []
    for word in shlex.split(words.group(1)):
        if "FILE_DEFS_OWN_FOLDERS" in word:
            flags += [part for folder in own_folders() for part in ("-I", slashed(folder))]
            continue
        for _ in range(len(known)):
            word = re.sub(r"\$\{?([A-Z_]+)\}?", lambda used: known.get(used.group(1), used.group(0)), word)
        flags.append(slashed(word) if os.sep in word or "/" in word else word)
    return flags


def included(path):
    with open(path, encoding="utf-8", errors="replace") as source:
        return INCLUDE.findall(source.read())


# The header that the quoted include `text` names from the folder of `including`, as the compiler looks first. None
# where no file is there, and the include path then finds it
def resolved(including, text):
    candidate = slashed(os.path.join(os.path.dirname(including), text))
    return candidate if os.path.isfile(candidate) else None


# A folder with this name under an example holds one version of its program. The script examples/miner/build_miner.sh
# builds v1 from device and host, and v2 from device/v2 and host/v2.
VERSION_FOLDER = re.compile(r"^v[0-9]+$")


# The program that a source builds into. An example's own folder under examples is a program, and its builds see no
# header of another example. A version folder under the example is a program of its own, for example
# examples/miner/v2. For every other tree, the program is "".
def scope_of(path):
    parts = os.path.relpath(path, ROOT).replace("\\", "/").split("/")
    # each program of ui, such as ui/cli or ui/gui, is a scope: two programs can each have a header of one name
    if (len(parts) > 2) and (parts[0] == "ui"):
        return "/".join(parts[:2])
    if (len(parts) <= 2) or (parts[0] != "examples"):
        return ""
    versions = [part for part in parts[2:-1] if VERSION_FOLDER.match(part)]
    return "/".join(parts[:2] + versions[:1])


# The programs whose headers a source of `scope` reads, the nearest first: its version, its example, then the trees.
def scopes_of(scope):
    chain = []
    while scope:
        chain.append(scope)
        scope = scope.rsplit("/", 1)[0] if scope.count("/") > 1 else ""
    return chain + [""]


# The header that an include of `name` in a source of `scope` reaches: the first in the order of scopes_of.
def header_of(by_name, scope, name):
    for each in scopes_of(scope):
        header = by_name.get(each, {}).get(name)
        if header is not None:
            return header
    return None


# the headers some .c file reaches through its includes, followed by name through the repository's own headers
def c_headers(files, by_name):
    reached = set()
    waiting = [path for path in files if path.endswith(".c")]
    while waiting:
        including = waiting.pop()
        for text in included(including):
            header = resolved(including, text) or header_of(by_name, scope_of(including), os.path.basename(text))
            if (header is not None) and (header not in reached):
                reached.add(header)
                waiting.append(header)
    return reached



# CUDA, and the GPU's architecture as run.sh reads it. On Windows, also the MSVC toolset and the Windows SDK that
# clang's CUDA headers need. This tree's imp finds each
def toolchain():
    nvcc = toolchain_where.where("cuda", quiet=True)
    # the code follows a link to nvcc, such as /usr/local/bin/nvcc, to the toolkit's own bin folder
    cuda = os.path.dirname(os.path.dirname(os.path.realpath(nvcc))) if nvcc else ""
    capability = ""
    try:
        answer = subprocess.run(["nvidia-smi", "--query-gpu=compute_cap", "--format=csv,noheader"],
                                capture_output=True, text=True, timeout=30)
        lines = answer.stdout.split()
        capability = lines[0].replace(".", "") if lines else ""
    except (OSError, subprocess.SubprocessError):
        capability = ""
    host = []
    if sys.platform == "win32":
        # The MSVC and the SDK that this tree's imp finds. A toolset's cl is <toolset>\bin\Hostx64\x64\cl.exe.
        # The SDK's rc is Windows Kits\10\bin\<version>\x64\rc.exe
        cl = toolchain_where.where("msvc", "cl", quiet=True)
        rc = toolchain_where.where("winsdk", "rc", quiet=True)
        if cl:
            toolset = cl
            for _ in range(4):
                toolset = os.path.dirname(toolset)
            host += ["-Xmicrosoft-visualc-tools-root", toolset.replace("\\", "/")]
        if rc:
            version = os.path.dirname(os.path.dirname(rc))
            kits = os.path.dirname(os.path.dirname(version))
            host += ["-Xmicrosoft-windows-sdk-root", kits.replace("\\", "/"), "-Xmicrosoft-windows-sdk-version",
                     os.path.basename(version)]
    return cuda.replace("\\", "/"), "sm_" + (capability or "86"), host


def arguments():
    parser = argparse.ArgumentParser(description="The compilation database of the trees, for clangd or for a scanner.")
    parser.add_argument("--out", default=OUT, help="the file that the database goes to")
    parser.add_argument("--under", action="append", default=[],
                        help="a folder from the top of the tree; only its sources get an entry")
    parser.add_argument("--merge", default="",
                        help="a database of a build; its entries stay, and a translation unit it does not have gets one")
    parser.add_argument("--no-toolchain", action="store_true",
                        help="ask imp for no CUDA and no MSVC; a CUDA entry gets no toolkit, for a reader of C alone")
    return parser.parse_args()


# The entries of the build's database, and each translation unit that it does not have from `entries`. A header gets
# no entry, because the build's database has translation units only.
def merged(path, entries):
    with open(path, encoding="utf-8") as built:
        retained = json.load(built)
    have = {slashed(os.path.join(entry.get("directory", ""), entry["file"])) for entry in retained}
    added = [entry for entry in entries if (not entry["file"].endswith(".h")) and (entry["file"] not in have)]
    print("  %d entries of the build at %s, %d added" % (len(retained), slashed(path), len(added)))
    return retained + added


def main():
    options = arguments()
    files = sources()
    by_name = {"": {}}
    # the names that two or more headers of one scope share, and the folder of each header of the scope
    shared = {}
    header_folders = {"": set()}
    for path in files:
        if path.endswith(".h") and not in_library(path):
            name = os.path.basename(path)
            scope = scope_of(path)
            named = by_name.setdefault(scope, {})
            header_folders.setdefault(scope, set()).add(os.path.dirname(path))
            if name in named:
                shared.setdefault(scope, set()).add(name)
            else:
                named[name] = path
    # Two headers of one name are a fault only where an include gives that name alone. The folder of its source must
    # also hold neither header. The union include path then cannot tell them apart. An include with a folder in it
    # names its header from the top of the tree, which the builds put on the include path
    for path in files:
        if in_library(path):
            continue
        for text in included(path):
            name = os.path.basename(text)
            unclear = (text == name) and any(name in shared.get(each, ()) for each in scopes_of(scope_of(path)))
            if unclear and (resolved(path, text) is None):
                print("  %s includes \"%s\", which two headers have, and its own folder holds neither; the union "
                      "include path cannot tell them apart" % (path, text))
                return 1
    reached = c_headers(files, by_name)
    # imp finds the toolkits, and the tree builds imp to ask it. A reader of the C alone, such as bounds_check.py,
    # needs neither the toolkits nor that build
    cuda, architecture, host = ("", "sm_86", []) if options.no_toolchain else toolchain()
    folders = {scope: ["-I" + directory for directory in sorted(found)] for scope, found in header_folders.items()}
    # the owners of the programs, which each build of a program includes ahead of every source (platform_places.h)
    owners = [word for name in ("ui/cli/src/cli_owners.h", "ui/r2d/r2d_owners.h") for word in ("-include", slashed(os.path.join(ROOT, name)))]
    includes = library_flags() + owners + folders[""] + ["-I" + slashed(ROOT)]
    cuda_flags = ["clang++", "-xcuda", "--cuda-gpu-arch=" + architecture, "-Wno-unknown-cuda-version", "-std=c++17"]
    if cuda:
        cuda_flags.insert(2, "--cuda-path=" + cuda)
    # CUDA 13 retains cub, thrust and libcu++ under include/cccl, which nvcc puts on the path itself and clang does not
    if cuda and os.path.isdir(cuda + "/include/cccl"):
        cuda_flags += ["-isystem", cuda + "/include/cccl"]
    c_flags = ["clang", "-xc", "-std=c11"]
    # A .cpp source is host C++ and can use the CUDA driver's headers.
    cxx_flags = ["clang++", "-xc++", "-std=c++17"] + (["-isystem", cuda + "/include"] if cuda else [])
    flags_of = {"c": c_flags, "cuda": cuda_flags, "c++": cxx_flags}
    bounds = [slashed(os.path.join(ROOT, folder)) + "/" for folder in options.under]
    entries = []
    counts = {"cuda": 0, "c": 0, "c++": 0}
    for path in files:
        if bounds and (in_library(path) or not any(path.startswith(bound) for bound in bounds)):
            continue
        if path.endswith(".cpp"):
            type = "c++"
        elif path.endswith(".c") or (path in reached) or in_library(path):
            type = "c"
        else:
            type = "cuda"
        counts[type] += 1
        # The folders of the version come before the folders of the example. Then clang finds the header of the version.
        scoped = [flag for each in scopes_of(scope_of(path))[:-1] for flag in folders.get(each, [])]
        entries.append({"directory": slashed(ROOT), "file": path,
                        "arguments": flags_of[type] + host + scoped + includes + ["-c", path]})
    print("  %d entries (%d as CUDA for %s, %d as C11, %d as C++17), %d include directories, CUDA at %s"
          % (len(entries), counts["cuda"], architecture, counts["c"], counts["c++"],
             sum(len(each) for each in folders.values()), cuda or "none found"))
    if options.merge:
        entries = merged(options.merge, entries)
    os.makedirs(os.path.dirname(os.path.abspath(options.out)), exist_ok=True)
    with open(options.out, "w", encoding="ascii", newline="\n") as out:
        json.dump(entries, out, indent=1)
        out.write("\n")
    print("  written to %s" % slashed(options.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
