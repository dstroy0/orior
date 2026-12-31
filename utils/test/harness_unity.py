# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""What the harness's modules share for a Unity suite: Unity itself, the runner of a suite and the words of its compile.
The counts of GCC's coverage and their report are here too.

A suite is a directory test_<name>/ under utils/test, at the place of its source, as harness_mirror.py writes it. It
holds one test_<name> source with file-scope `void test_<case>(void)` cases, and the generated runner beside it.

The generator reads case names out of the source text: a function it does not collect never runs and the suite still
passes. The command reports a near miss, which fails the run. It fetches Unity once into build/unity at the tag that MMgr's suites pin.
"""

import collections
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import toolchain_where  # noqa: E402

UNITY_REPOSITORY = "https://github.com/ThrowTheSwitch/Unity.git"
UNITY_TAG = "v2.6.1"
GENERATED_RUNNER = "unity_runner.c"
# The folder that holds every suite: the unit folder, and each suite that harness_mirror.py writes at the place of
# its source
SUITES_FOUND = os.path.join("utils", "test")
TREE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# the deps that have suites of their own
SUITE_DEPS = ("export", "base", "arto", "tessera")
# the includes of orior and of each dep, from which an include names a header
INCLUDES_TOPS = ("includes", "deps/export/includes", "deps/base/includes", "deps/arto/includes", "deps/tessera/includes")

# The seconds that a suite runs at max before the harness stops it. A suite under a sanitizer gets four times as long.
# The thread sanitizer runs code up to fifteen times slower, and the builds of the other suites share the processors
# while it runs
SUITE_LIMIT_S = 300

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
    """The clang target triple and the program suffix and libraries for this machine."""
    if sys.platform == "win32":
        # a suite embeds the manifest of long paths
        manifest = os.path.join(TREE, support_folder(TREE), "long_paths.manifest")
        return "x86_64-pc-windows-msvc", ".exe", ["-lws2_32", "-lsynchronization", "-lsecur32", "-lcrypt32", "-lshell32", "-ladvapi32", "-luser32", "-lole32", "-luuid",
                                                  "-Xlinker", "/MANIFEST:EMBED", "-Xlinker", "/MANIFESTINPUT:" + manifest.replace("\\", "/")]
    machine = os.uname().machine
    if sys.platform == "darwin":
        return machine + "-apple-darwin", "", ["-lpthread", "-lm", "-framework", "CoreServices", "-framework", "Security"]
    # a program of Linux is static with no C library: linux_runtime.c gives its entry
    ldd = subprocess.run(["ldd", "--version"], capture_output=True, text=True, check=False)
    if "musl" in (ldd.stdout + ldd.stderr).lower():
        return machine + "-alpine-linux-musl", "", ["-nostdlib", "-static"]
    return machine + "-unknown-linux-gnu", "", ["-nostdlib", "-static"]


def link_words(root):
    """The thin LTO link flags matching deps/export/includes/program/build_parts/lto_words.sh. The library is bitcode, and a suite links it through lld."""
    cache = os.path.join(root, "build", "lto_cache").replace("\\", "/")
    os.makedirs(cache, exist_ok=True)
    # the check of the calls of MMgr is off under LTO, as lto_words.sh of export has it
    words = ["-flto=thin", "-DMMGR_CALL_CHECKS=0"]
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


def compile_words(root):
    """The include roots and MMgr's configuration."""
    mmgr = os.path.join(root, "deps", "mmgr")
    words = ["-I", root, *(word for folder in INCLUDES_TOPS for word in ("-I", os.path.join(root, *folder.split("/")))), "-I", os.path.join(mmgr, "include"), "-I", os.path.join(mmgr, "src"), "-I", os.path.join(root, "deps", "embedded_types", "include"),
             "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0", "-DMMGR_ALIGN_BYTES=32", "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1", "-DMMGR_CARCER_OWNERS=1024u",
             "-I", os.path.join(root, os.path.dirname(os.path.dirname(os.path.dirname(support_folder(root)))))]
    # the atomics of AArch64 on Linux inline: the outline helpers need the C library
    if sys.platform.startswith("linux") and os.uname().machine == "aarch64":
        words.append("-mno-outline-atomics")
    # No math call sets errno with no C library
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
    written."""
    return dict(os.environ, GIT_CONFIG_COUNT="3", GIT_CONFIG_KEY_0="commit.gpgsign", GIT_CONFIG_VALUE_0="false", GIT_CONFIG_KEY_1="tag.gpgsign", GIT_CONFIG_VALUE_1="false", GIT_CONFIG_KEY_2="core.autocrlf", GIT_CONFIG_VALUE_2="false")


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


def totals_printed(suites, tests, failures, failing, label):
    """The run's totals printed under `label`, read by harness.py run as `N checks, M failed`: the process's exit code."""
    print("%s test: %d suites, %d checks, %d failed, %d suites failing%s" % (label, suites, tests, failures, len(failing), (": " + ", ".join(failing)) if failing else ""), flush=True)
    return 1 if failing else 0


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
    """The folders under build/ that hold a .gcda of GCC's counters."""
    found = []
    for top, _, files in os.walk(os.path.join(root, "build")):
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
    """The .gcda of the suites of the matrix read by gcovr into build/sonarqube/coverage.xml, in SonarQube's generic
    coverage format. The call prints the summary. The count leaves out test code, build products and the deps, which
    have their own scans."""
    sonar = os.path.join("build", "sonarqube")
    os.makedirs(os.path.join(root, sonar), exist_ok=True)
    counts = [os.path.join(folder, name) for folder in gcc_counts_folders(root) for name in sorted(os.listdir(folder)) if name.endswith(".gcda")]
    if not counts:
        print("coverage: no counts under build/, and `run --coverage` writes them", flush=True)
        return 1
    gcov = gcc_tool("gcov")
    if gcov is None:
        print("coverage: gcov is not on the PATH, and nothing reads the counts", flush=True)
        return 1
    # A function of a .cu can stand on two lines, one for each arm of an #if, and two builds then give two lines.
    # The mode `separate` counts each of them. By default gcovr then stops and writes no report
    # gcovr calls a count past 2**32 suspicious. The coverage build updates 64-bit counters with atomics, and a true
    # count can pass that bound. The threshold 0 turns the guard off, as the manual of gcovr says
    return subprocess.run([sys.executable, "-m", "gcovr", "--root", ".", "--gcov-executable", gcov, "--exclude", "utils/test/",
                           "--exclude", "build/", "--exclude", "deps/", "--gcov-suspicious-hits-threshold", "0",
                           "-j", str(os.cpu_count() or 1), *counts, "--sonarqube", os.path.join(sonar, "coverage.xml"),
                           "--merge-mode-functions", "separate", "--print-summary"], cwd=root, check=False).returncode


