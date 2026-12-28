#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
"""
harness.py - the one entry point for orior's test suites.

utils/test/test_matrix.json is the source of truth: one env per suite, each with the script that
builds and runs it. Every build and run is a tessera job. `run` passes each suite's script to
tessera_run, which admits it on the device's daemon, and the daemon decides what runs beside what.

    `harness.py run`                      every suite in the matrix.
    `harness.py run codegen_device cell`  those suites alone.
    `harness.py run --report-out PATH`    and write the run's summary as a Markdown table.
    `harness.py run --coverage --host`    each suite built with GCC's counters, its streams merged into the .gcda for
                                          `cli coverage report`.

    `harness.py run --at HASH`            the suites of orior as it was at a commit.
    `harness.py run chain --only CHECK`   one check of the chain suite.
    `harness.py run NAME --build-only`    a suite built and not started.
    `harness.py run --idle SECONDS`       a suite this long with no output and no new process is hung (1800; 0 never).
    `harness.py run --host | --device`    each job on the host, with the suites that measure the device left out. Or
                                          each job on the device, which says to run with --host on a machine with none.

    `harness.py build gui | cli | mmgr`   the window's and the command line's programs, and MMgr's suites, built.
    `harness.py build tessera`            the system's tessera daemon and tessera_run, built and published to
                                          build/tessera_host
                                          (harness_build.py).

    `harness.py arith prove | match`      the Lean theory of deps/export/includes/base/arith built, and its model compared with the C
                                          bit for bit (harness_arith.py).

    `harness.py exact_types prove`        the Lean theory of deps/export/includes/base/exact_types deps/base/includes/base/exact_types built (harness_exact_types.py).

    `harness.py cli build | test | coverage`  the CLI built, its Unity suites run, and their coverage merged (harness_cli.py).
    `harness.py cli run -- WORD...`       one command of the CLI as built (harness_cli.py).
    `harness.py seal FILE...`             the seal of a table file, written and checked (harness_seal.py).
    `harness.py cu wrappers | build`      every .cu given a thin wrapper, and nvcc builds the wrappers (harness_cu.py).
    `harness.py container ...`            the window's systems as containers that stay up, each with its own copy of the
                                          tree. They are Linux, Ubuntu on arm64, Raspberry Pi's Debian, Windows and
                                          macOS (harness_container.py).

    `harness.py corpora place | fetch`     the text corpora, fetched to a drive (harness_corpora.py)

    `harness.py docs ste`                 every technical document checked against ASD-STE100 (harness_docs.py).
    `harness.py doctor`                   what the CLI's suites need on this machine, what is not there, and how to get it
                                          (harness_doctor.py).
    `harness.py example compare NAME`     an example in C compared with the same one in Python (harness_example.py).
    `harness.py evidence r`               the R hypotheses' CSVs written from build/corpora and each script run (harness_evidence.py).
    `harness.py lng witness`              every target table's probes run through its tool, each witness cell written (harness_lng.py).
    `harness.py lng prove`                the ladder cases and the matrix rows into theory/lng, and its Lean proofs built (harness_lng.py).

    `harness.py source ...`               the C sources read by the compiler and the linker's tools (harness_build.py).
    `harness.py package [--check]`        the install bundle: imp, tab and the license texts archived, installed and removed (harness_package.py).
    `harness.py push`                     main rebased onto origin/main, the source table joined, and pushed (harness_push.py).
    `harness.py services up | status | down`  the servers that the CLI's suites sign in to, as containers of this
                                          machine's Docker: PostgreSQL, MySQL, MariaDB and an ssh hop (harness_services.py).

    `harness.py sonarqube ...`            the server's project, scan and duplications (harness_sonarqube.py).
    `harness.py window ...`               the released window started, ended, pictured, measured, its suite run (harness_window.py).
    `harness.py wsl ...`                  the ext4 test volume under WSL, the tree copied onto it, commands run there (harness_wsl.py).

Every invocation is a line of build/harness/harness.log: when it began, the command line, its exit code, its
seconds and its output's file. The harness keeps its output whole under build/harness/log/.

--at exports the commit once, with git archive, to build/trees/<commit>. It fetches the commit from origin
where this clone does not hold it. Then it runs that tree's matrix there, and its logs go to
build/harness/at_<commit>/.

Every suite's nvcc goes through one compile cache, build/compile_cache (utils/maint/engine/compile_cache.py, set up
by utils/maint/engine/build_stamp.sh). The first suite that needs a source compiles it once for a tree and set of
flags, and the rest link its object. The cache keys a tree by its committed files, uncommitted changes and untracked
files, or by its commit where the run pins one.

Each suite's output goes to build/harness/<env>.log. A suite passes when
its job exits 0, every "test exit N" line it printed is 0, and no check failed ("N checks, M
failed"). A suite that prints "not run:" and no check line has the status NOT RUN. One that prints no
check line and no exit line has the status NO CHECKS. The harness reports it, and never reads its silence as a pass.

An env holds:

    `desc`    what the suite proves.
    `script`  the script, relative to the repository, that bash runs.
    `src`     the sources it builds, as +<path> under src/.
    `tests`   the test folders it runs, under utils/test/.
    `env`     settings the script runs under, NAME: VALUE.

    `wsl`     true where the script runs under WSL, which takes its settings on the command line. It runs on the
              ext4 test volume where the host has one (harness.py wsl).

Every change to the matrix goes through `harness.py env`, which splices the one env it changes
into the file as text: a change is a minimal diff. Nothing else in the file moves. A script
that must touch the table imports this module and calls splice_after, splice_replace or
splice_remove, then write_verified.
"""

import argparse
import concurrent.futures
import errno
import io
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tarfile
import time
import traceback

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import harness_arith  # noqa: E402
import harness_build  # noqa: E402
import harness_cli  # noqa: E402
import harness_container  # noqa: E402
import harness_corpora  # noqa: E402
import harness_cu  # noqa: E402
import harness_docs  # noqa: E402
import harness_doctor  # noqa: E402
import harness_evidence  # noqa: E402
import harness_example  # noqa: E402
import harness_exact_types  # noqa: E402
import harness_lng  # noqa: E402
import harness_mirror  # noqa: E402
import harness_wsl  # noqa: E402
import harness_package  # noqa: E402
import harness_push  # noqa: E402
import harness_seal  # noqa: E402
import harness_services  # noqa: E402
import harness_unity  # noqa: E402
import harness_sonarqube  # noqa: E402
import harness_window  # noqa: E402

ROOT = findroot.root()
TABLE = findroot.at("utils", "test", "test_matrix.json")

LOCK_TIMEOUT_S = 120.0  # a writer that cannot get in by then reports rather than racing
LOCK_STALE_S = 300.0  # a lock older than this belonged to a run that died
LOCK_POLL_S = 0.05


# ---------------------------------------------------------------------------
# table locking
# ---------------------------------------------------------------------------


def lock_acquire(table):
    """Take the table's lock, or report why not. O_EXCL is the atomic part on both platforms."""
    lock = str(table) + ".lock"
    deadline = time.time() + LOCK_TIMEOUT_S
    while True:
        try:
            fd = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
            os.write(fd, str(os.getpid()).encode())
            os.close(fd)
            return lock
        except OSError as e:
            if e.errno != errno.EEXIST:
                raise
        try:
            if time.time() - os.path.getmtime(lock) > LOCK_STALE_S:
                os.unlink(lock)  # the holder is gone; take it on the next pass
                continue
        except OSError:
            continue  # it vanished between the test and the stat: retry
        if time.time() > deadline:
            return None
        time.sleep(LOCK_POLL_S)


def lock_release(lock):
    try:
        os.unlink(lock)
    except OSError:
        pass


# ---------------------------------------------------------------------------
# text splices: the harness edits the table as text, and a write is a minimal diff
# ---------------------------------------------------------------------------


def env_span(text, name):
    """(pad, key_start, close) for an env. These are the indent it sits at and the index of its opening quote. The
    third is the index of the close brace that matches its object.

    The brace scan steps over string literals. A desc is free text and may carry a lone brace,
    which a counter that reads every character would take for structure.
    """
    m = re.search(r'^([ \t]*)"%s"\s*:\s*\{' % re.escape(name), text, re.M)
    if not m:
        raise KeyError(name)
    depth = 0
    start = m.start() + len(m.group(1))
    i = text.index("{", m.start())
    while i < len(text):
        c = text[i]
        if c == '"':
            i += 1
            while i < len(text) and text[i] != '"':
                i += 2 if text[i] == "\\" else 1
        elif c == "{":
            depth += 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                return m.group(1), start, i
        i += 1
    raise KeyError(name)


def reindent(block, pad):
    return "\n".join(pad + l[2:] if l.startswith("  ") else pad + l.strip() for l in block.split("\n"))


def splice_after(text, anchor, name, entry):
    """Insert entry as text directly after the anchor env's closing brace."""
    pad, _, close = env_span(text, anchor)
    # the render opens with a line's end after its brace, which would leave a blank line ahead of the entry
    block = json.dumps({name: entry}, indent=2)[1:-1].strip("\n").rstrip()
    return text[: close + 1] + ",\n" + reindent(block, pad) + text[close + 1 :]


def splice_first(text, name, entry):
    """Insert entry as text into a matrix that has no env."""
    at = text.index('"envs": {') + len('"envs": {')
    block = json.dumps({name: entry}, indent=2)[1:-1].strip("\n").rstrip()
    return text[:at] + "\n" + reindent(block, "    ") + "\n  " + text[at:].lstrip()


def splice_replace(text, name, entry):
    """Replace an env's whole `"name": {...}` in place, rendered at the indent it already sits at.

    The same render as splice_after: an updated env and a new one have the same indent. The render
    leaves out the leading pad, because the text ahead of key_start already carries it.
    """
    pad, key_start, close = env_span(text, name)
    block = json.dumps({name: entry}, indent=2)[1:-1].rstrip()
    return text[:key_start] + reindent(block, pad).lstrip() + text[close + 1 :]


def splice_remove(text, name):
    """Cut an env's whole `"name": {...}` out, with the one comma that joined it to the envs beside it.

    The comma sits after the close brace for every env but the last, where it sits before the key.
    A cut of the wrong comma, or of neither, leaves a table that no parser reads.
    """
    pad, key_start, close = env_span(text, name)
    end = close + 1
    tail = text[end:]
    lead = len(tail) - len(tail.lstrip(" \t\r\n"))
    if tail[lead : lead + 1] == ",":
        end += lead + 1  # not the last env: take the comma that follows it, and the rest of its line
        while end < len(text) and text[end] in " \t\r":
            end += 1
        if text[end : end + 1] == "\n":
            end += 1
        # and its line from the start: its indent does not stay behind ahead of the next env's
        return text[: key_start - len(pad)] + text[end:]
    head = text[:key_start]
    cut = len(head.rstrip(" \t\r\n"))
    if head[cut - 1 : cut] == ",":
        cut -= 1  # the last env: take the comma that preceded it
    return text[:cut] + text[end:]


def read_table(path):
    with open(path, "r", encoding="utf-8") as fh:
        text = fh.read()
    return text, json.loads(text)


def write_verified(path, text, before, changed, expect):
    """Write only where the table, parsed again, matches `expect` for `changed` and has no other change."""
    after = json.loads(text)
    for name, want in expect.items():
        if after["envs"].get(name) != want:
            print("the spliced env did not round-trip:", name)
            return 1
    for k in before["envs"]:
        if k in changed:
            continue
        if before["envs"][k] != after["envs"].get(k):
            print("collateral change in", k)
            return 1
    with open(path, "w", encoding="utf-8", newline="") as fh:
        fh.write(text)
    return 0


# ---------------------------------------------------------------------------
# env add / update / remove / list
# ---------------------------------------------------------------------------


def src_filter(p):
    """A path in the matrix's own src definition, whichever form it arrived in.

    The matrix writes a source as `+<path>`, and a caller reading the matrix passes it back already
    written that way. Wrapping a second time gives `+<+<path>>`, which names nothing.
    """
    p = p.strip()
    return p if p.startswith(("+<", "-<")) else "+<%s>" % p


def settings(pairs):
    """{NAME: VALUE} from NAME=VALUE arguments, or None and the one argument of another form."""
    out = {}
    for pair in pairs:
        name, sep, value = pair.partition("=")
        if not sep or not name:
            return None, pair
        out[name] = value
    return out, None


def locked(edit):
    """Run `edit(text, before)` under the table's lock; it returns the exit status."""
    lock = lock_acquire(TABLE)
    if not lock:
        print("could not take the table lock within %.0fs" % LOCK_TIMEOUT_S)
        return 1
    try:
        text, before = read_table(TABLE)
        return edit(text, before)
    finally:
        lock_release(lock)


def cmd_env_add(a):
    def edit(text, before):
        envs = before["envs"]
        if a.name in envs:
            print("env already present:", a.name)
            return 1
        if envs and a.after not in envs:
            print("anchor env not found:", a.after)
            return 1
        if not os.path.isfile(os.path.join(ROOT, *a.script.split("/"))):
            print("no such script:", a.script)
            return 1
        values, wrong = settings(a.env)
        if values is None:
            print("not NAME=VALUE:", wrong)
            return 1
        entry = {"desc": a.desc, "script": a.script, "src": [src_filter(p) for p in a.src], "tests": list(a.tests)}
        if values:
            entry["env"] = values
        if a.wsl:
            entry["wsl"] = True
        text = splice_after(text, a.after, a.name, entry) if envs else splice_first(text, a.name, entry)
        rc = write_verified(TABLE, text, before, {a.name}, {a.name: entry})
        if rc == 0:
            print("added %s" % a.name)
        return rc

    return locked(edit)


def cmd_env_update(a):
    """Change an env of the matrix. Every list option adds unless its --drop- twin removes."""

    def edit(text, before):
        envs = before["envs"]
        if a.name not in envs:
            print("env not found:", a.name)
            return 1
        entry = json.loads(json.dumps(envs[a.name]))  # a copy the splice is verified against

        def merge(key, add, drop, wrap=None):
            cur = list(entry.get(key, []))
            for v in drop:
                v = wrap(v) if wrap else v
                if v in cur:
                    cur.remove(v)
                else:
                    print("not present in %s.%s: %s" % (a.name, key, v))
            for v in add:
                v = wrap(v) if wrap else v
                if v not in cur:
                    cur.append(v)
            entry[key] = cur

        merge("src", a.src, a.drop_src, wrap=src_filter)
        merge("tests", a.tests, a.drop_tests)
        values, wrong = settings(a.env)
        if values is None:
            print("not NAME=VALUE:", wrong)
            return 1
        env = dict(entry.get("env", {}))
        for name in a.drop_env:
            if env.pop(name, None) is None:
                print("not present in %s.env: %s" % (a.name, name))
        env.update(values)
        if env:
            entry["env"] = env
        else:
            entry.pop("env", None)
        if a.desc is not None:
            entry["desc"] = a.desc
        if a.script is not None:
            if not os.path.isfile(os.path.join(ROOT, *a.script.split("/"))):
                print("no such script:", a.script)
                return 1
            entry["script"] = a.script
        if a.wsl is not None:
            if a.wsl:
                entry["wsl"] = True
            else:
                entry.pop("wsl", None)
        if entry == envs[a.name]:
            print("no change:", a.name)
            return 0
        text = splice_replace(text, a.name, entry)
        rc = write_verified(TABLE, text, before, {a.name}, {a.name: entry})
        if rc == 0:
            print("updated %s" % a.name)
        return rc

    return locked(edit)


def cmd_env_remove(a):
    """Cut envs out of the matrix. The cut keeps their tests. A test folder that no env names then stops
    running, and that errors unless --force."""

    def edit(text, before):
        envs = before["envs"]
        missing = [n for n in a.name if n not in envs]
        if missing:
            print("env not found:", " ".join(missing))
            return 1
        if len(envs) - len(set(a.name)) < 1:
            print("erroring, not emptying the table")
            return 1
        retained = {n: e for n, e in envs.items() if n not in set(a.name)}
        still_run = set()
        for e in retained.values():
            still_run.update(e.get("tests") or [])
        orphaned = []
        for n in set(a.name):
            for t in envs[n].get("tests") or []:
                if t not in still_run:
                    orphaned.append("%s (only in %s)" % (t, n))
        if orphaned and not a.force:
            print("these test folders would stop running - name them in another env first, or pass --force:")
            for o in sorted(set(orphaned)):
                print("   ", o)
            return 1
        if a.verbose:
            # Where each test folder still runs after the cut of these envs
            covers = {}
            for n, e in retained.items():
                for t in e.get("tests") or []:
                    covers.setdefault(t, []).append(n)
            for n in sorted(set(a.name)):
                tests = envs[n].get("tests") or []
                print("%s (%d test folder%s)" % (n, len(tests), "" if len(tests) == 1 else "s"))
                for t in tests:
                    where = covers.get(t) or []
                    print("    %-52s %s" % (t, ("still in: " + ", ".join(sorted(where))) if where else "NOWHERE ELSE"))
        for n in set(a.name):
            text = splice_remove(text, n)
        left = [n for n in set(a.name) if n in json.loads(text)["envs"]]
        if left:
            print("still present after the splice:", " ".join(left))
            return 1
        rc = write_verified(TABLE, text, before, set(a.name), {})
        if rc == 0:
            print("removed %d env(s)" % len(set(a.name)))
        return rc

    return locked(edit)


def cmd_env_list(a):
    with open(TABLE, encoding="utf-8") as f:
        envs = json.load(f)["envs"]
    for name, e in envs.items():
        if a.verbose:
            print("%-32s %s" % (name, e.get("script", "")))
        else:
            print(name)
    return 0


# ---------------------------------------------------------------------------
# run: each env's script as a tessera job
# ---------------------------------------------------------------------------

TESSERA_RUN_CANDIDATES = (
    os.environ.get("HARNESS_TESSERA_RUN", ""),
    os.path.join(ROOT, "build", "tessera_host", "tessera_run.exe"),
    os.path.join(ROOT, "build", "tessera_host", "tessera_run"),
)
SCRIPT_BUILD = os.path.join(ROOT, "build", "harness")
# a suite admitted and silent this long is hung
IDLE_SECONDS = 1800
# the processors a suite reserves where its env names none. A suite that links cached objects peaks near one. The
# daemon still reserves a suite's measured peak where that is more
PROCESSORS = 2


def find_tessera_run():
    for c in TESSERA_RUN_CANDIDATES:
        if c and os.path.isfile(c):
            return c
    return None


def script_bash():
    """The bash that runs a suite script, Git's on Windows (harness_cli.bash), as a Windows path where tessera_run is a
    Windows program."""
    return harness_cli.bash().replace("\\", "/")


def wsl_path(path):
    """A Windows path as WSL mounts it: D:/a/b -> /mnt/d/a/b."""
    p = os.path.abspath(path).replace("\\", "/")
    if len(p) > 1 and p[1] == ":":
        return "/mnt/%s%s" % (p[0].lower(), p[2:])
    return p


def gitlinks_exported(full, partial):
    """Each gitlink of the commit filled in the export. git archive leaves a gitlink as an empty folder. The tree comes
    from the repository at the path of the gitlink in this clone, at the commit that the gitlink records. Where the
    clone has no repository at that path, the tree comes from the one of the same name under deps/. That repository
    fetches the commit from its origin where it does not hold it. False where the export of a gitlink fails."""
    listed = subprocess.run(["git", "-C", ROOT, "ls-tree", "-r", full], capture_output=True, text=True, check=True)
    for row in listed.stdout.splitlines():
        mode, type, sha, path = row.split(None, 3)
        if type != "commit":
            continue
        repository = os.path.join(ROOT, path)
        if not os.path.isdir(repository):
            repository = os.path.join(ROOT, "deps", os.path.basename(path))
        held = subprocess.run(["git", "-C", repository, "cat-file", "-e", sha + "^{commit}"], capture_output=True)
        if held.returncode != 0:
            subprocess.run(["git", "-C", repository, "fetch", "--quiet", "origin", sha])
        archive = subprocess.run(["git", "-C", repository, "archive", "--format=tar", sha], capture_output=True)
        if archive.returncode != 0:
            print("harness: the gitlink %s at %s cannot be exported" % (path, sha[:12]), flush=True)
            return False
        with tarfile.open(fileobj=io.BytesIO(archive.stdout)) as tar:
            tar.extractall(os.path.join(partial, path), filter="tar")
    return True


def pinned_root(commit):
    """orior as it was at a commit, exported once to build/trees/<commit>. The export fetches the commit from origin
    where this clone does not hold it. A .pinned file names the commit, the compile cache's key for it. None where
    git cannot name the commit, or where the export of a gitlink fails."""
    found = subprocess.run(["git", "-C", ROOT, "rev-parse", "--verify", "--quiet", commit + "^{commit}"],
                           capture_output=True, text=True)
    if found.returncode != 0:
        subprocess.run(["git", "-C", ROOT, "fetch", "--quiet", "origin", commit])
        found = subprocess.run(["git", "-C", ROOT, "rev-parse", "--verify", "--quiet", commit + "^{commit}"],
                               capture_output=True, text=True)
    if found.returncode != 0:
        return None
    full = found.stdout.strip()
    tree = os.path.join(ROOT, "build", "trees", full)
    pinned = os.path.join(tree, ".pinned")
    if not os.path.isfile(pinned):
        archive = subprocess.run(["git", "-C", ROOT, "archive", "--format=tar", full], capture_output=True, check=True)
        partial = tree + ".part"
        shutil.rmtree(partial, ignore_errors=True)
        with tarfile.open(fileobj=io.BytesIO(archive.stdout)) as tar:
            tar.extractall(partial, filter="tar")
        if not gitlinks_exported(full, partial):
            shutil.rmtree(partial, ignore_errors=True)
            return None
        with open(os.path.join(partial, ".pinned"), "w", encoding="utf-8", newline="\n") as fh:
            fh.write(full + "\n")
        shutil.rmtree(tree, ignore_errors=True)
        os.replace(partial, tree)
    return tree


def under_wsl(e):
    """Whether an env's suite runs under WSL: one that the matrix marks wsl, on Windows. On Linux the script of such a
    suite runs as any other does."""
    return os.name == "nt" and bool(e.get("wsl"))


def script_command(name, e, tessera, root=ROOT, script_build=SCRIPT_BUILD, place=()):
    """The command line and the environment one env's suite runs under. The suite's script reads `place`: the word of
    the run's place, --host or --device. It is empty where the script makes its own choice."""
    # A coverage run builds into a folder apart from the plain run's. A plain build there would put a .gcno of other
    # shapes beside the .gcda of the coverage run
    out = os.path.join(script_build, name + ("-coverage" if os.environ.get("ORIOR_COVERAGE") else ""))
    os.makedirs(out, exist_ok=True)
    env = dict(os.environ)
    env.update(e.get("env", {}))
    env["BUILD_OUT"] = out
    # one compile cache for every suite, pinned or not: the first suite of a tree compiles its objects
    env["COMPILE_CACHE_DIR"] = os.path.join(ROOT, "build", "compile_cache").replace("\\", "/")
    # a suite compiles what the cache lacks as many at a time as the processors it reserves
    env["COMPILE_CACHE_JOBS"] = str(e.get("processors", PROCESSORS))
    # The temporary files of the suite go to its own folder under build/. They never go to the temporary folder of the
    # system. nvcc and cl write their intermediate files there. A suite that stops early leaves them, and the next run
    # of the suite removes them before it starts.
    temporary = os.path.join(out, "tmp")
    shutil.rmtree(temporary, ignore_errors=True)
    os.makedirs(temporary, exist_ok=True)
    env["TEMP"] = temporary
    env["TMP"] = temporary
    env["TMPDIR"] = temporary.replace("\\", "/")
    if "CYCLE_RECORD_CHECK" in env or "CYCLE_RECORD_REPORT" in env:
        cache = os.path.join(out, "cycle_cache")
        os.makedirs(cache, exist_ok=True)
        env["CYCLE_CACHE"] = cache.replace("\\", "/")
    # a suite the harness runs itself names its command, and any other names its script
    if e.get("harness"):
        return [tessera, "--processors", str(e.get("processors", PROCESSORS)), "--name", "harness " + name, "--",
                sys.executable, os.path.join(root, "utils", "test", "harness.py"), *e["harness"]], env
    script = os.path.join(root, *e["script"].split("/"))
    if under_wsl(e):
        # WSL takes no environment from here: the settings ride on the command line. Where WSL has the ext4 volume and
        # the tree is this one, the script is the copy on that volume. The output then goes to the build folder of the
        # copy. Else both are the tree through WSL's 9p mount, where each small write of a tool crosses to Windows
        on_volume = (root == ROOT) and harness_wsl.mounted()
        where = "%s/%s" % (harness_wsl.TREE, e["script"]) if on_volume else wsl_path(script)
        built = "%s/build/harness/%s" % (harness_wsl.TREE, os.path.basename(out)) if on_volume else wsl_path(out)
        sets = " ".join("%s=%s" % (k, v) for k, v in sorted(list(e.get("env", {}).items()) + [("BUILD_OUT", built)]))
        return ["wsl.exe", "bash", "-lc", " ".join(["%s bash %s" % (sets, where), *place])], env
    cmd = [
        tessera,
        "--processors",
        str(e.get("processors", PROCESSORS)),
        "--name",
        "harness " + name,
        "--",
        script_bash(),
        script.replace("\\", "/"),
        *place,
    ]
    return cmd, env


def script_started(cmd, root, env, output):
    """The process of a suite and its job on Windows, or None for the job elsewhere. The process starts suspended and
    joins the job before it runs. Every process under it is then in the job, also one whose parent ended."""
    if os.name != "nt":
        return subprocess.Popen(cmd, cwd=root, env=env, stdout=output, stderr=subprocess.STDOUT,
                                start_new_session=True), None
    import harness_win32 as win

    process = subprocess.Popen(cmd, cwd=root, env=env, stdout=output, stderr=subprocess.STDOUT,
                               creationflags=win.CREATE_SUSPENDED)
    job = win.job_joined(process._handle)
    if win.threads_resumed(process.pid) == 0:
        process.kill()
    return process, job


def script_processes(job):
    """How many processes a suite started, or 0 where no job counts them."""
    if job is None:
        return 0
    import harness_win32 as win

    return win.job_processes_started(job) or 0


def script_end_tree(process, job):
    """End a suite's job and every process it started."""
    if job is not None:
        import harness_win32 as win

        win.job_ended(job)
    elif os.name == "nt":
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], capture_output=True)
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except OSError:
            pass
    process.wait()


def script_run_one(name, e, tessera, root=ROOT, script_build=SCRIPT_BUILD, idle=IDLE_SECONDS, place=()):
    """Run one env's suite. Returns (name, status, checks, failed, exit, log path, seconds).

    After the daemon admits it, a suite is hung where its log does not grow and it starts no process for `idle`
    seconds. The env's "idle_seconds" goes before `idle`. A build that prints nothing starts a compiler for each
    source, and is not hung. The harness ends the job of a hung suite with every process in it, and the suite fails.

    The wait for the daemon prints nothing, and the count of idle seconds starts after it. The count for a WSL suite
    starts at the suite's start."""
    cmd, env = script_command(name, e, tessera, root, script_build, place)
    log = os.path.join(script_build, name + ".log")
    idle = e.get("idle_seconds", idle)
    t0 = time.time()
    hung = False
    with open(log, "w", encoding="utf-8", errors="replace") as fh:
        process, job = script_started(cmd, root, env, fh)
        # a WSL suite is no tessera job: nothing admits it, and its clock starts with it
        admitted = under_wsl(e)
        size = 0
        started = 0
        grew = time.time()
        while process.poll() is None:
            time.sleep(5.0)
            now_size = os.fstat(fh.fileno()).st_size
            now_started = script_processes(job)
            if now_started != started:
                started = now_started
                grew = time.time()
            if now_size != size:
                size = now_size
                grew = time.time()
                if not admitted:
                    with open(log, encoding="utf-8", errors="replace") as seen:
                        admitted = " admitted after " in seen.read()
            elif admitted and idle > 0 and time.time() - grew > idle:
                hung = True
                script_end_tree(process, job)
        rc = process.returncode
        if hung:
            fh.write("\n  harness: no output and no process started for %d s once admitted; the suite's processes were ended\n" % idle)
            rc = rc or 1
    secs = time.time() - t0
    with open(log, encoding="utf-8", errors="replace") as fh:
        text = fh.read()
    checks, failed, exits = harness_cli.output_read(text)
    # a suite passes when the job exited 0, every "test exit" it printed is 0 and no check failed. A script that
    # built nothing and ran nothing prints no check line. The harness reports it, and never reads its silence as a pass
    if rc != 0 or failed or any(exits):
        status = "FAIL"
    elif checks == 0 and "not run:" in text:
        status = "NOT RUN"
    elif checks == 0 and not exits:
        status = "NO CHECKS"
    else:
        status = "PASS"
    return name, status, checks, failed, rc, log, secs


def script_reads(e, setting, root=ROOT):
    """Whether the script of one env reads `setting` from its environment. A suite under WSL gets no environment."""
    if under_wsl(e) or not e.get("script"):
        return False
    with open(os.path.join(root, *e["script"].split("/")), encoding="utf-8") as script:
        return ("${%s:-}" % setting) in script.read()


def script_report(path, results, secs):
    failed = sum(1 for r in results if r[1] not in ("PASS", "NOT RUN"))
    md = [
        "# Test Report",
        "",
        "**Generated:** " + time.strftime("%Y-%m-%d %H:%M:%S"),
        "",
        "**Command:** `harness.py run` over %d suites" % len(results),
        "**Result:** %d passed, %d not passed - %ds" % (len(results) - failed, failed, secs),
        "",
        "## Summary",
        "",
        "| Suite | Status | Checks | Failed | Exit | Duration |",
        "| :---- | :----- | -----: | -----: | ---: | -------: |",
    ]
    for name, status, checks, failed_checks, rc, _, run_secs in results:
        md.append("| `%s` | %s | %d | %d | %d | %ds |" % (name, status, checks, failed_checks, rc, run_secs))
    full = os.path.join(ROOT, *path.split("/")) if not os.path.isabs(path) else path
    with open(full, "w", encoding="utf-8", newline="\n") as fh:
        fh.write("\n".join(md) + "\n")


def cmd_run(a):
    root, script_build = ROOT, SCRIPT_BUILD
    if a.at:
        root = pinned_root(a.at)
        if root is None:
            print("error: no commit %s here or at origin, or a gitlink of it that cannot be exported" % a.at)
            return 1
        script_build = os.path.join(SCRIPT_BUILD, "at_" + os.path.basename(root)[:12])
        print("pinned: %s" % root)
    # A pinned tree retains its own commit's layout, and that layout can hold the matrix at test/.
    matrix = os.path.join(root, "utils", "test", "test_matrix.json")
    if not os.path.isfile(matrix):
        matrix = os.path.join(root, "test", "test_matrix.json")
    with open(matrix, encoding="utf-8") as f:
        table = json.load(f)["envs"]
    tessera = find_tessera_run()
    if not tessera:
        print("error: tessera_run not found (set HARNESS_TESSERA_RUN): every build and run is a tessera job")
        return 1
    names = a.envs or list(table)
    missing = [n for n in names if n not in table]
    if missing:
        print("not a suite in utils/test/test_matrix.json: " + " ".join(missing))
        return 1
    # A setting of the run reaches a suite only where its script reads it. A script that does not read it would run whole
    for wanted, setting in ((a.only, "CHAIN_ONLY"), (a.build_only, "HARNESS_BUILD_ONLY")):
        unread = [n for n in names if wanted and not script_reads(table[n], setting, root)]
        if unread:
            print("error: nothing ran, the script of each of these suites does not read %s: %s" % (setting, " ".join(unread)))
            return 1
        os.environ.pop(setting, None)
    if a.only:
        os.environ["CHAIN_ONLY"] = " ".join(a.only)
    if a.build_only:
        os.environ["HARNESS_BUILD_ONLY"] = "1"
    os.makedirs(script_build, exist_ok=True)
    # A coverage run builds each suite with gcov's counters (includes/build_sources.sh). Each program writes a
    # stream of its counts into the folder that ORIOR_GCOV_STREAMS names, and tessera_run gives each job this
    # environment. The counts of an earlier run go first, and the streams merge into the .gcda once every suite ends
    if a.coverage:
        streams = harness_unity.gcc_coverage_cleared(root)
        os.environ["ORIOR_COVERAGE"] = "1"
        os.environ["ORIOR_GCOV_STREAMS"] = streams.replace("\\", "/")
    # the suites that run under WSL run on the ext4 volume where WSL has it, and the harness copies the tree there first
    if (root == ROOT) and any(under_wsl(table[n]) for n in names) and harness_wsl.mounted():
        print("wsl suites run on %s" % harness_wsl.TREE)
        if harness_wsl.synced() != 0:
            print("error: the tree could not be copied onto the volume")
            return 1
    total = len(names)
    results = []
    t0 = time.time()
    # the daemon decides what runs beside what. The suites go to it together; -j bounds how many wait at once
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, a.jobs)) as pool:
        # the place that the run names goes to each suite's script, and none leaves each script its own
        place = ["--host"] if a.host else (["--device"] if a.device else [])
        futures = [pool.submit(script_run_one, n, table[n], tessera, root, script_build, a.idle, place) for n in names]
        for i, f in enumerate(concurrent.futures.as_completed(futures), 1):
            name, status, checks, failed, rc, log, secs = f.result()
            results.append((name, status, checks, failed, rc, log, secs))
            print(
                "[%d/%d] %-34s %-9s %d checks, %d failed, exit %d, %.0f s" % (i, total, name, status, checks, failed, rc, secs),
                flush=True,
            )
            if status != "PASS" or a.verbose:
                print("    log: %s" % log)
    bad = sorted(r[0] for r in results if r[1] not in ("PASS", "NOT RUN"))
    print("\n%d/%d suites passed, %.0f s" % (total - len(bad), total, time.time() - t0))
    if bad:
        print("not passed: " + " ".join(bad))
    if a.report_out:
        script_report(a.report_out, sorted(results), int(time.time() - t0))
        print("Report written: %s" % a.report_out)
    merged = harness_unity.gcc_streams_merged(root) if a.coverage else 0
    return 1 if (bad or merged) else 0


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------


def _subcommands(parser):
    """{name: subparser} for a parser's one subparser group."""
    for action in parser._actions:
        if isinstance(action, argparse._SubParsersAction):
            return action.choices
    return {}


def cmd_help(a):
    """Every command's own help in one call, or one command's."""
    subs = _subcommands(build_parser())
    if a.command:
        if a.command not in subs:
            print("no such command: %s (try `harness.py help`)" % a.command, file=sys.stderr)
            return 2
        subs[a.command].print_help()
        for name, nested in sorted(_subcommands(subs[a.command]).items()):
            print("\n### harness.py %s %s" % (a.command, name))
            print(nested.format_help().strip())
        return 0
    print(__doc__.strip())
    for name in sorted(subs):
        print("\n" + "-" * 78)
        print("### harness.py %s" % name)
        print(subs[name].format_help().strip())
        for nested_name, nested in sorted(_subcommands(subs[name]).items()):
            print("\n  ### harness.py %s %s" % (name, nested_name))
            print(nested.format_help().strip())
    return 0


def build_parser():
    ap = argparse.ArgumentParser(
        prog="harness.py",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    sub = ap.add_subparsers(dest="group", required=True)

    p = sub.add_parser("help", help="every command's help in one call, or one command's")
    p.add_argument("command", nargs="?")
    p.set_defaults(fn=cmd_help)

    env = sub.add_parser(
        "env",
        help="the test matrix",
        description="Every change to utils/test/test_matrix.json goes through one of these, spliced in as "
        "text so the diff names only what changed.",
    ).add_subparsers(dest="cmd", required=True)

    p = env.add_parser("add", help="splice a new env into the matrix")
    p.add_argument("name")
    p.add_argument("--after", help="env to insert after, which only a matrix with no env goes without")
    p.add_argument("--script", required=True, help="the suite's script, repository-relative")
    p.add_argument("--desc", default="")
    p.add_argument("--src", action="extend", nargs="+", default=[], help="sources it builds, under src/")
    p.add_argument("--tests", action="extend", nargs="+", default=[], help="test folders it runs, under utils/test/")
    p.add_argument("--env", action="append", default=[], metavar="NAME=VALUE", help="a setting the script runs under")
    p.add_argument("--wsl", action="store_true", help="run the script under WSL")
    p.set_defaults(fn=cmd_env_add)

    p = env.add_parser("update", help="change an existing env")
    p.add_argument("name")
    p.add_argument("--script", default=None)
    p.add_argument("--desc", default=None)
    p.add_argument("--src", action="extend", nargs="+", default=[])
    p.add_argument("--drop-src", action="extend", nargs="+", default=[], dest="drop_src")
    p.add_argument("--tests", action="extend", nargs="+", default=[])
    p.add_argument("--drop-tests", action="extend", nargs="+", default=[], dest="drop_tests")
    p.add_argument("--env", action="append", default=[], metavar="NAME=VALUE")
    p.add_argument("--drop-env", action="append", default=[], dest="drop_env", metavar="NAME")
    p.add_argument("--wsl", action=argparse.BooleanOptionalAction, default=None)
    p.set_defaults(fn=cmd_env_update)

    p = env.add_parser("remove", help="cut envs out of the matrix")
    p.add_argument("name", nargs="+")
    p.add_argument("--force", action="store_true", help="remove even where a test folder stops running")
    p.add_argument("-v", "--verbose", action="store_true", help="print each env's test folders and where they still run")
    p.set_defaults(fn=cmd_env_remove)

    p = env.add_parser("list", help="print the envs the matrix defines")
    p.add_argument("-v", "--verbose", action="store_true", help="with each env's script")
    p.set_defaults(fn=cmd_env_list)

    p = sub.add_parser("run", help="run suites, each as a tessera job")
    p.add_argument("envs", nargs="*")
    p.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4, help="how many suites wait on the daemon at once")
    p.add_argument("-v", "--verbose", action="store_true", help="print every suite's log path, not only the ones that did not pass")
    p.add_argument("--report-out", metavar="PATH", help="write the run's summary here")
    p.add_argument("--at", metavar="HASH", help="run the suites of orior as it was at this commit (fetched from origin if need be)")
    p.add_argument("--idle", type=int, default=IDLE_SECONDS, metavar="SECONDS", help="end a suite this long with no output and no new process once admitted (0: never)")
    p.add_argument("--coverage", action="store_true", help="build each suite with GCC's counters and merge their counts into the .gcda that `cli coverage report` reads")
    place = p.add_mutually_exclusive_group()
    p.add_argument("--only", action="append", default=[], metavar="CHECK", help="run this check of the suite alone, once for each check (chain)")
    p.add_argument("--build-only", action="store_true", help="build the programs of the suite and start none of them (interface_sass)")
    place.add_argument("--host", action="store_true", help="run each job on the host; a suite that measures the device is left out")
    place.add_argument("--device", action="store_true", help="run each job on the device, which the machine must have")
    p.set_defaults(fn=cmd_run)
    for module in (harness_arith, harness_build, harness_cli, harness_container, harness_corpora, harness_cu, harness_docs, harness_doctor, harness_evidence, harness_example, harness_exact_types, harness_lng, harness_mirror, harness_package, harness_push, harness_seal, harness_services, harness_sonarqube, harness_window, harness_wsl):
        module.register(sub)
    return ap


LOG = os.path.join(SCRIPT_BUILD, "harness.log")
LOG_DIR = os.path.join(SCRIPT_BUILD, "log")


class Teed:
    """A stream written to the console and to the invocation's log alike."""

    def __init__(self, console, retained):
        self.console = console
        self.retained = retained

    def write(self, text):
        self.console.write(text)
        self.retained.write(text)

    def flush(self):
        self.console.flush()
        self.retained.flush()


def main():
    """The command run, its output kept under build/harness/log, and the invocation a line of build/harness/harness.log.
    The line gives when it began, the command line, its exit code, its seconds and its output's file."""
    ap = build_parser()
    a, extra = ap.parse_known_args()
    if extra and not getattr(a, "takes_extra", False):
        ap.error("unrecognized arguments: %s" % " ".join(extra))
    a.extra = extra
    os.makedirs(LOG_DIR, exist_ok=True)
    began = time.time()
    stamp = time.strftime("%Y%m%d-%H%M%S", time.localtime(began))
    name = "_".join(word for word in (a.group, getattr(a, "command", None)) if word)
    path = os.path.join(LOG_DIR, "%s_%s.log" % (stamp, name))
    words = " ".join(sys.argv[1:])
    console_out, console_err = sys.stdout, sys.stderr
    # the console shows the escape of a character that its code page has not, and the run goes on
    console_out.reconfigure(errors="backslashreplace")
    code = 1
    with open(path, "w", encoding="utf-8", errors="replace") as retained:
        retained.write("$ harness.py %s\n" % words)
        sys.stdout, sys.stderr = Teed(console_out, retained), Teed(console_err, retained)
        try:
            code = a.fn(a) or 0
        except BaseException:
            traceback.print_exc()
            raise
        finally:
            sys.stdout, sys.stderr = console_out, console_err
            with open(LOG, "a", encoding="utf-8") as log:
                log.write("%s\t%s\t%d\t%.0f\t%s\n" % (time.strftime("%Y-%m-%dT%H:%M:%S", time.localtime(began)), words, code, time.time() - began, os.path.relpath(path, ROOT).replace("\\", "/")))
    return code


if __name__ == "__main__":
    sys.exit(main())
