# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py cli test: impero's Unity suites generated, built and run.

    harness.py cli test [name...]
    harness.py cli test --sanitize address|thread|undefined|memory|leak|hwaddress
    harness.py cli test --cases name

    harness.py cli coverage build
    harness.py cli coverage test
    harness.py cli coverage report

The first runs every suite, or the suites named. With --sanitize, it builds and runs the same under that sanitizer,
and a report fails its suite. With --cases, it prints what the generator registers in a suite, and what it would skip.
The coverage build builds the library, the suites, the program and the window with --coverage. The coverage test runs
the suites built for coverage. The coverage report merges their counts through gcovr into
build/sonarqube/coverage.xml.

A suite is a directory test_<name>/ under utils/test, at the place of its source, as harness_mirror.py writes it. It
holds one test_<name>.c with file-scope `void test_<case>(void)` cases, and the generated unity_runner.c beside it. Each
suite links the library. A suite under utils/test/ui/gui links the window's archive ahead of it. The harness builds that
archive for a run that holds such a suite.

The generator reads case names out of the source text: a function it does not collect never runs and the suite still
passes. The command reports a near miss, which fails the run. It fetches Unity once into build/unity at the tag that MMgr's suites pin.
"""

import collections
import concurrent.futures
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import toolchain_where  # noqa: E402

ROOT = None
UNITY_REPOSITORY = "https://github.com/ThrowTheSwitch/Unity.git"
UNITY_TAG = "v2.6.1"
GENERATED_RUNNER = "unity_runner.c"
SUITES = os.path.join("utils", "test", "src", "ui", "cli", "unit")
# The folder that holds every suite: the unit folder, and each suite that harness_mirror.py writes at the place of
# its source
SUITES_FOUND = os.path.join("utils", "test")
TREE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# the deps whose suites link the library of the programs. LStar is a dep that a checkout can leave out
SUITE_DEPS = ("export", "base", "window", "LStar")
# the support of the suites of the command line, over the support of export that each suite links
SUPPORT = os.path.join(SUITES, "support", "cli_unity.c")
# The suffix of a coverage build's folders, as ORIOR_COVERAGE names them in ui/cli/build.sh.
COVERAGE = "-coverage"
# The folder of the suites of the window's sources. Such a suite links the window's archive ahead of the library, as
# `ui/cli/build.sh window-library` builds it
WINDOW_SUITES = os.path.join(SUITES_FOUND, "ui", "gui")
# the includes of orior and of each dep, from which an include names a header
INCLUDES_TOPS = ("includes", "deps/export/includes", "deps/base/includes", "deps/window/includes", "deps/arto/includes", "deps/tessera/includes",
                 "deps/LStar/includes")
# The window block's parts of the program's own, as WINDOW_WORDS in ui/cli/build.sh gives them. Every suite takes them,
# as the library does. Thus a suite sees the block that the library has
WINDOW_WORDS = ["-DBLOCK_PARTS_OWN(part_)=part_(THEME_IMAGE,1u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,2u)part_(WORDMARK_FLIGHT,2u)part_(WORDMARK_WORK,1u)"]

# The seconds that a suite runs at max before the harness stops it. A suite under a sanitizer gets four times as long.
# The thread sanitizer runs code up to fifteen times slower, and the builds of the other suites share the processors
# while it runs
SUITE_LIMIT_S = 300
SANITIZED_LIMIT_S = 4 * SUITE_LIMIT_S

# What Unity's generate_test_runner.rb collects, and the shape that a case has to have, which the generator collects.
UNITY_CASE = re.compile(r"^[ \t]*void[ \t]+(test_\w+)[ \t]*\([ \t]*(?:void)?[ \t]*\)", re.M)
NEAR_MISS = re.compile(r"^[ \t]*void[ \t]+(\w+)[ \t]*\([ \t]*(?:void)?[ \t]*\)[ \t]*\r?\n[ \t]*\{", re.M)
NOT_A_CASE = ("setUp", "tearDown", "main", "suiteSetUp", "suiteTearDown")
# Unity's last line of a run: "3 Tests 0 Failures 0 Ignored"
RESULT = re.compile(r"^(\d+) Tests (\d+) Failures (\d+) Ignored", re.M)


def runner_cases(path):
    """The cases Unity's generator registers in `path`, and the functions it would skip."""
    with open(path, encoding="utf-8") as source:
        text = source.read()
    found = UNITY_CASE.findall(text)
    missed = [name for name in NEAR_MISS.findall(text) if name not in found and name not in NOT_A_CASE]
    return found, missed


def unity_folder(root):
    """Unity's source tree under build/, cloned at its tag where it is not there yet."""
    folder = os.path.join(root, "build", "unity")
    if not os.path.isfile(os.path.join(folder, "src", "unity.c")):
        subprocess.run(["git", "clone", "--quiet", "--depth", "1", "--branch", UNITY_TAG, UNITY_REPOSITORY, folder], check=True)
    return folder


def support_folder(root):
    """The folder of the support that each suite links, from the top of the tree: of `root`, or of its dep export."""
    own = os.path.join("utils", "test", "support")
    return own if os.path.isfile(os.path.join(root, own, "suite.c")) else os.path.join("deps", "export", own)


def support_sources(root):
    """The sources of the support: that of export, and that of the command line where the tree has one."""
    return [path for path in (os.path.join(support_folder(root), "suite.c"), SUPPORT) if os.path.isfile(os.path.join(root, path))]


def suite_run_folder(root, suite_dir, run):
    """The folder that a suite runs in: `run`, or for a suite of a library the same folder of that library. A suite names
    the files of its repository from there. A suite of LStar runs in the tree of the programs, whose deps it reads."""
    tree = suite_tree(root, suite_dir)
    if tree == root or os.path.basename(tree) == "LStar":
        return run
    folder = os.path.join(tree, "build", os.path.basename(run))
    os.makedirs(folder, exist_ok=True)
    return folder


def suite_tree(root, suite_dir):
    """The top of the repository that has the suite in `suite_dir`: the dep of `root` that it is in, or `root`."""
    parts = os.path.relpath(suite_dir, root).replace("\\", "/").split("/")
    return os.path.join(root, *parts[:2]) if parts[0] == "deps" else root


def suite_folders(root):
    """The folders that the harness finds its suites in: that of `root`, then that of each dep that has one."""
    deps = os.path.join(root, "deps")
    folders = [SUITES_FOUND] + [os.path.join("deps", dep, SUITES_FOUND) for dep in SUITE_DEPS]
    return tuple(folder for folder in folders if os.path.isdir(os.path.join(root, folder)) or not os.path.isdir(deps))


def generate_runner(root, suite_dir, unity, extension=".c", options=None):
    """Write suite_dir/unity_runner<extension> from the one source of the suite with that extension, .cu for a suite that nvcc
    compiles. The generator takes its options from `options`, a path from the top of the tree. Line ends are LF and the path is
    relative to the tree, which leaves the tracked file the same on every machine."""
    options = options or os.path.join(support_folder(root), "unity_runner.yml")
    runner = GENERATED_RUNNER[: -len(".c")] + extension
    sources = [name for name in sorted(os.listdir(suite_dir)) if name.endswith(extension) and name != runner]
    holding = [name for name in sources if runner_cases(os.path.join(suite_dir, name))[0]]
    if len(holding) != 1:
        raise SystemExit("unit: %s has test cases in %d sources, and a runner registers exactly one: %s" % (suite_dir, len(holding), ", ".join(holding)))
    ruby = toolchain_where.where("ruby")
    if ruby is None:
        raise SystemExit("unit: no ruby is found, and Unity's generator needs it")
    # The generator writes the source's path into the runner as it gets it. The path from the top of the tree with forward
    # slashes, read from the top of the tree, is the same on every machine.
    # A suite of a dep has its path from the top of that dep, thus the file that the dep tracks stays as it is
    tree = suite_tree(root, suite_dir)
    source = os.path.relpath(os.path.join(suite_dir, holding[0]), tree).replace("\\", "/")
    out = os.path.join(suite_dir, runner)
    subprocess.run([ruby, os.path.join(unity, "auto", "generate_test_runner.rb"), os.path.join(root, options), source, out],
                   check=True, cwd=tree)
    with open(out, "rb") as written:
        text = written.read()
    fixed = text.replace(b"\r\n", b"\n")
    fixed = fixed.replace(root.replace("\\", "/").encode() + b"/", b"").replace(root.replace("/", "\\").encode() + b"\\", b"")
    if fixed != text:
        with open(out, "wb") as rewritten:
            rewritten.write(fixed)
    return os.path.join(tree, source)


def host_target():
    """The clang target triple and the program suffix and libraries for this machine, matching what ui/cli/build.sh builds."""
    if sys.platform == "win32":
        # a suite embeds the manifest of long paths, as each program of ui/cli/build.sh does
        manifest = os.path.join(TREE, support_folder(TREE), "long_paths.manifest")
        return "x86_64-pc-windows-msvc", ".exe", ["-lws2_32", "-lsynchronization", "-lsecur32", "-lcrypt32", "-lshell32", "-ladvapi32", "-luser32", "-lole32", "-luuid",
                                                  "-Xlinker", "/MANIFEST:EMBED", "-Xlinker", "/MANIFESTINPUT:" + manifest.replace("\\", "/")]
    machine = os.uname().machine
    if sys.platform == "darwin":
        return machine + "-apple-darwin", "", ["-lpthread", "-lm", "-framework", "CoreServices", "-framework", "Security"]
    # a program of Linux is static with no C library, as ui/cli/build.sh links it: linux_runtime.c gives its entry
    ldd = subprocess.run(["ldd", "--version"], capture_output=True, text=True, check=False)
    if "musl" in (ldd.stdout + ldd.stderr).lower():
        return machine + "-alpine-linux-musl", "", ["-nostdlib", "-static"]
    return machine + "-unknown-linux-gnu", "", ["-nostdlib", "-static"]


def window_libraries(target):
    """The system's libraries that the window links on `target`, as ui/cli/build.sh links them, without the program's
    own subsystem and entry."""
    if "windows" in target:
        return ["-lgdi32", "-ldwmapi", "-ld3d12", "-ldxgi", "-ldxguid", "-lhid"]
    if "darwin" in target:
        return ["-lobjc", "-framework", "AppKit", "-framework", "QuartzCore", "-framework", "CoreGraphics", "-framework", "CoreFoundation",
                "-framework", "IOKit"]
    return []


def program_name(root, program_id):
    """The name of the program `program_id` that the tree builds, as bin_names.tsv at the top of the tree gives it."""
    with open(os.path.join(root, "bin_names.tsv"), encoding="utf-8") as names:
        return next(line.split("\t")[1] for line in names if line.startswith(program_id + "\t"))


def window_archive(root, library):
    """The window's archive beside the library at `library`, as `ui/cli/build.sh window-library` writes it."""
    return os.path.join(os.path.dirname(library), "lib" + program_name(root, "gui") + ".a")


def window_suite(root, suite_dir):
    """Whether the suite in `suite_dir` tests a source of the window."""
    relative = os.path.relpath(suite_dir, root)
    return (relative == WINDOW_SUITES) or relative.startswith(WINDOW_SUITES + os.sep)


def link_words(root):
    """The thin LTO link flags matching deps/export/includes/program/build_parts/lto_words.sh. The library is bitcode, and a suite links it through lld."""
    cache = os.path.join(root, "build", "lto_cache").replace("\\", "/")
    os.makedirs(cache, exist_ok=True)
    words = ["-flto=thin"]
    if sys.platform == "win32":
        return words + ["-fuse-ld=lld", "-Wl,/lldltocache:" + cache, "-Wl,/lldltocachepolicy:cache_size_bytes=8g"]
    if sys.platform == "darwin":
        return words + ["-Wl,-cache_path_lto," + cache]
    # the linker of LLVM, beside its clang, under the name a system gives it with its version or without
    for name in ("ld.lld", "ld.lld-21", "ld.lld-20", "ld.lld-19", "ld.lld-18", "ld.lld-17"):
        found = toolchain_where.where("llvm", name, quiet=True)
        if found:
            return words + ["-fuse-ld=" + found, "-Wl,--thinlto-cache-dir=" + cache, "-Wl,--thinlto-cache-policy=cache_size_bytes=8g"]
    return words


def program_words(root):
    """The words that only the programs compile the library with: their regions of the pool, their owners and the parts of
    their window. A tree with no program has none."""
    owners = os.path.join(root, "ui", "cli", "src", "cli_owners.h")
    if not os.path.isfile(owners):
        return []
    return ["-DMMGR_CARCER_REGIONS=16u", "-DMMGR_CARCER_REGION_BYTES=4194304u", "-DMMGR_CARCER_LARGE_REGION_BYTES=68157440u",
            "-include", owners, *WINDOW_WORDS]


def compile_words(root):
    """The include roots and MMgr's configuration, matching what ui/cli/build.sh compiles the library with."""
    mmgr = os.path.join(root, "deps", "mmgr")
    words = ["-I", root, *(word for folder in INCLUDES_TOPS for word in ("-I", os.path.join(root, *folder.split("/")))), "-I", os.path.join(mmgr, "include"), "-I", os.path.join(mmgr, "src"), "-I", os.path.join(root, "deps", "embedded_types", "include"),
             "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0", "-DMMGR_ALIGN_BYTES=32", "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", "-DMMGR_CARCER_OWNERS=1024u",
             "-I", os.path.join(root, os.path.dirname(os.path.dirname(os.path.dirname(support_folder(root))))), *program_words(root)]
    # the atomics of AArch64 on Linux inline, as atomic_words_of in ui/cli/build.sh writes them: the outline helpers
    # need the C library
    if sys.platform.startswith("linux") and os.uname().machine == "aarch64":
        words.append("-mno-outline-atomics")
    # No math call sets errno with no C library, as words_of in ui/cli/build.sh says
    if sys.platform.startswith("linux"):
        words.append("-fno-math-errno")
    return words


def suite_dirs(root, names, suites=None, extension=".c"):
    """Each suite's folder, sorted: those named, or every one under `suites`, one folder or a tuple of folders. With no
    `suites`, those of the tree and of its deps."""
    suites = suites or suite_folders(root)
    bases = (suites,) if isinstance(suites, str) else tuple(suites)
    found = {}
    for base in bases:
        for folder, _, files in os.walk(os.path.join(root, base)):
            leaf = os.path.basename(folder)
            if leaf.startswith("test_") and (leaf + extension) in files:
                # a suite runs by its name, and two suites of one name would leave one of them unrun
                name = leaf[len("test_"):]
                if name in found:
                    raise SystemExit("unit: two suites named %s, in %s and %s" % (name, found[name], folder))
                found[name] = folder
    if not names:
        return [found[name] for name in sorted(found)]
    missing = [name for name in names if name not in found]
    if missing:
        raise SystemExit("unit: no suite named %s under %s" % (", ".join(missing), " or ".join(bases)))
    return [found[name] for name in names]


def plain_words(root):
    """The compile and link flags of a suite, as the library is bitcode that a suite links through LTO."""
    return ["-O1", "-g", "-flto=thin", *link_words(root)]


def sanitize_words(root, sanitize):
    """The compile and link flags of a suite built under a sanitizer, as ORIOR_SANITIZE has them in ui/cli/build.sh. On
    Windows they take the C runtime's DLL and no bitcode."""
    words = ["-fsanitize=" + sanitize, "-fsanitize-recover=" + sanitize, "-fno-omit-frame-pointer"]
    if sys.platform == "win32":
        return ["-O1", "-g", "-fuse-ld=lld", *words, "-fms-runtime-lib=dll", "-D_DLL"]
    return [*plain_words(root), *words]


def sanitize_env(sanitize, report_path, env):
    """`env` with a sanitizer's reports not halting and written from `report_path`, and on Windows the address sanitizer's
    runtime, which lies beside the compiler's libraries, on the PATH. `env` as it is where the call names no sanitizer."""
    if not sanitize:
        return env
    # the leak sanitizer reports at the end and has no halt to turn off; the undefined behavior's report names its stack
    for name, words in (("ASAN_OPTIONS", "halt_on_error=0"), ("TSAN_OPTIONS", "halt_on_error=0"), ("MSAN_OPTIONS", "halt_on_error=0"),
                        ("HWASAN_OPTIONS", "halt_on_error=0"), ("UBSAN_OPTIONS", "halt_on_error=0:print_stacktrace=1"), ("LSAN_OPTIONS", "")):
        given = os.environ.get(name, "")
        env[name] = words + (":" if words else "") + "log_path=" + report_path + ((":" + given) if given else "")
    if sys.platform == "win32":
        found = subprocess.run([os.environ.get("CC", "clang"), "-print-file-name=clang_rt.asan_dynamic-x86_64.dll"], capture_output=True, text=True, check=False)
        env["PATH"] = os.path.dirname(found.stdout.strip()) + os.pathsep + env.get("PATH", "")
    return env


def coverage_words():
    """The compile and link flags of a suite built for coverage, matching ORIOR_COVERAGE in ui/cli/build.sh."""
    words = ["-O0", "-g", "--coverage", "-fprofile-update=atomic"]
    return words + ["-fuse-ld=lld"] if sys.platform == "win32" else words


def run_folder(root, build_suffix):
    """The folder that a suite's program builds and runs in: a coverage or sanitizer build's is apart from the plain
    build's."""
    return os.path.join(root, "build", "cli_unit" + build_suffix)


# The folders under the top of the tree whose files a suite's build reads, which git's object ids key
KEYED_TOPS = ("ui", "includes", "deps", "src", SUITES_FOUND.replace("\\", "/"))
# the mode that git lists a dep with, as one entry of the index
GITLINK = "160000 "


def file_opens(path):
    """Whether the file at `path` opens. A removed file stays in its folder on Windows until each program that has it
    open lets it go. It opens for no other program. No build can read such a file."""
    try:
        with open(path, "rb"):
            return True
    except OSError:
        return False


def checkout_ids(top, tops):
    """Every file of the checkout at `top` under the folders `tops`, or every file where `tops` is empty, by its path from
    `top`, with its git object id. A file that the working tree leaves as the index holds it has the id of the index. A
    file that the working tree changed, or that git does not track, has the id that git hash-object gives it as it stands.
    The ids leave out a file that the working tree removed, and a file that does not open. They leave out each dep of the
    checkout, which git lists as one entry with no files."""
    def listed(*words):
        out = subprocess.run(["git", *words, "-z", "--", *tops], cwd=top, capture_output=True, check=True).stdout
        return [path for path in out.decode("utf-8", "surrogateescape").split("\0") if path]

    ids = {}
    for entry in listed("ls-files", "-s"):
        described, path = entry.split("\t", 1)
        if not described.startswith(GITLINK):
            ids[path] = described.split()[1]
    changed = sorted(set(listed("diff", "--name-only") + listed("ls-files", "--others", "--exclude-standard")))
    present = [path for path in changed if file_opens(os.path.join(top, path))]
    for path in changed:
        ids.pop(path, None)
    if present:
        hashed = subprocess.run(["git", "hash-object", "--stdin-paths"], cwd=top, input="\n".join(present).encode("utf-8", "surrogateescape"),
                                capture_output=True, check=True).stdout.decode().split()
        ids.update(zip(present, hashed))
    return ids


def tree_ids(root):
    """The ids of checkout_ids for `root` under KEYED_TOPS, and for each dep that has a checkout, by the path of each file
    from `root`. A suite of a dep and a header of a dep then change the key as those of `root` do."""
    ids = checkout_ids(root, KEYED_TOPS)
    deps = os.path.join(root, "deps")
    for dep in sorted(os.listdir(deps)) if os.path.isdir(deps) else []:
        # a dep with no checkout has no .git, and git in its folder gives the files of `root`
        if os.path.exists(os.path.join(deps, dep, ".git")):
            ids.update(("deps/%s/%s" % (dep, path), id_) for path, id_ in checkout_ids(os.path.join(deps, dep), ()).items())
    return ids


def archive_digest(path):
    """The SHA-1 of the bytes of the file at `path`, which git does not track, or of no bytes where there is none."""
    digest = hashlib.sha1()
    if os.path.isfile(path):
        with open(path, "rb") as archive:
            for piece in iter(lambda: archive.read(1 << 20), b""):
                digest.update(piece)
    return digest.hexdigest()


def suite_keys(root, library):
    """What every suite's key shares. It holds the ids of every header that a suite can include, the tag of Unity, and
    the library's bytes. The window's archive's bytes go apart, into the keys of the window's suites alone. The ids of
    every file under KEYED_TOPS ride along for each suite's own."""
    ids = tree_ids(root)
    shared = hashlib.sha1()
    for path in sorted(path for path in ids if path.endswith((".h", ".inc"))):
        shared.update(("%s %s\n" % (path, ids[path])).encode("utf-8", "surrogateescape"))
    shared.update(UNITY_TAG.encode())
    shared.update(archive_digest(library).encode())
    window = archive_digest(window_archive(root, library)) if os.path.isdir(os.path.join(root, "ui", "gui")) else ""
    return ids, shared.hexdigest(), window


def suite_key(root, suite_dir, keys, command):
    """The key of one suite's build. It holds the shared key, the ids of the suite's files, the support file and the
    runner's options, and the command's words. A suite of the window's also holds its archive's bytes. The generated
    runner comes from the source, the options and Unity, and those stand for it."""
    ids, shared, window = keys
    key = hashlib.sha1(shared.encode())
    if window_suite(root, suite_dir):
        key.update(window.encode())
    folder = os.path.relpath(suite_dir, root).replace("\\", "/") + "/"
    named = [path for path in ids if path.startswith(folder) and not path.endswith("/" + GENERATED_RUNNER)]
    support = support_sources(root) + [os.path.join(support_folder(root), "unity_runner.yml")]
    for path in sorted(named) + [one.replace("\\", "/") for one in support]:
        key.update(("%s %s\n" % (path, ids.get(path, ""))).encode("utf-8", "surrogateescape"))
    key.update("\0".join(command).encode("utf-8", "surrogateescape"))
    return key.hexdigest()[:16]


def suite_built(root, suite_dir, unity, library, target, suffix, libraries, run, flags, keys=None):
    """The suite's program built in `run` with `flags`: its path and None, or None and the report of why it did not build.
    Where `keys` come from suite_keys, the program's name carries the key of its build. A program of the same key stays,
    and the programs of the suite's other keys go."""
    name = os.path.basename(suite_dir)
    source = generate_runner(root, suite_dir, unity)
    _, missed = runner_cases(source)
    if missed:
        return None, "  %s: the generator skips %s; rename each to test_<name>" % (name, ", ".join(missed))
    runner = os.path.join(suite_dir, GENERATED_RUNNER)
    # Each line of the report goes to the system as Unity ends it, through the line of the platform. The buffer of a C
    # library keeps the report to the end of the process, and an end before its flush leaves none
    unity_words = ["-DUNITY_OUTPUT_CHAR(a)=cli_unity_output_char(a)", "-DUNITY_OUTPUT_CHAR_HEADER_DECLARATION=cli_unity_output_char(int)"]
    # Unity on Linux, with no C library, has no math of the system. Its jump out of a failed or ignored test goes through
    # the support code's own setjmp (suite_jump.h), not <setjmp.h>. Windows and macOS keep their C library's
    if target.endswith("-linux-gnu") or target.endswith("-linux-musl"):
        unity_words += ["-DUNITY_EXCLUDE_SETJMP_H", "-DUNITY_EXCLUDE_MATH_H",
                        "-include", os.path.join(root, support_folder(root), "suite_jump.h"),
                        "-DUNITY_TEST_PROTECT()=(cli_unity_setjmp(cli_unity_jump_frame()) == 0)",
                        "-DUNITY_TEST_ABORT()=cli_unity_longjmp(cli_unity_jump_frame(), 1)"]
    # a suite of the window's links the window's archive ahead of the library, whose calls the window makes. It also
    # links the system's libraries that the window needs
    linked = [library]
    if window_suite(root, suite_dir):
        linked = [window_archive(root, library), library, *window_libraries(target)]
    command = [os.environ.get("CC", "clang"), "--target=" + target, "-std=c11", *flags, *compile_words(root),
               # Unity's default includes <stdnoreturn.h>, whose `noreturn` macro breaks `__declspec(noreturn)` in the MSVC headers
               "-I", os.path.join(unity, "src"), "-DUNITY_INCLUDE_DOUBLE", "-DUNITY_NORETURN=_Noreturn", *unity_words, source, runner,
               os.path.join(unity, "src", "unity.c"), *(os.path.join(root, path) for path in support_sources(root)), *linked, *libraries]
    key = suite_key(root, suite_dir, keys, command) if keys is not None else None
    program = os.path.join(run, name + (("-" + key) if key else "") + suffix)
    if key and os.path.isfile(program):
        return program, None
    built = subprocess.run([*command, "-o", program], capture_output=True, text=True, check=False)
    if built.returncode != 0:
        return None, "  %s did not compile:\n%s" % (name, "\n".join((built.stdout + built.stderr).splitlines()[-24:]))
    if key:
        retained = name + "-" + key
        for entry in os.listdir(run):
            if entry.startswith(name + "-") and not entry.startswith(retained):
                os.remove(os.path.join(run, entry))
    return program, None


def build_suite(root, suite_dir, unity, library, target, suffix, libraries, run, flags):
    """The suite's program built in `run` with `flags`: its path, or None with the compiler's output printed."""
    program, report = suite_built(root, suite_dir, unity, library, target, suffix, libraries, run, flags)
    if report is not None:
        print(report, flush=True)
    return program


def lowered_priority():
    """Tests run below the window and the machine's own work."""
    if sys.platform == "win32":
        import ctypes  # pylint: disable=import-outside-toplevel

        below_normal = 0x00004000
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), below_normal)
    else:
        os.nice(9)


def suite_env():
    """A suite's environment: git signs none of its fixtures' commits and tags, and git leaves their line ends as
    written. The suites also get the settings of each service of harness.py services that runs, where the caller gives
    none."""
    import harness_services  # pylint: disable=import-outside-toplevel

    return dict(harness_services.settings(), **os.environ, GIT_CONFIG_COUNT="3", GIT_CONFIG_KEY_0="commit.gpgsign", GIT_CONFIG_VALUE_0="false", GIT_CONFIG_KEY_1="tag.gpgsign", GIT_CONFIG_VALUE_1="false", GIT_CONFIG_KEY_2="core.autocrlf", GIT_CONFIG_VALUE_2="false")


def sanitizer_reports(name, run):
    """Each report a sanitizer wrote in `run` saved as <name>.sanitizer.<pid>, its summary lines printed: how many there were."""
    reports = [one for one in os.listdir(run) if one.startswith("sanitizer.")]
    for one in reports:
        path = os.path.join(run, one)
        with open(path, encoding="utf-8", errors="replace") as report:
            summaries = collections.Counter(line.rstrip() for line in report if line.startswith("SUMMARY:"))
        for line, count in sorted(summaries.items()):
            print("  sanitizer %d %s" % (count, line), flush=True)
        os.replace(path, os.path.join(run, name + "." + one))
    return len(reports)


def program_ran(name, program, run, env, limit=SUITE_LIMIT_S):
    """A suite's program run in `run`, with a line for it: its tests, its failures, and whether the suite failed. A
    sanitizer's report fails it, and the call prints the pool's and owners' lines that it prints under
    ORIOR_CELLS_OWNERS. The harness stops a suite that runs past `limit` seconds.

    The program writes into files and never into pipes. A process that a suite starts and leaves behind inherits the
    suite's output handles. A pipe stays open while that process lives, which a read of the pipe would wait out. A
    read meets a file's end as the program ends, whatever else holds the file."""
    out_path = os.path.join(run, name + ".out.txt")
    err_path = os.path.join(run, name + ".err.txt")
    began = time.monotonic()
    with open(out_path, "w", encoding="utf-8") as out, open(err_path, "w", encoding="utf-8") as err:
        try:
            ran = subprocess.run([program], cwd=run, env=env, stdin=subprocess.DEVNULL, stdout=out, stderr=err, timeout=limit, check=False)
        except subprocess.TimeoutExpired:
            print("  %s: stopped after %d s" % (name, limit), flush=True)
            return 0, 0, True
    seconds = time.monotonic() - began
    with open(out_path, encoding="utf-8", errors="replace") as out:
        stdout = out.read()
    with open(err_path, encoding="utf-8", errors="replace") as err:
        stderr = err.read()
    for line in stdout.splitlines():
        if line.startswith("cells "):
            print(line, flush=True)
    result = RESULT.search(stdout)
    failed = (sanitizer_reports(name, run) > 0) or result is None or ran.returncode != 0
    if failed:
        print("\n".join(line for line in stdout.splitlines() if ":FAIL" in line) or stdout[-3000:], flush=True)
        print(stderr[-1000:], flush=True)
        print("  %s: exit %d" % (name, ran.returncode), flush=True)
    if result is None:
        # where Unity gives no count, the line names the time that the suite ran and the bytes of its output on the disk
        print("  %s: no count, %.2f s, output %d bytes, errors %d bytes" % (name, seconds, os.path.getsize(out_path), os.path.getsize(err_path)), flush=True)
        return 0, 0, failed
    print("  %s: %s tests, %s failures, %s ignored" % (name, result.group(1), result.group(2), result.group(3)), flush=True)
    return int(result.group(1)), int(result.group(2)), failed


def totals_printed(suites, tests, failures, failing, label="cli"):
    """The run's totals printed under `label`, read by harness.py run as `N checks, M failed`: the process's exit code."""
    print("%s test: %d suites, %d checks, %d failed, %d suites failing%s" % (label, suites, tests, failures, len(failing), (": " + ", ".join(failing)) if failing else ""), flush=True)
    return 1 if failing else 0


def run_suites(root, names, library_built, sanitize=""):
    """Every suite named built and run, under the sanitizer named where one is. `library_built(target, window)` builds impero for the
    target, and the window's archive too where `window` is true, and answers impero's archive, or None. Prints a line for each
    suite and the totals, and answers the process's exit code."""
    lowered_priority()
    target, suffix, libraries = host_target()
    # A sanitized suite of Linux links the C library that the sanitizer's runtime needs. It takes the entry that
    # ui/cli/build.sh compiles for its sanitized programs, ahead of the library, so that its thread calls come first.
    # The plain and coverage links stay as they are
    hosted = bool(sanitize) and (target.endswith("-linux-gnu") or target.endswith("-linux-musl"))
    if hosted:
        libraries = []
    suites = suite_dirs(root, names)
    library = library_built(target, any(window_suite(root, suite_dir) for suite_dir in suites))
    if library is None:
        return 1
    unity = unity_folder(root)
    run = run_folder(root, ("-" + sanitize) if sanitize else "")
    os.makedirs(run, exist_ok=True)
    flags = sanitize_words(root, sanitize) if sanitize else plain_words(root)
    if hosted:
        flags = [*flags, os.path.join(root, "build", "cli", target + "-" + sanitize, "sanitize_main.o"), "-Wl,--allow-multiple-definition"]
    env = sanitize_env(sanitize, "sanitizer", suite_env())
    # impero as built beside the library, which the sessions suite starts as a session's far end
    imp = os.path.join(root, "build", "cli", target + (("-" + sanitize) if sanitize else ""), "imp" + suffix)
    if os.path.isfile(imp):
        env = dict(env, ORIOR_IMP=imp)
    tests = 0
    failures = 0
    failing = []
    # A tree that is no checkout of git, as a container's copy, has no ids to key a suite with: each suite builds again
    checkout = subprocess.run(["git", "rev-parse", "--is-inside-work-tree"], cwd=root, capture_output=True, check=False).returncode == 0
    keys = suite_keys(root, library) if checkout else None
    # The suites build at once, one build to a processor, and each runs in its order as soon as its build ends. The
    # runs go one at a time, as suites share the fixtures of the tree
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as pool:
        builds = [pool.submit(suite_built, root, suite_dir, unity, library, target, suffix, libraries, run, flags, keys) for suite_dir in suites]
        for suite_dir, build in zip(suites, builds):
            name = os.path.basename(suite_dir)
            program, report = build.result()
            if program is None:
                print(report, flush=True)
                failing.append(name)
                continue
            ran_tests, ran_failures, failed = program_ran(name, program, suite_run_folder(root, suite_dir, run), env,
                                                          SANITIZED_LIMIT_S if sanitize else SUITE_LIMIT_S)
            tests += ran_tests
            failures += ran_failures
            if failed:
                failing.append(name)
    return totals_printed(len(suites), tests, failures, failing)


def coverage_folders(root, target):
    """The folders that hold a coverage build's objects and programs, where each writes its .gcno and .gcda. They are
    the CLI's, its suites' and the window's checks' (utils/test/src/ui/gui/gui_test.sh)."""
    return [os.path.join(root, "build", "cli", target + COVERAGE), run_folder(root, COVERAGE), os.path.join(root, "build", "gui_test" + COVERAGE)]


def coverage_built(root, names, library_built):
    """Every suite named built for coverage and not run, for a build wrapper to record, apart from what a test compiles.
    `library_built(target, window)` builds impero for coverage, and the window's archive too where `window` is true, and
    answers impero's archive, or None. Answers the process's exit code."""
    lowered_priority()
    target, suffix, libraries = host_target()
    suites = suite_dirs(root, names)
    library = library_built(target, any(window_suite(root, suite_dir) for suite_dir in suites))
    if library is None:
        return 1
    unity = unity_folder(root)
    run = run_folder(root, COVERAGE)
    os.makedirs(run, exist_ok=True)
    flags = coverage_words()
    # coverage_ran finds each program by the suite's name alone, and a coverage build carries no key
    keys = None
    failing = []
    # the suites build at once, one build to a processor, and the reports print in the suites' order
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as pool:
        builds = [pool.submit(suite_built, root, suite_dir, unity, library, target, suffix, libraries, run, flags, keys) for suite_dir in suites]
        for suite_dir, build in zip(suites, builds):
            program, report = build.result()
            if program is None:
                print(report, flush=True)
                failing.append(os.path.basename(suite_dir))
    print("cli coverage: %d suites built, %d did not%s" % (len(suites) - len(failing), len(failing), (": " + ", ".join(failing)) if failing else ""), flush=True)
    return 1 if failing else 0


def coverage_ran(root, names):
    """Every suite named run from its coverage build, the .gcda of any earlier run removed first, which leaves the counts this run's alone.
    Prints a line for each suite and the totals, and answers the process's exit code."""
    lowered_priority()
    target, suffix, _ = host_target()
    for folder in coverage_folders(root, target):
        for top, _, files in os.walk(folder):
            for name in files:
                if name.endswith(".gcda"):
                    os.remove(os.path.join(top, name))
    run = run_folder(root, COVERAGE)
    env = suite_env()
    # impero of the coverage build, which the sessions suite starts as a session's far end, as run_suites names the
    # plain build's. Its own counts then land beside the suites'
    imp = os.path.join(root, "build", "cli", target + COVERAGE, "imp" + suffix)
    if os.path.isfile(imp):
        env = dict(env, ORIOR_IMP=imp)
    tests = 0
    failures = 0
    failing = []
    suites = suite_dirs(root, names)
    for suite_dir in suites:
        name = os.path.basename(suite_dir)
        program = os.path.join(run, name + suffix)
        if not os.path.isfile(program):
            print("  %s: not built, `cli coverage build` builds it" % name, flush=True)
            failing.append(name)
            continue
        ran_tests, ran_failures, failed = program_ran(name, program, suite_run_folder(root, suite_dir, run), env)
        tests += ran_tests
        failures += ran_failures
        if failed:
            failing.append(name)
    return totals_printed(len(suites), tests, failures, failing)


# The folder of the streams of GCC's counters, under the top of the tree. Each program of a coverage run of the matrix
# writes its stream there (deps/base/includes/platform/posix/linux/linux_gcc_gcov.c)
GCC_STREAMS = os.path.join("build", "coverage_streams")


def gcc_tool(name):
    """GCC's gcov or gcov-tool of the version of cc. Debian and Ubuntu name each with the major version after it. The
    call takes that name where the system has it, else the name alone. None where neither is on the PATH."""
    found = subprocess.run(["cc", "-dumpversion"], capture_output=True, text=True, check=False)
    major = found.stdout.strip().split(".")[0]
    for candidate in ([name + "-" + major] if major else []) + [name]:
        path = shutil.which(candidate)
        if path:
            return path
    return None


def gcc_counts_folders(root):
    """The folders under build/ that hold a .gcda of GCC's counters. They are each folder with a .gcda but those of
    clang's (coverage_folders), whose counts llvm-cov reads."""
    target = host_target()[0]
    clang = [os.path.abspath(folder) for folder in coverage_folders(root, target)]
    found = []
    for top, folders, files in os.walk(os.path.join(root, "build")):
        here = os.path.abspath(top)
        if any(here == folder or here.startswith(folder + os.sep) for folder in clang):
            folders[:] = []
            continue
        if any(name.endswith(".gcda") for name in files):
            found.append(top)
    return sorted(found)


def gcc_coverage_cleared(root):
    """The .gcda of GCC's counters and the streams of an earlier run removed. The counts of the next run then stand
    alone, as coverage_ran does for clang's. Answers the folder of the streams, made empty."""
    for folder in gcc_counts_folders(root):
        for name in os.listdir(folder):
            if name.endswith(".gcda"):
                os.remove(os.path.join(folder, name))
    streams = os.path.join(root, GCC_STREAMS)
    shutil.rmtree(streams, ignore_errors=True)
    os.makedirs(streams, exist_ok=True)
    return streams


def gcc_streams_merged(root):
    """Each stream of the run added to the .gcda of its objects through gcov-tool merge-stream. GCC's manual merges the
    stream of a program with no C library this way. The merges run one at a time, since two merges of one .gcda at once
    would race. The call removes each stream that merged. Prints a line of the totals and answers the exit code."""
    streams = os.path.join(root, GCC_STREAMS)
    names = sorted(name for name in os.listdir(streams) if name.endswith(".gcfn")) if os.path.isdir(streams) else []
    if not names:
        print("coverage: no stream of GCC's counters in %s" % GCC_STREAMS, flush=True)
        return 0
    tool = gcc_tool("gcov-tool")
    if tool is None:
        print("coverage: gcov-tool is not on the PATH, and %d streams stay in %s" % (len(names), GCC_STREAMS), flush=True)
        return 1
    failed = []
    for name in names:
        path = os.path.join(streams, name)
        merged = subprocess.run([tool, "merge-stream", path], capture_output=True, text=True, check=False)
        if merged.returncode == 0:
            os.remove(path)
        else:
            failed.append(name)
            print("  %s: %s" % (name, (merged.stderr or merged.stdout).strip()), flush=True)
    print("coverage: %d streams merged, %d did not" % (len(names) - len(failed), len(failed)), flush=True)
    return 1 if failed else 0


def coverage_report(root):
    """The .gcda merged through gcovr into build/sonarqube/coverage.xml, in SonarQube's generic coverage format. The call
    prints the summary. The count leaves out test code, build products and MMgr, which has its own scan.

    The program gcovr runs one gcov to a pass, and its manual merges passes through their JSON. The gcov of llvm-cov
    reads the counts of clang's --coverage: those of the CLI, its suites and the window's checks. GCC's gcov reads those
    of the suites of the matrix, where a coverage run left any. That pass names each .gcda of GCC as a file, which gcovr
    then reads alone. A folder of build/ can also hold a .gcno of another compiler or of an earlier build, with no
    .gcda. A last pass merges the two into the report."""
    target = host_target()[0]
    sonar = os.path.join("build", "sonarqube")
    os.makedirs(os.path.join(root, sonar), exist_ok=True)
    gcovr = [sys.executable, "-m", "gcovr", "--root", "."]
    # gcovr calls a count past 2**32 suspicious, for the counts that GCC's bug 68080 garbles. Threads that update one
    # counter with no atomics garble it. Each coverage build here updates 64-bit counters with atomics. A nested walk
    # of chain_build.c counts 4865724864 for one line. The threshold 0 thus turns the guard off, as gcovr's manual says
    filters = ["--exclude", "utils/test/", "--exclude", "build/", "--exclude", "deps/mmgr/", "--exclude", "deps/embedded_types/",
               "--gcov-suspicious-hits-threshold", "0", "-j", str(os.cpu_count() or 1)]
    passes = [("llvm-cov gcov", os.path.join(sonar, "coverage_clang.json"), [folder for folder in coverage_folders(root, target) if os.path.isdir(folder)])]
    gcc_counts = [os.path.join(folder, name) for folder in gcc_counts_folders(root) for name in sorted(os.listdir(folder)) if name.endswith(".gcda")]
    if gcc_counts:
        gcov = gcc_tool("gcov")
        if gcov is None:
            print("coverage: gcov is not on the PATH, and the counts of the matrix are left out", flush=True)
            return 1
        passes.append((gcov, os.path.join(sonar, "coverage_gcc.json"), gcc_counts))
    traces = []
    for executable, trace, folders in passes:
        if not folders:
            continue
        code = subprocess.run([*gcovr, "--gcov-executable", executable, "--json", trace, *filters, *folders], cwd=root, check=False).returncode
        if code != 0:
            return code
        traces += ["--add-tracefile", trace]
    if not traces:
        print("coverage: no counts under build/, `cli coverage test` or `run --coverage` writes them", flush=True)
        return 1
    return subprocess.run([*gcovr, *traces, "--sonarqube", os.path.join(sonar, "coverage.xml"), "--print-summary"], cwd=root, check=False).returncode


def show_cases(root, name):
    """What the generator registers in a suite, and what it would skip."""
    folder = suite_dirs(root, [name])[0]
    found, missed = runner_cases(os.path.join(folder, os.path.basename(folder) + ".c"))
    print("%s: %d cases\n  %s" % (name, len(found), "\n  ".join(found)))
    if missed:
        print("skipped by the generator: %s" % ", ".join(missed))
    return 1 if missed else 0
