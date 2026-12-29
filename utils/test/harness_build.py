# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py build and harness.py source: the builds of the window's program and MMgr's suites. Also the reads of
the C sources by the compiler and the tools of the linker.

    Run `harness.py build gui` to build the release program of the window. It first ends each window that runs it.
    Run `harness.py build cli [TARGET]` to build the program of the command line, with its debug information.
    Run `harness.py build image` to build the Linux test image from ui/test/docker.

    Run `harness.py build mmgr [--suffix S] [--flags F] [--tests R]` to build MMgr's Unity suites under
    build/mmgr_tests<S>. It gives the owner queue the room that orior gives it. It runs the accuracy suites, or
    those that R matches.

    Run `harness.py source tidy` to run clang-tidy and cppcheck in that image. The reports go under build/sonarqube.
    Run `harness.py source analyze <source>...` to run the clang static analyzer over C sources or folders. The
    findings go to build/harness/out/analyze.txt.
    Run `harness.py source syntax <source>...` to check each C source with the compiler alone. It builds nothing.

    Run `harness.py source cross <file>...` to compile each file for Linux and macOS, every warning of the house on.
    Run `harness.py source prose` to see the findings of the comment check in the changed files.
    Run `harness.py source names` to search the lines that the change adds for the names that the tree bans.

    Run `harness.py source tests-syntax` to check the C file of each ui test. The errors go to build/harness/out.
    Run `harness.py source frames` to list each CLI function with a stack frame of 64 KB or more.
    Run `harness.py source static-sizes <list>` to list the .bss and .data bytes of each object, the largest last.
    Run `harness.py source static-symbols <name>...` to list the zero-filled statics of a CLI object.

    Run `harness.py source format` to run clang-format over the C of ui and includes/platform. It lists the files
    that change.

    Run `harness.py source format-only [folder]...` to sort each changed C file. A file is format where clang-format
    of its committed text gives its text in the tree, else edited. The list goes to build/harness/out/format_only.tsv.
    Run `harness.py source repeats [folder] [lines]` to list the runs of C lines that two or more places hold. It
    drops blank and comment lines, and the longest run comes first.

    Run `harness.py source unreached [folder]` to list each function that no code names but its definition and
    prototypes. The list goes to build/harness/out/unreached.txt.
    Run `harness.py source cells [folder]` to list each persistent take with its function, its target, its releases
    and its escape class. The list goes to build/harness/out/cells.tsv.

    Run `harness.py source byte-loops [folder]...` to list each loop that steps one byte at a time over a text. The
    list goes to build/harness/out/byte_loops.tsv.
    Run `harness.py source messages` to check each message ID that the code names against the catalogs that it reads.
    The list goes to build/harness/out/messages.txt.

Logs and listings go under build/ and build/harness/out."""

import concurrent.futures
import hashlib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

import harness_change  # noqa: E402
import harness_includes  # noqa: E402
import harness_reaches  # noqa: E402
import harness_move  # noqa: E402
import harness_rename  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
BUILD = os.path.join(ROOT, "build")
OUT = os.path.join(BUILD, "harness", "out")
MMGR = os.path.join(ROOT, "deps", "mmgr")
EMBEDDED_TYPES = os.path.join(ROOT, "deps", "embedded_types")
MMGR_FLAGS = ["-I", os.path.join(MMGR, "include"), "-I", os.path.join(MMGR, "src"), "-I", os.path.join(EMBEDDED_TYPES, "include"), "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0", "-DMMGR_ALIGN_BYTES=32", "-DMMGR_CARCER_OWNERS=1024u",
              "-DMMGR_CARCER_REGIONS=16u", "-DMMGR_CARCER_REGION_BYTES=4194304u", "-DMMGR_CARCER_LARGE_REGION_BYTES=68157440u"]
# the owners of the command line, which tabvla alone has
CLI_OWNERS = "ui/cli/src/cli_owners.h"
if os.path.isfile(os.path.join(ROOT, *CLI_OWNERS.split("/"))):
    MMGR_FLAGS += ["-include", os.path.join(ROOT, *CLI_OWNERS.split("/"))]
# the includes of this repository and of each dep, from which an include names a header
INCLUDE_FOLDERS = [top for top in ["includes", *("deps/%s/includes" % dep for dep in sorted(os.listdir(os.path.join(ROOT, "deps")))),
                               "deps/export/includes/base/exact_types/integers",
                               "deps/base/includes/base/exact_types/integers"]
                   if os.path.isdir(os.path.join(ROOT, *top.split("/")))]
MMGR_FLAGS += [word for top in INCLUDE_FOLDERS for word in ("-I", os.path.join(ROOT, *top.split("/")))]
FRAME_LARGEST = 65536
FRAME_JOBS = 16
MIB = 1048576.0


def tail(path, count):
    with open(path, encoding="utf-8", errors="replace") as retained:
        return "".join(retained.readlines()[-count:])


def grep(path, pattern, count):
    with open(path, encoding="utf-8", errors="replace") as retained:
        return [line.rstrip("\n") for line in retained if re.search(pattern, line)][:count]


def cmd_build_gui(a):
    import harness_window

    if os.name == "nt":
        harness_window.windows_ended()
    import harness_cli

    log = os.path.join(BUILD, "gui_build.log")
    with open(log, "wb") as out:
        built = subprocess.run([harness_cli.bash(), os.path.join(ROOT, "ui", "cli", "build.sh"), "window"], cwd=ROOT, stdout=out, stderr=subprocess.STDOUT)
    return built_reported(log, built)


def built_reported(log, built):
    """The report of a run of ui/cli/build.sh from its log: 0 where it built, 1 where it did not.

    ui/cli/build_needs.sh starts each line of its list with "  needs:", and the report shows all of them. A build
    that stopped on the list shows the list alone, because the list tells what to do. A build that failed for another
    reason also shows its errors. A note of the list, such as the note on lld, does not hide them.
    """
    needs = grep(log, r"^  needs:", 60)
    if needs:
        print("\n".join(needs))
    if built.returncode != 0:
        if not (needs and needs[-1].endswith("Then run the build again.")):
            print("\n".join(grep(log, r"^error", 5)))
            print(tail(log, 3), end="")
        return 1
    print(tail(log, 1), end="")
    return 0


def cmd_build_cli(a):
    """The command line's program, its debug information kept in a file next to it, for the host or for `a.target`."""
    import harness_window

    # a window runs the program as its session's far end, and Windows writes no program that is running
    if os.name == "nt":
        harness_window.windows_ended()
    import harness_cli

    log = os.path.join(BUILD, "cli_build.log")
    words = [harness_cli.bash(), os.path.join(ROOT, "ui", "cli", "build.sh")] + ([a.target] if a.target else [])
    with open(log, "wb") as out:
        built = subprocess.run(words, cwd=ROOT, stdout=out, stderr=subprocess.STDOUT)
    return built_reported(log, built)


def cmd_build_tessera(a):
    """tessera's host programs, the system's daemon and tessera_run, built and published to build/tessera_host
    (deps/tessera/includes/compute/tessera/build.sh). Under WSL the same command builds and publishes the Linux programs."""
    import harness_cli

    out = os.path.join(BUILD, "tessera_host_build")
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ)
    env["BUILD_OUT"] = out.replace("\\", "/")
    log = os.path.join(BUILD, "tessera_build.log")
    words = [harness_cli.bash(), os.path.join(ROOT, "deps", "tessera", "includes", "compute", "tessera", "build.sh")]
    with open(log, "wb") as written:
        built = subprocess.run(words, cwd=ROOT, env=env, stdout=written, stderr=subprocess.STDOUT)
    if built.returncode != 0:
        print("\n".join(grep(log, r"error|failed", 8)))
        print(tail(log, 3), end="")
        return 1
    print(tail(log, 1), end="")
    return 0


def cmd_build_mmgr(a):
    tree = os.path.join(BUILD, "mmgr_tests" + a.suffix)
    # Unity's generator runs on the Ruby that this tree's imp finds, first on the PATH of the build
    ruby = toolchain_where.where("ruby")
    if ruby is None:
        return 1
    env = dict(os.environ)
    env["PATH"] = os.path.dirname(ruby) + os.pathsep + env.get("PATH", "")
    configure_log = tree + "_configure.log"
    build_log = tree + "_build.log"
    with open(configure_log, "wb") as out:
        configured = subprocess.run(
            ["cmake", "-S", MMGR, "-B", tree, "-G", "Ninja", "-DMMGR_BUILD_TESTS=ON", "-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=clang", "-DCMAKE_C_FLAGS=-DMMGR_CARCER_OWNERS=1024u " + a.flags, "-DFETCHCONTENT_SOURCE_DIR_EMBEDDED_TYPES=" + EMBEDDED_TYPES.replace("\\", "/")],
            cwd=ROOT, env=env, stdout=out, stderr=subprocess.STDOUT,
        )
    if configured.returncode != 0:
        print(tail(configure_log, 20), end="")
        return 1
    with open(build_log, "wb") as out:
        # one compile for each processor
        built = subprocess.run(["cmake", "--build", tree, "--parallel", str(os.cpu_count() or 4)], cwd=ROOT, env=env, stdout=out, stderr=subprocess.STDOUT)
    if built.returncode != 0:
        print("\n".join(grep(build_log, "error", 20)))
        return 1
    ran = subprocess.run(["ctest", "--test-dir", tree, "-R", a.tests, "--output-on-failure"], cwd=ROOT, env=env, capture_output=True, text=True, errors="replace")
    print("".join((ran.stdout + ran.stderr).splitlines(keepends=True)[-25:]), end="")
    return ran.returncode


TEST_IMAGE = "orior-test-window"
TIDY_CHECKS = "clang-analyzer-*,bugprone-*,cert-*,concurrency-*,performance-*,misc-*,-misc-include-cleaner,-bugprone-easily-swappable-parameters,-misc-no-recursion"
TIDY_OUT = "build/sonarqube/clang-tidy.txt"
CPPCHECK_OUT = "build/sonarqube/cppcheck.xml"


def cmd_build_image(a):
    """The Linux test image built from ui/test/docker, the one the window's suite runs in and the C analysis runs in."""
    log = os.path.join(BUILD, "image_build.log")
    with open(log, "wb") as out:
        built = subprocess.run(["docker", "build", "-t", TEST_IMAGE, os.path.join(ROOT, "ui", "test", "docker")], cwd=ROOT, stdout=out, stderr=subprocess.STDOUT)
    if built.returncode != 0:
        print(tail(log, 12), end="")
        return 1
    print(tail(log, 1), end="")
    return 0


def cmd_source_tidy(a):
    """clang-tidy with the checks of the clang static analyzer, and cppcheck, over the C sources of the CLI and the
    query. They run in the Linux test image with the words of the build. Their reports go under build/sonarqube, and
    the SonarQube scan imports them."""
    os.makedirs(os.path.join(BUILD, "sonarqube"), exist_ok=True)
    words = "-std=c11 -I deps/mmgr/include -I deps/mmgr/src -I deps/embedded_types/include -DMMGR_ENABLE_DMA=0 -DMMGR_ENABLE_EXTRAM=0 -DMMGR_ALIGN_BYTES=32 -DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1 -DMMGR_CARCER_OWNERS=1024u -DMMGR_CARCER_REGIONS=16u -DMMGR_CARCER_REGION_BYTES=4194304u -DMMGR_CARCER_LARGE_REGION_BYTES=68157440u" + (" -include " + CLI_OWNERS if os.path.isfile(os.path.join(ROOT, *CLI_OWNERS.split("/"))) else "")
    inside = (
        "find %s -name '*.c' -not -path '*/bundle/*' | sort > build/sonarqube/tidy_files.txt"
        " && xargs -a build/sonarqube/tidy_files.txt -P %d -I{} sh -c \"clang-tidy -quiet -checks='%s' {} -- %s 2>/dev/null\" > %s"
        "; cppcheck --quiet --enable=warning,style,performance,portability --std=c11 --language=c --inline-suppr --xml --xml-version=2"
        " -D__clang__=1 -D__GNUC__=13 -DEMBED_WORD_BITS=64 %s --file-list=build/sonarqube/tidy_files.txt --output-file=%s; wc -l < %s"
    ) % (" ".join(a.folders), FRAME_JOBS, TIDY_CHECKS, words, TIDY_OUT, " ".join(re.findall(r"-I \S+|-D\S+", words) + (["--include=" + CLI_OWNERS] if os.path.isfile(os.path.join(ROOT, *CLI_OWNERS.split("/"))) else [])), CPPCHECK_OUT, TIDY_OUT)
    top = ROOT.replace("\\", "/")
    ran = subprocess.run(["docker", "run", "--rm", "-v", top + ":/usr/src", "-w", "/usr/src", TEST_IMAGE, "sh", "-c", inside], cwd=ROOT, capture_output=True, text=True, errors="replace")
    print((ran.stdout + ran.stderr).strip()[-2000:])
    if ran.returncode != 0:
        return 1
    print("clang-tidy: %s, cppcheck: %s" % (TIDY_OUT, CPPCHECK_OUT))
    return 0


def cmd_source_analyze(a):
    """The clang static analyzer over the C sources named, or each source under the folders named. It builds nothing.
    Each finding goes to build/harness/out/analyze.txt, and the call prints the count of each checker."""
    os.makedirs(OUT, exist_ok=True)
    listed = os.path.join(OUT, "analyze.txt")
    checkers = subprocess.run(["clang", "-cc1", "-analyzer-checker-help"], capture_output=True, text=True, errors="replace").stdout
    bound = "security.ArrayBound" if "security.ArrayBound" in checkers else "alpha.security.ArrayBoundV2"
    sources = []
    for named in a.sources:
        full = os.path.join(ROOT, named)
        if os.path.isdir(full):
            sources.extend(os.path.join(folder, name) for folder, _, names in os.walk(full) for name in names if name.endswith(".c"))
        else:
            sources.append(full)

    def findings_of(source):
        how = ["-fsyntax-only", "-ferror-limit=0"] if a.compile_only else ["--analyze", "--analyzer-output", "text", "-Xclang", "-analyzer-checker=" + bound, "-o", os.devnull]
        said = subprocess.run(
            ["clang", *how, "-std=c11", *harness_unity.WINDOW_WORDS, "-I", ROOT, "-I", os.path.join(ROOT, "build", "unity", "src"), "-DUNITY_INCLUDE_DOUBLE", "-DUNITY_NORETURN=_Noreturn", *MMGR_FLAGS, "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", source],
            cwd=ROOT,
            capture_output=True,
            text=True,
            errors="replace",
        )
        types = r"warning|error|note" if a.notes else r"warning|error"
        return [line for line in (said.stdout + said.stderr).splitlines() if re.search(r":\d+:\d+: (?:fatal )?(%s):" % types, line)]

    with concurrent.futures.ThreadPoolExecutor(max_workers=FRAME_JOBS) as pool:
        written = [line for lines in pool.map(findings_of, sources) for line in lines]
    found = written if a.notes else sorted(set(written))
    with open(listed, "w", encoding="utf-8") as out:
        out.write("".join(line + "\n" for line in found))
    counts = {}
    for line in found:
        named = re.search(r"\[([\w.-]+)\]$", line)
        key = named.group(1) if named else "error"
        counts[key] = counts.get(key, 0) + 1
    for key in sorted(counts, key=counts.get, reverse=True):
        print(counts[key], key)
    print("%d findings over %d sources: %s" % (len(found), len(sources), listed))
    return 0


def device_folders(source):
    """The folders of headers for a source of the device or of an example, as include words. A program of the device names
    a header of the engine with no folder. The folders are each folder of the engine, the simulations, the codecs, the
    period and tessera that holds a tracked header. An example gets its own folders too."""
    if not (source.endswith(".cu") or source.startswith(("src/cu/", "examples/"))):
        return []
    tops = ["src/cu/engine", "src/sims/cu", "deps/export/includes/codecs", "deps/base/includes/codecs", "deps/base/includes/formats/dicom", "deps/arto/includes/compute/period", "deps/tessera/includes/compute/tessera"]
    parts = source.split("/")
    if parts[0] == "examples":
        tops.append("/".join(parts[:3]) if len(parts) > 3 else "/".join(parts[:2]))
    listed = subprocess.run(["git", "-C", ROOT, "ls-files", "--recurse-submodules", "--", *("%s/**/*.h" % top for top in tops), *("%s/*.h" % top for top in tops)], capture_output=True, text=True, check=True)
    return sorted({os.path.dirname(name) for name in listed.stdout.splitlines()})


def cmd_source_syntax(a):
    """Each source checked by the compiler alone. A .cu or a .cpp source goes through the C++ compiler as host code with
    no device, as the build of its program gives it. EMBED_CALL leaves out each member that is zero, and so the C++
    check gives no warning for that. The folders of a.include go to the compiler before those of device_folders. The
    errors print before the warnings, and thus the bound of the text cuts no error."""
    status = 0
    warns = ["-W" + named for named in a.warn]
    folders = [word for folder in a.include for word in ("-I", os.path.join(ROOT, *folder.split("/")))]
    for source in a.sources:
        cxx = source.endswith((".cu", ".cpp"))
        own = [word for folder in device_folders(source.replace("\\", "/")) for word in ("-I", os.path.join(ROOT, *folder.split("/")))]
        words = ["c++", "-std=c++20", "-DPLATFORM_DEVICE_ABSENT", "-D__CUDACC_VER_MAJOR__=0", "-D__CUDACC_VER_MINOR__=0", "-Wno-missing-field-initializers", "-x", "c++"] if cxx else ["cc", "-std=c11"]
        said = subprocess.run([*words, "-Wall", "-Wextra", *warns, "-fsyntax-only", *folders, *own, *MMGR_FLAGS, *harness_unity.WINDOW_WORDS, os.path.join(ROOT, source)], capture_output=True, text=True, errors="replace")
        text = said.stdout + said.stderr
        if said.returncode == 0 and not text.strip():
            print("%s: clean" % source)
            continue
        print("%s:" % source)
        lines = [line for line in text.splitlines() if re.search("error|warning", line)]
        found = "\n".join(sorted(lines, key=lambda line: "error:" not in line))
        print(found if warns else found[:20 * 200])
        status = 1
    return status


def cmd_source_tests_syntax(a):
    os.makedirs(OUT, exist_ok=True)
    listed = os.path.join(OUT, "tests_syntax.txt")
    top = os.path.join(ROOT, "utils", "test", "src", "ui")
    unity = os.path.join(ROOT, "build", "unity", "src")
    sources = [
        os.path.join(folder, name)
        for folder, _, names in os.walk(top)
        for name in names
        if name.endswith(".c") and (name != "unity_runner.c")
    ]

    def errors_of(source):
        said = subprocess.run(
            ["clang", "-std=c11", "-fsyntax-only", "-I", ROOT, "-I", unity, "-DUNITY_INCLUDE_DOUBLE", "-DUNITY_NORETURN=_Noreturn", *MMGR_FLAGS, source],
            capture_output=True,
            text=True,
            errors="replace",
        )
        return [line for line in (said.stdout + said.stderr).splitlines() if "error:" in line]

    errors = []
    with concurrent.futures.ThreadPoolExecutor(FRAME_JOBS) as pool:
        for found in pool.map(errors_of, sorted(sources)):
            errors.extend(found)
    with open(listed, "w", encoding="utf-8", newline="\n") as out:
        out.write("".join(line + "\n" for line in errors))
    print(len(errors))
    counts = {}
    for line in errors:
        key = re.sub(r":.*error:", ": ", line)
        counts[key] = counts.get(key, 0) + 1
    for key, count in sorted(counts.items(), key=lambda item: -item[1])[:40]:
        print("%7d %s" % (count, key))
    return 0


def frame_lines(source):
    compiler = os.environ.get("CC", "clang")
    said = subprocess.run(
        [compiler, "--target=x86_64-pc-windows-msvc", "-std=c11", "-O2", "-c", "-o", os.devnull, "-Wframe-larger-than=%d" % FRAME_LARGEST, *harness_unity.WINDOW_WORDS, *MMGR_FLAGS, "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", source],
        capture_output=True, text=True, errors="replace",
    )
    return [line for line in (said.stdout + said.stderr).splitlines() if ("stack frame size" in line) or ("error:" in line)]


def cmd_source_frames(a):
    listed = os.path.join(BUILD, "harness", "frames.txt")
    sources = [os.path.join(folder, name) for top in ("ui/cli/src", "includes/platform") for folder, _, names in os.walk(os.path.join(ROOT, *top.split("/"))) for name in names if name.endswith(".c")]
    with concurrent.futures.ThreadPoolExecutor(max_workers=FRAME_JOBS) as pool:
        found = [line for lines in pool.map(frame_lines, sorted(sources)) for line in lines]
    os.makedirs(os.path.dirname(listed), exist_ok=True)
    with open(listed, "w", encoding="utf-8", newline="\n") as out:
        out.write("".join(line + "\n" for line in found))
    print("\n".join(found))
    print("%d functions, %s" % (len(found), listed))
    return 0


def section_bytes(path):
    said = subprocess.run(["llvm-readobj", "--sections", path], capture_output=True, text=True, errors="replace")
    total = 0
    taking = False
    for line in said.stdout.splitlines():
        if re.search(r"Name: \.(bss|data)\b", line):
            taking = True
        elif "Name:" in line:
            taking = False
        elif taking and "RawDataSize:" in line:
            total += int(line.split()[1])
    return total


def cmd_source_static_sizes(a):
    os.makedirs(OUT, exist_ok=True)
    listed = os.path.join(OUT, "static_sizes.txt")
    with open(a.list, encoding="utf-8") as retained:
        objects = [line.strip() for line in retained if line.strip()]
    sized = sorted((section_bytes(path), path) for path in objects)
    with open(listed, "w", encoding="utf-8", newline="\n") as out:
        out.write("".join("%d %s\n" % pair for pair in sized))
    print("total %.1f MiB" % (sum(size for size, _ in sized) / MIB))
    for size, path in sized[-40:]:
        print("%9.1f MiB  %s" % (size / MIB, path))
    return 0


def cmd_source_static_symbols(a):
    for name in a.names:
        path = os.path.join(BUILD, "cli", "x86_64-pc-windows-msvc", "objects", "ui__cli__src__%s.c.o" % name)
        sections = subprocess.run(["llvm-objdump", "-h", path], capture_output=True, text=True, errors="replace").stdout
        end = next((int(line.split()[2], 16) for line in sections.splitlines() if len(line.split()) > 2 and line.split()[1] == ".bss"), 0)
        symbols = subprocess.run(["llvm-nm", "-n", path], capture_output=True, text=True, errors="replace").stdout
        statics = [(int(parts[0], 16), parts[2]) for parts in (line.split() for line in symbols.splitlines()) if len(parts) == 3 and parts[1] in "bB"]
        sized = [((statics[at + 1][0] if at + 1 < len(statics) else end) - start, symbol) for at, (start, symbol) in enumerate(statics)]
        print("== " + name)
        for size, symbol in sorted(sized, reverse=True)[:6]:
            print("%10.1f KiB  %s" % (size / 1024.0, symbol))
    return 0


def digest(path):
    with open(path, "rb") as retained:
        return hashlib.md5(retained.read()).hexdigest()


FORMAT_BATCH = 200


def cmd_source_format(a):
    os.makedirs(OUT, exist_ok=True)
    # the lattice stays as it is until the window's own computing replaces it
    files = sorted(os.path.join(folder, name) for top in ("ui/gui/src", "ui/cli/src", "ui/query/src", "includes/platform") for folder, _, names in os.walk(os.path.join(ROOT, *top.split("/"))) for name in names if name.endswith((".c", ".h")) and name not in ("lattice.c", "lattice.h"))
    before = {path: digest(path) for path in files}
    # a few at a time, since every file on one command line passes the length Windows takes
    for at in range(0, len(files), FORMAT_BATCH):
        subprocess.run(["clang-format", "-i", *files[at:at + FORMAT_BATCH]], check=True)
    changed = [path for path in files if digest(path) != before[path]]
    with open(os.path.join(OUT, "format_changed.txt"), "w", encoding="utf-8", newline="\n") as out:
        out.write("".join(findroot.rel(path) + "\n" for path in changed))
    print(len(files))
    print(len(changed))
    return 0


def cmd_source_format_only(a):
    """Each C file that the tree changes under the folders, and its kind. A file of the kind format holds the text that
    clang-format gives of its committed text. A file of the kind edited holds other text. A new file has no committed
    text."""
    listed = subprocess.run(["git", "diff", "--name-only", "--diff-filter=d", "--", *a.folders], cwd=ROOT, capture_output=True, text=True,
                            check=True).stdout.split()
    rows = []
    for name in (name for name in listed if name.endswith((".c", ".h"))):
        committed = subprocess.run(["git", "show", "HEAD:" + name], cwd=ROOT, capture_output=True)
        if committed.returncode:
            rows.append(("new", name))
            continue
        formatted = subprocess.run(["clang-format", "--assume-filename=" + name], cwd=ROOT, input=committed.stdout,
                                   capture_output=True, check=True).stdout
        with open(os.path.join(ROOT, *name.split("/")), "rb") as current:
            rows.append(("format" if current.read() == formatted else "edited", name))
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(OUT, "format_only.tsv"), "w", encoding="utf-8", newline="\n") as out:
        out.write("".join("%s\t%s\n" % row for row in rows))
    for kind in ("edited", "new", "format"):
        print("%s: %d" % (kind, sum(1 for row in rows if row[0] == kind)))
    print(os.path.join(OUT, "format_only.tsv"))
    return 0


def source_lines(path):
    """The lines of a C source with their numbers. The call drops blank lines, comment lines and bare braces, and
    folds the whitespace. Thus a run of these lines compares by what it does."""
    folded = []
    with open(path, encoding="utf-8", errors="replace") as source:
        for number, raw in enumerate(source, 1):
            text = " ".join(raw.split())
            if not text or text.startswith("//") or text in ("{", "}", "};", "else"):
                continue
            folded.append((number, text))
    return folded


def cmd_source_repeats(a):
    """The runs of a.lines or more folded lines that two or more places under a.folder hold. A run grows while each
    place continues with the same line. The longest run comes first, with the place of each copy."""
    window = a.lines
    files = sorted(os.path.join(folder, name) for folder, _, names in os.walk(os.path.join(ROOT, *a.folder.split("/"))) for name in names if name.endswith(".c"))
    per_file = {path: source_lines(path) for path in files}
    windows = {}
    for path, folded in per_file.items():
        for at in range(len(folded) - window + 1):
            windows.setdefault("\n".join(text for _, text in folded[at:at + window]), []).append((path, at))
    seen = set()
    runs = []
    for key, places in windows.items():
        if len(places) < 2 or places[0] in seen:
            continue
        length = window
        partners = places
        while True:
            advanced = [(path, at + 1) for path, at in partners]
            keys = set()
            for path, at in advanced:
                folded = per_file[path]
                if at + window > len(folded):
                    keys = None
                    break
                keys.add("\n".join(text for _, text in folded[at:at + window]))
            if keys is None or len(keys) != 1 or len(windows.get(next(iter(keys)), [])) < len(partners):
                break
            partners = advanced
            length += 1
            seen.update(partners)
        seen.update(places)
        runs.append((length, places))
    runs.sort(key=lambda run: -run[0])
    repeated = 0
    for length, places in runs:
        repeated += length * (len(places) - 1)
        spots = ", ".join("%s:%d" % (findroot.rel(path), per_file[path][at][0]) for path, at in places)
        print("%3d lines x%d: %s" % (length, len(places), spots))
    print("repeated lines: %d in %d runs" % (repeated, len(runs)))
    return 0


UNREACHED_DEFINITION = re.compile(r"^(?:static\s+|EMBED_INLINE\s+)*[A-Za-z_][\w \t\*]*?\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*\n\{", re.M)
UNREACHED_PROTOTYPE = re.compile(r"^[A-Za-z_][\w \t\*]*?\b[A-Za-z_]\w*\s*\([^;{}]*\)\s*;", re.M)


def code_of(text):
    """The text with its comments and the insides of its strings and characters blanked, each line kept in its place."""
    def blank(match):
        return re.sub(r"[^\n]", " ", match.group(0))

    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', blank, text, flags=re.S)


UNREACHED_TABLE = re.compile(r"\b([A-Za-z_]\w*)\s+EMBED_UNUSED\s*=\s*\{(.*?)\};", re.S)
UNREACHED_ROOTS = ("main", "wmain", "WinMain", "wWinMain", "DllMain")


def body_end(text, opened):
    """The place past the brace that closes the one at `opened`."""
    depth = 0
    for at in range(opened, len(text)):
        if text[at] == "{":
            depth += 1
        elif text[at] == "}":
            depth -= 1
            if depth == 0:
                return at + 1
    return len(text)


def cmd_source_unreached(a):
    """Each function defined in a C file under a.folder that no path from a program's main reaches. A body reaches each
    function it names, and each function that a table's member holds where it reads the member as table.member. Data
    outside every body reaches each function it names, as a table of handlers does. The product is ui/ and includes/,
    and a test reaches nothing. The list goes to build/harness/out/unreached.txt, by file, and the count to the screen."""
    product = [os.path.join(ROOT, *top.split("/")) for top in ("ui", *INCLUDES_TOPS)]
    texts = {}
    for top in product:
        for folder, _, names in os.walk(top):
            for name in names:
                if name.endswith((".c", ".h", ".cu")):
                    path = os.path.join(folder, name)
                    with open(path, encoding="utf-8", errors="replace") as source:
                        texts[path] = code_of(source.read())
    # each definition with its body, each table's members, and the names that file-scope data holds
    bodies = {}
    places = {}
    members = {}
    held = set()
    for path, text in texts.items():
        for table in UNREACHED_TABLE.finditer(text):
            for member, target in re.findall(r"\.([A-Za-z_]\w*)\s*=\s*([A-Za-z_]\w*)", table.group(2)):
                members[(table.group(1), member)] = target
        spans = []
        for match in UNREACHED_DEFINITION.finditer(text):
            opened = match.end() - 1
            end = body_end(text, opened)
            name = match.group(1)
            bodies.setdefault(name, []).append(text[opened:end])
            places.setdefault(name, (path, text.count("\n", 0, match.start(1)) + 1))
            spans.append((match.start(), end))
        outside = []
        last = 0
        for start, end in spans:
            outside.append(text[last:start])
            last = end
        outside.append(text[last:])
        # a prototype and a table name a function and reach none
        data = UNREACHED_PROTOTYPE.sub("", UNREACHED_TABLE.sub("", "".join(outside)))
        held.update(re.findall(r"[A-Za-z_]\w*", data))
    # The walk from each main and each function that data holds, through each body's names and table members
    reached = set()
    waiting = [name for name in bodies if (name in UNREACHED_ROOTS) or (name in held)]
    while waiting:
        name = waiting.pop()
        if name in reached:
            continue
        reached.add(name)
        for body in bodies.get(name, []):
            for table, member in re.findall(r"\b([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)", body):
                target = members.get((table, member))
                if (target is not None) and (target not in reached):
                    waiting.append(target)
            for word in set(re.findall(r"[A-Za-z_]\w*", body)):
                if (word in bodies) and (word not in reached):
                    waiting.append(word)
    wanted = os.path.join(ROOT, *a.folder.split("/"))
    found = []
    for name, (path, line) in places.items():
        if path.startswith(wanted) and path.endswith(".c") and (name not in reached) and \
                name not in ("if", "while", "for", "switch", "return", "sizeof"):
            found.append((findroot.rel(path), line, name))
    found.sort()
    out = os.path.join(ROOT, "build", "harness", "out", "unreached.txt")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as listing:
        for path, line, name in found:
            listing.write("%s:%d %s\n" % (path, line, name))
    files = len({path for path, _, _ in found})
    print("unreached: %d functions in %d files under %s, listed in %s" % (len(found), files, a.folder, findroot.rel(out)))
    return 0


def bound_names(listed):
    """The names that a parameter list or a destructure pattern binds. The value of a default and a renamed key are
    reads, and the call does not count them as names that bind."""
    listed = re.sub(r"=[^,{}\[\]]*", "", listed)
    listed = re.sub(r"[A-Za-z_$][\w$]*\s*:", "", listed)
    return set(re.findall(r"[A-Za-z_$][\w$]*", listed))


def family_of(path, files):
    """The split that holds a module: `run` for run.js, and for run/panel.js where run.js is also in the files. Any
    other module is a split alone. The check compares the top-level names of the modules of one split only. Two
    modules of different splits can share a name."""
    stem = os.path.splitext(path)[0]
    folder = os.path.dirname(path)
    return folder if folder + ".js" in files else stem


CELL_TAKE = re.compile(r"persistent_buf_alloc\(|\bplatform_cell_(?:taken|cleared)\(")
CELL_RELEASE = re.compile(r"\b(?:buf_release|platform_cell_released)\(\s*(?:\(void \*\)\s*(?:\(uintptr_t\)\s*)?)?([A-Za-z_][\w>.\[\]-]*)")
# the lines that a take of the platform has at max, its tier among them
CELL_TAKE_LINES = 5
CELL_SOURCES = (".c", ".cpp", ".cu", ".h")
CELL_OWNER = re.compile(r"(g_\w+_owner|args->owner|owner)\s*\)")
CELL_FUNCTION = re.compile(r"^(?:static |EMBED_INLINE |[A-Za-z_][\w *]*\b)[\w *]*?\b([A-Za-z_]\w*)\s*\([^;]*$")
CELL_ASSIGN = re.compile(r"(?<![=!<>])=(?!=)")
# a store of a name into a member, an element, a dereference or a file-scope variable, not a designated argument
CELL_STORE = r"(?:\w+(?:->|\.)\w+(?:\[[^\]]*\])?|\w+\[[^\]]*\]|\*\s*\w+|\b[sg]_\w+)\s*=\s*\(?(?:\([^()]*\)\s*)?%s\s*[;,)]"


def cell_functions(lines):
    """Each function of a C source as (name, first line, last line). The braces from the line after the signature
    give the body. The name is the last identifier before the parenthesis of the signature."""
    found = []
    name = None
    depth = 0
    start = 0
    for at, text in enumerate(lines):
        stripped = text.rstrip()
        if depth == 0:
            match = CELL_FUNCTION.match(stripped)
            if match and not stripped.endswith(";") and not stripped.startswith(("typedef", "#", "//", "struct ", "EMBED_TABLE")):
                name = match.group(1)
            if stripped == "{" and name is not None:
                depth = 1
                start = at
                continue
            if stripped.startswith("}") or stripped.endswith(";"):
                name = name if (stripped and not stripped.endswith(";")) else None
            continue
        depth += text.count("{") - text.count("}")
        if depth <= 0:
            found.append((name, start, at))
            name = None
            depth = 0
    return found


def cell_persistent(lines, at):
    """1 where line `at` begins a persistent take: a take of the guard, or a take of the platform whose call names
    PLATFORM_TIER_PERSISTENT. A comment and a declaration are no take."""
    match = CELL_TAKE.search(lines[at])
    if match is None or lines[at].lstrip().startswith(("//", "*", "/*")):
        return False
    if match.group(0).startswith("persistent"):
        return True
    call = "\n".join(lines[at:at + CELL_TAKE_LINES])[match.end():]
    depth = 1
    for place, letter in enumerate(call):
        depth += (letter == "(") - (letter == ")")
        if depth == 0:
            return "PLATFORM_TIER_PERSISTENT" in call[:place]
    return False


def cell_target(lines, at):
    """The target of the take at line `at`: the text before the `=` on that line or the lines above, without its
    declaration. The target is `literal` for a take in a brace initializer. It is `` for a take that goes straight
    to a call or to the return."""
    joined = ""
    for back in range(0, 4):
        text = lines[at - back].strip() if at - back >= 0 else ""
        # a line above that ends a statement or opens a brace is another statement's: the take's own begins after it
        if (back > 0) and text.endswith(("{", ";", "}")):
            break
        joined = text + " " + joined
        if (back > 0) and (CELL_ASSIGN.search(text) or text.endswith(",")):
            break
    head = CELL_TAKE.split(joined)[0]
    if "return " in head:
        return "return"
    assigned = CELL_ASSIGN.search(head)
    if assigned is None:
        return "literal" if head.rstrip().endswith(("{", ",")) else ""
    left = head[:assigned.start()].strip()
    # the declaration's type words stripped: the last word, with its member path, is the target
    words = re.split(r"\s+", left)
    return words[-1].strip("*") if words else ""


def cell_type(body, target):
    """The escape class of the cell of a take in its function, in the terms of escape analysis.

    `local`: the function releases the name and gives it to no callee.
    `local argument`: the function gives the name to a callee, then releases it.
    `stored`: the target is a member or a file-scope variable.
    `returned`: the function returns the name, or keeps it past its end.

    `argument`: the function gives the name to a callee and does not release it.
    `unreleased`: the function does not release, keep, return or give the name.
    `literal`: the take is in a brace initializer.
    `unknown`: the call reads no name."""
    if target == "return":
        return "returned"
    if target in ("literal", ""):
        return target or "unknown"
    if "->" in target or "." in target or target.startswith("s_") or target.startswith("g_") or target.startswith("*"):
        return "stored"
    released = any(match.group(1) == target for text in body for match in CELL_RELEASE.finditer(text))
    name = re.escape(target)
    store = re.compile(CELL_STORE % name)
    others = [text for text in body if not CELL_TAKE.search(text) and not re.search(r"\b(?:buf_release|platform_cell_released)\b", text)]
    returned = any(re.search(r"return\s+\(?\s*" + name + r"\b", text) or store.search(text) or re.search(r"EXCHANGE\w*\(.*\b" + name + r"\s*\)", text) for text in others)
    if returned:
        return "returned"
    # the name passed to a callee, as a designated argument or a plain one: the callee may retain it
    argument = any(re.search(r"(?:\.\w+\s*=\s*|[(,]\s*)\(?(?:\([^()]*\)\s*)?" + name + r"\s*[,)]", text) for text in others)
    if released:
        return "local" if not argument else "local argument"
    return "argument" if argument else "unreleased"


def cmd_source_cells(a):
    """Each persistent take under a.folder, with its function, its owner and its target. The row also gives where the
    function releases the target, and the escape class of the cell. The rows go to build/harness/out/cells.tsv, and
    the call counts the classes."""
    root = os.path.join(ROOT, *a.folder.split("/"))
    files = sorted(os.path.join(folder, name) for folder, _, names in os.walk(root) for name in names if name.endswith(CELL_SOURCES))
    rows = []
    for path in files:
        with open(path, encoding="utf-8", errors="replace") as source:
            lines = source.read().split("\n")
        functions = cell_functions(lines)
        for at in range(len(lines)):
            if not cell_persistent(lines, at):
                continue
            function = next(((name, start, end) for name, start, end in functions if start <= at <= end), ("", at, at))
            body = lines[function[1]:function[2] + 1]
            target = cell_target(lines, at)
            owner = CELL_OWNER.search(" ".join(lines[at:at + 3]))
            releases = [str(function[1] + offset + 1) for offset, line in enumerate(body) if any(match.group(1) == target for match in CELL_RELEASE.finditer(line))]
            rows.append((os.path.relpath(path, ROOT).replace("\\", "/"), at + 1, function[0], owner.group(1) if owner else "", target, cell_type(body, target), " ".join(releases)))
    os.makedirs(OUT, exist_ok=True)
    listed = os.path.join(OUT, "cells.tsv")
    with open(listed, "w", encoding="utf-8", newline="\n") as out:
        out.write("file\tline\tfunction\towner\ttarget\tescape class\treleased at\n")
        out.write("".join("\t".join(str(field) for field in row) + "\n" for row in rows))
    classes = {}
    for row in rows:
        classes[row[5]] = classes.get(row[5], 0) + 1
    print("\n".join("%6d %s" % (count, name) for name, count in sorted(classes.items(), key=lambda pair: -pair[1])))
    print("%d takes, %s" % (len(rows), listed))
    return 0


# The loops that step one byte at a time over a text. The loop's variable or pointer moves by 1. Its condition or body
# reads a character at that variable. The compiler gives the types. Thus a typedef of a character counts, and an index
# into words does not
BYTE_LOOP_MATCHERS = [
    "set output diag",
    "set bind-root false",
    'let step anyOf(unaryOperator(anyOf(hasOperatorName("++"), hasOperatorName("--")), hasUnaryOperand(ignoringParenImpCasts('
    'declRefExpr(to(varDecl().bind("v")))))), binaryOperator(anyOf(hasOperatorName("+="), hasOperatorName("-=")), hasLHS('
    'ignoringParenImpCasts(declRefExpr(to(varDecl().bind("v"))))), hasRHS(ignoringParenImpCasts(integerLiteral(equals(1))))))',
    'let named expr(anyOf(ignoringParenImpCasts(declRefExpr(to(varDecl(equalsBoundNode("v"))))), hasDescendant(declRefExpr('
    'to(varDecl(equalsBoundNode("v")))))))',
    'let access expr(anyOf(arraySubscriptExpr(hasBase(hasType(pointsTo(isAnyCharacter()))), hasIndex(named)), '
    'arraySubscriptExpr(hasBase(allOf(hasType(pointsTo(isAnyCharacter())), named))), unaryOperator('
    'hasOperatorName("*"), hasUnaryOperand(allOf(hasType(pointsTo(isAnyCharacter())), named)))))',
    "let reads anyOf(access, hasDescendant(access))",
    "match stmt(isExpansionInMainFile(), anyOf(forStmt(hasIncrement(step), anyOf(hasCondition(reads), hasBody(reads))), "
    "whileStmt(hasBody(hasDescendant(step)), anyOf(hasCondition(reads), hasBody(reads))), doStmt(hasBody(hasDescendant("
    'step)), anyOf(hasCondition(reads), hasBody(reads))))).bind("loop")',
]

# What a byte loop's text does, the first class that holds. The classes are a copy, a compare of two texts, a fill and a
# count. Then a search or a skip that ends at a byte, and else a step of the loop's own work
BYTE_LOOP_CLASSES = [
    ("copy", re.compile(r"(\w+\s*\[[^\]]+\]|\*\s*\w+)\s*=\s*[\w>.\-]+\s*\[[^\]]+\]\s*;|\*\s*\w+\s*=\s*\*\s*\w+\s*;")),
    ("compare", re.compile(r"\[[^\]]+\]\s*[!=]=\s*[\w>.\-()]+\s*\[[^\]]+\]")),
    ("fill", re.compile(r"\[[^\]]+\]\s*=\s*(?:0|0u|'[^']+'|\w+)\s*;")),
    ("count", re.compile(r"\bif\s*\([^;{]*\[[^\]]+\][^;{]*\)\s*\{?\s*\w+\s*\+=\s*1")),
    ("search", re.compile(r"\b(?:break|return)\b|\[[^\]]+\]\s*[!=]=\s*'")),
]


def byte_loop_target(path):
    """The target a source parses under: Linux's for a POSIX or Linux source, Apple's for a Darwin one, else the host's."""
    named = path.replace("\\", "/")
    if "/posix/" in named or "/linux/" in named or named.endswith("_linux.c") or "/x11" in named:
        return ["--target=x86_64-unknown-linux-gnu"]
    if "/darwin/" in named or "/macos/" in named or named.endswith("_darwin.c"):
        return ["--target=arm64-apple-darwin"]
    return []


def byte_loop_text(lines, at):
    """The loop that starts on the line `at`, from its head to its closing brace or its first statement's end."""
    depth = 0
    opened = False
    taken = []
    for text in lines[at:at + 400]:
        taken.append(text)
        code = re.sub(r"//.*|'(?:\\.|[^'])*'|\"(?:\\.|[^\"])*\"", "", text)
        depth += code.count("{") - code.count("}")
        opened = opened or ("{" in code)
        if opened and depth <= 0:
            break
        if not opened and code.rstrip().endswith(";") and not code.lstrip().startswith(("for", "while")):
            break
    return taken


def byte_loop_plain(text):
    """The MMgr call that a byte loop is whole, where its body is one plain statement. That statement is a copy, a
    fill, a compare, a skip, a search or a count of one byte. An empty answer is a loop with work of its own in it."""
    code = re.sub(r"//[^\n]*", "", "\n".join(text))
    code = re.sub(r"\s+", " ", code).strip()
    head = re.match(r"(for|while)\s*\((.*?)\)\s*(\{.*\}|;)$", code)
    if head is None:
        return ""
    kind, condition, body = head.group(1), head.group(2), head.group(3)
    # the condition of a for: its middle part, between its two semicolons at the top level
    if kind == "for":
        parts = condition.split(";")
        if len(parts) != 3:
            return ""
        condition = parts[1]
    inner = body.strip("{} ;").strip()
    statements = [part.strip() for part in inner.split(";") if part.strip()]
    step = r"^(?:\w+\s*(?:\+=|-=)\s*1\w*|\w+\s*(?:\+\+|--)|(?:\+\+|--)\s*\w+)$"
    subscript = r"[\w>.\-]+\s*\[[^\]]+\]"
    if kind == "while":
        work = [part for part in statements if not re.match(step, part)]
        if len(statements) == len(work):
            return ""
        statements = work
    if not statements:
        if re.search(subscript + r"\s*[!=]=\s*" + subscript, condition):
            return "compare: cellul.diff"
        return "skip or search: cellul.chr, span, span_not, ascii.in" if re.search(subscript, condition) else ""
    if len(statements) != 1:
        return ""
    one = statements[0]
    if re.match(r"^" + subscript + r"\s*=\s*" + subscript + r"$", one):
        return "copy: memor.cpy"
    if re.match(r"^" + subscript + r"\s*=\s*[^\[\]()]+$", one):
        return "fill: memor.set"
    if re.match(r"^if\s*\(.*" + subscript + r".*\)\s*\{?\s*\w+\s*(?:\+=\s*1\w*|\+\+)\s*\}?$", one):
        return "count: cellul.chr jumps"
    return ""


# The catalogs of the messages. The first is that of export, which each program joins with its own. Each other has the
# folders of its program. This repository has no catalog of its own
MESSAGES_SHARED = "deps/export/includes/text/messages/catalogs"
# the includes of orior and of each dep
INCLUDES_TOPS = ("includes", "deps/export/includes", "deps/base/includes", "deps/tessera/includes", "deps/arto/includes")
MESSAGES_PROGRAMS = ()
# The ID of a command_line_message call, or the expression of the id of a MessageCfg. A choice between two IDs has each of
# its literals read as an ID
MESSAGE_NAMED = re.compile(r'command_line_message\(\s*"([^"]+)"|MessageCfg\)\{\s*\.id = ([^,]+),', re.S)
# a string literal on one line. A quote in a character literal starts no string
MESSAGE_LITERAL = re.compile(r'(?<!\')"((?:[^"\\\n]|\\.)*)"')
MESSAGE_VALUE = re.compile(r"\{([^{}]+)\}")
# the catalog ID of a text member of commands.json
COMMANDS_TEXT = re.compile(r'"(?:label|title|input|hint|dark|light)": "([^"]+)"')


def message_catalog(path):
    """The messages of one catalog, each ID and its text."""
    import json
    with open(path, encoding="utf-8") as catalog:
        return json.load(catalog).get("messages", {})


def messages_named(tops):
    """What the code and the commands.json under the folders `tops` name. That is each ID with the first file that names
    it, and each string literal of the code."""
    named = {}
    literals = set()
    for top in tops:
        for folder, _, names in os.walk(os.path.join(ROOT, *top.split("/"))):
            for name in names:
                if not (name.endswith((".c", ".h")) or name == "commands.json"):
                    continue
                path = os.path.join(folder, name)
                with open(path, encoding="utf-8", errors="replace") as source:
                    text = source.read()
                if name == "commands.json":
                    # each text member is an ID that the read of the commands takes the text of
                    for found in COMMANDS_TEXT.finditer(text):
                        named.setdefault(found.group(1), findroot.rel(path))
                    continue
                for found in MESSAGE_NAMED.finditer(text):
                    for ident in [found.group(1)] if found.group(1) else MESSAGE_LITERAL.findall(found.group(2)):
                        named.setdefault(ident, findroot.rel(path))
                literals.update(MESSAGE_LITERAL.findall(text))
    return named, literals


def messages_translated(folder, english):
    """The faults of the translations in the catalogs of `folder`, against the messages `english` of the same folder."""
    lines = []
    full = os.path.join(ROOT, *folder.split("/"))
    for name in sorted(os.listdir(full)):
        if not name.endswith(".json") or name == "en.json":
            continue
        for ident, text in sorted(message_catalog(os.path.join(full, name)).items()):
            if ident not in english:
                lines.append("foreign\t%s/%s\t%s" % (folder, name, ident))
            elif set(MESSAGE_VALUE.findall(text)) != set(MESSAGE_VALUE.findall(english[ident])):
                lines.append("differs\t%s/%s\t%s" % (folder, name, ident))
    return lines


def cmd_source_messages(a):
    """The check of each ID that the code names. An ID of includes must be in the catalog of includes. An ID of a
    program must be in that catalog or in the program's own.

    `absent`: the code names the ID, and no catalog that it reads holds it.
    `twice`: the catalog of a program holds an ID that the catalog of includes holds.
    `unused`: a catalog holds the ID, and no code that reads the catalog names it.
    `foreign`: a translation holds an ID that English does not hold.
    `differs`: the names in braces of a translation are not those of English.

    The listing goes to build/harness/out/messages.txt. The answer is 1 for any fault but `unused`."""
    os.makedirs(OUT, exist_ok=True)
    shared = message_catalog(os.path.join(ROOT, *MESSAGES_SHARED.split("/"), "en.json"))
    named, used = messages_named(INCLUDES_TOPS)
    count = len(named)
    lines = ["absent\t%s\t%s" % (ident, named[ident]) for ident in sorted(named) if ident not in shared]
    used |= set(named)
    lines += messages_translated(MESSAGES_SHARED, shared)
    unused = []
    total = len(shared)
    for folder, tops in MESSAGES_PROGRAMS:
        english = message_catalog(os.path.join(ROOT, *folder.split("/"), "en.json")) if folder else {}
        named, literals = messages_named(tops)
        count += len(named)
        total += len(english)
        lines += ["absent\t%s\t%s" % (ident, named[ident]) for ident in sorted(named) if ident not in english and ident not in shared]
        lines += ["twice\t%s\t%s" % (folder, ident) for ident in sorted(english) if ident in shared]
        # a literal that is an ID counts as a use, as a field of a call can carry the ID to its message
        literals |= set(named)
        unused += ["unused\t%s\t%s" % (folder, ident) for ident in sorted(english) if ident not in literals]
        used |= literals
        if folder:
            lines += messages_translated(folder, english)
    unused += ["unused\t%s\t%s" % (MESSAGES_SHARED, ident) for ident in sorted(shared) if ident not in used]
    with open(os.path.join(OUT, "messages.txt"), "w", encoding="utf-8", newline="\n") as out:
        out.write("".join(line + "\n" for line in lines + unused))
    print("messages: %d IDs in English, %d of includes, %d named in the code, %d faults, %d unused"
          % (total, len(shared), count, len(lines), len(unused)))
    for line in (lines + unused)[:40]:
        print("  " + line)
    return 1 if lines else 0


def cmd_source_byte_loops(a):
    """Each loop under the folders that steps one byte at a time over a text, as the compiler types it. Each goes to
    build/harness/out/byte_loops.tsv with its class and its head, and the call prints the count of each class."""
    sources = []
    for named in a.folders:
        full = os.path.join(ROOT, *named.split("/"))
        if os.path.isfile(full):
            sources.append(full)
            continue
        for folder, folders, names in os.walk(full):
            folders[:] = [name for name in folders if os.path.join(folder, name) not in [os.path.join(ROOT, *skip.split("/")) for skip in a.skip]]
            sources.extend(os.path.join(folder, name) for name in names if name.endswith(".c"))
    query = toolchain_where.where("llvm", "clang-query")
    if query is None:
        return 1
    words = [word for matcher in BYTE_LOOP_MATCHERS for word in ("-c", matcher)]

    def loops_of(source):
        said = subprocess.run(
            [query, *words, source, "--", "-std=c11", "-I", ROOT, "-I", os.path.join(ROOT, "build", "unity", "src"), "-DUNITY_INCLUDE_DOUBLE",
             "-DUNITY_NORETURN=_Noreturn", *MMGR_FLAGS, "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", "-DBLOCK_PARTS_OWN(part_)=part_(THEME_IMAGE,1u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,2u)part_(WORDMARK_FLIGHT,2u)part_(WORDMARK_WORK,1u)",
             *byte_loop_target(source)],
            cwd=ROOT, capture_output=True, text=True, errors="replace",
        )
        lines = [int(found.group(1)) for found in re.finditer(r":(\d+):\d+: note: \"loop\" binds here", said.stdout + said.stderr)]
        failed = re.search(r": (?:fatal )?error:", said.stdout + said.stderr) is not None
        return source, sorted(set(lines)), failed

    with concurrent.futures.ThreadPoolExecutor(max_workers=FRAME_JOBS) as pool:
        found = list(pool.map(loops_of, sorted(sources)))
    rows = []
    for source, lines_at, _ in found:
        if not lines_at:
            continue
        with open(source, encoding="utf-8", errors="replace") as read:
            lines = read.read().split("\n")
        for line in lines_at:
            text = byte_loop_text(lines, line - 1)
            joined = " ".join(part.strip() for part in text)
            body = re.sub(r"//[^\n]*", "", "\n".join(text))
            kind = next((name for name, pattern in BYTE_LOOP_CLASSES if pattern.search(body)), "step")
            plain = byte_loop_plain(text)
            rows.append((os.path.relpath(source, ROOT).replace("\\", "/"), line, kind, plain, len(text), joined[:240]))
    os.makedirs(OUT, exist_ok=True)
    listed = os.path.join(OUT, "byte_loops.tsv")
    plains = {}
    for row in rows:
        if row[3]:
            plains[row[3]] = plains.get(row[3], 0) + 1
    print("plain loops, each one MMgr call whole:")
    print("\n".join("%6d %s" % (count, name) for name, count in sorted(plains.items(), key=lambda pair: -pair[1])))
    print("loops with work of their own, by what the work reads as:")
    with open(listed, "w", encoding="utf-8", newline="\n") as out:
        out.write("file\tline\tclass\tplain\tlines\tloop\n")
        out.write("".join("\t".join(str(field) for field in row) + "\n" for row in rows))
    kinds = {}
    for row in rows:
        if not row[3]:
            kinds[row[2]] = kinds.get(row[2], 0) + 1
    print("\n".join("%6d %s" % (count, name) for name, count in sorted(kinds.items(), key=lambda pair: -pair[1])))
    unparsed = [os.path.relpath(source, ROOT).replace("\\", "/") for source, _, failed in found if failed]
    for source in unparsed:
        print("  not parsed whole: %s" % source)
    print("%d loops over %d sources, %d not parsed whole: %s" % (len(rows), len(sources), len(unparsed), listed))
    return 0


def register(sub):
    """The build and source groups' commands added to harness.py's subparsers."""
    group = sub.add_parser("build", help="the window's program and MMgr's suites built")
    build = group.add_subparsers(dest="command", required=True)
    p = build.add_parser("gui", help="the window's release program, every window running from it ended first")
    p.set_defaults(fn=cmd_build_gui)
    p = build.add_parser("cli", help="the command line's program, its debug information next to it, every window ended first")
    p.add_argument("target", nargs="?", default="", help="the target triple, the host's where none is named")
    p.set_defaults(fn=cmd_build_cli)
    p = build.add_parser("tessera", help="the system's tessera daemon and tessera_run, built and published to build/tessera_host")
    p.set_defaults(fn=cmd_build_tessera)
    p = build.add_parser("mmgr", help="MMgr's Unity suites built and the accuracy suites run")
    p.add_argument("--suffix", default="", help="the build tree's suffix under build/mmgr_tests")
    p.add_argument("--flags", default="", help="C flags past the tree's own")
    p.add_argument("--tests", default=".", help="the suites run, as ctest matches their names; every suite built by default")
    p.set_defaults(fn=cmd_build_mmgr)
    p = build.add_parser("image", help="the Linux test image built from ui/test/docker")
    p.set_defaults(fn=cmd_build_image)

    group = sub.add_parser("source", help="the C sources read by the compiler and the linker's tools")
    source = group.add_subparsers(dest="command", required=True)
    p = source.add_parser("syntax", help="each C, C++ or CUDA source checked by the compiler alone, nothing built")
    p.add_argument("sources", nargs="+", help="repository-relative")
    p.add_argument("--warn", action="append", default=[], help="a warning more, as conversion for -Wconversion, each finding written in full")
    p.add_argument("--include", action="append", default=[], metavar="FOLDER", help="a folder of headers, from the top of the tree")
    p.set_defaults(fn=cmd_source_syntax)
    p = source.add_parser("tests-syntax", help="every ui test's C file checked, the errors to build/harness/out/tests_syntax.txt")
    p.set_defaults(fn=cmd_source_tests_syntax)
    p = source.add_parser("frames", help="each CLI function whose stack frame is 64 KB or more, to build/harness/frames.txt")
    p.set_defaults(fn=cmd_source_frames)
    p = source.add_parser("static-sizes", help="each object's .bss and .data bytes, to build/harness/out/static_sizes.txt")
    p.add_argument("list", help="a file naming one object a line")
    p.set_defaults(fn=cmd_source_static_sizes)
    p = source.add_parser("static-symbols", help="the zero-filled statics of CLI objects, largest first")
    p.add_argument("names", nargs="+", help="the source's name under ui/cli/src, without .c")
    p.set_defaults(fn=cmd_source_static_symbols)
    p = source.add_parser("format", help="clang-format over ui/gui/src, ui/cli/src, ui/query/src and includes/platform, the files changed listed")
    p.set_defaults(fn=cmd_source_format)
    p = source.add_parser("format-only", help="each changed C file as format, edited or new against clang-format of its committed text, to build/harness/out/format_only.tsv")
    p.add_argument("folders", nargs="*", default=["."], help="the folders or files read, from the top of the tree")
    p.set_defaults(fn=cmd_source_format_only)
    p = source.add_parser("repeats", help="the runs of C lines located in two or more places under the folder, the longest first")
    p.add_argument("folder", nargs="?", default="deps/window/includes/window", help="the folder read, from the top of the tree")
    p.add_argument("lines", nargs="?", type=int, default=6, help="the fewest folded lines a run has")
    p.set_defaults(fn=cmd_source_repeats)
    p = source.add_parser("unreached", help="each function under the folder that no code of the product reaches, to build/harness/out/unreached.txt")
    p.add_argument("folder", nargs="?", default="ui", help="the folder read, from the top of the tree")
    p.set_defaults(fn=cmd_source_unreached)
    p = source.add_parser("cells", help="every persistent take under the folder with its function, target, releases and escape class, to build/harness/out/cells.tsv")
    p.add_argument("folder", nargs="?", default="ui/cli/src", help="the folder under the tree to read, ui/cli/src by default")
    p.set_defaults(fn=cmd_source_cells)
    p = source.add_parser("byte-loops", help="each loop that steps one byte at a time over a text, to build/harness/out/byte_loops.tsv")
    p.add_argument("folders", nargs="*", default=["ui", "includes"], help="the folders or sources read, from the top of the tree")
    p.add_argument("--skip", nargs="*", default=[], help="the folders under them left out")
    p.set_defaults(fn=cmd_source_byte_loops)
    p = source.add_parser("messages", help="each message ID that the code names checked against the catalogs that it reads, to build/harness/out/messages.txt")
    p.set_defaults(fn=cmd_source_messages)
    p = source.add_parser("analyze", help="the clang static analyzer over the sources or folders named, its findings under build/harness/out")
    p.add_argument("sources", nargs="+", help="C sources or folders, from the top of the tree")
    p.add_argument("--notes", action="store_true", help="each finding's path through the code written after it")
    p.add_argument("--compile-only", action="store_true", help="the compiler's errors and warnings alone, with no analysis")
    p.set_defaults(fn=cmd_source_analyze)
    p = source.add_parser("tidy", help="clang-tidy with the static analyzer, and cppcheck, in the Linux image, their reports under build/sonarqube")
    p.add_argument("--folders", nargs="+", default=["ui/cli/src", "ui/query/src", "includes/platform"], help="the folders read, from the top of the tree")
    p.set_defaults(fn=cmd_source_tidy)
    harness_rename.register(source)
    harness_move.register(source)
    harness_change.register_source(source)
    harness_includes.register(source)
    harness_reaches.register(source)
