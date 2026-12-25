# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py reddo2d: the checks of the sprite engine and its demo. The source group gains the checks of a change.

    `harness.py reddo2d check [name...]`  each *_test.c under utils/test/src/includes/reddo/reddo2d, or those named.
    `harness.py reddo2d r2d [name...]`    each *_test.c under utils/test/src/ui/r2d, or those named.
    `harness.py reddo2d audio [name...]`    each *_test.c under utils/test/src/includes/reddo/audio, or those named.
    `harness.py reddo2d physics [name...]`  each *_test.c under utils/test/src/includes/reddo/physics, or those named.

    `harness.py reddo2d demo`             the demo game built, and played to its end from its replay.
    `harness.py reddo2d lights [--at S]`  the lights example played from its replay on the harness's display, and its
                                          window pictured after S seconds to build/harness/lights.png. `--game` plays
                                          another game named lights from the same replay.
    `harness.py reddo2d full`             the window's checks, the checks of physics, of reddo2d and of r2d, the
                                          window, the game compositor and the demo, with one summary.

    `harness.py source cross FILE...`     each file compiled for Linux on x86_64 and aarch64 and for macOS on arm64.
    `harness.py source prose`             the comment check of utils/maint/prose, its findings in the changed files.
    `harness.py source names`             the lines that the change adds, searched for the names that the tree bans.

A child's output streams through the harness's own. The log of the call under build/harness/log thus holds it."""

import hashlib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import harness_cli  # noqa: E402
import harness_unity  # noqa: E402

ROOT = findroot.root()
GUI_CHECKS = os.path.join(ROOT, "utils", "test", "src", "ui", "gui", "gui_test.sh")
REDDO2D_CHECKS = os.path.join(ROOT, "utils", "test", "src", "includes", "reddo", "reddo2d", "reddo2d_test.sh")
R2D_CHECKS = os.path.join(ROOT, "utils", "test", "src", "ui", "r2d", "r2d_test.sh")
AUDIO_CHECKS = os.path.join(ROOT, "utils", "test", "src", "includes", "reddo", "audio", "audio_test.sh")
PHYSICS_CHECKS = os.path.join(ROOT, "utils", "test", "src", "includes", "reddo", "physics", "physics_test.sh")
GAME_BUILD = os.path.join(ROOT, "includes", "reddo", "reddo2d", "game_compositor", "build.sh")
DEMO_GAME = os.path.join(ROOT, "examples", "reddo2d", "demo.game")
DEMO_FOLDER = os.path.join(ROOT, "build", "demo_try")
DOCS_CHECK = os.path.join(ROOT, "utils", "maint", "prose", "docs_check")
MACOS_SDK = os.path.join(ROOT, "build", "sdk", "MacOSX14.5.sdk")
CROSS_TARGETS = ("x86_64-linux-gnu", "aarch64-linux-gnu", "arm64-apple-macos14")
# The words of the house that a cross compile turns on, and the defines and folders of MMgr that a source reads
CROSS_WORDS = ["-std=c11", "-fsyntax-only", "-Wall", "-Wextra", "-Wconversion", "-Wsign-conversion", "-Wshorten-64-to-32",
               "-Wdouble-promotion", "-Wfloat-conversion", "-I", "includes/mmgr/include", "-I", "includes/mmgr/src",
               "-I", "includes/embedded_types/include", "-DMMGR_ENABLE_DMA=0", "-DMMGR_ENABLE_EXTRAM=0",
               "-DMMGR_ALIGN_BYTES=32", "-DMMGR_ENABLE_HW_MEM_CAPACITY_CB=1",
               "-include", "ui/cli/src/cli_owners.h", "-include", "ui/r2d/r2d_owners.h",
               "-DBLOCK_PARTS_OWN(part_)=part_(TAB_BEADS,2u)part_(THEME_IMAGE,1u)part_(PREFERENCES,1u)part_(PREFERENCES_GROUND,2u)part_(DIALOG,1u)part_(DIALOG_GROUND,2u)part_(FLOATED,1u)part_(WORDMARK_UNDER,1u)part_(WORDMARK_NAME,1u)part_(WORDMARK_FLIGHT,1u)part_(WORDMARK_WORK,1u)"]
# A warning that the house style gives and keeps: a compound literal names the fields that it sets, and no others
CROSS_HOUSE = "missing field"
# The names that the tree bans, each as its length and the SHA-256 of its lower case. The file holds no name
BANNED_NAMES = ((6, "c857d09db23e6822e3600bc06ad8d58f92ed62bc8efd81c753f77048662cb97d"),
                (9, "c70eca6b0f88f44d81a41311647e50fda1ac454ec04ffd442b0eb4743a993131"))
# The play of the demo: player 1 walks in and jabs, and player 2 guards. Then come a kick, a dash, a jump with a dive
# kick, and a grab. Each line is a tick, a key and its change
DEMO_REPLAY = ("replay stick_fighter", "10 key D pressed", "60 key D released", "70 key F pressed", "71 key F released",
               "90 key U pressed", "100 key H pressed", "101 key H released", "130 key U released", "140 key G pressed",
               "141 key G released", "180 key R pressed", "181 key R released", "230 key W pressed", "238 key H pressed",
               "239 key H released", "246 key W released", "300 key T pressed", "301 key T released",
               "330 key Left pressed", "360 key Left released", "362 key K pressed", "363 key K released",
               "420 key S pressed", "425 key G pressed", "426 key G released", "460 key S released",
               "520 key E pressed", "521 key E released", "600 key J pressed", "601 key J released")
LIGHTS_GAME = os.path.join(ROOT, "examples", "reddo2d", "lights.game")
LIGHTS_FOLDER = os.path.join(ROOT, "build", "lights_try")
# The walk of the lights example: Raze walks left, then turns right to the statue. The last line ends the game
LIGHTS_REPLAY = ("replay lights", "20 key A pressed", "40 key A released", "50 key D pressed", "51 key D released",
                 "1800 key Escape pressed")

# The numbers of Windows. First is the message that a window answers with no work. Then come the message of a change of
# the settings, and the setting of the animations. Last is the command of the system menu, with its minimize and its
# restore. The button of a window in the taskbar sends the same commands
WM_NULL = 0x0000
WM_SETTINGCHANGE = 0x001A
SPI_SETCLIENTAREAANIMATION = 0x1043
WM_SYSCOMMAND = 0x0112
SC_MINIMIZE = 0xF020
SC_RESTORE = 0xF120
# the name of the step that minimizes the window
MINIMIZE_STEP = "the minimize"


def checks_ran(script, names, label):
    """The checks of `script` run, each one that `names` gives or every one, and their count printed. The exit code

    A script that ends with no check fails, and the call prints its exit code"""
    seen = []
    code = harness_cli.streamed([harness_cli.bash(), script, *names], seen=seen, env=harness_unity.suite_env())
    checks, failed, exits = harness_cli.output_read("".join(seen))
    failing = sum(1 for one in exits if one != 0) + (1 if code == 124 else 0)
    print("%s: %d checks, %d failed, %d of %d files failing" % (label, checks, failed, failing, len(exits)), flush=True)
    if not exits:
        print("%s: the script ran no check, exit %d" % (label, code), flush=True)
        return code or 1
    return code or (1 if (failed or failing) else 0)


def cmd_check(a):
    """The checks of reddo2d, each *_test.c under utils/test/src/includes/reddo/reddo2d, or those named"""
    return checks_ran(REDDO2D_CHECKS, a.names, "reddo2d check")


def cmd_r2d(a):
    """The checks of r2d, each *_test.c under utils/test/src/ui/r2d, or those named"""
    return checks_ran(R2D_CHECKS, a.names, "r2d check")


def cmd_audio(a):
    """The checks of the sound, each *_test.c under utils/test/src/includes/reddo/audio, or those named"""
    return checks_ran(AUDIO_CHECKS, a.names, "audio check")


def cmd_physics(a):
    """The checks of physics, each *_test.c under utils/test/src/includes/reddo/physics, or those named"""
    return checks_ran(PHYSICS_CHECKS, a.names, "physics check")


def game_program(label):
    """The path of the game compositor of the host, or None where it is not there.

    The call prints the miss under `label`"""
    target, suffix, _ = harness_unity.host_target()
    program = os.path.join(ROOT, "build", "cli", target, harness_unity.program_name(ROOT, "game_compositor") + suffix)
    if os.path.isfile(program):
        return program
    print("%s: %s is not there. Run `harness.py reddo2d full` or the game compositor's build.sh" %
          (label, os.path.relpath(program, ROOT)), flush=True)
    return None


def cmd_demo(a):
    """The game compositor built, and the demo game played in its window from its replay. The run passes where the game
    plays each step of the replay to its end. The replay has the inputs alone, and the check `game_digest` compares the
    digests of the steps"""
    code = harness_cli.streamed([harness_cli.bash(), GAME_BUILD])
    if code:
        return code
    program = game_program("demo")
    if not program:
        return 1
    os.makedirs(DEMO_FOLDER, exist_ok=True)
    replay = os.path.join(DEMO_FOLDER, "demo.replay")
    with open(replay, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(DEMO_REPLAY) + "\n")
    code = harness_cli.streamed([program, DEMO_GAME, "--replay", replay])
    print("demo: exit %d, %s" % (code, "a step failed" if code else "each step played"), flush=True)
    return code


def window_kept(process, handle):
    """Whether the game of `process` runs after its window `handle` gets a change of the settings, minimizes and
    restores. Each of them is an event that the system gives the game. A host that is not Windows sends none, and the
    answer is True"""
    if os.name != "nt":
        return True
    import ctypes
    import time

    user32 = ctypes.windll.user32
    user32.SendMessageTimeoutW.argtypes = (ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t,
                                           ctypes.c_uint, ctypes.c_uint, ctypes.c_void_p)
    user32.PostMessageW.argtypes = (ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t)
    user32.IsIconic.argtypes = (ctypes.c_void_p,)
    steps = (("the change of the settings",
              lambda: user32.SendMessageTimeoutW(handle, WM_SETTINGCHANGE, SPI_SETCLIENTAREAANIMATION, 0, 0, 1000,
                                                 None)),
             (MINIMIZE_STEP, lambda: user32.PostMessageW(handle, WM_SYSCOMMAND, SC_MINIMIZE, 0)),
             ("the restore", lambda: user32.PostMessageW(handle, WM_SYSCOMMAND, SC_RESTORE, 0)))
    for name, step in steps:
        step()
        time.sleep(0.5)
        # Windows keeps a program that faults for some seconds before its exit. A message to its window then waits for
        # the exit, and Windows can answer it as the program ends. Thus the answer counts only while the program runs
        answered = user32.SendMessageTimeoutW(handle, WM_NULL, 0, 0, 0, 10000, None)
        time.sleep(0.5)
        shown = user32.IsIconic(handle) == (1 if name == MINIMIZE_STEP else 0)
        if answered and shown and (process.poll() is None):
            continue
        try:
            print("lights: the game ended at %s, exit 0x%08X" % (name, process.wait(timeout=5) & 0xFFFFFFFF),
                  flush=True)
        except subprocess.TimeoutExpired:
            print("lights: the window does not take %s" % name, flush=True)
        return False
    print("lights: the game runs after a change of the settings, a minimize and a restore", flush=True)
    return True


def cmd_lights(a):
    """The lights example played in its window from its replay. The window goes onto the harness's display, and after
    `at` seconds its pixels go to build/harness/NAME.png. Then the harness ends the game. The output of the game goes
    to build/lights_try/lights.log, and the harness prints that log where the window does not show.

    On Windows the harness then sends the window a change of the settings of the system, minimizes it and restores it.
    The game must run after them"""
    import time

    import harness_window

    program = game_program("lights")
    if not program:
        return 1
    os.makedirs(LIGHTS_FOLDER, exist_ok=True)
    replay = os.path.join(LIGHTS_FOLDER, "lights.replay")
    with open(replay, "w", encoding="utf-8", newline="\n") as handle:
        handle.write("\n".join(LIGHTS_REPLAY) + "\n")
    log = os.path.join(LIGHTS_FOLDER, "lights.log")
    with open(log, "wb") as output:
        process = subprocess.Popen([program, a.game, "--replay", replay], cwd=ROOT, stdin=subprocess.DEVNULL,
                                   stdout=output, stderr=output)
    try:
        if not harness_window.window_placed(process.pid, None, titled=False):
            with open(log, encoding="utf-8", errors="replace") as written:
                print(written.read(), end="", flush=True)
            return 1
        time.sleep(a.at)
        found = harness_window.window_of(process.pid)
        if not found:
            return 1
        _, handle, rect = found
        path = harness_window.shot_path(a.to)
        width, height = harness_window.shot_written(handle, rect, 0, 0, path)
        print("lights: shot %d x %d: %s" % (width, height, path), flush=True)
        return 0 if window_kept(process, handle) else 1
    finally:
        if process.poll() is None:
            process.terminate()
            process.wait(timeout=10)


def cmd_full(a):
    """The checks of the window, of physics, of reddo2d and of r2d. Then the window and the game compositor built, and
    the demo played. Each step runs where the steps before it pass, and one summary follows"""
    steps = (("window check", lambda: checks_ran(GUI_CHECKS, [], "window check")),
             ("physics check", lambda: checks_ran(PHYSICS_CHECKS, [], "physics check")),
             ("reddo2d check", lambda: checks_ran(REDDO2D_CHECKS, [], "reddo2d check")),
             ("r2d check", lambda: checks_ran(R2D_CHECKS, [], "r2d check")),
             ("window build", lambda: harness_cli.streamed([harness_cli.bash(), harness_cli.CLI_BUILD, "window"])),
             ("game compositor build", lambda: harness_cli.streamed([harness_cli.bash(), GAME_BUILD])),
             ("demo", lambda: cmd_demo(a)))
    results = []
    for name, step in steps:
        code = step()
        results.append((name, code))
        if code:
            break
    print("\n== reddo2d full", flush=True)
    for name, code in results:
        print("%-24s %s" % (name, "pass" if code == 0 else "exit %d" % code), flush=True)
    return max((code for _, code in results), default=0)


def cmd_cross(a):
    """Each file compiled for syntax alone on each cross target, with every warning of the house. The macOS target
    reads the SDK under build/sdk. Where the SDK is not there, the run leaves that target out and says so"""
    resources = subprocess.run(["clang", "-print-resource-dir"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout.strip()
    found = 0
    for target in CROSS_TARGETS:
        if "apple" in target:
            if not os.path.isdir(MACOS_SDK):
                print("cross: %s left out, %s is not there" % (target, os.path.relpath(MACOS_SDK, ROOT)), flush=True)
                continue
            extra = ["-isysroot", MACOS_SDK]
        else:
            extra = ["-nostdinc", "-isystem", os.path.join(resources, "include")]
        for path in a.files:
            done = subprocess.run(["clang", "--target=" + target, *extra, *CROSS_WORDS, path], cwd=ROOT,
                                  capture_output=True, text=True, encoding="utf-8", errors="replace")
            for line in done.stderr.splitlines():
                if re.search(r"\b(error|warning):", line) and CROSS_HOUSE not in line:
                    print("%s %s" % (target, line), flush=True)
                    found += 1
    print("cross: %d files, %d findings" % (len(a.files), found), flush=True)
    return 1 if found else 0


def changed_files():
    """The files that the change touches, by their paths from the top. They are each file that differs from HEAD, and
    each new file that git does not ignore"""
    listed = subprocess.run(["git", "diff", "--name-only", "HEAD"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    new = subprocess.run(["git", "ls-files", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True,
                         text=True, encoding="utf-8", errors="replace").stdout
    return sorted(set(line for line in (listed + new).splitlines() if line))


def cmd_prose(a):
    """The comment check of utils/maint/prose run over the files that `files` names, or over the tree for the changed
    files. The run prints each finding in those files. A check that stops before its count is a failure"""
    files = a.files or changed_files()
    done = subprocess.run([sys.executable, DOCS_CHECK, *(os.path.join(ROOT, name) for name in a.files)], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if "file(s) checked" not in done.stdout + done.stderr:
        print("prose: the check stopped with exit %d\n%s" % (done.returncode, done.stderr[-2000:]), flush=True)
        return 1
    # a finding names its file and one line of it, and a block that the check leaves out has a range of lines
    ends = re.compile("/(?:" + "|".join(re.escape(name.replace("\\", "/")) for name in files) + r"):\d+: ")
    found = [line for line in (done.stdout + done.stderr).splitlines() if ends.search(line.replace("\\", "/"))]
    for line in found:
        print(line, flush=True)
    print("prose: %d files, %d findings" % (len(files), len(found)), flush=True)
    return 1 if found else 0


def banned_in(text):
    """Whether `text` holds a name that the tree bans, in any case"""
    lowered = text.lower()
    for length, digest in BANNED_NAMES:
        for start in range(0, len(lowered) - length + 1):
            if hashlib.sha256(lowered[start:start + length].encode("utf-8")).hexdigest() == digest:
                return True
    return False


def cmd_names(a):
    """The lines that the change adds, and the paths of its files, searched for the names that the tree bans. A new
    file counts whole"""
    found = 0
    added = subprocess.run(["git", "diff", "HEAD", "--unified=0"], cwd=ROOT, capture_output=True, text=True,
                           encoding="utf-8", errors="replace").stdout
    for line in added.splitlines():
        if line.startswith("+") and not line.startswith("+++") and banned_in(line):
            print("names: %s" % line, flush=True)
            found += 1
    new = subprocess.run(["git", "ls-files", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True,
                         text=True, encoding="utf-8", errors="replace").stdout.splitlines()
    for name in changed_files():
        if banned_in(name):
            print("names: the path %s" % name, flush=True)
            found += 1
    for name in new:
        path = os.path.join(ROOT, name)
        if not os.path.isfile(path):
            continue
        with open(path, encoding="utf-8", errors="replace") as handle:
            for number, line in enumerate(handle, 1):
                if banned_in(line):
                    print("names: %s:%d" % (name, number), flush=True)
                    found += 1
    print("names: %d findings" % found, flush=True)
    return 1 if found else 0


def register(sub):
    """The reddo2d group's commands added to harness.py's subparsers"""
    group = sub.add_parser("reddo2d", help="the checks of the sprite engine, its demo, and the full run of both")
    reddo2d = group.add_subparsers(dest="command", required=True)
    p = reddo2d.add_parser("check", help="each *_test.c under utils/test/src/includes/reddo/reddo2d, or those named")
    p.add_argument("names", nargs="*", help="checks by name, pose or edit")
    p.set_defaults(fn=cmd_check)
    p = reddo2d.add_parser("r2d", help="each *_test.c under utils/test/src/ui/r2d, or those named")
    p.add_argument("names", nargs="*", help="checks by name")
    p.set_defaults(fn=cmd_r2d)
    p = reddo2d.add_parser("audio", help="each *_test.c under utils/test/src/includes/reddo/audio, or those named")
    p.add_argument("names", nargs="*")
    p.set_defaults(fn=cmd_audio)
    p = reddo2d.add_parser("physics", help="each *_test.c under utils/test/src/includes/reddo/physics, or those named")
    p.add_argument("names", nargs="*", help="checks by name")
    p.set_defaults(fn=cmd_physics)
    p = reddo2d.add_parser("demo", help="the demo game built, and played to its end from its replay")
    p.set_defaults(fn=cmd_demo)
    p = reddo2d.add_parser("lights", help="the lights example played from its replay on the harness's display, and "
                           "its window pictured")
    p.add_argument("--at", type=float, default=4.0, help="the seconds from the place of the window to the picture")
    p.add_argument("--to", default="lights", help="the name of the picture under build/harness")
    p.add_argument("--game", default=LIGHTS_GAME, help="a game named lights in place of the example, for its replay")
    p.set_defaults(fn=cmd_lights)
    p = reddo2d.add_parser("full", help="the window's checks, the checks of reddo2d, the window and the game "
                           "compositor built, and the demo, with one summary")
    p.set_defaults(fn=cmd_full)


def register_source(source):
    """The checks of a change added to the source group's subparsers"""
    p = source.add_parser("cross", help="each file compiled for syntax alone for Linux on x86_64 and aarch64 and for "
                          "macOS on arm64, every warning of the house on")
    p.add_argument("files", nargs="+", help="C files, from the top of the tree")
    p.set_defaults(fn=cmd_cross)
    p = source.add_parser("prose", help="the comment check of utils/maint/prose, its findings in the changed files")
    p.add_argument("files", nargs="*", help="files from the top of the tree; the changed files where none is named")
    p.set_defaults(fn=cmd_prose)
    p = source.add_parser("names", help="the lines that the change adds, searched for the names that the tree bans")
    p.set_defaults(fn=cmd_names)
