# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py cli: builds the CLI, runs its checks and times its common paths.

    harness.py cli build                  the CLI library and programs, ui/cli/build.sh.

    harness.py cli test [name...]         the CLI's Unity suites, each of them with no name.

    harness.py cli coverage build|test|report  the suites for gcov, and their report in build/sonarqube/coverage.xml.

    harness.py cli run -- WORD...         one command of the CLI as built, from the root of the tree.

    harness.py cli bench [--label L] [--repeat N]  the times of the common paths, with rows in build/harness/bench.

A child's output streams through the harness's own; the invocation's log under build/harness/log therefore holds it."""

import argparse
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
CLI_BUILD = "ui/cli/build.sh"
CLI_BENCH = "utils/test/src/ui/cli/cli_bench.sh"
# the lines a suite's checks print as the harness reads them: "N checks, M failed" and "test exit N"
CHECKS_LINE = re.compile(r"(\d+) checks, (\d+) failed")
EXIT_LINE = re.compile(r"test exit (\d+)")


def output_read(text):
    """(checks, failed, exits) of a suite's output: the checks and failures its check lines count, and every test exit
    it printed."""
    checks = failed = 0
    for m in CHECKS_LINE.finditer(text):
        checks += int(m.group(1))
        failed += int(m.group(2))
    return checks, failed, [int(m.group(1)) for m in EXIT_LINE.finditer(text)]


def checks_summed(label, text, code):
    """The checks of the output `text` counted, printed after `label`. Each failed check prints above the count, with
    the words of its own line. The call gives the failed checks, the files that failed, and every test exit."""
    checks, failed, exits = output_read(text)
    # a file ended as stalled printed no exit of its own
    failing = sum(1 for one in exits if one != 0) + (1 if code == 124 else 0)
    for line in text.splitlines():
        if line.startswith("  FAIL "):
            print("%s: failed: %s" % (label, line[len("  FAIL "):]), flush=True)
    print("%s: %d checks, %d failed, %d of %d files failing" % (label, checks, failed, failing, len(exits)), flush=True)
    return failed, failing, exits


def bash():
    """The bash the scripts run under: on Windows, Git's, not the System32 one that opens WSL."""
    if os.name != "nt":
        return "bash"
    # the bash of toolchains.json passes over System32 and WindowsApps, where the bash that opens WSL is
    found = toolchain_where.where("bash")
    if found is None:
        raise SystemExit("Git's bash was not found")
    return found


def processor_seconds(process, job=None):
    """The processor time of a child and its descendants, in seconds. None where the system does not give it. On
    Windows `job` gives the descendants. The child joins that job as it starts (harness_win32.job_joined)."""
    if os.name == "nt":
        import harness_win32 as win

        return win.job_processor_seconds(job) if job else None
    # a system with no /proc, as macOS has none, cannot say
    if not os.path.isdir("/proc"):
        return None
    # every process under the child, running or ended: a process's own stat counts its running children not at all
    parents = {}
    ticks = {}
    for name in os.listdir("/proc"):
        if not name.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % name, encoding="ascii", errors="replace") as stat:
                fields = stat.read().rsplit(")", 1)[1].split()
            parents[int(name)] = int(fields[1])
            ticks[int(name)] = int(fields[11]) + int(fields[12]) + int(fields[13]) + int(fields[14])
        except (OSError, IndexError, ValueError):
            continue
    if process.pid not in ticks:
        return None
    total = 0
    for pid, ticked in ticks.items():
        above = pid
        while (above != process.pid) and (above in parents) and (above != 1):
            above = parents[above]
        total += ticked if above == process.pid else 0
    return total / os.sysconf("SC_CLK_TCK")


def idle_processor_seconds():
    """The time that the processors of the machine had no work, summed over each of them, in seconds. None where the
    system does not give it."""
    if os.name == "nt":
        import harness_win32 as win

        return win.idle_processor_seconds()
    try:
        with open("/proc/stat", encoding="ascii", errors="replace") as stat:
            return int(stat.readline().split()[4]) / os.sysconf("SC_CLK_TCK")
    except (OSError, IndexError, ValueError):
        return None


# A child stalls where it gives no line and uses no processor time for STALL_SECONDS, and the harness then ends it. A
# quiet child that still works gets a heartbeat line each HEARTBEAT_SECONDS. The tests run at a low priority, and on a
# full machine a child that has work waits for its turn. Thus only the time with a processor to spare counts toward a
# stall. SPARE_SHARE is the share of one processor that the machine must have to spare
STALL_SECONDS = 90
HEARTBEAT_SECONDS = 30
SPARE_SHARE = 0.5


def streamed(command, cwd=ROOT, env=None, stall=STALL_SECONDS, seen=None):
    """Runs a command and gives its exit code. Its output goes line by line to the harness's standard output, and each
    line goes to `seen` where that is a list.

    A quiet child gets a heartbeat line each HEARTBEAT_SECONDS. The harness ends a child that uses no processor time
    for `stall` seconds while the machine has a processor to spare. The exit code is then 124.

    A child whose work runs inside a container shows no processor time here. Give such a child no `stall`, and it has
    the heartbeat alone."""
    import queue
    import threading
    import time

    # on Windows the child starts suspended and joins a job before it runs. The job then counts every process under it
    job = None
    flags = 0
    if os.name == "nt":
        import harness_win32 as win

        flags = win.CREATE_SUSPENDED
    process = subprocess.Popen(command, cwd=cwd, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", bufsize=1, creationflags=flags)
    if os.name == "nt":
        job = win.job_joined(process._handle)
        if win.threads_resumed(process.pid) == 0:
            process.kill()
            process.wait()
            print("not started: the child's thread could not be let run: %s" % " ".join(command), flush=True)
            return 1
    lines = queue.Queue()

    def reading():
        for line in process.stdout:
            lines.put(line)
        lines.put(None)

    threading.Thread(target=reading, daemon=True).start()
    quiet_since = time.monotonic()
    said_at = quiet_since
    cpu_was = processor_seconds(process, job)
    idle_was = idle_processor_seconds()
    looked_at = quiet_since
    still = 0.0
    while True:
        try:
            line = lines.get(timeout=5)
        except queue.Empty:
            now = time.monotonic()
            cpu = processor_seconds(process, job)
            idle = idle_processor_seconds()
            spare = (idle is None) or (idle_was is None) or (idle - idle_was >= SPARE_SHARE * (now - looked_at))
            still += (now - looked_at) if spare else 0.0
            if cpu is not None and cpu_was is not None and cpu > cpu_was + 0.05:
                still = 0.0
            idle_was = idle
            looked_at = now
            cpu_was = cpu if cpu is not None else cpu_was
            # a system that cannot say the child's processor time, as macOS cannot, gives no ground to call a quiet
            # child stalled: the heartbeat alone
            if (stall is not None) and (cpu is not None) and (still >= stall):
                print("stalled: no output and no processor time for %d s, ended: %s" % (stall, " ".join(command)), flush=True)
                # the child's own children are in its job, and a stalled check is such a child of its script
                if job is not None:
                    win.job_ended(job)
                process.kill()
                process.wait()
                return 124
            if now - said_at >= HEARTBEAT_SECONDS:
                said_at = now
                print("alive: quiet %d s, processor %.1f s" % (now - quiet_since, cpu or 0.0), flush=True)
            continue
        if line is None:
            break
        print(line, end="", flush=True)
        if seen is not None:
            seen.append(line)
        quiet_since = said_at = looked_at = time.monotonic()
        idle_was = idle_processor_seconds()
        still = 0.0
    return process.wait()


def cmd_cli_build(a):
    return streamed([bash(), CLI_BUILD])


def checks_env(a):
    """The checks' environment: a suite's, which leaves the fixtures' commits and tags unsigned, with the settings
    `--sanitize` and `--owners` give."""
    env = harness_unity.suite_env()
    if a.sanitize:
        env["ORIOR_SANITIZE"] = a.sanitize
    if a.owners:
        env["ORIOR_CELLS_OWNERS"] = "1"
    return env


def library_archive(folder):
    """The path of impero's archive in build/cli/<folder>."""
    return os.path.join(ROOT, "build", "cli", folder, "lib" + harness_unity.program_name(ROOT, "cli") + ".a")


def suite_library_built(target, env):
    """The library of the suites of a repository with no command line, built through the support of export. Its path, or None
    where the build failed."""
    script = os.path.join(harness_unity.support_folder(ROOT), "suite_library.sh").replace("\\", "/")
    code = streamed([bash(), script, "."], env=env)
    if code != 0:
        print("the build of the suites' library ended with %d" % code, flush=True)
        return None
    return os.path.join(ROOT, "build", "suites", target, "libsuites.a")


def cmd_cli_test(a):
    if a.cases:
        return harness_unity.show_cases(ROOT, a.cases)
    build_env = harness_unity.sanitize_env(a.sanitize, "build/sanitizer_build", dict(checks_env(a) or os.environ))
    if a.owners:
        os.environ["ORIOR_CELLS_OWNERS"] = "1"
    # the suites that fake a tool in Python run it with the harness's own interpreter
    os.environ["ORIOR_TEST_PYTHON"] = sys.executable

    def library_built(target, window):
        """impero's library built for `target` through ui/cli/build.sh, and the window's archive where `window` is true:
        impero's archive, or None where a build failed."""
        if not os.path.isfile(os.path.join(ROOT, CLI_BUILD)):
            return suite_library_built(target, build_env)
        code = streamed([bash(), CLI_BUILD, "library", target], env=build_env)
        if code != 0:
            print("the library's build ended with %d" % code, flush=True)
            return None
        # the program too, from the same objects: the sessions suite starts it as a session's far end
        code = streamed([bash(), CLI_BUILD, target], env=build_env)
        if code != 0:
            print("the program's build ended with %d" % code, flush=True)
            return None
        code = streamed([bash(), CLI_BUILD, "window-library", target], env=build_env) if window else 0
        if code != 0:
            print("the window's archive's build ended with %d" % code, flush=True)
            return None
        return library_archive(target + (("-" + a.sanitize) if a.sanitize else ""))

    return harness_unity.run_suites(ROOT, a.names, library_built, a.sanitize)


def coverage_env():
    """The environment that makes ui/cli/build.sh build for coverage."""
    return dict(os.environ, ORIOR_COVERAGE="1")


def coverage_library_built(target, window):
    """impero's library built for coverage for `target`, and the window's archive where `window` is true: impero's
    archive, or None where a build failed."""
    if streamed([bash(), CLI_BUILD, "library", target], env=coverage_env()) != 0:
        return None
    if window and (streamed([bash(), CLI_BUILD, "window-library", target], env=coverage_env()) != 0):
        return None
    return library_archive(target + "-coverage")


def cmd_cli_coverage_build(a):
    # The program and the window have no suite. Their build lets a build wrapper record every source
    code = harness_unity.coverage_built(ROOT, a.names, coverage_library_built)
    for words in ((CLI_BUILD,), (CLI_BUILD, "window")):
        code = code or streamed([bash(), *words], env=coverage_env())
    return code


def cmd_cli_coverage_test(a):
    code = harness_unity.coverage_ran(ROOT, a.names)
    if a.names:
        return code
    # The window's checks run too, built for coverage, for the lines of the window and the view that no suite of the CLI
    # reaches. They take the display that the caller gives, as `window check` does. The scan's job gives a virtual one
    # through xvfb-run, as the job of ui.yml does
    import harness_window

    env = dict(harness_unity.suite_env(), ORIOR_COVERAGE="1")
    seen = []
    ran = streamed([bash(), harness_window.GUI_CHECKS], seen=seen, env=env)
    failed, failing, _ = checks_summed("window check", "".join(seen), ran)
    return code or ran or (1 if (failed or failing) else 0)


def cmd_cli_coverage_report(a):
    return harness_unity.coverage_report(ROOT)


def cmd_cli_run(a):
    # A command can work inside a container, which shows no processor time here. Thus it gets the heartbeat alone
    target, suffix, _ = harness_unity.host_target()
    program = os.path.join(ROOT, "build", "cli", target, harness_unity.program_name(ROOT, "cli") + suffix)
    if not os.path.isfile(program):
        print("%s is not built: harness.py cli build" % program)
        return 1
    words_given = a.words[1:] if a.words[:1] == ["--"] else a.words
    return streamed([program, *words_given], stall=None)


def cmd_cli_bench(a):
    if not a.docker:
        return streamed([bash(), CLI_BENCH, a.label, str(a.repeat)])
    # The sources go into the container's own filesystem first, and thus the rows measure the code and not the mount.
    # The rows of the run go after those of the host's bench.tsv, under a label that says where they ran
    inside = ("mkdir -p /work /usr/src/build/harness/bench && cp -r /usr/src/ui /usr/src/src /usr/src/utils /usr/src/bin_names.tsv /work/"
              " && cd /work && bash utils/test/src/ui/cli/cli_bench.sh %s %d"
              " && cat build/harness/bench/bench.tsv >> /usr/src/build/harness/bench/bench.tsv") % ("docker-" + a.label, a.repeat)
    return streamed(["docker", "run", "--rm", "-v", ROOT + ":/usr/src", "-w", "/usr/src", "orior-test-window", "sh", "-c", inside], stall=None,
                    env=dict(os.environ, MSYS_NO_PATHCONV="1"))




def register(sub):
    """The cli group's commands added to harness.py's subparsers."""
    group = sub.add_parser("cli", help="the CLI built and its checks run")
    cli = group.add_subparsers(dest="command", required=True)
    p = cli.add_parser("build", help="the CLI library and programs, through ui/cli/build.sh")
    p.set_defaults(fn=cmd_cli_build)
    p = cli.add_parser("test", help="the CLI's Unity suites generated, built and run, every one where none is named")
    p.add_argument("names", nargs="*", help="suite names, the module of utils/test/src/ui/cli/unit/<module>/test_<module>")
    p.add_argument("--cases", default="", help="print what the generator registers in this suite and what it would skip")
    p.add_argument("--sanitize", choices=("address", "thread", "undefined", "memory", "leak", "hwaddress"), default="", help="the suites built and run under this sanitizer, a report failing its suite")
    p.add_argument("--owners", action="store_true", help="each suite's end prints MMgr's owner table, every owner's bytes now and its peak")
    p.set_defaults(fn=cmd_cli_test)
    p = cli.add_parser("coverage", help="the CLI's Unity suites built for gcov, run, and their counts merged through gcovr for the scanner")
    coverage = p.add_subparsers(dest="step", required=True)
    q = coverage.add_parser("build", help="the library, the suites, the program and the window built with --coverage under build/cli/<target>-coverage")
    q.add_argument("names", nargs="*", help="suite names, every suite where none are named")
    q.set_defaults(fn=cmd_cli_coverage_build)
    q = coverage.add_parser("test", help="the suites built for coverage run, the .gcda of any earlier run removed first, and the window's checks where no suite is named")
    q.add_argument("names", nargs="*", help="suite names, every suite where none are named")
    q.set_defaults(fn=cmd_cli_coverage_test)
    q = coverage.add_parser("report", help="the .gcda merged through gcovr into build/sonarqube/coverage.xml")
    q.set_defaults(fn=cmd_cli_coverage_report)
    p = cli.add_parser("run", help="one command of the CLI as built, from the root of the tree")
    p.add_argument("words", nargs=argparse.REMAINDER, help="the command and its words, after --")
    p.set_defaults(fn=cmd_cli_run)
    p = cli.add_parser("bench", help="the CLI's common paths timed over ui/cli/src, rows retained in build/harness/bench/bench.tsv")
    p.add_argument("--label", default="", help="the run's label in the retained rows, such as before or after")
    p.add_argument("--repeat", type=int, default=5, help="how many times each pass runs, the least time retained")
    p.add_argument("--docker", action="store_true", help="run in the Linux test image, on a copy of the tree inside it")
    p.set_defaults(fn=cmd_cli_bench)


