# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py window rest, press, read, probe and r2d: a window that runs, driven as a person drives it and read as a
debugger reads it. Each command takes the window of --id, or the one that window.pid names.

    harness.py window rest top|left|foot|corner [--shot NAME]

    harness.py window press X Y [--after EDGE] [--to X Y] [--shot NAME]

    harness.py window read EXPR...

    harness.py window probe --break FN [EXPR...] [--stop FN] [--count N] [--within FN COUNT] -- ACTION...

    harness.py window r2d FILE

rest moves the window's pointer by hand from inside the window to the band of an edge, and waits there. The claim then
shows the part of that edge. The top shows the bar, and the left shows the strip. The foot shows the status bar, and
the top-right corner shows the controls.

press moves the pointer by hand onto x, y, waits, and presses there. With --after, a rest at that edge comes first, so
that the part of the edge is out for the press. With --to, the press drags to that place before the release.

read prints the values of debugger expressions in the process, through cdb attached without a stop of the process. An
expression names a global as module!name, as r2d!g_r2d.frame.status.

probe attaches cdb to the process and sets a breakpoint at each --break function. Each hit prints the expressions of
its function, and the process goes on. It quits at a --stop function, after --count hits, or at the COUNT-th call of
the --within function. Meanwhile the ACTION runs: a window command of the harness, as click 56 206, with --id added.
The debugger detaches as it quits, and the process goes on. The log goes to build/harness/window_probe.txt.

r2d starts tab alone on the display, opens FILE in r2d through tab, and puts the window of r2d on top. The process id
of r2d goes to build/harness/r2d.pid, and the command prints it. With --alone, the harness starts r2d on FILE itself,
with no tab, and keeps its output in build/harness/r2d_alone.txt.

Each --shot NAME writes the whole window to build/harness/NAME.png, and at half its size to NAME_half.png."""

import argparse
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from utils.tools import toolchain_where  # noqa: E402

import harness_window  # noqa: E402

EDGES = ("top", "left", "foot", "corner")
# the distance in pixels from the window's side at which a rest lies in the band of that edge
EDGE_INSET = 6
# the distance in pixels from the right side of a rest in the top-right corner
CORNER_INSET = 20
PROBE_LOG = os.path.join(harness_window.HARNESS_BUILD, "window_probe.txt")
R2D_PID = os.path.join(harness_window.HARNESS_BUILD, "r2d.pid")
# the seconds that the search for the process of r2d waits after tab opens the file
R2D_START_S = 30.0
# what r2d alone writes, its output and its errors together
R2D_ALONE_LOG = os.path.join(harness_window.HARNESS_BUILD, "r2d_alone.txt")


def edge_places(edge, width, height):
    """The place inside the window where the hand starts, and the place in the band of `edge` where it rests."""
    if edge == "top":
        return (width // 2, height // 3), (width // 2, EDGE_INSET)
    if edge == "left":
        return (width // 4, height // 2), (EDGE_INSET, height // 2)
    if edge == "foot":
        return (width // 2, height * 2 // 3), (width // 2, height - EDGE_INSET)
    return (width - width // 8, height // 3), (width - CORNER_INSET, EDGE_INSET)


def hand_moved(process_id, x, y, seed):
    """The window's pointer moved by hand to x, y, through the move command of the window group."""
    return harness_window.cmd_move(argparse.Namespace(x=x, y=y, via=None, pause=0.02, id=process_id, title="", human=True,
                                                      seed=seed))


def rested(process_id, edge, seed, settle):
    """The pointer moved by hand into the window, then to the band of `edge`, where it waits `settle` seconds. 0 where
    the moves ran, else 1."""
    found = harness_window.window_of(process_id)
    if not found:
        return 1
    width, height = harness_window.screen().client_size(found[1])
    inside, band = edge_places(edge, width, height)
    if hand_moved(process_id, inside[0], inside[1], seed) or hand_moved(process_id, band[0], band[1], seed + 1):
        return 1
    time.sleep(settle)
    print("window %d rests at the %s, %d,%d" % (found[0], edge, band[0], band[1]))
    return 0


def shots_written(process_id, name):
    """The whole window written to build/harness/NAME.png, and at half its size to NAME_half.png. 0 where it wrote
    both, else 1."""
    found = harness_window.window_of(process_id)
    if not found:
        return 1
    _, handle, rect = found
    for path, half in ((harness_window.shot_path(name), False), (harness_window.shot_path(name + "_half"), True)):
        width, height = harness_window.shot_written(handle, rect, 0, 0, path, None, half)
        print("shot %d x %d: %s" % (width, height, path))
    return 0


def cmd_rest(a):
    if rested(a.id, a.edge, a.seed, a.settle):
        return 1
    return shots_written(a.id, a.shot) if a.shot else 0


def pressed_held(a):
    """The press dragged to --to, where the button stays down for --rest seconds before the release."""
    found = harness_window.window_of(a.id)
    if not found:
        return 1
    win = harness_window.screen()
    win.pointer_sent(found[1], a.x, a.y, True, False, [(a.to[0], a.to[1])], a.button)
    time.sleep(a.rest)
    win.pointer_sent(found[1], a.to[0], a.to[1], False, True, (), a.button)
    return 0


def cmd_press(a):
    if a.after and rested(a.id, a.after, a.seed, a.settle):
        return 1
    if hand_moved(a.id, a.x, a.y, a.seed + 2):
        return 1
    time.sleep(a.hover)
    code = pressed_held(a) if (a.rest > 0.0) and a.to else harness_window.cmd_click(
        argparse.Namespace(x=a.x, y=a.y, to=a.to, via=None, count=1, button=a.button, hold=(), id=a.id, title=""))
    if code or not a.shot:
        return code
    time.sleep(a.settle)
    return shots_written(a.id, a.shot)


def module_of(process_id):
    """The name of the process's program without its folder and its extension, as cdb names its module."""
    return os.path.splitext(os.path.basename(harness_window.screen().image_path(process_id)))[0]


def cdb_answer(text):
    """The part of cdb's output after it reads its commands, with the lines of its natvis files left out."""
    start = text.find("Reading initial command")
    lines = (text[start:] if start >= 0 else text).splitlines()
    return "\n".join(line for line in lines if "natvis" not in line.lower())


def cmd_read(a):
    found = harness_window.window_of(a.id)
    if not found:
        return 1
    debugger = toolchain_where.where("cdb")
    if debugger is None:
        return 1
    commands = "; ".join("dx " + expression for expression in a.expressions) + "; qd"
    # -pv attaches without a stop of the process, and qd detaches from it
    answer = subprocess.run([debugger, "-pv", "-p", str(found[0]), "-c", commands], cwd=harness_window.ROOT,
                            stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
    print(cdb_answer(answer.stdout))
    return 0


def probe_commands(a, module):
    """The command line of cdb for the probe: a breakpoint at each --break, --stop and --within function, then go."""

    def named(function):
        return function if "!" in function else module + "!" + function

    after_hit = ".if (@$t0 >= %d) {qd} .else {g}" % a.count if a.count else "g"
    commands = ["r $t0=0"]
    for words in a.breaks or []:
        shown = "".join("dx -r1 %s; " % expression for expression in words[1:])
        commands.append('bp %s "r $t0=@$t0+1; .echo HIT %s; %s%s"' % (named(words[0]), words[0], shown, after_hit))
    for function in a.stops or []:
        commands.append('bp %s ".echo STOPPED AT %s; qd"' % (named(function), function))
    if a.within:
        commands.append('bp /1 %s %s ".echo NOT REACHED WITHIN %s CALLS OF %s; qd"' % (named(a.within[0]), a.within[1],
                                                                                        a.within[1], a.within[0]))
    commands.append("g")
    return "; ".join(commands)


def cmd_probe(a):
    found = harness_window.window_of(a.id)
    if not found:
        return 1
    process_id = found[0]
    debugger = toolchain_where.where("cdb")
    if debugger is None:
        return 1
    if not (a.breaks or a.stops or a.within):
        print("a probe needs a --break, a --stop or a --within")
        return 1
    action = a.action[1:] if a.action[:1] == ["--"] else a.action
    os.makedirs(harness_window.HARNESS_BUILD, exist_ok=True)
    with open(PROBE_LOG, "wb") as log:
        # -pd detaches cdb from the process as cdb ends. The process then goes on, whatever way cdb ends
        attached = subprocess.Popen([debugger, "-pd", "-p", str(process_id), "-c", probe_commands(a, module_of(process_id))],
                                    cwd=harness_window.ROOT, stdin=subprocess.DEVNULL, stdout=log, stderr=subprocess.STDOUT)
        time.sleep(a.attach)
        if action:
            words = action + ([] if "--id" in action else ["--id", str(process_id)])
            subprocess.run([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "harness.py"), "window",
                            *words], cwd=harness_window.ROOT, stdin=subprocess.DEVNULL)
        try:
            attached.wait(a.seconds)
        except subprocess.TimeoutExpired:
            attached.terminate()
            attached.wait()
            print("cdb did not quit within %d s and was ended; the process goes on" % a.seconds)
    with open(PROBE_LOG, encoding="utf-8", errors="replace") as retained:
        print(cdb_answer(retained.read()))
    print("log: %s" % PROBE_LOG)
    return 0


def r2d_processes():
    """The ids of each process that runs the build's r2d."""
    win = harness_window.screen()
    wanted = os.path.join(os.path.dirname(harness_window.program()), harness_window.bin_named("r2d") +
                          (".exe" if os.name == "nt" else "")).lower()
    name = os.path.basename(wanted)
    return {process_id for process_id, _, exe in win.processes() if exe.lower() == name and
            win.image_path(process_id).lower() == wanted}


def r2d_alone(a):
    """r2d started by the harness on the file, with no tab, its output kept. Where it ends within --wait seconds, the
    command prints its exit and its output. Else it puts the window on top and writes the process id."""
    program = os.path.join(os.path.dirname(harness_window.program()), harness_window.bin_named("r2d") +
                           (".exe" if os.name == "nt" else ""))
    env = dict(os.environ, ORIOR_ROOT=harness_window.ROOT)
    if a.debugged:
        # cdb starts r2d and runs it to its first fault, then prints the fault, the registers and the stack, and quits.
        # A fault at the start ends r2d before the probe can attach, and this way cdb holds it from its start
        debugger = toolchain_where.where("cdb")
        if debugger is None:
            print("cdb is not on this machine")
            return 1
        answer = subprocess.run([debugger, "-g", "-c", ".lastevent; r; kn 40; q", program, a.file],
                                cwd=harness_window.ROOT, env=env, stdin=subprocess.DEVNULL, capture_output=True,
                                timeout=max(a.wait, 120.0))
        print(cdb_answer(answer.stdout.decode("utf-8", errors="replace")))
        return 0
    with open(R2D_ALONE_LOG, "wb") as out:
        process = subprocess.Popen([program, a.file], cwd=harness_window.ROOT, env=env, stdin=subprocess.DEVNULL,
                                   stdout=out, stderr=subprocess.STDOUT)
    try:
        code = process.wait(a.wait)
    except subprocess.TimeoutExpired:
        code = None
    if code is not None:
        with open(R2D_ALONE_LOG, encoding="utf-8", errors="replace") as kept:
            print("r2d ended with %d:\n%s" % (code, kept.read()))
        return 1
    if not harness_window.window_placed(process.pid, a.display, titled=False):
        return 1
    with open(R2D_PID, "w", encoding="utf-8") as out:
        out.write("%d\n" % process.pid)
    print("r2d %d on top: %s, its output in %s" % (process.pid, R2D_PID, R2D_ALONE_LOG))
    return 0


def cmd_r2d(a):
    if a.alone:
        return r2d_alone(a)
    if harness_window.cmd_start(argparse.Namespace(display=a.display, id=0, telemetry=False)):
        return 1
    tab_id = harness_window.pid_read()
    time.sleep(a.wait)
    before = r2d_processes()
    imp = os.path.join(os.path.dirname(harness_window.program()), harness_window.bin_named("cli") +
                       (".exe" if os.name == "nt" else ""))
    subprocess.run([imp, "tab", "tab-open-as", a.file, a.kind], cwd=harness_window.ROOT, stdin=subprocess.DEVNULL)
    until = time.monotonic() + R2D_START_S
    started = set()
    while time.monotonic() < until and not started:
        time.sleep(0.2)
        started = r2d_processes() - before
    if not started:
        print("no r2d started within %d s" % R2D_START_S)
        return 1
    process_id = min(started)
    if not harness_window.window_placed(process_id, a.display, titled=False):
        return 1
    with open(R2D_PID, "w", encoding="utf-8") as out:
        out.write("%d\n" % process_id)
    print("tab %d, r2d %d on top: %s" % (tab_id, process_id, R2D_PID))
    return 0


def register(window):
    """The rest, press, read, probe and r2d commands, added to the window group."""
    p = window.add_parser("rest", help="the pointer moved by hand to the band of an edge, where it waits for the edge's part")
    p.add_argument("edge", choices=EDGES, help="the top's bar, the left's strip, the foot's status bar or the corner's controls")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--seed", type=int, default=1, help="the seed of the hand's paths")
    p.add_argument("--settle", type=float, default=2.0, help="the seconds that the pointer rests")
    p.add_argument("--shot", default="", help="the whole window pictured after the rest, to build/harness/NAME.png and NAME_half.png")
    p.set_defaults(fn=cmd_rest)

    p = window.add_parser("press", help="the pointer moved by hand onto a pixel of the window's client, then a press there")
    p.add_argument("x", type=int)
    p.add_argument("y", type=int)
    p.add_argument("--after", choices=EDGES, default="", help="a rest at this edge first, so that its part is out")
    p.add_argument("--to", type=int, nargs=2, metavar=("X", "Y"), help="where the press drags to before the release")
    p.add_argument("--button", choices=("left", "right", "middle"), default="left", help="the button pressed")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--seed", type=int, default=1, help="the seed of the hand's paths")
    p.add_argument("--hover", type=float, default=1.0, help="the seconds that the pointer waits on the place before the press")
    p.add_argument("--rest", type=float, default=0.0, help="the seconds that the button stays down at --to before the release")
    p.add_argument("--settle", type=float, default=2.0, help="the seconds of a rest, and the seconds after the press before the shot")
    p.add_argument("--shot", default="", help="the whole window pictured after the press, to build/harness/NAME.png and NAME_half.png")
    p.set_defaults(fn=cmd_press)

    p = window.add_parser("read", help="debugger expressions in the process printed by cdb, the process not stopped")
    p.add_argument("expressions", nargs="+", help="each a dx expression, a global as module!name, as r2d!g_r2d.frame.status")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_read)

    p = window.add_parser("probe", help="cdb's breakpoints in the process while a window command runs, to build/harness/window_probe.txt")
    p.add_argument("--break", dest="breaks", nargs="+", action="append", metavar="WORD",
                   help="a function, then the dx expressions that each hit prints, as r2d_chrome_pressed *((R2dCfg*)@rcx)")
    p.add_argument("--stop", dest="stops", action="append", metavar="FN", help="a function at which cdb quits")
    p.add_argument("--count", type=int, default=0, help="the hits of the --break functions after which cdb quits, none where 0")
    p.add_argument("--within", nargs=2, metavar=("FN", "COUNT"), help="cdb quits at this call of this function")
    p.add_argument("--attach", type=float, default=3.0, help="the seconds that cdb takes to attach before the action")
    p.add_argument("--seconds", type=int, default=120, help="the seconds after which cdb is ended where it has not quit")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("action", nargs=argparse.REMAINDER, help="after --, a window command of the harness, as click 56 206")
    p.set_defaults(fn=cmd_probe)

    p = window.add_parser("r2d", help="tab started alone, a file opened in r2d through tab, and r2d put on top")
    p.add_argument("file", help="the file, from the top of the tree, as examples/reddo2d/raze.skeleton")
    p.add_argument("--kind", default="skeleton", help="the kind that tab opens the file as")
    p.add_argument("--display", default=harness_window.DISPLAY, help="the display's device name")
    p.add_argument("--wait", type=float, default=4.0, help="the seconds after the start of tab before the open")
    p.add_argument("--alone", action="store_true", help="r2d started by the harness with no tab, its output to "
                   "build/harness/r2d_alone.txt; --wait is the seconds in which an end of r2d prints its output")
    p.add_argument("--debugged", action="store_true", help="with --alone, r2d started under cdb, which prints the "
                   "first fault with the registers and the stack, then quits")
    p.set_defaults(fn=cmd_r2d)
