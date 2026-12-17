#!/usr/bin/env python3
# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# The sweep runs every command and option of impero, as `imp help` lists them, on a window of its own (isolated.py).
# That is the released window in C, on a tree and a home of the sweep's own. Thus a command that acts in the window acts
# in that one, on the display that the caller gives the sweep. The display shows each command as it lands. The sweep
# runs each command bare, with each of its words filled and each option given. It also runs it with each choice that its
# words offer on its own.
#
# A word to fill gets a value of the sweep's tree. The sweep also runs the help's own forms and the completions for each
# shell. Also the job lists and a job displayed on the top's own tree, which only read.
#
# The sweep gives each form that acts in the window its settle, and takes a picture of the window's frame into the run's
# shots/. Then the sweep closes each dialog of the system that the window opened, as the system's picker. Escape closes
# the rest that the form left open. Where the window ends under a form, the sweep records it as
# crashed by that form. It starts the window again on its home and tree, and goes on.
#
# The window's telemetry is on for the sweep. Each command that reaches the window writes where it got to into
# window.log: its chain, its part and what came of it. The report names each command that got to no part, which has no
# handler, and counts the rest by their way and part.
#
# After the command line, each command that acts in the window goes three ways more. The mouse chooses it with the
# window's own pointer, through its menu's title and the rows that hold it. The keys press each chord of the help's
# shortcuts. The comms layer records the commands as door macros and sends each one through a session on this machine.
# Each way's span of window.log tells which way brought each line. The report names each window command that the mouse
# or the comms layer did not bring.
#
# The sweep does not run a form that would reach another machine, a container or the bug tracker, or one that opens
# another window. The report names it. Each form's record keeps its words, its exit code, how long it took, the ends of
# what it said and its picture. The report flags those that crashed first, then those that did not end in their time.
# Then come those that ended with an error, each with what it said.
#
#   Usage:  python -I ui/test/cli_sweep.py [--display <name>] [--wait 60] [--settle 1] [--only <text>]
#
# The sweep keeps each run in the top's build/ui_test/cli_sweep/<time>/: cli_sweep.md, cli_sweep.json, window.log,
# shots/, and the window's home and tree.

import argparse
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "utils" / "test"))
import harness_window  # noqa: E402
import isolated  # noqa: E402

HERE = Path(__file__).resolve().parent
TOP = HERE.parents[1]
CLI = TOP / "build" / "cli" / harness_window.host_target() / ("imp.exe" if os.name == "nt" else "imp")


# The value that each word to fill gets, by its name. A word not named here gets VALUE
FILLED = {
    "file": "main.py", "path": "main.py", "folder": "sub", "archive": "sub/none.zip", "name": "sweep_name", "text": "greet",
    "url": "file:///nonexistent/sweep.git", "tool": "sweep-none", "container": "sweep-none", "commit": "HEAD", "branch": "main",
    "line": "3", "percent": "50", "n": "1", "count": "1", "times": "2", "key": "x", "keys": "Ctrl+Alt+Shift+F12", "job": "sweep",
    "ext,...": "swp", "a,b": "one,two", "name,...": "sweep", "word,...": "one", "q,q": "\",'", "group": "sweep_group",
    "variable": "count", "comment": "1", "stash": "0", "words": "one", "test": "test_main.py", "table": "people", "save": "1",
    "run.qry": "none.qry", "pattern": "*.py", "part": "sm_86", "pane": "explorer", "macro": "sweep", "item": "branch",
    "function": "greet", "from": "query", "to": "learn", "title": "sweep", "taking": "1", "step": "1", "slot": "0", "shell": "bash",
    "set": "sweep", "schema": "main", "ruleset": "none.krs", "plugin": "python", "open": "/*", "close": "*/", "mode": "sweep",
    "listing.sass": "none.sass", "language": "python", "type": "error", "id": "sweep", "icon": "file", "exception": "ValueError",
    "arch": "sm_86", "cu": "none.cu", "command": "save", "connection": "sweep", "message": "sweep", "condition": "True",
    "color": "#336699", "font": "monospace", "address": "0", "bytes": "16", "frame": "0", "host:port": "127.0.0.1:9",
    "megabytes": "1", "encoding": "utf-8", "other commit": "HEAD", "other": "HEAD", "mark": "S", "subject": "sweep",
    "template": "sweep", "retained": "count", "hits": "1", "word": "sweep",
}
VALUE = "sweep"

# The menus open at once at most, as the window's CLI_MENU_LEVELS is. Also the steps of one door macro at most, as its
# CLI_DOOR_MACRO_STEPS is. Last, the seconds that window.log rests before the sweep counts a macro's steps as done
MENU_LEVELS = 4
MACRO_STEPS = 64
REST_S = 1.5
# The seconds past its settle that a form may wait before the sweep dismisses a dialog that it showed
DIALOG_WAIT_S = 4.0

# The forms not run, by the word that marks them, and why
BLOCKED = {
    "open-remote": "it reaches another machine",
    "profile-remote": "it reaches another machine",
    "attach-address": "it reaches another machine",
    "report-issue": "it files a report on the bug tracker",
    "dev-container": "it starts a container",
    "clone": "it fetches a repository over the network",
    "container-run": "it runs a command in a container",
    "container-start": "it starts a container",
    "container-stop": "it stops a container",
    "container-restart": "it restarts a container",
    "container-terminal": "it opens a container's terminal",
    "container-open": "it opens a container",
    "new-window": "it opens another window",
    "open-folder-window": "it opens another window",
    "tab-new-window": "it opens another window",
    "file-open-window": "it opens another window",
    "open-folder": "it opens another window",
    "open-workspace": "it opens another window",
    "telemetry": "it turns off the telemetry that the sweep reads",
    "exit": "it closes the sweep's window",
}


def usages():
    """Each usage of the help: its words, the words that fill in after them, and whether it acts in the window."""
    notified = subprocess.run([str(CLI), "help"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
    joined = []
    for line in notified.splitlines():
        if line.startswith("  imp ") or line.startswith("  orior "):
            joined.append(line.strip())
        elif line.startswith("    ") and joined and not line.strip().startswith("*") and not re.match(r"^\s{20,}", line):
            joined[-1] += " " + line.strip()
    out = []
    for line in joined:
        spec = re.split(r"\s{2,}", line, maxsplit=1)[0]
        window = "* " in line[len(spec) :][:60]
        # a usage of alternatives each its own command, as `a | b <x>`, after the menu and the command where it names
        # them
        alternatives = split_top(" ".join(spec.split()[1:]), "|", spaced=True)
        prefix = []
        for at, alternative in enumerate(alternatives):
            words = alternative.split() if at == 0 else prefix + alternative.split()
            head = []
            while words and re.match(r"^[a-z][a-z0-9-]*$", words[0]):
                head.append(words.pop(0))
            prefix = head[:2] if (at == 0 and len(head) >= 2) else prefix
            out.append({"head": head, "spec": " ".join(words), "window": window})
    return out


def tokens(spec):
    """The spec's words at its top, a bracket's words retained together."""
    out, depth, word = [], 0, ""
    for character in spec:
        depth += character in "[<"
        depth -= character in "]>"
        if character == " " and depth == 0:
            if word:
                out.append(word)
            word = ""
        else:
            word += character
    return out + ([word] if word else [])


def filled(token, choice=0):
    """A token as the words it gives: a word to fill its value, a choice its `choice`th, an option bracket its words."""
    token = token[:-3] if token.endswith("...") and len(token) > 3 else token
    if token.startswith("<") and token.endswith(">"):
        inner = token[1:-1]
        if "|" in inner:
            picked = inner.split("|")[choice % len(inner.split("|"))]
            return [FILLED.get(picked, picked)]
        return [FILLED.get(inner, VALUE)]
    if token.startswith("[") and token.endswith("]"):
        inner = token[1:-1]
        parts = split_top(inner, "|")
        # a bracket whose choices are of its last word alone, as [--leave all|none], retains its words before it
        if len(parts) > 1 and len(tokens(parts[0])) > 1 and all(len(tokens(part)) == 1 for part in parts[1:]):
            lead = tokens(parts[0])
            last = [lead[-1]] + parts[1:]
            return [word for one in lead[:-1] for word in filled(one)] + filled(last[choice % len(last)])
        picked = parts[choice % len(parts)]
        # a bracket of one word that names what fills it, as [folder], gets that word's value
        if picked in FILLED:
            return [FILLED[picked]]
        if picked.startswith("path[:line"):
            return ["main.py:3:5"]
        return [word for one in tokens(picked) for word in filled(one)]
    if "|" in token:
        return [token.split("|")[choice % len(token.split("|"))]]
    if token in ("...", "<file>..."):
        return []
    return [token.rstrip(".")]


def split_top(text, mark, spaced=False):
    """`text` parted at each `mark` outside its brackets, or, where `spaced`, at each with a space on either side."""
    out, depth, part = [], 0, ""
    for at, character in enumerate(text):
        depth += character in "[<"
        depth -= character in "]>"
        apart = not spaced or (text[at - 1 : at] == " " and text[at + 1 : at + 2] == " ")
        if character == mark and depth == 0 and apart:
            out.append(part.strip())
            part = ""
        else:
            part += character
    return [one for one in out + [part.strip()] if one]


def forms(usage):
    """The forms that the sweep runs a usage in: bare, each word filled, and each choice of each word on its own. The
    sweep does not run orior bare, since it opens a window of its own. A file given alone gets a line and a column
    too."""
    if not usage["head"]:
        return [["main.py"], ["main.py:3"], ["main.py:3:5"]] if usage["spec"].startswith("<file>") else []
    parts = tokens(usage["spec"])
    out = [list(usage["head"])]
    full = [word for part in parts for word in filled(part)]
    out.append(usage["head"] + full)
    for at, part in enumerate(parts):
        choices = len(split_top(part[1:-1], "|") if part.startswith(("[", "<")) else part.split("|"))
        for choice in range(1, choices):
            out.append(usage["head"] + [word for other, one in enumerate(parts) for word in filled(one, choice if other == at else 0)])
    seen, unique = set(), []
    for one in out:
        if tuple(one) not in seen:
            seen.add(tuple(one))
            unique.append(one)
    return unique


class CliSweeper:
    def __init__(self, options):
        self.options = options
        self.stamp = time.strftime("%Y%m%d-%H%M%S")
        self.out = TOP / "build" / "ui_test" / "cli_sweep" / self.stamp
        self.out.mkdir(parents=True)
        self.shots = self.out / "shots"
        self.shots.mkdir()
        self.window = isolated.Window(self.out, options.display)
        # each impero that the sweep runs writes where its console command got to after what it says
        self.window.env["ORIOR_TELEMETRY"] = "1"
        self.telemetry_on()
        self.records = []
        # each way's span of window.log after the command line's: the way, and the bytes it began and ended at
        self.spans = []
        # the window commands that the mouse and the comms layer run, as the run sets them
        self.commands = []

    def telemetry_on(self):
        """The window's telemetry turned on. Each command that reaches it then writes its line into window.log: its
        chain, the part it got to, and what came of it."""
        subprocess.run([str(CLI), "help", "telemetry", "on"], cwd=self.window.tree, env=self.window.env, capture_output=True, timeout=self.options.wait, stdin=subprocess.DEVNULL)

    def log_at(self):
        """The bytes that window.log holds now: where the next way's lines begin."""
        log = self.out / "window.log"
        return log.stat().st_size if log.exists() else 0

    def commands_landed(self):
        """Each `command <chain> <part> <outcome>` line of window.log, as (way, chain, part, outcome), in their order.
        The span of the log that holds the line names its way: the command line, the mouse, the keys or the comms."""
        landed = []
        log = self.out / "window.log"
        if not log.exists():
            return landed
        text = log.read_bytes()
        at = 0
        for line in text.split(b"\n"):
            parts = line.decode("utf-8", "replace").split()
            if len(parts) == 4 and parts[0] == "command":
                way = next((one for one, begun, ended in self.spans if begun <= at < ended), "command line")
                landed.append((way, parts[1], parts[2], parts[3]))
            at += len(line) + 1
        return landed

    def console_landed(self):
        """Each `command <chain> console <outcome>` or `command <chain> terminal <outcome>` line that a form's impero
        wrote to its error stream, as (chain, outcome), in the forms' order."""
        landed = []
        for record in self.records:
            for line in (record.get("err") or "").splitlines():
                parts = line.split()
                if len(parts) == 4 and parts[0] == "command" and parts[2] in ("console", "terminal"):
                    landed.append((parts[1], parts[3]))
        return landed

    def imp(self, *words):
        """impero run on the sweep's window with `words`: its exit code, or None where it did not end in its time."""
        try:
            return subprocess.run([str(CLI)] + list(words), cwd=self.window.tree, env=self.window.env, capture_output=True, timeout=self.options.wait, stdin=subprocess.DEVNULL).returncode
        except subprocess.TimeoutExpired:
            return None

    def span(self, way, run):
        """`run` called as the way `way`, with its span of window.log kept for the report."""
        begun = self.log_at()
        try:
            run()
        finally:
            if not self.window.alive():
                self.window.restarted()
                self.telemetry_on()
            self.spans.append((way, begun, self.log_at()))

    def mouse_ran(self, commands):
        """Each command chosen with the window's own pointer. It goes to the title of its menu, then to each row whose
        items hold it, and last to its own row. It clicks at each. The pointer goes on until the command's line comes, or
        no control leads further. Escape closes what it left open. The system's cursor stays off the window."""
        self.window.cursor_away()
        for menu, command in commands:
            begun = self.log_at()
            for _ in range(MENU_LEVELS + 1):
                if self.imp("help", "pointer", "to", "item", command, "--speed", "0") != 0:
                    break
                # a row that the move marks can scroll its menu, and the second aim finds it where it came to rest
                time.sleep(0.15)
                self.imp("help", "pointer", "to", "item", command, "--speed", "0")
                self.imp("help", "pointer", "click")
                time.sleep(0.2)
                if f"command {command} ".encode() in (self.out / "window.log").read_bytes()[begun:]:
                    break
            if f"command {command} ".encode() not in (self.out / "window.log").read_bytes()[begun:]:
                # the window's frame where the pointer did not bring the command, before Escape closes what it opened
                self.window.shot(self.shots / f"mouse_{command}.png")
            self.window.escaped()
            self.window.escaped()
        self.imp("help", "pointer", "off")

    def keys_ran(self):
        """Each chord that `imp help keys` lists pressed as the keyboard presses it, but those of a command that leaves
        the sweep's window. Escape closes what each left open."""
        # the labels of the commands that leave the sweep's window, as the help gives them after their usage
        helped = subprocess.run([str(CLI), "help"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
        blocked = set()
        for line in helped.splitlines():
            words = line.split()
            if len(words) >= 3 and words[0] == "imp" and words[2] in BLOCKED and "* " in line:
                blocked.add(line.split("* ", 1)[1].strip())
        notified = subprocess.run([str(CLI), "help", "keys"], capture_output=True, text=True, encoding="utf-8", errors="replace").stdout
        for line in notified.splitlines():
            parts = re.split(r"\s{2,}", line.strip())
            if not line.startswith("  ") or len(parts) != 2 or parts[0] in blocked:
                continue
            self.window.keys(*parts[1].split())
            time.sleep(0.2)
            self.window.escaped()

    def comms_ran(self, commands):
        """The commands sent over the comms layer. A session joins the sweep's own tree on this machine. Each run of up
        to MACRO_STEPS commands goes into a door macro of their chains, and the macro goes to every host. The far end on
        this machine sends each step to the sweep's window. The record's own runs fall outside the span"""
        address = f"local:{self.window.tree}"
        if self.imp("sessions", "session-join", address) != 0:
            return
        for first in range(0, len(commands), MACRO_STEPS):
            self.imp("sessions", "door-record", "sweep")
            for menu, command in commands[first : first + MACRO_STEPS]:
                self.imp(menu, command)
                self.window.escaped()
            self.imp("sessions", "door-stop")
            begun = self.log_at()
            self.imp("sessions", "door-send", "sweep")
            # the steps go one at a time as the host answers each, and the span ends once the log rests
            self.log_rested()
            self.spans.append(("comms", begun, self.log_at()))
            self.window.escaped()
        self.imp("sessions", "session-leave", address)

    def log_rested(self):
        """A wait until window.log grows no more for REST_S seconds, MACRO_STEPS times that at most."""
        until = time.time() + (REST_S * MACRO_STEPS)
        size = self.log_at()
        rested = time.time()
        while time.time() < until and time.time() - rested < REST_S:
            time.sleep(0.1)
            now = self.log_at()
            if now != size:
                size, rested = now, time.time()

    def window_commands(self, every):
        """Each command that acts in the window, once, as its menu's word and its command, from the usages of the help.
        Those that leave the sweep's window are not among them."""
        seen = []
        for usage in every:
            head = usage["head"]
            pair = (head[0], head[-1]) if len(head) >= 2 else None
            if usage["window"] and pair and pair not in seen and pair[1] not in BLOCKED:
                seen.append(pair)
        return seen

    def pictured(self, index, record):
        """A form that acts in the window, given its settle, with the frame pictured and what it left open closed."""
        time.sleep(self.options.settle)
        path = self.shots / ("%04d.png" % index)
        if self.window.shot(path):
            record["shot"] = str(path.relative_to(self.out))
        self.window.escaped()

    def ran(self, words):
        """One form run: its record."""
        record = {"words": words}
        blocked = next((why for word, why in BLOCKED.items() if word in words), None)
        if blocked:
            record["blocked"] = blocked
            return record
        began = time.time()
        process = subprocess.Popen([str(CLI)] + words, cwd=self.window.tree, env=self.window.env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, stdin=subprocess.DEVNULL)
        try:
            out, err = process.communicate(timeout=self.options.settle + DIALOG_WAIT_S)
        except subprocess.TimeoutExpired:
            # A form that asks the reader waits until a person answers the window's dialog. A person dismisses it, and
            # the sweep does too, once the form has had its settle and a dialog of the window shows
            if self.window.dialog_shown():
                record["dismissed"] = True
                self.window.escaped()
            try:
                out, err = process.communicate(timeout=max(0.0, self.options.wait - (time.time() - began)))
            except subprocess.TimeoutExpired:
                process.kill()
                out, err = process.communicate()
                record["code"] = None
                record["late"] = True
                record["err"] = err.decode("utf-8", "replace")[-600:]
                record["ms"] = round((time.time() - began) * 1000)
                return record
        record["code"] = process.returncode
        record["out"] = out.decode("utf-8", "replace")[-600:]
        record["err"] = err.decode("utf-8", "replace")[-600:]
        record["ms"] = round((time.time() - began) * 1000)
        return record

    def run(self):
        try:
            every = [(["help"], False)] + [(["--completions", shell], False) for shell in ("bash", "zsh", "fish", "powershell")]
            every += [(["--root", str(TOP), "run", "list"], False), (["--root", str(TOP), "list"], False)]
            for usage in usages():
                every += [(one, usage["window"]) for one in forms(usage)]
            if self.options.only:
                every = [one for one in every if self.options.only in " ".join(one[0])]
            listed = usages()
            print(f"{len(every)} forms; the window's tree is {self.window.tree}")
            for index, (words, acts) in enumerate(every, 1):
                record = self.ran(words)
                if acts and not record.get("blocked"):
                    self.pictured(index, record)
                # a form that moves a window off the sweep's display has it moved back before the next form
                self.window.kept()
                if not self.window.alive():
                    # the window ended under the form: recorded as its crash, and started again for the forms after it
                    record["window_ended"] = self.window.restarted()
                    self.telemetry_on()
                self.records.append(record)
                state = record.get("blocked") or ("did not end" if record.get("late") else f"exit {record['code']}")
                state += f", the window ended {record['window_ended']}" if "window_ended" in record else ""
                print(f"{index:4d}/{len(every)} {' '.join(words)[:70]:70s} {state}", flush=True)
            # the window's commands again by the mouse, by the keys and over the comms layer
            commands = self.window_commands(listed)
            if self.options.only:
                commands = [one for one in commands if self.options.only in " ".join(one)]
            self.commands = commands
            print(f"{len(commands)} window commands by the mouse, the keys and the comms layer", flush=True)
            self.span("mouse", lambda: self.mouse_ran(commands))
            if not self.options.only:
                self.span("keys", self.keys_ran)
            self.comms_ran(commands)
        finally:
            self.write()
            self.window.close()

    def write(self):
        crashed = [one for one in self.records if (isinstance(one.get("code"), int) and (one["code"] < 0 or one["code"] >= 0xC0000000)) or "window_ended" in one]
        late = [one for one in self.records if one.get("late")]
        failed = [one for one in self.records if isinstance(one.get("code"), int) and 0 < one["code"] < 0xC0000000]
        blocked = [one for one in self.records if one.get("blocked")]
        lines = [f"# The command line's sweep, {self.stamp}", ""]
        lines += [f"{len(self.records)} forms: {len(crashed)} crashed, {len(late)} did not end in {self.options.wait:.0f} s, {len(failed)} ended with an error, {len(blocked)} not run.", ""]

        def said(one):
            return (one.get("err") or one.get("out") or "").strip().splitlines()[-1:] or [""]

        for title, records, detail in (
            ("Crashed", crashed, lambda one: (f"the window ended with {one['window_ended']}" if "window_ended" in one else f"exit {one['code']:#x}") + f": {said(one)[0][:300]}"),
            ("Did not end", late, lambda one: said(one)[0][:300]),
            ("Ended with an error", failed, lambda one: f"exit {one['code']}: {said(one)[0][:300]}"),
            ("Not run", blocked, lambda one: one["blocked"]),
        ):
            lines += [f"## {title}", ""] + [f"- `imp {' '.join(one['words'])}`: {detail(one)}" for one in records] + [""]
        # Where each command got to in the window, from its telemetry, by each way. A chain that got nowhere has no
        # part, and the report names it first. A window command that the mouse or the comms layer did not bring is
        # next. The rest count by their way and part
        landed = self.commands_landed()
        nowhere = sorted({(way, chain) for way, chain, _, outcome in landed if outcome == "none"})
        lines += ["## Got nowhere in the window", ""] + [f"- `{chain}` by the {way}" for way, chain in nowhere] + [""]
        # the console's own lines, each at the end of what its form wrote to the error stream
        console = self.console_landed()
        lines += ["## Got nowhere in the command line", ""] + [f"- `{chain}`" for chain in sorted({chain for chain, outcome in console if outcome == "none"})] + [""]
        commands = [command for _, command in self.commands]
        for way in ("mouse", "comms"):
            brought = {chain for one, chain, _, _ in landed if one == way}
            missed = [command for command in commands if command not in brought]
            lines += [f"## Not brought by the {way}", ""] + [f"- `{command}`" for command in missed] + [""]
        parts = {}
        for way, chain, part, _ in landed:
            parts.setdefault((way, part), set()).add(chain)
        lines += ["## Where the commands got to", ""] + [f"- by the {way}, {part}: {len(chains)}" for (way, part), chains in sorted(parts.items())] + [""]
        (self.out / "cli_sweep.json").write_text(json.dumps({"forms": self.records, "landed": landed, "console": console}, indent=1), encoding="utf-8")
        (self.out / "cli_sweep.md").write_text("\n".join(lines), encoding="utf-8")
        print(f"the report is {self.out / 'cli_sweep.md'}")


def main():
    # each line said as the code prints it. Where a file keeps a run's output, the code reads it as it goes
    sys.stdout.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)
    parser = argparse.ArgumentParser(description="Sweep every command and option of impero on a window of the sweep's own.")
    parser.add_argument("--display", default="", help="the display the window is put on: the system's first where none is named")
    parser.add_argument("--wait", type=float, default=60.0, help="seconds a form is given to end")
    parser.add_argument("--settle", type=float, default=1.0, help="seconds a form that acts in the window is given before its picture")
    parser.add_argument("--only", help="run only the forms whose words hold this text")
    CliSweeper(parser.parse_args()).run()


if __name__ == "__main__":
    main()
