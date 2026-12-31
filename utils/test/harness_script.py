# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""What the harness's modules share to run a script: the bash, the run of a child, and the read of its output."""

import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

ROOT = findroot.root()
# the lines a suite's checks print as the harness reads them: "N checks, M failed" and "test exit N"
CHECKS_LINE = re.compile(r"(\d+) checks, (\d+) failed")
EXIT_LINE = re.compile(r"test exit (\d+)")
# the first line of a check that failed, and what it says where a suite asked for a device and got none
FAILED_LINE = re.compile(r"^\s*FAIL(?:ED)?\b.*$", re.MULTILINE)
NO_DEVICE = re.compile(r"tessera: the (?:sim's job is requested|device's daemon admits the test's job)|the device's tessera daemon did not admit the test|FAIL a device answers$")


def output_read(text):
    """(checks, failed, exits) of a suite's output: the checks and failures its check lines count, and every test exit
    it printed."""
    checks = failed = 0
    for m in CHECKS_LINE.finditer(text):
        checks += int(m.group(1))
        failed += int(m.group(2))
    return checks, failed, [int(m.group(1)) for m in EXIT_LINE.finditer(text)]


def device_refused(text):
    """1 where the first check that failed says that the suite asked for a device and got none. A failure before it, a
    build that failed and a suite that says nothing are no such answer."""
    first = FAILED_LINE.search(text)
    return first is not None and "build failed" not in text and "did not build" not in text and NO_DEVICE.search(first.group(0)) is not None


def bash():
    """The bash the scripts run under: on Windows, Git's, not the System32 one that opens WSL."""
    if os.name != "nt":
        return "bash"
    # the bash of utils/tools/toolchain_where.py passes over System32 and WindowsApps, where the bash that opens WSL is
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


def suite_library_built(target, env):
    """The library of the suites of a repository with no command line, built through the support of export. Its path, or None
    where the build failed."""
    script = os.path.join(os.path.join("deps", "export", "utils", "test", "support"), "suite_library.sh").replace("\\", "/")
    code = streamed([bash(), script, "."], env=env)
    if code != 0:
        print("the build of the suites' library ended with %d" % code, flush=True)
        return None
    return os.path.join(ROOT, "build", "suites", target, "libsuites.a")
