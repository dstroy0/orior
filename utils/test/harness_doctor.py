# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py doctor: what the CLI's suites need on this machine, what is not there, and how to get it.

    harness.py doctor

The first part looks at the machine now. It checks Docker and the services of harness.py services. It checks the
first Python on the PATH with the packages that the suites import, and the programs that the suites start.

The second part reads the last `harness.py cli test`. Each suite keeps its output in build/cli_unit/<suite>.out.txt,
and each case that a suite ignored says why there. The doctor groups those reasons, and gives the fix of each. It
counts the cases of another system apart, since no fix on this machine runs them. For a reason with no fix in the
table, the doctor names the test that gives it, to read there."""

import os
import re
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

RUN = findroot.at("build", "cli_unit")
IGNORED = re.compile(r"^(?P<file>[^:]+):(?P<line>\d+):(?P<test>[^:]+):IGNORE: ?(?P<why>.*)$")

# The reasons of cases that only another system runs, or only a machine without a tool. Each is the start of a
# reason that a suite prints
OTHER_SYSTEM = (
    "the Windows loader's search", "a job object is Windows's", "a Windows section", "a Windows drive",
    "a drive is Windows's", "a path's case is ignored on Windows", "git's bash launcher is Windows's",
    "the reader's PATH on Windows is the registry's", "no Visual Studio with its C++ tools is found",
    "a Linux memfd seal", "POSIX file modes", "a login shell is POSIX's", "a process group is POSIX's",
    "a POSIX path", "a path from the root is POSIX's", "the host of the remote mode runs on Linux and macOS",
    "a WSL distribution is Windows's",
    # the cases of a machine without a tool, which a machine with it skips
    "the Python kernel has debugpy",
)

# The fix of each reason, by the start of the reason that a suite prints
FIXES = (
    ("ORIOR_PG_PASSWORD", "harness.py services up"),
    ("ORIOR_MYSQL_PASSWORD", "harness.py services up"),
    ("no PostgreSQL answers", "harness.py services up"),
    ("no MySQL answers", "harness.py services up"),
    ("no MariaDB answers", "harness.py services up"),
    ("no ssh or password is named for the tests", "harness.py services up"),
    ("no Python with pytest", "install pytest into the first Python on the PATH: {python} -m pip install pytest"),
    ("no Python kernel", "install ipykernel into a Python that impero finds: {python} -m pip install ipykernel"),
    ("no kernel on this machine", "install ipykernel into a Python that impero finds: {python} -m pip install ipykernel"),
    ("the Python kernel has no debugpy", "install debugpy beside ipykernel: {python} -m pip install debugpy"),
    ("no Python", "install Python 3, and put it on the PATH as python3 (python on Windows)"),
    ("no keychain", "on Linux, install secret-tool (package libsecret-tools) and run a Secret Service, such as "
                    "GNOME Keyring, in the session; on macOS and Windows the system's keychain serves"),
    ("no C compiler", "install clang, or add its folder to utils/tools/toolchain_folders.tsv"),
    ("no nvcc is found", "install the CUDA toolkit, or add its folder to utils/tools/toolchain_folders.tsv"),
    ("the machine has no bash", "install bash, and put it on the PATH"),
    ("the job shows no line, the machine having no bash", "install bash, and put it on the PATH"),
    ("no bash on this machine", "install bash, and put it on the PATH"),
    ("the system has no monospace", "install a monospace font, such as DejaVu Sans Mono (package fonts-dejavu-core)"),
    ("no tree is found", "run the suites inside a clone of orior, or set ORIOR_ROOT to one"),
    ("no impero is named for the tests", "build impero first: harness.py cli build"),
    ("ORIOR_CUPS", "harness.py services up, or set ORIOR_CUPS to host:port of a CUPS server with a shared printer "
                   "that takes PDF"),
    ("ORIOR_REMOTE_TEST_HOST", "name the far host in build/harness/remote_tests.json: \"host\" is user@host of an "
                               "ssh server on port 22 that takes the key ~/.ssh/id_ed25519, \"imp\" is imp's path "
                               "there, and \"tree\" is a tree there; ~/.ssh/known_hosts must know the host"),
    ("ORIOR_REMOTE_TEST_DOCKER", "harness.py services up imp, or name a container in build/harness/remote_tests.json "
                                 "as \"docker\" and imp's path in it as \"docker_imp\""),
    ("ORIOR_REMOTE_TEST_WSL", "name a WSL distribution in build/harness/remote_tests.json as \"wsl\" and imp's path "
                              "in it as \"wsl_imp\""),
    ("ORIOR_DISASM_LOOP", "set ORIOR_DISASM_LOOP to a C source file; the loop needs LLVM's clang, llvm-nm and "
                          "llvm-objdump, and Ghidra"),
    ("the build's tool is not on this machine", "install the build tool that the case names, and put it on the PATH"),
)


def found(program):
    """The path of `program` on the PATH that the suites run with, or None."""
    return shutil.which(program)


def first_python():
    """The path of the first Python on the suites' PATH, as the suites find it, or None."""
    return found("python") if sys.platform == "win32" else found("python3")


def imports(python, module):
    """1 where `python` imports `module`."""
    ran = subprocess.run([python, "-c", "import " + module], stdin=subprocess.DEVNULL, capture_output=True, check=False)
    return ran.returncode == 0


def line(ok, name, said):
    """One line of the machine's part: a mark, the thing, and what the doctor saw or what to do."""
    print("  %s %-14s %s" % ("ok" if ok else "--", name, said), flush=True)


def machine_read():
    """The machine's part: each thing that the suites need, there or not, and what to do where it is not."""
    import harness_services  # pylint: disable=import-outside-toplevel

    print("this machine")
    docker = harness_services.docker_program()
    answered = None
    if docker is not None:
        answered = subprocess.run([docker, "info", "--format", "{{.OSType}}"], stdin=subprocess.DEVNULL,
                                  capture_output=True, text=True, check=False)
    if docker is None:
        line(0, "docker", "not installed: install Docker Engine (Linux) or Docker Desktop, for harness.py services")
    elif answered.returncode != 0:
        line(0, "docker", "does not answer: start its engine; on Linux, join the docker group and log in again")
    else:
        line(answered.stdout.strip() == "linux", "docker", "answers, with %s containers" % answered.stdout.strip())
    if docker is not None and answered.returncode == 0:
        states = {name: harness_services.container_state(service["container"])
                  for name, service in harness_services.SERVICES.items()}
        down = [name for name, state in states.items() if state != "running"]
        line(not down, "services", "all run" if not down else
             "%s not running: harness.py services up" % ", ".join(down))
    python = first_python()
    if python is None:
        line(0, "python", "not on the PATH: install Python 3")
    else:
        line(1, "python", python)
        for module, use in (("pytest", "the Python test runs"), ("ipykernel", "the notebook kernels"),
                            ("debugpy", "the debugger of a kernel")):
            there = imports(python, module)
            line(there, module, "in that Python" if there else
                 "not in that Python, for %s: %s -m pip install %s" % (use, python, module))
    # the toolchains as this tree's imp finds them, then the programs that are no toolchain, on the PATH
    for tool, program, use in (("llvm", "clang", "the C compiler of the suites' builds"),
                               ("bash", "bash", "the jobs' shell"), ("git", "git", "the suites' fixtures")):
        where = toolchain_where.where(tool, program, quiet=True)
        line(where is not None, program, where if where else
             "not found, for %s: add its folder to utils/tools/toolchain_folders.tsv" % use)
    for program, use in (("ssh", "the tunnels"), ("secret-tool", "the keychain")):
        if program == "secret-tool" and not sys.platform.startswith("linux"):
            continue
        where = found(program)
        line(where is not None, program, where if where else "not on the PATH, for %s" % use)
    return python


def toolchains_read():
    """Each toolchain of utils/tools/toolchain_folders.tsv for this system, with the path of its program."""
    print("\nthe toolchains")
    system = toolchain_where.system_named()
    with open(toolchain_where.TABLE, encoding="utf-8") as table:
        rows = [text.rstrip("\r\n").split("\t") for text in table if not text.startswith("#")]
    for tool in dict.fromkeys(row[0] for row in rows if row[1] == system):
        where = toolchain_where.where(tool, quiet=True)
        line(where is not None, tool, where if where else "not found")
    print("\n  a toolchain that is not found: install it, or add its folder to utils/tools/toolchain_folders.tsv")


def skips_read():
    """Each case that the last run ignored: its reason, its test and its file, from the suites' output files. A suite
    that the tree no longer holds left its output behind, and that output tells nothing of this tree. Thus the call
    reads only the suites that harness_unity finds now."""
    import harness_unity

    skips = []
    newest = 0.0
    if not os.path.isdir(RUN):
        return skips, newest
    present = {os.path.basename(folder) for folder in harness_unity.suite_dirs(findroot.root(), [])}
    for entry in sorted(os.listdir(RUN)):
        if not entry.endswith(".out.txt") or entry[: -len(".out.txt")] not in present:
            continue
        path = os.path.join(RUN, entry)
        newest = max(newest, os.path.getmtime(path))
        with open(path, encoding="utf-8", errors="replace") as out:
            for text in out:
                found = IGNORED.match(text.rstrip("\n"))
                if found:
                    skips.append((found.group("why").strip(), entry[:-len(".out.txt")], found.group("file"),
                                  found.group("line")))
    return skips, newest


def fix_of(why):
    """The fix of a reason, or None where the table holds none."""
    for start, fix in FIXES:
        if why.startswith(start):
            return fix
    return None


def skips_said(skips, newest, python):
    """The run's part: the reasons grouped, each with its count, its suites and its fix."""
    if not skips and newest == 0.0:
        print("\nthe last cli test: none found in %s; run harness.py cli test first" % os.path.relpath(RUN, findroot.root()))
        return
    hours = (time.time() - newest) / 3600.0
    print("\nthe last cli test's ignored cases (%s, %.1f hours ago)" % (os.path.relpath(RUN, findroot.root()), hours))
    other = [skip for skip in skips if skip[0].startswith(OTHER_SYSTEM)]
    here = [skip for skip in skips if not skip[0].startswith(OTHER_SYSTEM)]
    reasons = {}
    for skip in here:
        reasons.setdefault(skip[0], []).append(skip)
    for why, cases in sorted(reasons.items(), key=lambda pair: -len(pair[1])):
        suites = sorted({case[1] for case in cases})
        print("  %3d  %s  (%s)" % (len(cases), why, ", ".join(suites)))
        fix = fix_of(why)
        if fix is None:
            print("       no fix in the doctor's table yet: read %s:%s" % (cases[0][2], cases[0][3]))
        else:
            print("       fix: %s" % fix.format(python=python or "python3"))
    if not here:
        print("  none that this machine can run")
    print("  %3d  cases of another system, or of a machine without a tool, which no fix here runs" % len(other))


def cmd_doctor(a):
    del a
    python = machine_read()
    toolchains_read()
    skips, newest = skips_read()
    skips_said(skips, newest, python)
    return 0


def register(sub):
    """The doctor's command added to harness.py's subparsers."""
    p = sub.add_parser("doctor", help="what the CLI's suites need on this machine, what is not there, and how to get it")
    p.set_defaults(fn=cmd_doctor)
