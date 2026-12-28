# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness.py window: the released window started, ended, watched, pictured and measured. On Windows the calls go
through harness_win32.py, and on an X11 display through harness_x11.py, which has the same calls (screen()).

- `harness.py window start [--display NAME] [--id N]`: one window alone, placed on the display. With no name, that
  is the system's first: \\\\.\\DISPLAY1 on Windows, the X server's first monitor elsewhere.
- `harness.py window ended`: every window of the release program ended.
- `harness.py window watch [--seconds 25]`: started alone with its output kept, ended after.
- `harness.py window shot [--id N] [--width 480] [--height 320] [--to NAME] [--crop X Y W H] [--half]`: its top-left
  pictured to build/harness/window_shot.png, or to NAME.png. A width or a height of 0 takes the whole window.
- `harness.py window rest|press|read|probe|r2d`: a window driven and read live, as a person and a debugger do
  (harness_window_live.py).
- `harness.py window zoom [--x --y --width --height --scale]`: a part drawn larger to build/harness/window_zoom.png.
- `harness.py window record [--for 3000] [--start]`: recorded as a video at the display's rate, lossless, into
  build/harness/recordings. With --start, started and recorded from before its first frame.
- `harness.py window slide [REC] [--from S] [--to S] [--crop]`: a video slid through a frame at a time, each against
  the one before, into build/harness/slide (harness_record.py).
- `harness.py window frames [VIDEO] [--thumb X] [--rate R]`: each frame's text blank, plain or colored, and where it
  was still as the scrollbar's thumb moved, to build/harness/frames.tsv (harness_record.py).
- `harness.py window scroll X Y [--wheel] [--moves N]`: a drag or a wheel at a pace, and the frame times over it.
- `harness.py window typing [--count N] [--spacing MS]`: characters typed at a pace, and the frame times over them.
- `harness.py window dump [--path FILE]`: the newest crash dump read under cdb, or core file under gdb on Linux,
  the faulting stack.
- `harness.py window regions [--id N] [--count 12]`: committed bytes by type and the largest allocations.
- `harness.py window debug [--seconds 45]`: run under cdb, or gdb on Linux, the stack where it faults.
- `harness.py window memory [--id N]`: its process tree's working set, private working set and commit.
- `harness.py window luminance [--floor 78] [--plugins P...]`: the palette's colors and the plugins' tokens by
  lightness, the chrome off the ladder marked.
- `harness.py window cpu [--minutes 2] [--step 5] [--spike 150]`: its processor time each step, its busiest threads,
  and a stack of the busiest past the spike, to window_cpu.txt.
- `harness.py window gpu [--seconds 50] [--id N]`: its process tree's GPU 3D engine share each second and its
  processor time, to window_gpu.txt.
- `harness.py window poll [--minutes 2] [--step 2] [--id N]`: system and window processor share, threads, handles,
  working set, commit, reserve and MMgr's telemetry each step, to build/harness/window_poll.tsv.
- `harness.py window wiggle [--rounds 40] [--seed 1]`: the system's cursor over the edges with a wobble. It counts
  activations, almost, near misses, passes and leaves.
- `harness.py window in-job --id N`: whether a process sits in a job, or on POSIX in a process group of its own.
- `harness.py window check [NAME...] [--on HOST | --docker]`: the window's C checked here, or on a Linux host over ssh
  or in the harness's Linux image (harness_window_host.py).
- `harness.py window test [arg...]`: the command line's commands swept over a window of its own
  (harness_window_test.py).

The window's program is build/cli/<target>/<gui>, .exe on Windows, as ui/cli/build.sh window writes it, gui as bin_names.tsv
names it. Every start ends the windows of that program first. One window therefore runs at a time. Its process id
goes into build/harness/window.pid for the commands that read it back."""

import os
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))

from utils.tools import findroot  # noqa: E402
from utils.tools import toolchain_where  # noqa: E402

ROOT = findroot.root()
HARNESS_BUILD = os.path.join(ROOT, "build", "harness")
PID_FILE = os.path.join(HARNESS_BUILD, "window.pid")
# the first display by Windows' device name. Elsewhere the first display is the first monitor that the X server names
# (display_numbered)
DISPLAY = r"\\.\DISPLAY1" if os.name == "nt" else ""
PLACE_TRIES = 100
PLACE_POLL_S = 0.1
MIB = 1048576.0


def bin_named(wanted):
    """The name bin_names.tsv gives the program with this id."""
    with open(os.path.join(ROOT, "bin_names.tsv"), encoding="utf-8") as table:
        head = table.readline().rstrip("\n").split("\t")
        for line in table:
            row = dict(zip(head, line.rstrip("\n").split("\t")))
            if row.get("id") == wanted:
                return row["name"]
    raise SystemExit("bin_names.tsv names no %s" % wanted)


def gui_name():
    return bin_named("gui")


def host_target():
    """The target triple ui/cli/build.sh builds for on this machine."""
    if os.name == "nt":
        return "x86_64-pc-windows-msvc"
    import platform

    return "%s-%s" % (platform.machine(), "apple-darwin" if sys.platform == "darwin" else "unknown-linux-gnu")


def program():
    return os.path.join(ROOT, "build", "cli", host_target(), gui_name() + (".exe" if os.name == "nt" else ""))


def screen():
    """The module that reads and drives this system's windows: harness_win32 on Windows, harness_x11 on an X display.
    The two have the same calls."""
    if os.name == "nt":
        import harness_win32

        return harness_win32
    import harness_x11

    return harness_x11


def display_numbered(number):
    """The name of display `number` as the system's settings count them from 1, the first where `number` is 0."""
    if os.name == "nt":
        return "\\\\.\\DISPLAY%d" % (number or 1)
    names = screen().display_names()
    if not 1 <= (number or 1) <= len(names):
        raise SystemExit("no display %d: the X server names %s" % (number, ", ".join(names)))
    return names[(number or 1) - 1]



def pid_written(process_id):
    os.makedirs(HARNESS_BUILD, exist_ok=True)
    with open(PID_FILE, "w", encoding="utf-8") as out:
        out.write("%d\n" % process_id if process_id else "")


def pid_read():
    try:
        with open(PID_FILE, encoding="utf-8") as retained:
            return int(retained.read().strip() or 0)
    except (OSError, ValueError):
        return 0


def windows_ended():
    """Every window running from the release program ended, whatever started it; how many were."""
    win = screen()
    wanted = program().lower()
    name = (gui_name() + (".exe" if os.name == "nt" else "")).lower()
    running = [process_id for process_id, _, exe in win.processes() if exe.lower() == name and win.image_path(process_id).lower() == wanted]
    for process_id in running:
        win.ended(process_id)
    pid_written(0)
    return len(running)


def window_placed(process_id, display, titled=True):
    """The process's window waited for and moved onto the display's working area. It stays above every other window
    there, the telemetry's windows too. The window of a started tab has its own title; with `titled` 0 the place
    takes any title, as r2d's title is the name of its file. A window under the person's pointer goes to the side of the
    display that the pointer is not on, where one has the room. Else the moves of that pointer join the moves that the
    harness posts. True once it is there."""
    win = screen()
    display = display or display_numbered(1)
    areas = win.displays()
    if display not in areas:
        print("no display %s (attached: %s)" % (display, " ".join(sorted(areas))))
        return False
    left, top, right, bottom = areas[display]
    titles_wanted = (gui_name(), "orior")
    for _ in range(PLACE_TRIES):
        time.sleep(PLACE_POLL_S)
        handle, title = win.main_window(process_id)
        if not handle or (titled and title not in titles_wanted):
            continue
        rect = win.window_rect(handle)
        centre_x = (rect[0] + rect[2]) // 2
        centre_y = (rect[1] + rect[3]) // 2
        clear = win.left_clear(rect, areas[display])
        if left <= centre_x < right and top <= centre_y < bottom and clear == rect[0]:
            win.window_topmost(handle)
            print("window %d on %s at %d,%d" % (process_id, display, rect[0], rect[1]))
            return True
        win.window_moved(handle, clear if left <= centre_x < right else left, top)
    print("the window of %d did not show on %s" % (process_id, display))
    return False


WINDOW_ERRORS = os.path.join(HARNESS_BUILD, "window_errors.txt")


def core_limit_lifted():
    """In the child before it runs the window: its core file's size limit raised to the hard limit."""
    import resource

    _, hard = resource.getrlimit(resource.RLIMIT_CORE)
    resource.setrlimit(resource.RLIMIT_CORE, (hard, hard))


def window_started(stdout=None, stderr=None):
    """The release window started alone, from the repository's top, its id retained. Its error stream, which carries
    the cells' log, goes to build/harness/window_errors.txt where the caller names none."""
    windows_ended()
    env = dict(os.environ)
    errors = stderr or open(WINDOW_ERRORS, "wb")
    # on POSIX the window may write its core as it faults, up to the hard limit, for harness.py window dump
    lifted = None if os.name == "nt" else core_limit_lifted
    process = subprocess.Popen([program()], cwd=ROOT, env=env, stdin=subprocess.DEVNULL, stdout=stdout or subprocess.DEVNULL, stderr=errors,
                               preexec_fn=lifted)
    pid_written(process.pid)
    return process


def cmd_start(a):
    win = screen()

    if a.id:
        if not win.alive(a.id):
            print("no process %d" % a.id)
            return 1
        process_id = a.id
    else:
        process_id = window_started().pid
    placed = window_placed(process_id, a.display, titled=not a.id)
    if placed and a.telemetry:
        telemetry_on()
    return 0 if placed else 1


def telemetry_on():
    """The running window's telemetry lines turned on through the interface. The cells' log each memory tick, the
    frames' line, the walk's and the frame take's go to its error stream. A window writes none until asked."""
    subprocess.run([program(), "help", "telemetry", "on"], cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True)


def cmd_ended(a):
    print("ended %d" % windows_ended())
    return 0


def cmd_keys(a):
    """The keys named sent to the window as real input, in order."""
    win = screen()

    found = window_of(a.id, a.title)
    if not found:
        return 1
    process_id, handle, _ = found
    if not win.keys_sent(handle, a.names, a.repeats):
        print("window %d could not be brought to the front; nothing sent" % process_id)
        return 1
    print("window %d sent %d keys" % (process_id, len(a.names)))
    return 0


def cmd_ask(a):
    """A question asked in the window's dialog, modal over the window with the focus. The command waits until a person
    answers, then prints the label of the button pressed; a close with no answer exits 1."""
    words = [program(), "help", "ask"] + (["--error"] if a.error else []) + [a.title, a.body] + a.buttons
    answered = subprocess.run(words, cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace")
    sys.stdout.write(answered.stdout)
    sys.stderr.write(answered.stderr)
    return answered.returncode


def cmd_chars(a):
    """Every character of the texts posted to the window as characters typed, one past the basic plane as its two
    surrogates, with no key pressed."""
    win = screen()

    found = window_of(a.id, a.title)
    if not found:
        return 1
    process_id, handle, _ = found
    text = "".join(a.texts)
    win.chars_sent(handle, text)
    print("window %d sent %d characters" % (process_id, len(text)))
    return 0


def cmd_wheel(a):
    """The wheel turned at x, y of the window's client, by notches toward the reader where positive. With --shots, the
    call reads the window's pixels that many times right after the turn, and then writes them to wheel0.png and on."""
    win = screen()

    found = window_of(a.id)
    if not found:
        return 1
    process_id, handle, rect = found
    win.wheel_sent(handle, a.x, a.y, a.rows)
    begun = time.monotonic()
    shots = []
    for _ in range(a.shots):
        rows = win.screen_pixels(rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1], handle)
        shots.append((time.monotonic() - begun, rows))
    for at, (after, rows) in enumerate(shots):
        path = shot_path("wheel%d" % at)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        win.png_written(path, rows)
        print("shot after %d ms: %s" % (after * 1000, path))
    print("window %d wheel turned %d at %d,%d" % (process_id, a.rows, a.x, a.y))
    return 0


FRAMES_LINE = re.compile(r"^frames (\d+) draw (\d+) (\d+) displayed (\d+) (\d+) moving (\d+) events (\d+) (\d+) gap (\d+)"
                         r" passes (\d+) paced (\d+) frame_part (\d+) after (\d+)\s*$")


def cmd_scroll(a):
    """A scroll driven at the window's pace and its frames read back. A press on x, y drags --moves times by --step
    pixels down, or across with --across, a --spacing of milliseconds between moves. With --wheel, the wheel turns
    --moves times by --units of 120 a notch instead. Then the frames' telemetry lines the window wrote over the run,
    as frames_lines_print gives them."""
    import time

    win = screen()

    found = window_of(a.id, None)
    if not found:
        return 1
    process_id, handle, _ = found
    telemetry_on()
    try:
        offset = os.path.getsize(WINDOW_ERRORS)
    except OSError:
        offset = 0
    pause = a.spacing / 1000.0
    if a.wheel:
        for _ in range(a.moves):
            win.wheel_units_sent(handle, a.x, a.y, a.units, a.across)
            time.sleep(pause)
    else:
        moved = [(a.x + (a.step * at if a.across else 0), a.y + (0 if a.across else a.step * at))
                 for at in range(1, a.moves + 1)]
        win.pointer_sent(handle, a.x, a.y, True, False)
        for x, y in moved:
            win.pointer_sent(handle, x, y, False, False, [(x, y)])
            time.sleep(pause)
        win.pointer_sent(handle, moved[-1][0], moved[-1][1], False, True)
    time.sleep(2.5)
    print("window %d %s %d moves, %d ms apart" % (process_id, "wheel" if a.wheel else "drag", a.moves, a.spacing))
    frames_lines_print(offset)
    return 0


def frames_lines_print(offset):
    """The frames' telemetry lines the window wrote past `offset` of its error stream, one row each. A row holds the
    frames, the draw's mean and max, and the time from a frame's order to its display, mean and max. Then the events'
    mean and max and the longest gap between frames on display, all in microseconds. Then the passes of the view's
    loop, and the passes that waited for the refresh because a move woke them."""
    with open(WINDOW_ERRORS, "rb") as retained:
        retained.seek(offset)
        text = retained.read().decode("utf-8", errors="replace")
    lines = [found.groups() for found in map(FRAMES_LINE.match, text.splitlines()) if found]
    print("frames  draw_us mean max  shown_us mean max  events_us mean max  gap_max_us  passes  paced")
    for fields in lines:
        frames, draw, draw_max, shown, shown_max, _, events, events_max, gap, passes, paced, _, _ = (
            int(field) for field in fields)
        print("%6d  %9d %6d  %8d %6d  %11d %6d  %11d  %6d  %5d" % (frames, draw, draw_max, shown, shown_max, events,
                                                                    events_max, gap, passes, paced))


def cmd_typing(a):
    """Characters typed into the window at a pace, and its frame times over the run. The run types --count characters
    of --text in turn, --spacing milliseconds apart, each posted as the character typed. Then the frames' telemetry
    lines the window wrote over the run."""
    import time

    win = screen()

    found = window_of(a.id, None)
    if not found:
        return 1
    process_id, handle, _ = found
    telemetry_on()
    try:
        offset = os.path.getsize(WINDOW_ERRORS)
    except OSError:
        offset = 0
    pause = a.spacing / 1000.0
    for at in range(a.count):
        win.chars_sent(handle, a.text[at % len(a.text)])
        time.sleep(pause)
    time.sleep(2.5)
    print("window %d typed %d characters, %d ms apart" % (process_id, a.count, a.spacing))
    frames_lines_print(offset)
    return 0


def cmd_keymap(a):
    """Every key the harness presses by name, with its virtual key, and the modifiers a chord names before it."""
    win = screen()

    for name, (key, extended) in sorted(win.KEY_NAMES.items(), key=lambda item: (item[1][0], item[0])):
        print("%-18s 0x%02X%s" % (name, key, "  extended" if extended else ""))
    print("modifiers: %s" % ", ".join(sorted(win.MODIFIER_OF)))
    print("any other single character is typed on the key the layout gives it, or sent as the character itself")
    return 0


def cmd_click(a):
    """A press of --button at x, y of the window's client posted to its queue, dragged to --to where the caller names
    one, and released."""
    win = screen()

    found = window_of(a.id, a.title)
    if not found:
        return 1
    process_id, handle, _ = found
    via = [(a.via[at], a.via[at + 1]) for at in range(0, len(a.via or []) - 1, 2)]
    moved = via + ([(a.to[0], a.to[1])] if a.to else [])
    for _ in range(a.count):
        win.pointer_sent(handle, a.x, a.y, True, True, moved, a.button, a.hold)
    print("window %d pressed the %s button %d times at %d,%d%s" % (process_id, a.button, a.count, a.x, a.y,
                                                                   (" to %d,%d" % tuple(a.to)) if a.to else ""))
    return 0


def cmd_move(a):
    """The pointer moved to x, y of the window's client with no button down, through the places --via on its way. A
    --pause lies between the moves. A move that ends in an edge's band and rests there reveals the edge's part."""
    found = window_of(a.id, a.title)
    if not found:
        return 1
    process_id, handle, _ = found
    _QUEUED.append(handle)
    if window_piped(process_id):
        window_joined(process_id)
    else:
        _POSTED.append(handle)
    code = 0
    via = [(a.via[at], a.via[at + 1]) for at in range(0, len(a.via or []), 2)]
    # The window's own pointer, moved through the interface. The system's cursor stays where the person has it, and
    # the window reads no leave while its own pointer is on. A window with no pipe gets the moves in its queue
    import time

    if a.human:
        import random

        rng = random.Random(a.seed)
        here = pointer_place_read() or (via + [(a.x, a.y)])[0]
        for place in via + [(a.x, a.y)]:
            here = human_moved(human_path(here, place, rng), rng)
    else:
        for at, (x, y) in enumerate(via + [(a.x, a.y)]):
            if at:
                time.sleep(a.pause)
            code = pointer_said([x, y]) or code
    if code:
        print("window %d took no move of the pointer" % process_id)
        return code
    pointer_place_write(a.x, a.y)
    print("window %d pointer moved to %d,%d through %d places%s" % (process_id, a.x, a.y, len(via),
                                                                     " by hand" if a.human else ""))
    return 0


def cmd_mouse(a):
    """A mouse's moves posted to the window's queue for --seconds, as the system posts them for a mouse over the window.
    A move goes at each of --rate reports a second while the hand moves, and none while it rests. The hand goes along a
    person's path between places of the client, with a rest after each. The system's cursor does not move. Then the
    processor seconds the window used over the run, and the frames' telemetry lines it wrote."""
    import random
    import time

    win = screen()

    found = window_of(a.id, None)
    if not found:
        return 1
    process_id, handle, _ = found
    width, height = win.client_size(handle)
    if (width < 40) or (height < 40):
        print("window %d has no client to move over" % process_id)
        return 1
    telemetry_on()
    try:
        offset = os.path.getsize(WINDOW_ERRORS)
    except OSError:
        offset = 0
    rng = random.Random(a.seed)
    report = 1.0 / a.rate
    used_from = win.processor_seconds(process_id)
    began = time.perf_counter()
    here = (width // 2, height // 2)
    posted = 0
    while time.perf_counter() - began < a.seconds:
        place = (rng.randint(20, width - 20), rng.randint(20, height - 20))
        # the path's places at the times a hand reaches them. Each report then posts the place the hand is at
        path = human_path(here, place, rng)
        reached, at_time = [], 0.0
        for x, y, pause in path:
            at_time += pause
            reached.append((at_time, x, y))
        moved_from = time.perf_counter()
        last = None
        step = 0
        while step < len(reached):
            now = time.perf_counter() - moved_from
            while (step < len(reached) - 1) and (reached[step][0] <= now):
                step += 1
            # the hand between the path's last place and its next, at the share of the time between them gone by
            before = reached[step - 1] if step else (0.0, here[0], here[1])
            span = reached[step][0] - before[0]
            share = min(1.0, max(0.0, (now - before[0]) / span)) if span > 0.0 else 1.0
            x = round(before[1] + (reached[step][1] - before[1]) * share)
            y = round(before[2] + (reached[step][2] - before[2]) * share)
            if (x, y) != last:
                win.mouse_reported(handle, x, y)
                posted += 1
                last = (x, y)
            if now >= reached[-1][0]:
                break
            # A sleep here ends at the system timer's step, far longer than a report. The wait yields until the next
            # report's time
            due = time.perf_counter() + report
            while time.perf_counter() < due:
                time.sleep(0)
        here = place
        time.sleep(rng.uniform(0.15, 0.6))
    took = time.perf_counter() - began
    time.sleep(2.5)
    used_to = win.processor_seconds(process_id)
    used = (used_to - used_from) if (used_from is not None and used_to is not None) else -1.0
    print("window %d: %d moves posted over %.1f s, at most %d a second; %.3f processor seconds, %.1f%% of a core"
          % (process_id, posted, took, a.rate, used, 100.0 * used / (took + 2.5)))
    frames_lines_print(offset)
    return 0


POINTER_PLACE = os.path.join(ROOT, "build", "harness", "pointer_place.txt")


def pointer_place_read():
    """Where the harness last put the window's own pointer, as x, y; None where it put it nowhere yet."""
    try:
        with open(POINTER_PLACE, encoding="utf-8") as held:
            x, y = held.read().split()
        return int(x), int(y)
    except (OSError, ValueError):
        return None


def pointer_place_write(x, y):
    """The place the harness put the window's own pointer at, kept for the next human move's start."""
    os.makedirs(os.path.dirname(POINTER_PLACE), exist_ok=True)
    with open(POINTER_PLACE, "w", encoding="utf-8") as held:
        held.write("%d %d\n" % (x, y))


class WindowPipe:
    """The harness's own end of a window's comms interface, joined once and kept open, as reach.c joins it. The window's
    file in orior's home names its pipe and the key that grants the channel `command`. A frame is its length in four
    bytes, least first, then its bytes. A request is a type byte and its fields, each ended by a 0.

    The join is 'J' and the key, a listen 'L' and a channel, and a send 'S', the channel and 'B' and the body. A
    command's body is its id,
    menu, command and words, each ended by a 0. The window answers it as a message 'M' on answer/ and the id. The
    message's body is '1' where the command ran and '0' where it did not, then its text."""

    def __init__(self, process_id):
        with open(os.path.join(orior_home(), "windows", "%d.window" % process_id), "rb") as named:
            fields = named.read().split(b"\0")
        # Windows names a pipe that a file opens. POSIX names a Unix socket, which a file cannot open
        # (posix_interface.c)
        self.sock = None
        if os.name == "nt":
            self.end = open(fields[2].decode(), "r+b", buffering=0)
        else:
            import socket

            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            self.sock.connect(fields[2].decode())
            self.end = self.sock.makefile("rb", buffering=0)
        self.id = b"harness%d" % os.getpid()
        self.messages = []
        self.request(b"J" + fields[3] + b"\0")
        self.request(b"L" + b"answer/" + self.id + b"\0")

    def frame_write(self, data):
        frame = len(data).to_bytes(4, "little") + data
        if self.sock is not None:
            self.sock.sendall(frame)
        else:
            self.end.write(frame)

    def frame_read(self):
        head = self.whole(4)
        return self.whole(int.from_bytes(head, "little"))

    def whole(self, size):
        data = b""
        while len(data) < size:
            part = self.end.read(size - len(data))
            if not part:
                raise OSError("the window's interface shut")
            data += part
        return data

    def request(self, data):
        """`data` sent and its answer read: the answer's bytes after its type, an error where the window refused. A
        message can come before the answer, as the window answers a command before the interface answers its send:
        each one is kept for `command`."""
        self.frame_write(data)
        while True:
            answer = self.frame_read()
            if answer[:1] == b"R":
                raise OSError(answer[1:].decode(errors="replace"))
            if answer[:1] == b"A":
                return answer[1:]
            if answer[:1] == b"M":
                self.messages.append(answer)

    def command(self, menu, command, words):
        """The command run in the window as the command line runs it: (ran, its text)."""
        body = b"\0".join([self.id, menu.encode(), command.encode()] + [str(word).encode() for word in words]) + b"\0"
        self.request(b"S" + b"command\0" + b"B" + body)
        while True:
            message = self.messages.pop(0) if self.messages else self.frame_read()
            if message[:1] != b"M":
                continue
            channel, _, rest = message[1:].partition(b"\0")
            _, _, rest = rest.partition(b"\0")
            if channel == b"answer/" + self.id and rest[1:2] != b"2":
                return rest[1:2] == b"1", rest[2:].decode(errors="replace")


_JOINED = []
# the handle of a window that has no pipe of its own, as r2d. The command posts its moves to the window's queue
_POSTED = []
# the handle of the window that a move goes to where its pipe has no pointer command
_QUEUED = []


def window_piped(process_id):
    """1 where the window `process_id` names a pipe for the harness, else 0."""
    return os.path.exists(os.path.join(orior_home(), "windows", "%d.window" % process_id))


def window_joined(process_id):
    """The harness's pipe to the window `process_id`, joined once for the command that drives it."""
    if not _JOINED:
        _JOINED.append(WindowPipe(process_id))
    return _JOINED[0]


def pointer_said(words):
    """The window's pointer command run with `words` over the harness's one joined pipe: 0 where it ran, else 1. A
    window can have no pipe, or a pipe with no pointer command. A move to x, y then goes to the window's queue, as the
    system posts a mouse's move, and other words get 1."""
    if _POSTED:
        if len(words) != 2:
            return 1
        screen().pointer_moved(_POSTED[0], [(int(words[0]), int(words[1]))], 0.0)
        return 0
    ran, _ = _JOINED[0].command("help", "pointer", words)
    if not ran and _QUEUED and (len(words) == 2):
        screen().pointer_moved(_QUEUED[0], [(int(words[0]), int(words[1]))], 0.0)
        return 0
    return 0 if ran else 1


def cmd_raw(a):
    """The window's raw input through the interface's raw command. `on` reads the mouse's own motion, and `off` reads it
    no longer. `lock` holds the pointer in the window's middle, and `free` lets it go. `read` prints the motion added up
    since the last read, across then down. `nudge dx dy [count]` moves the system's mouse by dx, dy of its counts,
    count times, as the device sends them, on Windows."""
    import time

    found = window_of(a.id)
    if not found:
        return 1
    process_id = found[0]
    words = a.words
    if words[0] == "nudge":
        win = screen()

        dx, dy = int(words[1]), int(words[2])
        count = int(words[3]) if len(words) > 3 else 1
        for _ in range(count):
            win.mouse_nudged(dx, dy)
            time.sleep(0.01)
        print("window %d raw nudge %d %d, %d times" % (process_id, dx, dy, count))
        return 0
    window_joined(process_id)
    ran, text = _JOINED[0].command("help", "raw", words)
    print("window %d raw %s: %s" % (process_id, " ".join(words), (text or "done") if ran else "refused"))
    return 0 if ran else 1


def human_path(start, end, rng):
    """The places and the pauses of a person's move from `start` to `end`, each (x, y, seconds before it). The time
    the move takes rises with the log of its length, as Fitts' law gives it, and varies from move to move. The path
    is a curve bent to one side of the straight line.

    The speed rises and falls over it on the minimum-jerk curve.
    Each place shakes by a pixel or so, more while the hand is fast. A long move can pass its end and come back to
    it slowly. The last place is the end exactly."""
    import math

    (x0, y0), (x1, y1) = start, end
    dx, dy = x1 - x0, y1 - y0
    length = math.hypot(dx, dy)
    if length < 1.0:
        return [(x1, y1, 0.0)]
    seconds = (0.10 + 0.12 * math.log2(length / 12.0 + 1.0)) * rng.uniform(0.85, 1.2)
    steps = max(4, int(seconds / 0.012))
    across_x, across_y = -dy / length, dx / length
    bend = rng.uniform(-0.22, 0.22) * length
    along = rng.uniform(0.3, 0.7)
    bend_x, bend_y = x0 + dx * along + across_x * bend, y0 + dy * along + across_y * bend
    overshoot = (length > 120.0) and (rng.random() < 0.35)
    past = rng.uniform(4.0, 12.0) if overshoot else 0.0
    to_x, to_y = x1 + dx / length * past, y1 + dy / length * past
    places = []
    for step in range(1, steps + 1):
        share = step / steps
        eased = 10 * share ** 3 - 15 * share ** 4 + 6 * share ** 5
        x = (1 - eased) ** 2 * x0 + 2 * (1 - eased) * eased * bend_x + eased ** 2 * to_x
        y = (1 - eased) ** 2 * y0 + 2 * (1 - eased) * eased * bend_y + eased ** 2 * to_y
        speed = 16 * share ** 2 * (1 - share) ** 2
        shake = 0.4 + 1.4 * speed
        places.append((round(x + rng.gauss(0.0, shake)), round(y + rng.gauss(0.0, shake)),
                       seconds / steps * rng.uniform(0.7, 1.3)))
    if overshoot:
        back = rng.randint(4, 8)
        for step in range(1, back + 1):
            share = step / back
            places.append((round(to_x + (x1 - to_x) * share + rng.gauss(0.0, 0.4)),
                           round(to_y + (y1 - to_y) * share + rng.gauss(0.0, 0.4)), rng.uniform(0.015, 0.03)))
    places[-1] = (x1, y1, places[-1][2])
    return places


def human_moved(places, rng):
    """Each place sent to the window's own pointer after its pause, the time a send takes counted against the pause.
    The window reads the speed a hand moves at as near as the sends allow. The result is the place the move ends at."""
    import time

    for x, y, pause in places:
        sent_at = time.monotonic()
        pointer_said([x, y])
        time.sleep(max(0.0, pause - (time.monotonic() - sent_at)))
    return places[-1][0], places[-1][1]


def human_click(words, rng):
    """A press, a release or a click as a hand makes it. A click holds its button for 60 to 140 ms, and the pointer
    can drift a pixel while it is down."""
    import time

    if words[0] != "click":
        return pointer_said(words)
    button = words[1:2]
    code = pointer_said(["press", *button])
    time.sleep(rng.uniform(0.06, 0.14))
    place = pointer_place_read()
    if place and rng.random() < 0.3:
        pointer_said([place[0] + rng.choice((-1, 1)), place[1] + rng.choice((-1, 0, 1))])
    return code or pointer_said(["release", *button])


def cmd_pointer(a):
    """The window's own pointer driven through the interface's pointer command. The window draws the pointer and takes
    each input as the system's own, the system's cursor left where it is. The words go as the caller gives them. With
    --human a move and a drag go along a person's path, and a click holds as a hand does."""
    import random

    found = window_of(a.id)
    if not found:
        return 1
    process_id = found[0]
    window_joined(process_id)
    words = a.words + (["--speed", str(a.speed)] if a.speed is not None else [])
    numbers = [int(word) for word in words if word.lstrip("-").isdigit()]
    if not a.human:
        code = pointer_said(words)
        if (len(words) == 2) and (len(numbers) == 2):
            pointer_place_write(numbers[0], numbers[1])
        elif (words[0] == "drag") and (len(numbers) >= 2):
            pointer_place_write(numbers[-2], numbers[-1])
        print("window %d pointer %s: exit %d" % (process_id, " ".join(words), code))
        return code
    rng = random.Random(a.seed)
    start = pointer_place_read()
    if (len(words) == 2) and (len(numbers) == 2):
        end = human_moved(human_path(start or tuple(numbers), tuple(numbers), rng), rng)
        pointer_place_write(*end)
        code = 0
    elif (words[0] == "drag") and (len(numbers) >= 2) and (len(numbers) % 2 == 0):
        import time

        code = pointer_said(["press"])
        time.sleep(rng.uniform(0.05, 0.12))
        here = start or (numbers[0], numbers[1])
        for at in range(0, len(numbers), 2):
            here = human_moved(human_path(here, (numbers[at], numbers[at + 1]), rng), rng)
        time.sleep(rng.uniform(0.04, 0.10))
        code = code or pointer_said(["release"])
        pointer_place_write(*here)
    else:
        code = human_click(words, rng)
    print("window %d pointer %s by hand: exit %d" % (process_id, " ".join(words), code))
    return code


GUI_CHECKS = os.path.join(ROOT, "utils", "test", "src", "ui", "gui", "gui_test.sh")
# the program that writes the icon file of reddo
REDDO_ICON_CHECKS = os.path.join(ROOT, "utils", "test", "src", "includes", "reddo", "icon", "icon_test.sh")


def cmd_check(a):
    """The window's C checked without a display: every *_test.c under utils/test/src/ui/gui, or those named."""
    import harness_cli

    if a.docker or (a.on is not None):
        import harness_window_host

        return harness_window_host.checks_on_host(a)
    seen = []
    env = harness_cli.checks_env(a)
    if a.only:
        env["ORIOR_WINDOW_CHECKS"] = a.only
    code = harness_cli.streamed([harness_cli.bash(), GUI_CHECKS, *a.names], seen=seen, env=env)
    failed, failing, _ = harness_cli.checks_summed("window check", "".join(seen), code)
    return code or (1 if (failed or failing) else 0)


def cmd_icon(a):
    """The icon files of the programs. Each run builds the program that writes one, as it builds a check, and runs it. Each
    file goes beside the .rc that names it. A build on Windows compiles that .rc into its program. The file orior.ico is
    the icon of tab, from icon_file.c. The file reddo.ico is the icon of r2d and of reddo2d, from reddo_icon_file.c."""
    import harness_cli
    import shutil

    icons = (("orior.ico", ("ui", "gui", "src"), "gui_test", GUI_CHECKS, "icon_file"),
             ("reddo.ico", ("includes", "reddo", "icon"), "icon_test", REDDO_ICON_CHECKS, "reddo_icon_file"))
    written = [os.path.join(ROOT, "build", folder, name) for name, _, folder, _, _ in icons]
    for path in written:
        if os.path.exists(path):
            os.remove(path)
    for _, _, _, script, program in icons:
        code = harness_cli.streamed([harness_cli.bash(), script, program])
        if code:
            return code
    # The script prints the exit of the program and does not return it. An absent file is thus the failure
    absent = [os.path.basename(path) for path in written if not os.path.exists(path)]
    if absent:
        print("icon: not written: %s" % ", ".join(absent), flush=True)
        return 1
    for path, (name, folder, _, _, _) in zip(written, icons):
        retained = os.path.join(ROOT, *folder, name)
        shutil.copyfile(path, retained)
        print("icon: %s, %d bytes" % (os.path.relpath(retained, ROOT), os.path.getsize(retained)), flush=True)
    return 0


def orior_home():
    """orior's own folder, where it retains its state, as home.c finds it. That is ORIOR_HOME where set. Else it is
    orior in the user's APPDATA folder on Windows, and in $XDG_CONFIG_HOME or ~/.config elsewhere."""
    if os.environ.get("ORIOR_HOME"):
        return os.environ["ORIOR_HOME"]
    if os.name == "nt":
        return os.path.join(os.environ.get("APPDATA", os.path.expanduser("~")), "orior")
    return os.path.join(os.environ.get("XDG_CONFIG_HOME") or os.path.join(os.path.expanduser("~"), ".config"), "orior")


def cmd_session(a):
    """The tree's retained session in orior's state, written as the caller gives it. The tabs go in order with the one
    on display, under the key the window retains it by. The rest of the state stays as it is. Where the caller gives
    no tabs, the command reads the session and prints it. The window retains a session as text. The first line holds
    the tab on display, then each tab on a line of its own, each a path from the tree's top."""
    import json

    path = os.path.join(orior_home(), "state.json")
    key = "window.session." + os.path.normpath(ROOT)
    state = {}
    if os.path.exists(path):
        with open(path, encoding="utf-8") as retained:
            state = json.load(retained)
    if not a.tabs:
        print(state.get(key))
        return 0
    active = a.active or a.tabs[-1]
    state[key] = "".join(line + "\n" for line in [active] + list(a.tabs))
    with open(path, "w", encoding="utf-8") as retained:
        json.dump(state, retained, indent=2)
    print("retained %d tabs for %s, %s displayed, in %s" % (len(a.tabs), ROOT, active, path))
    return 0


def cmd_watch(a):
    win = screen()

    out_path = os.path.join(HARNESS_BUILD, "window_watch.out")
    err_path = os.path.join(HARNESS_BUILD, "window_watch.err")
    with open(out_path, "wb") as out, open(err_path, "wb") as err:
        process = window_started(out, err)
        try:
            code = process.wait(a.seconds)
            print("ended with %d within %d s" % (code, a.seconds))
        except subprocess.TimeoutExpired:
            print("still running after %d s, process %d" % (a.seconds, process.pid))
            win.ended(process.pid)
            pid_written(0)
    for label, path, count in (("out", out_path, 15), ("err", err_path, 25)):
        print("--- " + label)
        with open(path, encoding="utf-8", errors="replace") as retained:
            print("".join(retained.readlines()[-count:]), end="")
    return 0


def window_of(process_id, title=""):
    """(id, handle, rect) of the window of a process, the one window.pid names where the caller names none. With a
    title, the process's window of that title, as Preferences."""
    win = screen()

    process_id = process_id or pid_read()
    if not process_id or not win.alive(process_id):
        print("no process %d" % process_id)
        return None
    if title:
        handle, _ = win.titled_window(process_id, title)
    else:
        handle, _ = win.main_window(process_id)
    if not handle:
        print("the process %d has no window%s" % (process_id, (" titled " + title) if title else ""))
        return None
    return process_id, handle, win.window_rect(handle)


def rows_halved(rows):
    """The RGB rows at half their width and half their height. Each pixel is the mean of the four that it replaces."""
    halved = []
    for top in range(0, len(rows) - 1, 2):
        upper, lower = rows[top], rows[top + 1]
        pixels = len(upper) // 6
        row = bytearray(pixels * 3)
        for channel in range(3):
            row[channel::3] = bytes((a + b + c + d + 2) >> 2 for a, b, c, d in
                                    zip(upper[channel::6][:pixels], upper[3 + channel::6][:pixels],
                                        lower[channel::6][:pixels], lower[3 + channel::6][:pixels]))
        halved.append(bytes(row))
    return halved


def shot_path(name):
    """The path under build/harness of the picture `name`, with .png added where the name has none."""
    return os.path.join(HARNESS_BUILD, name if name.endswith(".png") else name + ".png")


def shot_written(handle, rect, width, height, path, crop=None, half=False):
    """The window's own pixels from its top-left, width by height, written to `path`. A width or a height of 0 takes
    the whole window. `crop` is x, y, width and height of the part that the picture keeps. With `half`, the picture
    is at half its size. A window over it on the screen hides none of the pixels. The result is the size written."""
    win = screen()

    width = width or rect[2] - rect[0]
    height = height or rect[3] - rect[1]
    rows = win.screen_pixels(rect[0], rect[1], width, height, handle)
    if crop:
        left, top, part_width, part_height = crop
        rows = [row[left * 3 : (left + part_width) * 3] for row in rows[top : top + part_height]]
    if half:
        rows = rows_halved(rows)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    win.png_written(path, rows)
    return len(rows[0]) // 3 if rows else 0, len(rows)


def cmd_shot(a):
    win = screen()

    found = window_of(a.id)
    if not found:
        return 1
    process_id, handle, rect = found
    if a.title:
        # another window of the process, as Preferences, pictured whole from its top-left
        handle, _ = win.titled_window(process_id, a.title)
        if not handle:
            print("window %d has no window titled %s" % (process_id, a.title))
            return 1
        rect = win.window_rect(handle)
        a.width = rect[2] - rect[0]
        a.height = rect[3] - rect[1]
    path = shot_path(a.to)
    width, height = shot_written(handle, rect, a.width, a.height, path, a.crop, a.half)
    print("window %d at %d,%d to %d,%d, shot %d x %d: %s" % (process_id, *rect, width, height, path))
    return 0


def frames_window_started():
    """The suite's build of the window started on a copy of the fixture tree, with a home of its own under
    build/harness/frames_run. It goes on the harness's display, for frames from its first moment. Returns the process."""
    import shutil

    win = screen()
    import harness_window_test as suite

    run = os.path.join(HARNESS_BUILD, "frames_run")
    shutil.rmtree(run, ignore_errors=True)
    tree = os.path.join(run, "tree")
    suite.copy_tree(os.path.join(suite.SUITE, "fixtures", "tree"), tree)
    os.makedirs(os.path.join(run, "home"), exist_ok=True)
    env = dict(os.environ)
    env.update({"ORIOR_HOME": os.path.join(run, "home"), "ORIOR_ROOT": tree, "ORIOR_NO_REPORTS": "1"})
    program = suite.window_program(gui_name())
    process = subprocess.Popen([program], cwd=tree, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    until = time.monotonic() + 60
    while time.monotonic() < until and not win.main_window(process.pid)[0]:
        time.sleep(0.05)
    window_placed(process.pid, DISPLAY)
    return process


def cmd_zoom(a):
    win = screen()

    found = window_of(a.id)
    if not found:
        return 1
    _, handle, rect = found
    path = os.path.join(HARNESS_BUILD, "window_zoom.png")
    # The window's own pixels whole, cut to the part asked for. A window over it hides none of them
    whole = win.screen_pixels(rect[0], rect[1], rect[2] - rect[0], rect[3] - rect[1], handle)
    rows = [row[a.x * 3 : (a.x + a.width) * 3] for row in whole[a.y : a.y + a.height]]
    win.png_written(path, win.rows_scaled(rows, a.scale))
    print("zoomed %d,%d %d x %d by %d: %s" % (a.x, a.y, a.width, a.height, a.scale, path))
    return 0


def cmd_dump(a):
    """The newest crash dump under build/harness/dumps, or the one --path names, read under cdb with the suite build's
    symbols. The faulting stack with its lines goes to build/harness/window_dump.txt and the screen. On Linux the dump
    is a core file, read under gdb."""
    if os.name != "nt":
        return dump_read_posix(a)
    folder = os.path.join(HARNESS_BUILD, "dumps")
    dumps = sorted((os.path.join(folder, name) for name in os.listdir(folder) if name.endswith(".dmp")), key=os.path.getmtime) if os.path.isdir(folder) else []
    path = a.path or (dumps[-1] if dumps else "")
    if not path:
        print("no dump under %s: turn on Windows Error Reporting's LocalDumps for %s.exe into it" % (folder, gui_name()))
        return 1
    debugger = toolchain_where.where("cdb")
    if debugger is None:
        return 1
    log = os.path.join(HARNESS_BUILD, "window_dump.txt")
    with open(log, "wb") as out:
        subprocess.run([debugger, "-z", path, "-y", os.path.dirname(program()), "-c", ".lines; .ecxr; kc 40; ~*kc 12; q"], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT)
    with open(log, "r", encoding="utf-8", errors="replace") as read:
        text = read.read()
    print("%s read under cdb: %s" % (path, log))
    print(text[text.find("ExceptionAddress") - 200 if "ExceptionAddress" in text else 0 :][:6000])
    return 0


def cmd_debug(a):
    if os.name != "nt":
        return debug_posix(a)
    debugger = toolchain_where.where("cdb")
    if debugger is None:
        return 1
    log = os.path.join(HARNESS_BUILD, "window_debug.txt")
    release = os.path.dirname(program())
    windows_ended()
    with open(log, "wb") as out:
        process = subprocess.Popen([debugger, "-y", release, "-g", "-G", "-c", "g; .lines; kc 25; q", program()], cwd=ROOT, stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT)
        try:
            process.wait(a.seconds)
        except subprocess.TimeoutExpired:
            process.kill()
            windows_ended()
            print("no fault within %d s" % a.seconds)
    decisive = re.compile(r"Access violation|orior|Call Site|^[0-9a-f]{2} ")
    with open(log, encoding="utf-8", errors="replace") as retained:
        lines = [line.rstrip("\n") for line in retained if decisive.search(line)]
    print("\n".join(lines[:40]))
    return 0


def cmd_regions(a):
    """The window's own process's committed bytes by type: private, mapped and image. Then its largest committed
    allocations of each type, every region of one allocation summed. Where the process grows outside the cellblock
    and the Rust allocator, this tells private heaps from mapped files."""
    win = screen()

    found = window_of(a.id)
    if not found:
        return 1
    process_id = found[0]
    types = {win.MEM_PRIVATE: "private", win.MEM_MAPPED: "mapped", win.MEM_IMAGE: "image"}
    totals = {}
    allocations = {}
    for _, allocation, size, state, type, _ in win.regions(process_id):
        if state != win.MEM_COMMIT:
            continue
        name = types.get(type, "other")
        totals[name] = totals.get(name, 0) + size
        allocations[(name, allocation)] = allocations.get((name, allocation), 0) + size
    print("process %d committed: %s" % (process_id, ", ".join("%s %d MB" % (name, bytes_ >> 20) for name, bytes_ in sorted(totals.items()))))
    largest = sorted(allocations.items(), key=lambda one: -one[1])[: a.count]
    # a mapped allocation named by the file behind it; one the paging file backs has no name
    files = win.mapped_names(process_id, [allocation for (name, allocation), _ in largest if name == "mapped"])
    for (name, allocation), size in largest:
        print("  %-8s %18s %6d MB  %s" % (name, "0x%x" % allocation, size >> 20, files.get(allocation, "")))
    return 0


# the record in llvm-pdbutil's listing of the globals: its section, counted from 1, and its byte in the section
POOL_RECORD = re.compile(r"`platform_site_platform_pool_ctx`\s+type = [^,]*, addr = (\d+):(\d+)")
# a section's header there: its number and the address that it takes in the image, in hexadecimal
SECTION_HEADER = re.compile(r"SECTION HEADER #(\d+)\s+\S+ name\s+[0-9A-F]+ virtual size\s+([0-9A-F]+) virtual address")
# gdb's x/2gx of the record: its address, then the cellblock's base and its size
POOL_RECORD_GDB = re.compile(r"^0x[0-9a-f]+.*?:\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s*$", re.M)
REGION_WORD = re.compile(r"-DMMGR_CARCER_(REGIONS|REGION_BYTES|LARGE_REGION_BYTES)=(\d+)u")


def pool_record(process_id):
    """(base, size) of the window's cellblock, read off its record while the process runs on. The debugger reads it on
    Linux. On Windows the symbols of the program give its address. Returns None where nothing reads the record."""
    if os.name != "nt":
        debugger = toolchain_where.where("gdb")
        if debugger is None:
            return None
        # the link renames the record, a static of platform_pool.c. Thus gdb names it through its source file
        words = [debugger, "-p", str(process_id), "-batch", "-ex",
                 "x/2gx &'platform_pool.c'::platform_site_platform_pool_ctx"]
        answered = subprocess.run(words, cwd=ROOT, stdin=subprocess.DEVNULL, capture_output=True, text=True)
        found = POOL_RECORD_GDB.search(answered.stdout)
        return (int(found.group(1), 16), int(found.group(2), 16)) if found else None
    reader = toolchain_where.where("llvm", "llvm-pdbutil")
    if reader is None:
        return None
    symbols = os.path.splitext(program())[0] + ".pdb"
    answered = subprocess.run([reader, "dump", "-globals", "-section-headers", symbols], cwd=ROOT,
                              stdin=subprocess.DEVNULL, capture_output=True, text=True)
    found = POOL_RECORD.search(answered.stdout)
    sections = {int(number): int(address, 16) for number, address in SECTION_HEADER.findall(answered.stdout)}
    if not found or int(found.group(1)) not in sections:
        return None
    win = screen()
    images = {allocation for _, allocation, _, _, type, _ in win.regions(process_id) if type == win.MEM_IMAGE}
    name = "\\" + os.path.basename(program()).lower()
    loaded = [at for at, path in win.mapped_names(process_id, images).items() if path.lower().endswith(name)]
    if not loaded:
        return None
    return win.words_read(process_id, loaded[0] + sections[int(found.group(1))] + int(found.group(2)), 2)


def region_knobs():
    """(regions, region bytes, large region bytes) as the window's build declares them."""
    with open(os.path.join(ROOT, "ui", "cli", "build.sh"), encoding="utf-8") as handle:
        knobs = {name: int(value) for name, value in REGION_WORD.findall(handle.read())}
    return knobs.get("REGIONS", 0), knobs.get("REGION_BYTES", 0), knobs.get("LARGE_REGION_BYTES", 0)


def cmd_pool(a):
    """The pages of the window's cellblock the process has resident, by area. The areas are the persistent tier and
    the gap under the regions, each thread's region and the large region. A region's resident pages are those its
    takes touched since the window started. The pages stay resident after the cells go back."""
    win = screen()

    found = window_of(a.id)
    if not found:
        return 1
    process_id = found[0]
    record = pool_record(process_id)
    if record is None:
        print("the cellblock's record could not be read")
        return 1
    base, size = record
    regions, region_bytes, large_bytes = region_knobs()
    pages = sorted(page for page in win.resident_pages(process_id) if base <= page < base + size)

    def resident(low, high):
        return sum(1 for page in pages if low <= page < high) * win.PAGE_BYTES

    area = regions * region_bytes + large_bytes
    rows = [("tiers and gap", base, base + size - area)]
    for region in range(regions):
        end = base + size - large_bytes - region * region_bytes
        rows.append(("region %d" % region, end - region_bytes, end))
    if large_bytes:
        rows.append(("large region", base + size - large_bytes, base + size))
    print("process %d cellblock %d MiB at 0x%x: resident %.1f MiB" % (process_id, size >> 20, base, len(pages) * win.PAGE_BYTES / MIB))
    for name, low, high in rows:
        print("  %-14s %7.1f MiB of %7.1f MiB" % (name, resident(low, high) / MIB, (high - low) / MIB))
    return 0


def cmd_memory(a):
    win = screen()

    types = {}
    wanted = program().lower()
    roots = [a.id] if a.id else [process_id for process_id, _, _ in win.processes() if win.image_path(process_id).lower() == wanted]
    if not roots:
        print("no window running")
        return 1
    every = win.processes()
    working_sum = private_sum = commit_sum = 0
    counted = 0
    for process_id in win.process_tree(roots[0]):
        said = win.memory(process_id)
        if said is None:
            continue
        private, working, commit = said
        name = types.get(process_id) or next((exe for other, _, exe in every if other == process_id), "?")
        print("%7d %-28s working %8.1f MiB  private %8.1f MiB  commit %8.1f MiB" % (process_id, name, working / MIB, private / MIB, commit / MIB))
        working_sum += working
        private_sum += private
        commit_sum += commit
        counted += 1
    print("sum working %.1f MiB, private %.1f MiB, commit %.1f MiB, %d processes" % (working_sum / MIB, private_sum / MIB, commit_sum / MIB, counted))
    return 0


def cmd_cpu(a):
    if os.name != "nt":
        return cpu_watch_posix(a)
    script = os.path.join(ROOT, "utils", "test", "window_cpu.ps1")
    log = os.path.join(ROOT, "build", "harness", "window_cpu.txt")
    words = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", script, "-Minutes", str(a.minutes),
             "-Step", str(a.step), "-Spike", str(a.spike), "-Log", log, "-Symbols", os.path.dirname(program())]
    process_id = a.id or pid_read()
    if process_id:
        words += ["-ProcessId", str(process_id)]
    return subprocess.call(words)


TELEMETRY = re.compile(r"^cells telemetry (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)\s*$")
OWNER_LINE = re.compile(r"^cells owner (\S+) (\d+) (\d+)\s*$")


def telemetry_read(offset):
    """MMgr's telemetry the window's main thread wrote to build/harness/window_errors.txt past `offset`. Returns the
    last telemetry line's fields or None, each owner's last (in use, peak), and the offset read to."""
    try:
        with open(WINDOW_ERRORS, "rb") as retained:
            retained.seek(offset)
            text = retained.read()
    except OSError:
        return None, {}, offset
    last = None
    owners = {}
    for line in text.decode("utf-8", errors="replace").splitlines():
        found = TELEMETRY.match(line)
        if found:
            last = tuple(int(field) for field in found.groups())
            continue
        named = OWNER_LINE.match(line)
        if named:
            owners[named.group(1)] = (int(named.group(2)), int(named.group(3)))
    return last, owners, offset + len(text)


def reserved_bytes(process_id):
    """The bytes of a process's address space reserved and not committed."""
    win = screen()

    return sum(size for _, _, size, state, _, _ in win.regions(process_id) if state == win.MEM_RESERVE)


def cmd_poll(a):
    """The released window polled each --step seconds for --minutes. Each step reads the system's processor share and
    the window's, its threads and handles, its working set, private working set, commit and reserve. Then MMgr's
    telemetry from its memory tick: the pool, the bytes in use, the two peaks, the turnstiles' queue and the lane
    passes. A row each step goes to build/harness/window_poll.tsv, and each owner whose in-use count moved."""
    win = screen()

    process_id = a.id or pid_read()
    if not process_id or not win.alive(process_id):
        print("no window running: harness.py window start")
        return 1
    telemetry_on()
    cores = os.cpu_count() or 1
    head = ["s", "system%", "window%", "threads", "handles", "working_MiB", "private_MiB", "commit_MiB", "reserve_MiB",
            "pool_MiB", "in_use_MiB", "persistent_peak_MiB", "temporary_peak_MiB", "queue", "lane_passes"]
    rows = []
    owners = {}
    offset = 0
    telemetry, moved, offset = telemetry_read(offset)
    owners.update(moved)
    system_before = win.system_times()
    window_before = win.processor_seconds(process_id) or 0.0
    started = time.monotonic()
    print("\t".join(head))
    while time.monotonic() - started < a.minutes * 60.0:
        time.sleep(a.step)
        if not win.alive(process_id):
            print("the window %d ended" % process_id)
            break
        system_now = win.system_times()
        window_now = win.processor_seconds(process_id) or window_before
        idle = system_now[0] - system_before[0]
        busy = (system_now[1] - system_before[1]) + (system_now[2] - system_before[2])
        system_share = 100.0 * (busy - idle) / busy if busy > 0.0 else 0.0
        window_share = 100.0 * (window_now - window_before) / (a.step * cores)
        system_before, window_before = system_now, window_now
        said = win.memory(process_id) or (0, 0, 0)
        found, moved, offset = telemetry_read(offset)
        telemetry = found or telemetry
        owners.update(moved)
        mmgr = telemetry or (0, 0, 0, 0, 0, 0)
        row = ["%.0f" % (time.monotonic() - started), "%.1f" % system_share, "%.2f" % window_share,
               str(win.thread_count(process_id)), str(win.handle_count(process_id) or 0),
               "%.1f" % (said[1] / MIB), "%.1f" % (said[0] / MIB), "%.1f" % (said[2] / MIB),
               "%.1f" % (reserved_bytes(process_id) / MIB),
               "%.1f" % (mmgr[0] / MIB), "%.2f" % (mmgr[1] / MIB), "%.2f" % (mmgr[2] / MIB), "%.2f" % (mmgr[3] / MIB),
               str(mmgr[4]), str(mmgr[5])]
        rows.append(row)
        print("\t".join(row))
    out = os.path.join(HARNESS_BUILD, "window_poll.tsv")
    with open(out, "w", encoding="utf-8", newline="\n") as retained:
        retained.write("\t".join(head) + "\n")
        retained.writelines("\t".join(row) + "\n" for row in rows)
        retained.write("\nowner\tin_use_bytes\tpeak_bytes\n")
        retained.writelines("%s\t%d\t%d\n" % (name, used, peak) for name, (used, peak) in sorted(owners.items(), key=lambda one: -one[1][1]))
    if telemetry is None:
        print("no MMgr telemetry line in %s" % WINDOW_ERRORS)
    print("owners by peak:")
    for name, (used, peak) in sorted(owners.items(), key=lambda one: -one[1][1])[: a.owners]:
        print("  %-32s in use %10d  peak %10d" % (name, used, peak))
    print("written to %s" % out)
    return 0


WIGGLE_TYPES = ("activate", "almost", "near", "pass", "leave")
WIGGLE_EDGES = ("top", "left", "bottom", "controls")


def wiggle_path(start, end, steps, wobble, chance):
    """The points from `start` to `end` in `steps`, as a hand moves a mouse. Each point goes aside by up to `wobble`
    pixels across the way, and eases in and out along it."""
    (x0, y0), (x1, y1) = start, end
    length = max(1.0, ((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5)
    across = (-(y1 - y0) / length, (x1 - x0) / length)
    points = []
    drift = 0.0
    for step in range(1, steps + 1):
        share = step / steps
        eased = share * share * (3.0 - 2.0 * share)
        drift = 0.7 * drift + chance.uniform(-wobble, wobble)
        fade = 1.0 - share
        points.append((x0 + (x1 - x0) * eased + across[0] * drift * fade, y0 + (y1 - y0) * eased + across[1] * drift * fade))
    return points


def wiggle_target(edge, round_type, rect, chance):
    """The screen point a round of `round_type` goes for at `edge` of the window `rect`, and the point it starts from."""
    left, top, right, bottom = rect
    width, height = right - left, bottom - top
    short = {"activate": chance.randint(0, 3), "almost": chance.randint(0, 3), "near": chance.randint(10, 40),
             "pass": chance.randint(0, 2), "leave": -chance.randint(10, 40)}[round_type]
    inside = (left + width * chance.uniform(0.3, 0.7), top + height * chance.uniform(0.35, 0.65))
    if edge == "top":
        return (left + width * chance.uniform(0.2, 0.8), top + short), inside
    if edge == "bottom":
        return (left + width * chance.uniform(0.2, 0.8), bottom - 1 - short), inside
    if edge == "left":
        return (left + short, top + height * chance.uniform(0.2, 0.8)), inside
    return (right - 1 - chance.randint(20, 120), top + short), inside


def cmd_wiggle(a):
    """The system's own cursor moved over the window for --rounds rounds, seeded by --seed. Each round goes at an edge
    with a wobble and does one of five things. It rests there long enough to bring its part in, or rests just under the
    delay. Else it stops short, passes through fast, or leaves the window and comes back. Every round goes to
    build/harness/wiggle.tsv with its times, beside the frames' lines in window_errors.txt."""
    import random

    win = screen()

    process_id = a.id or pid_read()
    if not process_id or not win.alive(process_id):
        print("no window running: harness.py window start")
        return 1
    handle, _ = win.main_window(process_id)
    rect = win.window_rect(handle)
    chance = random.Random(a.seed)
    out = os.path.join(HARNESS_BUILD, "wiggle.tsv")
    started = time.monotonic()
    with open(out, "w", encoding="utf-8", newline="\n") as log:
        log.write("round\tedge\ttype\tx\ty\trest_ms\tstart_s\talive\n")
        for round_at in range(a.rounds):
            edge = chance.choice(WIGGLE_EDGES)
            round_type = chance.choice(WIGGLE_TYPES)
            (x, y), inside = wiggle_target(edge, round_type, rect, chance)
            rest_ms = {"activate": chance.randint(350, 900), "almost": chance.randint(150, 290),
                       "near": chance.randint(200, 900), "pass": 0, "leave": chance.randint(50, 400)}[round_type]
            at_s = time.monotonic() - started
            steps = chance.randint(6, 14) if round_type == "pass" else chance.randint(20, 45)
            pause = 0.004 if round_type == "pass" else chance.uniform(0.008, 0.016)
            for point in wiggle_path(inside, (x, y), steps, chance.uniform(2.0, 14.0), chance):
                win.cursor_set(*point)
                time.sleep(pause)
            if round_type == "pass":
                # through the edge and on out of the band, its speed kept
                for point in wiggle_path((x, y), inside, steps, 4.0, chance):
                    win.cursor_set(*point)
                    time.sleep(pause)
            elif round_type == "leave":
                time.sleep(rest_ms / 1000.0)
                back = wiggle_target(edge, "activate", rect, chance)[0]
                for point in wiggle_path((x, y), back, chance.randint(5, 10), 3.0, chance):
                    win.cursor_set(*point)
                    time.sleep(0.01)
                time.sleep(chance.uniform(0.3, 0.8))
            else:
                # a hand at rest still trembles a pixel or so
                rested = 0.0
                while rested < rest_ms / 1000.0:
                    win.cursor_set(x + chance.randint(-1, 1), y + chance.randint(-1, 1))
                    time.sleep(0.03)
                    rested += 0.03
            for point in wiggle_path((x, y), inside, chance.randint(15, 30), chance.uniform(2.0, 10.0), chance):
                win.cursor_set(*point)
                time.sleep(chance.uniform(0.008, 0.016))
            time.sleep(chance.uniform(0.05, 0.6))
            alive = win.alive(process_id)
            log.write("%d\t%s\t%s\t%d\t%d\t%d\t%.3f\t%d\n" % (round_at, edge, round_type, x, y, rest_ms, at_s, alive))
            if not alive:
                print("the window ended in round %d: %s %s" % (round_at, edge, round_type))
                return 1
    print("%d rounds over %.1f s, the window alive, written to %s" % (a.rounds, time.monotonic() - started, out))
    return 0


def cmd_gpu(a):
    """The released window's process tree over --seconds: the processor time its processes used. Each second, the
    share of the GPU's 3D engine they kept busy, as typeperf reads the GPU Engine counters. Then their mean and their
    max, to build/harness/window_gpu.txt. On Linux the GPU's driver counts its 3D engine's time for each process
    (gpu_engine_seconds)."""
    if os.name != "nt":
        return gpu_posix(a)
    import csv
    win = screen()

    process_id = a.id or pid_read()
    if not process_id or not win.alive(process_id):
        print("no window running: harness.py window start")
        return 1
    tree = win.process_tree(process_id)
    before = {one: win.processor_seconds(one) or 0.0 for one in tree}
    sampled = os.path.join(HARNESS_BUILD, "window_gpu.csv")
    subprocess.run(["typeperf", r"\GPU Engine(*)\Utilization Percentage", "-si", "1", "-sc", str(a.seconds), "-f", "CSV", "-o", sampled, "-y"],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    each = {one: (win.processor_seconds(one) or 0.0) - before.get(one, 0.0) for one in win.process_tree(process_id)}
    used = sum(each.values())
    names = {one: exe for one, _, exe in win.processes()}
    named = re.compile(r"pid_(\d+)_.*engtype_3D\)")
    with open(sampled, encoding="utf-8", errors="replace", newline="") as retained:
        rows = list(csv.reader(retained))
    columns = [at for at, head in enumerate(rows[0]) if (found := named.search(head)) and int(found.group(1)) in tree] if rows else []
    seconds = []
    for row in rows[1:]:
        values = [row[at].strip() for at in columns if at < len(row)]
        if values and all(value for value in values):
            seconds.append(sum(float(value) for value in values))
    if not seconds:
        print("no GPU Engine sample named the window's processes")
        return 1
    lines = ["window %d, %d processes, %d s" % (process_id, len(tree), len(seconds)),
             "3D engine busy: mean %.2f%%, max %.2f%%" % (sum(seconds) / len(seconds), max(seconds)),
             "processor: %.2f s over %d s, %.1f%% of one core" % (used, a.seconds, 100.0 * used / a.seconds)]
    lines += ["  %7d %-28s %7.2f s" % (one, names.get(one, "?"), spent) for one, spent in sorted(each.items(), key=lambda retained: -retained[1]) if spent > 0.0]
    with open(os.path.join(HARNESS_BUILD, "window_gpu.txt"), "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    return 0


def core_files():
    """The core files of the window, newest last. They are those under build/harness/dumps, and those that a fault
    left at the tree's top, where the window starts. The kernel's core_pattern of `core` writes core.<pid> in the working folder."""
    folders = [os.path.join(HARNESS_BUILD, "dumps"), ROOT]
    found = []
    for folder in folders:
        if os.path.isdir(folder):
            found += [os.path.join(folder, name) for name in os.listdir(folder) if name == "core" or name.startswith("core.")]
    return sorted(found, key=os.path.getmtime)


def dump_read_posix(a):
    """harness.py window dump on Linux: the newest core file, or the one --path names, read under gdb against the
    window's program. The faulting stack and each thread's go to build/harness/window_dump.txt and the screen."""
    cores = core_files()
    path = a.path or (cores[-1] if cores else "")
    if not path:
        print("no core file under %s or at %s: a window that harness.py window start starts may dump its core there"
              % (os.path.join(HARNESS_BUILD, "dumps"), ROOT))
        return 1
    debugger = toolchain_where.where("gdb")
    if debugger is None:
        return 1
    log = os.path.join(HARNESS_BUILD, "window_dump.txt")
    with open(log, "wb") as out:
        subprocess.run([debugger, "-batch", "-ex", "bt 40", "-ex", "thread apply all bt 12", program(), path], cwd=ROOT,
                       stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT)
    with open(log, "r", encoding="utf-8", errors="replace") as read:
        text = read.read()
    print("%s read under gdb: %s" % (path, log))
    print(text[text.find("Program terminated") if "Program terminated" in text else 0 :][:6000])
    return 0


def debug_posix(a):
    """harness.py window debug on Linux: the window run under gdb, the stack where it faults written. The call ends a
    window that runs --seconds with no fault."""
    debugger = toolchain_where.where("gdb")
    if debugger is None:
        return 1
    log = os.path.join(HARNESS_BUILD, "window_debug.txt")
    windows_ended()
    with open(log, "wb") as out:
        process = subprocess.Popen([debugger, "-batch", "-ex", "run", "-ex", "bt 25", "--args", program()], cwd=ROOT,
                                   stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            process.wait(a.seconds)
        except subprocess.TimeoutExpired:
            # gdb and the window it runs share the session that the start made, and the end reaches both
            os.killpg(process.pid, 9)
            process.wait()
            windows_ended()
            print("no fault within %d s" % a.seconds)
    decisive = re.compile(r"received signal|^#\d+ |orior")
    with open(log, encoding="utf-8", errors="replace") as retained:
        lines = [line.rstrip("\n") for line in retained if decisive.search(line)]
    print("\n".join(lines[:40]))
    return 0


def cpu_watch_posix(a):
    """harness.py window cpu on Linux, as window_cpu.ps1 does it on Windows. Each --step seconds over --minutes, the
    milliseconds that the window used and its four busiest threads go to build/harness/window_cpu.txt. On a step at
    --spike milliseconds or more, gdb writes the busiest thread's stack too, and the thread runs on."""
    import time

    win = screen()
    log = os.path.join(HARNESS_BUILD, "window_cpu.txt")
    os.makedirs(HARNESS_BUILD, exist_ok=True)
    process_id = a.id or pid_read()
    if not process_id or not win.alive(process_id):
        with open(log, "w", encoding="utf-8", newline="\n") as out:
            out.write("no window running\n")
        print("no window running")
        return 1
    debugger = toolchain_where.where("gdb", quiet=True)
    lines = ["watch began %s pid %d" % (time.strftime("%Y-%m-%dT%H:%M:%S"), process_id)]
    before = {tid: spent for tid, (_, spent) in win.thread_seconds(process_id).items()}
    whole = win.processor_seconds(process_id) or 0.0
    until = time.time() + a.minutes * 60
    while time.time() < until:
        time.sleep(a.step)
        if not win.alive(process_id):
            lines.append("window ended")
            break
        now = win.processor_seconds(process_id) or whole
        used = int((now - whole) * 1000)
        whole = now
        hot = []
        for tid, (_, spent) in win.thread_seconds(process_id).items():
            delta = int((spent - before.get(tid, 0.0)) * 1000)
            before[tid] = spent
            if delta > 0:
                hot.append((delta, tid))
        hot.sort(reverse=True)
        line = "%s used_ms=%d " % (time.strftime("%H:%M:%S"), used) + "".join("t%d=%dms " % (tid, ms) for ms, tid in hot[:4])
        lines.append(line)
        print(line, flush=True)
        if used >= a.spike and hot and debugger:
            # gdb stops every thread until it detaches at its batch's end, and each thread runs on after
            read = subprocess.run([debugger, "-p", str(process_id), "-batch", "-ex", "thread apply all bt 40"], cwd=ROOT,
                                  stdin=subprocess.DEVNULL, capture_output=True, text=True, errors="replace").stdout
            block = re.search(r"^Thread \d+ \([^\n]*?LWP %d\b.*?(?=^Thread |\Z)" % hot[0][1], read, re.M | re.S)
            lines.append("  stack of %d :" % hot[0][1])
            lines += ["    " + one.strip() for one in (block.group(0).splitlines() if block else [])][:40]
    with open(log, "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")
    return 0


def gpu_posix(a):
    """harness.py window gpu on Linux. Over --seconds, the window's process tree's processor time. Each second, the
    share of the GPU's 3D engine that its processes kept busy, as the driver counts it (gpu_engine_seconds). Then
    their mean and their max, to build/harness/window_gpu.txt."""
    import time

    win = screen()
    process_id = a.id or pid_read()
    if not process_id or not win.alive(process_id):
        print("no window running: harness.py window start")
        return 1
    tree = win.process_tree(process_id)
    before = {one: win.processor_seconds(one) or 0.0 for one in tree}

    def engine():
        return sum(win.gpu_engine_seconds(one) or 0.0 for one in win.process_tree(process_id))

    seconds = []
    was = engine()
    for _ in range(a.seconds):
        time.sleep(1.0)
        now = engine()
        seconds.append(100.0 * (now - was))
        was = now
    each = {one: (win.processor_seconds(one) or 0.0) - before.get(one, 0.0) for one in win.process_tree(process_id)}
    used = sum(each.values())
    names = {one: exe for one, _, exe in win.processes()}
    lines = ["window %d, %d processes, %d s" % (process_id, len(tree), len(seconds)),
             "3D engine busy: mean %.2f%%, max %.2f%%" % (sum(seconds) / len(seconds), max(seconds)),
             "processor: %.2f s over %d s, %.1f%% of one core" % (used, a.seconds, 100.0 * used / a.seconds)]
    lines += ["  %7d %-28s %7.2f s" % (one, names.get(one, "?"), spent) for one, spent in sorted(each.items(), key=lambda kept: -kept[1]) if spent > 0.0]
    with open(os.path.join(HARNESS_BUILD, "window_gpu.txt"), "w", encoding="utf-8", newline="\n") as out:
        out.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    return 0


def cmd_in_job(a):
    win = screen()

    asked, inside = win.in_job(a.id)
    print("process %d asked %s in a job %s" % (a.id, asked, inside))
    return 0


PALETTE_HEADER = os.path.join(ROOT, "deps", "window", "includes", "window", "palette.h")
PALETTE_SOURCE = os.path.join(ROOT, "deps", "window", "includes", "window", "palette.c")
PLUGINS = os.path.join(ROOT, "ui", "plugins")


def srgb_channel(value):
    value /= 255.0
    return value / 12.92 if value <= 0.04045 else ((value + 0.055) / 1.055) ** 2.4


def lightness(r, g, b):
    """CIE lightness, 0 to 100, of an sRGB color."""
    y = 0.2126 * srgb_channel(r) + 0.7152 * srgb_channel(g) + 0.0722 * srgb_channel(b)
    return 116.0 * (y ** (1.0 / 3.0)) - 16.0 if y > 0.008856 else 903.3 * y


def color_parsed(text):
    hexed = re.match(r"#([0-9a-fA-F]{6})\b", text)
    if hexed:
        value = hexed.group(1)
        return tuple(int(value[at : at + 2], 16) for at in (0, 2, 4))
    rgbed = re.match(r"rgba?\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)", text)
    if rgbed:
        return tuple(int(part) for part in rgbed.groups())
    return None


def palette_fields():
    """The palette's fields in order from palette.h, each (name, count), an array its count and a color 1."""
    with open(PALETTE_HEADER, encoding="utf-8") as retained:
        header = retained.read()
    end = header.index("} Palette;")
    struct = header[header.rindex("typedef struct", 0, end) : end]
    sizes = {"WINDOW_MARKS": 8, "TERMINAL_COLORS": 16}
    fields = []
    for name, count in re.findall(r"Color (\w+)(?:\[(\w+)\])?;", struct):
        fields.append((name, int(sizes.get(count, count)) if count else 1))
    return fields


def palette_colors():
    """The dark palette's colors from palette.c in the fields' order: {field or field[at]: (r, g, b, alpha)}. The
    alpha is 255 where the color is opaque."""
    with open(PALETTE_SOURCE, encoding="utf-8") as retained:
        source = retained.read()
    dark = source[source.index("s_dark = {") : source.index("};", source.index("s_dark = {"))]
    values = []
    for words in re.findall(r"RGBA?\(([^)]*)\)", dark):
        parts = [int(part.strip().rstrip("u"), 0) for part in words.split(",")]
        values.append(tuple(parts) + ((255,) if len(parts) == 3 else ()))
    colors = {}
    at = 0
    for name, count in palette_fields():
        for index in range(count):
            if at < len(values):
                colors[name if count == 1 else "%s[%d]" % (name, index)] = values[at]
            at += 1
    return colors


def glare_lightness(ground):
    """The CIE lightness of the glare cap of the dark scheme: the luminance with a contrast of PALETTE_GLARE, from
    palette.c, with `ground`. The dark helix puts no token past it."""
    with open(PALETTE_SOURCE, encoding="utf-8") as retained:
        ratio = float(re.search(r"#define PALETTE_GLARE ([0-9.]+)f", retained.read()).group(1))
    y = ratio * (0.2126 * srgb_channel(ground[0]) + 0.7152 * srgb_channel(ground[1]) + 0.0722 * srgb_channel(ground[2])
                 + 0.05) - 0.05
    return 116.0 * (y ** (1.0 / 3.0)) - 16.0 if y > 0.008856 else 903.3 * y


def palette_names():
    """Each palette field's name as Colors shows it, from the named table of palette.c: {field or field[at]: name}."""
    with open(PALETTE_SOURCE, encoding="utf-8") as retained:
        source = retained.read()
    names = {}
    for name, field in re.findall(r'PALETTE_NAMED\("([^"]+)", (\w+)\)', source):
        names[field] = name
    for name, field, at in re.findall(r'PALETTE_NAMED_AT\("([^"]+)", (\w+), (\d+)ULL\)', source):
        names["%s[%s]" % (field, at)] = name
    return names


def plugin_tokens():
    """Every grammar plugin's token colors: [(plugin, token, (r, g, b, alpha))]."""
    import json

    tokens = []
    for folder in sorted(os.listdir(PLUGINS)):
        path = os.path.join(PLUGINS, folder, "plugin.json")
        if not os.path.isfile(path):
            continue
        with open(path, encoding="utf-8") as retained:
            try:
                plugin = json.load(retained)
            except ValueError:
                continue
        for token, value in (plugin.get("palette") or {}).items():
            hexed = re.match(r"#([0-9a-fA-F]{6})([0-9a-fA-F]{2})?$", value)
            if hexed:
                color = tuple(int(hexed.group(1)[at : at + 2], 16) for at in (0, 2, 4))
                tokens.append((folder, token, color + (int(hexed.group(2), 16) if hexed.group(2) else 255,)))
    return tokens


def cmd_luminance(a):
    """The window's colors on the luminance ladder. Every color of the dark palette and every token of the grammar
    plugins' palettes goes in, ranked by CIE lightness from --floor down. Each carries the field and the name Colors
    shows. The two rungs the ladder holds the chrome under come first, the operators' and the editor text's.

    The operators' rung is the glare cap where the plugins' operators are past it, as the dark helix puts them there. A
    color of the chrome at or above the operators' rung, or above the text's, goes in the list as off the ladder. The
    editor text above the operators' rung is off the ladder too."""
    colors = palette_colors()
    names = palette_names()
    text_light = lightness(*colors["editor_text"][:3])
    operators = [token for token in plugin_tokens() if token[1] == "operator"]
    operator_light = min(max((lightness(*token[2][:3]) for token in operators), default=100.0),
                         glare_lightness(colors["background_fill"]))
    print("rungs: operators %.1f, editor text %.1f" % (operator_light, text_light))
    # a translucent color shows over the chrome's surface: its lightness is the composite's
    surface = colors["surface"][:3]

    def seen(color):
        share = color[3] / 255.0
        return tuple(int(round(color[at] * share + surface[at] * (1.0 - share))) for at in range(3))

    ranked = [(lightness(*seen(color)), field, names.get(field, ""), color) for field, color in colors.items()]
    off = []
    if round(text_light) >= round(operator_light):
        off.append("editor_text")
        print("editor text %.1f off the ladder: at or above the operators' rung %.1f" % (text_light, operator_light))
    for light, field, name, color in sorted(ranked, key=lambda one: -one[0]):
        if light < a.floor:
            break
        alpha = "" if color[3] == 255 else " alpha %d, #%02x%02x%02x seen" % ((color[3],) + seen(color))
        chrome = not field.startswith(("editor_", "token", "terminal", "mark", "lattice")) and field not in ("caret", "match", "match_on", "bead_glint", "bead_caustic", "grain", "fuse_core")
        # the ladder's rungs are whole numbers: a color on the text's rung is on the ladder, one above it is off
        mark = ""
        if chrome and round(light) >= round(operator_light):
            mark = "  off the ladder: at the operators' rung"
        elif chrome and round(light) > round(text_light):
            mark = "  off the ladder: above the editor's text"
        if mark:
            off.append(field)
        print("%5.1f  %-22s %-30s #%02x%02x%02x%s%s" % (light, field, name, color[0], color[1], color[2], alpha, mark))
    print("tokens:")
    for plugin, token, color in sorted(plugin_tokens(), key=lambda one: -lightness(*one[2][:3])):
        light = lightness(*color[:3])
        if light < a.floor:
            break
        if a.plugins and plugin not in a.plugins:
            continue
        print("%5.1f  %-12s %-32s #%02x%02x%02x" % (light, plugin, token, color[0], color[1], color[2]))
    return 1 if off else 0


def register(sub):
    """The window group's commands added to harness.py's subparsers."""
    group = sub.add_parser("window", help="the released window started, ended, watched, pictured and measured (Windows)")
    window = group.add_subparsers(dest="command", required=True)

    p = window.add_parser("start", help="one window alone, placed on the display; or the process --id placed")
    p.add_argument("--display", default=DISPLAY, help="the display's device name")
    p.add_argument("--id", type=int, default=0, help="place this process's window, of any title, instead of starting one, and put it on top")
    p.add_argument("--telemetry", action="store_true", help="the window's telemetry lines written to build/harness/window_errors.txt from the start")
    p.set_defaults(fn=cmd_start)

    p = window.add_parser("ended", help="every window running from the release program ended")
    p.set_defaults(fn=cmd_ended)
    p = window.add_parser("keys", help="keys pressed in the window as the keyboard presses them, each named as the editor names a key")
    p.add_argument("names", nargs="+",
                   help="the keys in order: Right, Mod+Shift+Z, Alt+F4, Numpad7, 0x5B, or one character; window keymap lists them")
    p.add_argument("--repeats", type=int, default=0, help="the times the system repeats each key while it is held down, before it goes up")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--title", default="", help="another window of the process by its title, as Preferences")
    p.set_defaults(fn=cmd_keys)
    p = window.add_parser("ask", help="a question asked in the window's dialog, the button pressed printed once a person answers")
    p.add_argument("title", help="the dialog's title")
    p.add_argument("body", help="the dialog's text, its lines ended by a line end")
    p.add_argument("buttons", nargs="+", help="one to four button labels, the first the one Enter presses")
    p.add_argument("--error", action="store_true", help="the dialog tells of an error: its focus border is in the error color")
    p.set_defaults(fn=cmd_ask)
    p = window.add_parser("chars", help="text sent to the window as characters typed, any character, with no key pressed")
    p.add_argument("texts", nargs="+", help="the text, the words joined as given")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--title", default="", help="another window of the process by its title, as Preferences")
    p.set_defaults(fn=cmd_chars)
    p = window.add_parser("wheel", help="the wheel turned at a pixel of the window's client")
    p.add_argument("x", type=int)
    p.add_argument("y", type=int)
    p.add_argument("rows", type=int, help="the notches, toward the reader where positive")
    p.add_argument("--shots", type=int, default=0, help="the pictures of the window read one after the other right after the turn")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_wheel)
    p = window.add_parser("scroll", help="a drag or a wheel driven at a pace and the window's frame times over it")
    p.add_argument("x", type=int)
    p.add_argument("y", type=int)
    p.add_argument("--wheel", action="store_true", help="the wheel turned in place of a drag")
    p.add_argument("--across", action="store_true", help="the drag or the wheel runs across, not down")
    p.add_argument("--moves", type=int, default=120, help="the moves or the wheel's turns")
    p.add_argument("--step", type=int, default=4, help="the pixels a drag's move goes")
    p.add_argument("--units", type=int, default=40, help="the wheel's units a turn, 120 a notch")
    p.add_argument("--spacing", type=float, default=4.0, help="the milliseconds between moves or turns")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_scroll)
    p = window.add_parser("typing", help="characters typed at a pace and the window's frame times over them")
    p.add_argument("--text", default="abc def ", help="the characters typed in turn")
    p.add_argument("--count", type=int, default=200, help="the characters typed")
    p.add_argument("--spacing", type=float, default=60.0, help="the milliseconds between characters")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_typing)
    p = window.add_parser("mouse", help="a mouse's moves posted to the window at a mouse's rate, the cursor unmoved, and "
                                        "the processor and the frames over them")
    p.add_argument("--rate", type=int, default=1000, help="the moves a second while the hand moves, a mouse's reports")
    p.add_argument("--seconds", type=float, default=30.0, help="how long the hand moves and rests")
    p.add_argument("--seed", type=int, default=1, help="the seed of the hand's places and paths")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_mouse)
    p = window.add_parser("keymap", help="every key the keys command presses by name, with its virtual key")
    p.set_defaults(fn=cmd_keymap)
    p = window.add_parser("click", help="a press of the pointer posted to the window at a pixel of its client, dragged and released")
    p.add_argument("x", type=int)
    p.add_argument("y", type=int)
    p.add_argument("--to", type=int, nargs=2, metavar=("X", "Y"), help="where the press is dragged to before the release")
    p.add_argument("--via", type=int, nargs="+", metavar="XY", help="the places x y the drag goes through before --to, in order")
    p.add_argument("--count", type=int, default=1, help="how many presses in a row, two for a word, three for a line")
    p.add_argument("--button", choices=("left", "right", "middle"), default="left", help="the button pressed")
    p.add_argument("--hold", nargs="+", default=(), choices=("Shift", "Mod", "Ctrl", "Alt"), help="the modifiers held down through the click, as Shift for a click that extends a selection")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--title", default="", help="another window of the process by its title, as Preferences")
    p.set_defaults(fn=cmd_click)
    p = window.add_parser("move", help="the pointer moved to a pixel of the window's client with no button down")
    p.add_argument("x", type=int)
    p.add_argument("y", type=int)
    p.add_argument("--via", type=int, nargs="+", metavar="N", help="the places passed through on the way, x y pairs")
    p.add_argument("--pause", type=float, default=0.02, help="the seconds between one move and the next")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--title", default="", help="another window of the process by its title, as Preferences")
    p.add_argument("--human", action="store_true", help="along a person's path from the pointer's last place, at a "
                   "hand's speed with its shake and overshoot")
    p.add_argument("--seed", type=int, default=None, help="the seed of the --human path, the same path for the same seed")
    p.set_defaults(fn=cmd_move)
    p = window.add_parser("pointer", help="the window's own pointer driven: a press, a release, a click, a drag or the wheel")
    p.add_argument("words", nargs="+", help="press|release|click [left|middle|right], drag x y [x y ...], wheel up|down [n], "
                   "x y, off, or to tool|bar|menu|tab|control|grip|row|action <name>, the pointer carried to the "
                   "control's middle from wherever it is")
    p.add_argument("--speed", type=int, default=None, help="the pixels a second a `to` move goes at, 0 for at once, "
                   "the window's own glide speed where not given")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.add_argument("--human", action="store_true", help="a move and a drag along a person's path, at a hand's speed "
                   "with its shake and overshoot, and a click held as a hand holds it")
    p.add_argument("--seed", type=int, default=None, help="the seed of the --human path, the same path for the same seed")
    p.set_defaults(fn=cmd_pointer)
    p = window.add_parser("raw", help="the window's raw input: on, off, lock, free, read, or nudge dx dy [count]")
    p.add_argument("words", nargs="+", help="on|off|lock|free|read, or nudge dx dy [count]")
    p.add_argument("--id", type=int, default=0, help="the window's process, the started one where 0")
    p.set_defaults(fn=cmd_raw)
    p = window.add_parser("check", help="the window's C checked without a display, every check where none is named")
    p.add_argument("names", nargs="*", help="checks by name, raster or glyphs, each a *_test.c under utils/test/src/ui/gui")
    p.add_argument("--sanitize", choices=("address", "thread"), default="", help="the checks built and run under this sanitizer, a report failing its check")
    p.add_argument("--owners", action="store_true", help="each check's end prints MMgr's owner table, every owner's bytes now and its peak")
    p.add_argument("--only", default="", help="of window_test.c, the checks named here alone, separated by commas, as table or saves,closes")
    p.add_argument("--on", nargs="?", const="", default=None, metavar="HOST", help="the checks run on this Linux host over ssh, as user@host; alone, on the host the preference checks.host names (harness_window_host.py)")
    p.add_argument("--docker", action="store_true", help="the checks run in the harness's Linux image, the container orior-ui-linux (harness_window_host.py)")
    p.set_defaults(fn=cmd_check)
    p = window.add_parser("icon", help="the icon files of the programs on Windows: orior.ico for tab, and reddo.ico for r2d and reddo2d")
    p.set_defaults(fn=cmd_icon)
    p = window.add_parser("session", help="the tree's retained session in orior's state: written from the tabs given, or printed")
    p.add_argument("tabs", nargs="*", help="the tabs' paths from the tree's top, in order")
    p.add_argument("--active", help="the tab displayed; the last given where none")
    p.set_defaults(fn=cmd_session)

    p = window.add_parser("watch", help="started alone with its output retained, ended after --seconds where it still runs")
    p.add_argument("--seconds", type=int, default=25)
    p.set_defaults(fn=cmd_watch)

    p = window.add_parser("shot", help="the window's top-left pictured to build/harness/window_shot.png")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.add_argument("--width", type=int, default=480, help="the pixels across, 0 for the whole window")
    p.add_argument("--height", type=int, default=320, help="the pixels down, 0 for the whole window")
    p.add_argument("--title", default="", help="another window of the process pictured whole, by its title, as Preferences")
    p.add_argument("--to", default="window_shot", help="the picture's name under build/harness")
    p.add_argument("--crop", type=int, nargs=4, metavar=("X", "Y", "WIDTH", "HEIGHT"), help="the part of the shot that the picture keeps")
    p.add_argument("--half", action="store_true", help="the picture at half its size, each pixel the mean of four")
    p.set_defaults(fn=cmd_shot)

    p = window.add_parser("zoom", help="a part of the window drawn larger to build/harness/window_zoom.png")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.add_argument("--x", type=int, default=0)
    p.add_argument("--y", type=int, default=0)
    p.add_argument("--width", type=int, default=160)
    p.add_argument("--height", type=int, default=100)
    p.add_argument("--scale", type=int, default=5)
    p.set_defaults(fn=cmd_zoom)

    p = window.add_parser("dump", help="the newest crash dump under build/harness/dumps read under cdb, the faulting stack to build/harness/window_dump.txt")
    p.add_argument("--path", default="", help="a dump file; the newest under build/harness/dumps where none")
    p.set_defaults(fn=cmd_dump)

    p = window.add_parser("debug", help="run under cdb, its stack where it faults, to build/harness/window_debug.txt")
    p.add_argument("--seconds", type=int, default=45)
    p.set_defaults(fn=cmd_debug)

    p = window.add_parser("memory", help="the window's process tree, each one's working set, private working set and commit")
    p.add_argument("--id", type=int, default=0, help="the window's process, as the suite's; the released window's where none")
    p.set_defaults(fn=cmd_memory)

    p = window.add_parser("regions", help="the window's committed bytes by type, private, mapped and image, and its largest allocations")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.add_argument("--count", type=int, default=12, help="how many of the largest allocations are listed")
    p.set_defaults(fn=cmd_regions)

    p = window.add_parser("pool", help="the pages of the window's cellblock the process has resident, by area: the tiers and the gap, each thread's region and the large region")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.set_defaults(fn=cmd_pool)

    p = window.add_parser("luminance", help="the dark palette's colors and the grammar plugins' tokens by CIE lightness, from --floor down, the chrome off the ladder marked")
    p.add_argument("--floor", type=float, default=78.0, help="the lightness below which colors are left out")
    p.add_argument("--plugins", nargs="*", default=[], help="the plugins whose tokens are listed, every plugin where none is named")
    p.set_defaults(fn=cmd_luminance)

    p = window.add_parser("cpu", help="the window's processor time each --step s for --minutes, its busiest threads, "
                                       "and a stack of the busiest on a step past --spike ms, to build/harness/window_cpu.txt")
    p.add_argument("--minutes", type=int, default=2)
    p.add_argument("--step", type=int, default=5)
    p.add_argument("--spike", type=int, default=150)
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none, else the first tab process")
    p.set_defaults(fn=cmd_cpu)

    p = window.add_parser("gpu", help="the window's process tree over --seconds, the GPU's 3D engine it retained busy and the "
                                       "processor time it used, to build/harness/window_gpu.txt")
    p.add_argument("--seconds", type=int, default=50, help="how long it is watched, the lattice's whole loop where none is given")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.set_defaults(fn=cmd_gpu)

    p = window.add_parser("poll", help="the window polled each --step s for --minutes: system and window processor share, "
                                        "threads, handles, working set, commit, reserve and MMgr's telemetry, to build/harness/window_poll.tsv")
    p.add_argument("--minutes", type=float, default=2.0)
    p.add_argument("--step", type=float, default=2.0, help="the seconds between rows, MMgr's memory tick where none")
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.add_argument("--owners", type=int, default=20, help="how many owners are printed, by peak")
    p.set_defaults(fn=cmd_poll)

    p = window.add_parser("wiggle", help="the system's cursor moved over the window's edges with a wobble: activations, "
                                          "almost, near misses, passes and leaves, to build/harness/wiggle.tsv")
    p.add_argument("--rounds", type=int, default=40)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--id", type=int, default=0, help="the process; window.pid's where none")
    p.set_defaults(fn=cmd_wiggle)

    p = window.add_parser("in-job", help="whether a process sits in a job")
    p.add_argument("--id", type=int, required=True)
    p.set_defaults(fn=cmd_in_job)

    import harness_record
    import harness_window_live
    import harness_window_test

    harness_window_test.register(window)
    harness_record.register(window)
    harness_window_live.register(window)
