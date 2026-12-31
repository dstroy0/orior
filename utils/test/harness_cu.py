# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py cu: a thin wrapper for each .cu under src/cu and includes, and nvcc builds the wrappers through CMake.

    harness.py cu wrappers          writes the wrapper of each source under utils/test/src/cu/unit or utils/test/includes/unit.
                                    It removes each wrapper whose source does not exist.
    harness.py cu build [name...]   nvcc builds the wrappers into build/cu_unit. A name is the name of a source. With no name,
                                    it builds every one.
    harness.py cu test [name...]    writes the runner of each suite and builds the engine into build/cu_unit/engine.
                                    It links each suite with the engine and runs it. With no name, it does this for every one.

nvcc compiles a .cu as C++. Its static functions, kernels and device functions have no C linkage. Many of its signatures name std::
types that no C caller can write.

A wrapper is a translation unit that includes its source. A Unity suite that nvcc compiles includes the wrapper, and so the suite
calls every function of the source. The wrapper of a source with a `main` renames it to <source>_main. No two sources share a
header's name, as utils/maint/engine/clangd_database.py checks, and one include path serves them all.

A suite links the objects of the engine that src/build_engine.sh builds, through the split link of exact_types.sh, as
utils/test/src/cu/engine/engine_codec_test.sh links them. The object of the source that the suite wraps stays out, as the suite
compiles that source itself. The process stage of the platform (platform_process.c) holds main. It places the pool and calls
program_main, which the runner of the suite defines (unity_runner.yml)."""

import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_script  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
# each tree of .cu sources beside the folder its wrappers and suites are in, both from the top of the tree. The first
# folder holds the CMake lists that build every wrapper and suite
TREES = (("src/cu", "utils/test/src/cu/unit"), ("includes", "utils/test/includes/unit"))
SUITES = tuple(suites for _, suites in TREES)
WRAPPERS = os.path.join(ROOT, TREES[0][1])
# A coverage build goes into a folder of its own. Its objects and their .gcno never mix with those of a plain build
BUILD = os.path.join(ROOT, "build", "cu_unit" + ("-coverage" if os.environ.get("ORIOR_COVERAGE") else ""))
SUFFIX = "_wrap.cu"
# Unity's generator options for the runner of each suite here, which defines program_main for the process stage of the platform
RUNNER_OPTIONS = os.path.join(TREES[0][1], "unity_runner.yml")
# the folder the engine builds into for the suites, and the folder each suite's program, objects and cubin go into
ENGINE = os.path.join(BUILD, "engine")
SUITE_PROGRAMS = os.path.join(BUILD, "suites")
# the link of one suite with the engine, which bash runs with the words that its head names
SUITE_LINK = os.path.join(ROOT, TREES[0][1], "suite_link.sh")
HEAD = "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>\n// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational\n"
PROGRAM_ENTRY = re.compile(r"^\s*int\s+main\s*\(", re.M)


def sources():
    """Every .cu under each tree, as its path from the top of the tree with forward slashes, in sorted order."""
    found = []
    for tree, _ in TREES:
        folder = os.path.join(ROOT, *tree.split("/"))
        for top, _, files in os.walk(folder):
            found += [os.path.relpath(os.path.join(top, name), ROOT).replace("\\", "/") for name in files if name.endswith(".cu")]
    return sorted(found)


def wrapper_text(relative):
    """The wrapper of the source at `relative`, its `main` renamed where it has one. The include names the source from the top of
    the tree, which every wrapper's build has on its include path."""
    name = os.path.basename(relative)[: -len(".cu")]
    with open(os.path.join(ROOT, relative), encoding="utf-8", errors="replace") as source:
        has_entry = PROGRAM_ENTRY.search(source.read()) is not None
    lines = [HEAD + "// %s%s: %s as a translation unit a Unity suite includes, every function of the source in reach of the suite\n" % (name, SUFFIX, relative)]
    if has_entry:
        lines.append("#define main %s_main\n" % name)
    lines.append('#include "%s"\n' % relative)
    if has_entry:
        lines.append("#undef main\n")
    return "".join(lines)


def wrapper_path(relative):
    """Where the wrapper of the source at `relative` lies: under its tree's suites folder, at the source's path within the tree."""
    tree, suites = next((tree, suites) for tree, suites in TREES if relative.startswith(tree + "/"))
    within = relative[len(tree) + 1 : -len(".cu")]
    return os.path.join(ROOT, suites, *within.split("/")[:-1], os.path.basename(relative)[: -len(".cu")] + SUFFIX)


def cmd_cu_wrappers(a):
    wanted = {}
    for relative in sources():
        wanted[os.path.normpath(wrapper_path(relative))] = wrapper_text(relative)
    written = 0
    for path, text in wanted.items():
        current = None
        if os.path.isfile(path):
            with open(path, encoding="utf-8", newline="") as old:
                current = old.read()
        if current != text:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as out:
                out.write(text)
            written += 1
    removed = 0
    for suites in SUITES:
        for top, _, files in os.walk(os.path.join(ROOT, suites)):
            for name in files:
                path = os.path.normpath(os.path.join(top, name))
                if name.endswith(SUFFIX) and path not in wanted:
                    os.remove(path)
                    removed += 1
    print("cu wrappers: %d sources, %d written, %d removed" % (len(wanted), written, removed))
    return 0


def msvc_compiler():
    """MSVC's cl.exe, nvcc's host compiler on Windows, as utils/tools/toolchain_where.py finds it, or None."""
    return toolchain_where.where("msvc", "cl")


def msvc_env(compiler):
    """The environment that vcvars64.bat sets beside the cl.exe at `compiler`. CMake links its test programs through the linker
    and the resource compiler of MSVC, which read their tools and libraries from it."""
    studio = compiler[: compiler.lower().index(os.path.join("vc", "tools").lower())]
    script = os.path.join(studio, "VC", "Auxiliary", "Build", "vcvars64.bat")
    ran = subprocess.run('"%s" >nul && set' % script, shell=True, capture_output=True, text=True, check=False)
    return dict(line.split("=", 1) for line in ran.stdout.splitlines() if "=" in line)


def built(targets):
    """Configures the CMake project and builds `targets`, or every target where `targets` is empty, and returns the exit code.
    Ninja's -k 0 goes on past a target that does not compile, which lists every one that does not in one build."""
    cmake = toolchain_where.where("cmake")
    if cmake is None:
        return 1
    nvcc = toolchain_where.where("cuda")
    if nvcc is None:
        return 1
    configure = [cmake, "-S", WRAPPERS, "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
                 "-DCMAKE_CUDA_COMPILER=" + nvcc.replace("\\", "/")]
    env = None
    if sys.platform == "win32":
        compiler = msvc_compiler()
        if compiler is None:
            print("cu: no MSVC cl.exe for nvcc's host compiler")
            return 1
        configure += ["-DORIOR_CU_HOST=" + compiler.replace("\\", "/")]
        env = msvc_env(compiler)
    code = subprocess.run(configure, cwd=ROOT, env=env, check=False).returncode
    if code != 0:
        return code
    chosen = ["--target", *targets] if targets else []
    return subprocess.run([cmake, "--build", BUILD, *chosen, "--", "-k", "0"], cwd=ROOT, env=env, check=False).returncode


def cmd_cu_build(a):
    return built(["wrap_" + name for name in a.names])


def engine_built():
    """The engine built into ENGINE by src/build_engine.sh, its output in build/cu_unit/engine_build.txt: the exit code. Each object
    compiles again only where its source or a header it read changed."""
    os.makedirs(BUILD, exist_ok=True)
    log_path = os.path.join(BUILD, "engine_build.txt")
    # a suite links the objects of the engine, and the library itself has no reader here
    env = dict(os.environ, BUILD_OUT=ENGINE.replace("\\", "/"), ENGINE_OBJECTS_ONLY="1")
    with open(log_path, "w", encoding="utf-8") as log:
        code = subprocess.run([harness_script.bash(), os.path.join(ROOT, "src", "build_engine.sh")], cwd=ROOT, env=env,
                              stdout=log, stderr=subprocess.STDOUT, check=False).returncode
    if code != 0:
        with open(log_path, encoding="utf-8", errors="replace") as log:
            print("".join(log.readlines()[-20:]), flush=True)
        print("cu: the engine did not build, exit %d (%s)" % (code, log_path), flush=True)
    return code


def wrapped_source(name):
    """The source that the suite test_<name> wraps, from the top of the tree, or None where no source has that name."""
    found = [relative for relative in sources() if os.path.basename(relative) == name + ".cu"]
    return found[0] if found else None


def suite_linked(suite_dir, unity, suffix):
    """The program of the suite in `suite_dir`, linked with the engine through SUITE_LINK, or None where it did not link. The
    link's output goes to <program>.link.txt."""
    name = os.path.basename(suite_dir)
    source = wrapped_source(name[len("test_"):])
    if source is None:
        print("  %s wraps no source of src/cu or includes" % name, flush=True)
        return None
    os.makedirs(SUITE_PROGRAMS, exist_ok=True)
    program = os.path.join(SUITE_PROGRAMS, name + suffix)
    words = [ROOT, ENGINE, program, os.path.join(suite_dir, name + ".cu"), os.path.join(suite_dir, "unity_runner.cu"),
             source.replace("/", "__"), os.path.join(unity, "src")]
    log_path = os.path.join(SUITE_PROGRAMS, name + ".link.txt")
    with open(log_path, "w", encoding="utf-8") as log:
        code = subprocess.run([harness_script.bash(), SUITE_LINK, *(word.replace("\\", "/") for word in words)],
                              cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=False).returncode
    if code != 0 or not os.path.isfile(program):
        with open(log_path, encoding="utf-8", errors="replace") as log:
            lines = [line for line in log if "error" in line.lower()]
        print("".join(lines[-20:]), flush=True)
        print("  %s did not build (%s)" % (name, log_path), flush=True)
        return None
    return program


def suite_tried(suite_dir, unity, suffix, run, env):
    """One link and one run of a suite: its tests, its failures, and whether the suite failed."""
    program = suite_linked(suite_dir, unity, suffix)
    if program is None:
        return 0, 0, True
    return harness_unity.program_ran(os.path.basename(suite_dir), program, run, env)


def suite_judged(suite_dir, unity, suffix, run, env):
    """The result of a suite on a host that can have faulty memory. It has the tests, the failures, whether the suite failed, and
    whether its runs differ. A suite that fails once has to pass two more times, else the failure stands. The runners of CI
    set CI, and there the first run alone decides."""
    result = suite_tried(suite_dir, unity, suffix, run, env)
    if not result[2] or os.environ.get("CI"):
        return (*result, False)
    for _ in range(2):
        print("  %s: failed, runs again" % os.path.basename(suite_dir), flush=True)
        again = suite_tried(suite_dir, unity, suffix, run, env)
        if again[2]:
            return (*again, False)
    return (*again, True)


def cmd_cu_test(a):
    harness_unity.lowered_priority()
    unity = harness_unity.unity_folder(ROOT)
    suites = harness_unity.suite_dirs(ROOT, a.names, SUITES, ".cu")
    for suite_dir in suites:
        harness_unity.generate_runner(ROOT, suite_dir, unity, ".cu", RUNNER_OPTIONS)
    code = engine_built()
    if code != 0:
        return code
    run = os.path.join(BUILD, "run")
    os.makedirs(run, exist_ok=True)
    env = harness_unity.suite_env()
    # A suite tests host code. The driver shows it no device, and a call that has no stand-in then fails and launches nothing
    env["CUDA_VISIBLE_DEVICES"] = "-1"
    suffix = harness_unity.host_target()[1]
    tests = 0
    failures = 0
    failing = []
    unsteady = []
    for suite_dir in suites:
        name = os.path.basename(suite_dir)
        ran_tests, ran_failures, failed, differs = suite_judged(suite_dir, unity, suffix, run, env)
        tests += ran_tests
        failures += ran_failures
        if failed:
            failing.append(name)
        if differs:
            unsteady.append(name)
    if unsteady:
        print("cu test: %d suites failed once and then passed twice: %s" % (len(unsteady), ", ".join(unsteady)), flush=True)
    return harness_unity.totals_printed(len(suites), tests, failures, failing, "cu") or code


def register(sub):
    """The cu group's commands added to harness.py's subparsers."""
    group = sub.add_parser("cu", help="every .cu under src/cu and includes given a thin wrapper, and nvcc building the wrappers through CMake")
    cu = group.add_subparsers(dest="command", required=True)
    p = cu.add_parser("wrappers", help="each source's wrapper written under utils/test/src/cu/unit or utils/test/includes/unit, a wrapper whose source is gone removed")
    p.set_defaults(fn=cmd_cu_wrappers)
    p = cu.add_parser("build", help="nvcc builds the wrappers through CMake into build/cu_unit, every one where none is named")
    p.add_argument("names", nargs="*", help="source names without .cu, such as division")
    p.set_defaults(fn=cmd_cu_build)
    p = cu.add_parser("test", help="the Unity suites of the .cu sources generated, built by nvcc and run, every one where none is named")
    p.add_argument("names", nargs="*", help="source names without .cu, such as division")
    p.set_defaults(fn=cmd_cu_test)
