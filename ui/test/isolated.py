# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#
# A window of the sweep's own: the released window started on a tree of dummy files, with a home of its own. Thus a
# sweep neither reads nor changes the reader's orior. It goes on the display that the sweep gets: \\.\DISPLAY1 on
# Windows and the X server's first monitor elsewhere, unless the caller names another. The sweep reads its pixels off
# the screen there. harness_window.screen() gives the calls of each system, the same on both.

import json
import os
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "utils" / "test"))
import harness_window  # noqa: E402

HERE = Path(__file__).resolve().parent
TOP = HERE.parents[1]
GUI = Path(harness_window.program())

# The seconds that the window gets to show its frame once started
DISPLAYED_S = 120
# The pixels that a window's frame can pass its display's working area by on a side, as a maximized window's border does
EDGE_PX = 16

# The dummy files of the sweep's tree
DUMMIES = {
    "main.py": "\n".join([
        '"""A module the sweep opens."""', "", "import os", "", "", "def greet(name):", '    """Say hello."""',
        '    message = f"hello {name}"', "    # TODO: say it louder", "    return message", "", "", "class Counter:",
        "    def __init__(self):", "        self.count = 0", "", "    def add(self, by=1):", "        self.count += by",
        "        return self.count", "", "", 'if __name__ == "__main__":',
        '    print(greet(os.environ.get("USER", "sweep")))', "",
    ]),
    "app.js": "export function sum(values) {\n  let total = 0;\n  for (const value of values) {\n    total += value;\n  }\n  return total;\n}\n\nconsole.log(sum([1, 2, 3]));\n",
    "lib.rs": "pub fn twice(n: i32) -> i32 {\n    n * 2\n}\n\n#[cfg(test)]\nmod tests {\n    #[test]\n    fn doubles() {\n        assert_eq!(super::twice(2), 4);\n    }\n}\n",
    "README.md": "# Sweep\n\nA tree the sweep makes.\n\n- one\n- two\n\n```python\nprint('hi')\n```\n",
    "data.json": '{\n  "name": "sweep",\n  "items": [1, 2, 3],\n  "nested": {"on": true}\n}\n',
    "table.csv": "id,name,score\n1,ada,90\n2,bob,85\n3,cy,77\n",
    "style.css": "body {\n  margin: 0;\n  color: #222;\n}\n",
    "index.html": "<!doctype html>\n<html>\n  <head><link rel=\"stylesheet\" href=\"style.css\"></head>\n  <body><h1>Sweep</h1></body>\n</html>\n",
    "query.sql": "SELECT 1;\n\nSELECT name, score FROM people WHERE score > 80;\n",
    "test_main.py": "from main import greet\n\n\ndef test_greet():\n    assert greet('a') == 'hello a'\n",
    "sub/inner.txt": "a file one folder down\n",
    ".gitignore": "__pycache__/\n",
    "sweep.code-workspace": '{"folders": [{"path": "."}]}\n',
    "notes.ipynb": json.dumps({"cells": [{"cell_type": "markdown", "id": "m1", "metadata": {}, "source": ["# Notes"]}, {"cell_type": "code", "execution_count": None, "id": "c1", "metadata": {}, "outputs": [], "source": ["1 + 1"]}], "metadata": {"kernelspec": {"display_name": "Python 3", "language": "python", "name": "python3"}}, "nbformat": 4, "nbformat_minor": 5}, indent=1),
}


def make_tree(folder):
    """The sweep's tree: the dummy files, committed to a repository of its own, one changed since."""
    for name, text in DUMMIES.items():
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8", newline="\n")
    git = ["git", "-c", "user.name=sweep", "-c", "user.email=sweep@localhost", "-c", "commit.gpgsign=false"]
    subprocess.run(git + ["init", "-q", "-b", "main"], cwd=folder, check=True)
    subprocess.run(git + ["add", "-A"], cwd=folder, check=True)
    subprocess.run(git + ["commit", "-q", "-m", "first"], cwd=folder, check=True)
    with open(folder / "main.py", "a", encoding="utf-8", newline="\n") as handle:
        handle.write("\n\ndef added():\n    return 1\n")


class Window:
    """The sweep's window: its process, its home and its tree, under `run`."""

    def __init__(self, run, display):
        self.run = run
        self.home = run / "home"
        self.tree = run / "tree"
        self.home.mkdir(parents=True, exist_ok=True)
        self.tree.mkdir(parents=True, exist_ok=True)
        make_tree(self.tree)
        self.display = display or harness_window.display_numbered(1)
        self.log = open(run / "window.log", "ab")
        self.env = dict(os.environ)
        self.env.update({"ORIOR_HOME": str(self.home), "ORIOR_ROOT": str(self.tree), "ORIOR_NO_REPORTS": "1"})
        self.start()

    def start(self):
        """The window started on the sweep's home and tree, its frame waited for, and put on its display."""
        self.process = subprocess.Popen([str(GUI)], cwd=self.tree, env=self.env, stdin=subprocess.DEVNULL, stdout=self.log, stderr=self.log)
        win = harness_window.screen()
        until = time.time() + DISPLAYED_S
        self.handle = None
        while time.time() < until and not self.handle:
            if self.process.poll() is not None:
                raise SystemExit(f"the window closed as it started; its log is {self.run / 'window.log'}")
            self.handle, _ = win.main_window(self.process.pid)
            time.sleep(0.2)
        if not self.handle:
            self.close()
            raise SystemExit(f"the window showed no frame in {DISPLAYED_S} s; its log is {self.run / 'window.log'}")
        harness_window.window_placed(self.process.pid, self.display)
        self.handle, _ = win.main_window(self.process.pid)
        self.cursor_away()

    def cursor_away(self):
        """The system's cursor put on a corner of a display that no window of the process covers. While the cursor is
        over the window, the window moves its own pointer to the cursor. Thus a cursor on the window pulls back the
        pointer that a test drives, and the frames come at a different time. The first corner clear of every window of
        the process takes the cursor. Where the windows cover every corner, the method says so."""
        if not self.alive():
            return
        win = harness_window.screen()
        frames = [win.window_rect(handle) for handle in win.windows_of(self.process.pid)]
        for left, top, right, bottom in win.displays().values():
            for x, y in ((right - 1, bottom - 1), (left, bottom - 1), (right - 1, top), (left, top)):
                if not any(f_left <= x < f_right and f_top <= y < f_bottom for f_left, f_top, f_right, f_bottom in frames):
                    win.cursor_set(x, y)
                    return
        print("the system's cursor stays where it is: the window's frames cover each corner of every display", flush=True)

    def alive(self):
        return self.process.poll() is None

    def dialog_shown(self):
        """Whether the window shows a window of its own past its main window, as its dialog or Preferences."""
        return self.alive() and len(harness_window.screen().windows_of(self.process.pid)) > 1

    def keys(self, *names):
        """The keys named sent to the window as real input, in order."""
        if self.alive():
            harness_window.screen().keys_sent(self.handle, list(names))

    def escaped(self):
        """What a form left open closed. Escape goes first to each other window of the process, as the dialog and
        Preferences. A modal dialog holds the main window's keys while it shows. Then each dialog of the system that
        the window opened closes. Last, Escape goes to the main window."""
        if self.alive():
            win = harness_window.screen()
            for handle in win.windows_of(self.process.pid):
                if handle != self.handle:
                    win.keys_sent(handle, ["Escape"])
            win.dialogs_closed(self.process.pid)
        self.keys("Escape")
        self.kept()

    def kept(self):
        """Each window of the process moved back onto the sweep's display where a form took it off. The frame of a
        maximized window passes the working area by its border. Thus a window is on the display while its frame stays
        within EDGE_PX of the area on each side."""
        if not self.alive():
            return
        win = harness_window.screen()
        areas = win.displays()
        if self.display not in areas:
            return
        left, top, right, bottom = areas[self.display]
        for handle in win.windows_of(self.process.pid):
            frame = win.window_rect(handle)
            if (frame[0] < left - EDGE_PX) or (frame[1] < top - EDGE_PX) or (frame[2] > right + EDGE_PX) or (frame[3] > bottom + EDGE_PX):
                win.window_moved(handle, left, top)

    def shot(self, path):
        """The window's whole frame read off the screen into the PNG at `path`."""
        if not self.alive():
            return False
        win = harness_window.screen()
        left, top, right, bottom = win.window_rect(self.handle)
        win.png_written(str(path), win.screen_pixels(left, top, right - left, bottom - top))
        return True

    def ended(self):
        """The window's process ended, its exit code where it ended on its own, else None."""
        code = self.process.poll()
        if code is None:
            self.process.kill()
            self.process.wait(timeout=30)
        return code

    def restarted(self):
        """The window ended and started again on the same home and tree. The exit code that it ended with, or None
        where it was still running."""
        code = self.ended()
        self.start()
        return code

    def close(self):
        self.ended()
        self.log.close()
