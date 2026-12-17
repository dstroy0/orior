# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py cu: a thin wrapper for each .cu under src/cu and includes, and nvcc builds the wrappers through CMake.

    harness.py cu wrappers          writes the wrapper of each source under utils/test/src/cu/unit or utils/test/includes/unit.
                                    It removes each wrapper whose source does not exist.
    harness.py cu build [name...]   nvcc builds the wrappers into build/cu_unit. A name is the name of a source. With no name,
                                    it builds every one.
    harness.py cu test [name...]    writes the Unity suites of the .cu sources, and nvcc builds them. Then it runs them. With no
                                    name, it does this for every one.

nvcc compiles a .cu as C++. Its static functions, kernels and device functions have no C linkage. Many of its signatures name std::
types that no C caller can write.

A wrapper is a translation unit that includes its source. A Unity suite that nvcc compiles includes the wrapper, and so the suite
calls every function of the source. The wrapper of a source with a `main` renames it to <source>_main,
and the runner of the suite holds the main of the program. No two sources share a header's name, as
utils/maint/engine/clangd_database.py checks, and one include path serves them all."""

import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_unity  # noqa: E402

ROOT = findroot.root()
# each tree of .cu sources beside the folder its wrappers and suites are in, both from the top of the tree. The first
# folder holds the CMake lists that build every wrapper and suite
TREES = (("src/cu", "utils/test/src/cu/unit"), ("includes", "utils/test/includes/unit"))
SUITES = tuple(suites for _, suites in TREES)
WRAPPERS = os.path.join(ROOT, TREES[0][1])
BUILD = os.path.join(ROOT, "build", "cu_unit")
SUFFIX = "_wrap.cu"
# Unity's generator options for the runner of each suite here, which holds the entry, as the suites do not link the platform
RUNNER_OPTIONS = os.path.join(TREES[0][1], "unity_runner.yml")
HEAD = "// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>\n// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational\n"
PROGRAM_ENTRY = re.compile(r"^\s*int\s+main\s*\(", re.M)


def sources():
    """Every .cu under each tree but those of MMgr and embedded_types, which have their own suites. Each comes as its path from
    the top of the tree with forward slashes, in sorted order."""
    found = []
    for tree, _ in TREES:
        folder = os.path.join(ROOT, *tree.split("/"))
        for top, directories, files in os.walk(folder):
            if os.path.normpath(top) == os.path.normpath(folder):
                directories[:] = [name for name in directories if name not in ("mmgr", "embedded_types")]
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
    """MSVC's cl.exe, nvcc's host compiler on Windows, as this tree's imp finds it, or None."""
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


def cmd_cu_test(a):
    harness_unity.lowered_priority()
    unity = harness_unity.unity_folder(ROOT)
    suites = harness_unity.suite_dirs(ROOT, a.names, SUITES, ".cu")
    for suite_dir in suites:
        harness_unity.generate_runner(ROOT, suite_dir, unity, ".cu", RUNNER_OPTIONS)
    names = [os.path.basename(suite_dir) for suite_dir in suites]
    code = built(names)
    run = os.path.join(BUILD, "run")
    os.makedirs(run, exist_ok=True)
    env = harness_unity.suite_env()
    suffix = harness_unity.host_target()[1]
    tests = 0
    failures = 0
    failing = []
    for name in names:
        program = os.path.join(BUILD, "suites", name + suffix)
        if not os.path.isfile(program):
            print("  %s did not build" % name, flush=True)
            failing.append(name)
            continue
        ran_tests, ran_failures, failed = harness_unity.program_ran(name, program, run, env)
        tests += ran_tests
        failures += ran_failures
        if failed:
            failing.append(name)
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
