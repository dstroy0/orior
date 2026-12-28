# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""Checks the X11 client of deps/window/includes/platform/posix/linux/x11_wire.c against a headless Xvfb of its own.

    python3 -I utils/test/src/platform/x11_wire_test.py <x11_wire_test> <x11_xlib_keys> <x11_xlib_case> <keysymdef.h>

The last argument is keysymdef.h of the commit of xorgproto that utils/maint/engine/ucs_case_tables.py names. That
script fetches it into build/xorgproto. The script x11_wire_test.sh builds the three programs, fetches the file and
runs this script. The env x11_wire of test_matrix.json runs x11_wire_test.sh.

The script starts Xvfb on the first free display from :90, with a cookie file of its own, and listens on TCP too.
Each tool gets that display in its environment, and no tool reads the DISPLAY of the caller. Thus no window opens on
the screen of the person who runs the test.

The script checks each form of DISPLAY that libxcb parses, against what xdpyinfo does with it. It checks a refused
cookie, and the screen against xdpyinfo. It checks every key against Xlib's XLookupString with XKB off. It checks the
pixels of PutImage, and of CopyArea from a pixmap, through xwd. Last, it checks the requests that have a reply, and real keys and buttons through xdotool.
The script prints one line a check, then the count of checks and of failures, and exits 1 where any check fails.
"""

import os
import re
import secrets
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time

FAILURES = []
CHECKS = []


def check(name, passed, detail=""):
    """One check reported, and its failure counted."""
    print("%s %s%s" % ("ok  " if passed else "FAIL", name, (": " + detail) if detail else ""))
    CHECKS.append(name)
    if not passed:
        FAILURES.append(name)


def free_display():
    """The first display number from 90 that has no socket and no lock."""
    for number in range(90, 200):
        if not os.path.exists("/tmp/.X11-unix/X%d" % number) and not os.path.exists("/tmp/.X%d-lock" % number):
            return number
    sys.exit("no free display from :90 to :199")


def environment(display, authority):
    """The environment of a tool: the caller's, with DISPLAY and XAUTHORITY of the test's own server."""
    env = dict(os.environ)
    env["DISPLAY"] = display
    env["XAUTHORITY"] = authority
    return env


def run(words, env, stdin=None, timeout=60):
    """The exit code and the output of `words`."""
    done = subprocess.run(words, env=env, input=stdin, capture_output=True, text=True, timeout=timeout)
    return done.returncode, done.stdout


def xwd_pixels(window, env):
    """The pixels of `window` as xwd reads them: its width, its height, and a list of rows of 24-bit values."""
    done = subprocess.run(["xwd", "-id", window, "-silent"], env=env, capture_output=True, timeout=60)
    data = done.stdout
    fields = struct.unpack(">25I", data[:100])
    header_size, width, height = fields[0], fields[4], fields[5]
    byte_order, bits_per_pixel, bytes_per_line, colors = fields[7], fields[11], fields[12], fields[19]
    at = header_size + (colors * 12)
    order = "<" if byte_order == 0 else ">"
    rows = []
    for y in range(height):
        line = data[at + (y * bytes_per_line): at + (y * bytes_per_line) + (width * 4)]
        if bits_per_pixel != 32:
            sys.exit("xwd gave %d bits a pixel, and the check reads 32" % bits_per_pixel)
        rows.append([value & 0xFFFFFF for value in struct.unpack(order + "%dI" % width, line)])
    return width, height, rows


def pattern(x, y):
    """The pixel of the pattern of x11_wire_test's window mode."""
    return ((x & 0xFF) << 16) | ((y & 0xFF) << 8) | ((x + y) & 0xFF)


def window_checked(test, env, width, height):
    """A window of the window mode opened, its pixels read through xwd and compared with the pattern."""
    process = subprocess.Popen([test, "window", str(width), str(height)], env=env, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, text=True)
    line = process.stdout.readline().strip()
    if not line.startswith("window "):
        process.kill()
        check("put image %dx%d" % (width, height), False, "the test printed %r" % line)
        return
    read_width, read_height, rows = xwd_pixels(line.split()[1], env)
    process.stdin.close()
    process.wait(timeout=30)
    wrong = sum(1 for y in range(read_height) for x in range(read_width) if rows[y][x] != pattern(x, y))
    check("put image %dx%d" % (width, height), (read_width, read_height) == (width, height) and wrong == 0,
          "%dx%d read, %d pixels differ" % (read_width, read_height, wrong))


def copy_checked(test, env, width, height):
    """A window of the copy mode opened, and xwd reads its pixels. The top left quarter has to hold the pattern
    from width / 4, height / 4. The quarter from width / 2, height / 2 has to hold the pattern with blue 0xff ORed in,
    and the rest the pattern at its place. The copy through graphics exposures has to send one NoExposure, and the
    copy without them none."""
    process = subprocess.Popen([test, "copy", str(width), str(height)], env=env, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, text=True)
    words = process.stdout.readline().split()
    if (len(words) != 4) or (words[0] != "window"):
        process.kill()
        check("copy area %dx%d" % (width, height), False, "the test printed %r" % " ".join(words))
        return
    read_width, read_height, rows = xwd_pixels(words[1], env)
    process.stdin.close()
    process.wait(timeout=30)

    def wanted(x, y):
        if (x < width // 2) and (y < height // 2):
            return pattern(x + width // 4, y + height // 4)
        if (width // 2 <= x < width // 2 + width // 4) and (height // 2 <= y < height // 2 + height // 4):
            return pattern(x, y) | 0xFF
        return pattern(x, y)

    wrong = sum(1 for y in range(read_height) for x in range(read_width) if rows[y][x] != wanted(x, y))
    check("copy area %dx%d" % (width, height), (read_width, read_height) == (width, height) and wrong == 0,
          "%dx%d read, %d pixels differ" % (read_width, read_height, wrong))
    check("copy area %dx%d sends one NoExposure, through graphics exposures only" % (width, height), words[3] == "1",
          "%s NoExposure events" % words[3])


def displays_checked(test, number, authority):
    """Each form of DISPLAY, opened by the client and by xdpyinfo, which has to agree."""
    host = os.uname().nodename
    forms = [":%d" % number, ":%d.0" % number, "unix:%d" % number, "/tmp/.X11-unix/X%d" % number,
             "/tmp/.X11-unix/X%d.0" % number, "unix/:%d" % number, "localhost:%d" % number,
             "127.0.0.1:%d" % number, "tcp/localhost:%d" % number, "[::1]:%d" % number, "inet6/[::1]:%d" % number,
             "%s:%d" % (host, number), ":%d.1" % number, "localhost:%d.5" % number, "nonsense", ""]
    for form in forms:
        env = environment(form, authority)
        ours, _ = run([test, "connect"], env)
        theirs, _ = run(["xdpyinfo"], env)
        check("DISPLAY=%r opens as xdpyinfo opens it" % form, (ours == 0) == (theirs == 0),
              "client %d, xdpyinfo %d" % (ours, theirs))


def screen_checked(test, display, authority):
    """The screen of the setup, against what xdpyinfo prints of it."""
    env = environment(display, authority)
    code, ours = run([test, "connect"], env)
    _, theirs = run(["xdpyinfo"], env)
    fields = dict(line.split(" ", 1) for line in ours.strip().splitlines() if " " in line)
    dimensions = re.search(r"dimensions:\s+(\d+)x(\d+) pixels \((\d+)x(\d+) millimeters\)", theirs)
    root = re.search(r"root window id:\s+(0x[0-9a-f]+)", theirs)
    depth = re.search(r"depth of root window:\s+(\d+) planes", theirs)
    expected = {"width": dimensions.group(1), "height": dimensions.group(2), "width_mm": dimensions.group(3),
                "height_mm": dimensions.group(4), "root": str(int(root.group(1), 16)), "root_depth": depth.group(1)}
    for name, value in expected.items():
        check("screen %s" % name, (code == 0) and (fields.get(name) == value),
              "client %r, xdpyinfo %r" % (fields.get(name), value))
    has_32 = re.search(r"depth:\s+32 planes", theirs) is not None
    check("screen visual_32", fields.get("visual_32") == ("yes" if has_32 else "no"), "xdpyinfo depth 32: %s" % has_32)


def keys_checked(test, reference, display, authority):
    """Every keycode in every state, against Xlib's XLookupString with XKB off and the C locale."""
    env = environment(display, authority)
    code, ours = run([test, "keys"], env)
    xlib_env = dict(env)
    xlib_env["XKB_DISABLE"] = "1"
    xlib_env["LC_ALL"] = "C"
    xlib_code, theirs = run([reference, "keys"], xlib_env)
    our_lines = ours.strip().splitlines()
    their_lines = theirs.strip().splitlines()
    # A keycode with no keysym gives no text in the core protocol's _XTranslateKeySym, "if (!symbol) return 0". With
    # XKB off, Xlib's XLookupString still writes its text through XkbTranslateKeySym, whose _XkbKSToKnownSet gives
    # NoSymbol to _XimGetCharCode, and that gives one byte of 0. The client follows the core protocol there
    def known(a, b):
        fa, fb = a.split(), b.split()
        return (fa[2] == "0") and (fb[2] == "0") and (fa[3:] == ["0"]) and (fb[3:] == ["1", "00"])
    differ = [(a, b) for a, b in zip(our_lines, their_lines) if (a != b) and not known(a, b)]
    check("keys against Xlib", (code == 0) and (xlib_code == 0) and (len(our_lines) == len(their_lines)) and not differ,
          "%d lines, %d differ%s" % (len(our_lines), len(differ),
                                     "".join("\n      client %s\n      xlib   %s" % pair for pair in differ[:12])))


def defined_keysyms(path):
    """The values of every keysym that keysymdef.h defines."""
    found = set()
    with open(path, encoding="utf-8") as handle:
        for line in handle:
            match = re.match(r"^#define XK_\w+\s+0x([0-9a-f]+)\b", line)
            if match:
                found.add(int(match.group(1), 16))
    return found


def case_checked(test, reference, keysymdef):
    """The case of every keysym from 0 to 0xffff and of every Unicode keysym, against Xlib's XConvertCase.

    The client takes its cases from Unicode 18.0.0 and the exact mappings of keysymdef.h, and Xlib from its own ranges
    and tables of Unicode 4.0.0. Thus the client may change a case that Xlib keeps. The check fails where the two give
    different results that both change the keysym. It also fails where Xlib changes a case of a defined keysym that the
    client keeps, or where any keysym of Latin-1 differs. A keysym that keysymdef.h does not define can differ where
    Xlib's arithmetic of a legacy range changes it, as KeyBind.c says of itself: "ignore discontinuities"
    """
    defined = defined_keysyms(keysymdef)
    ours = subprocess.run([test, "case"], capture_output=True, text=True, timeout=600).stdout.splitlines()
    theirs = subprocess.run([reference], capture_output=True, text=True, timeout=600).stdout.splitlines()
    wrong = []
    client_only = 0
    xlib_gaps = 0
    for a, b in zip(ours, theirs):
        if a == b:
            continue
        keysym, lower_a, upper_a = (int(value, 16) for value in a.split())
        _, lower_b, upper_b = (int(value, 16) for value in b.split())
        for ours_value, theirs_value in ((lower_a, lower_b), (upper_a, upper_b)):
            if ours_value == theirs_value:
                continue
            if keysym < 0x100:
                wrong.append("0x%x: client %x %x, xlib %x %x" % (keysym, lower_a, upper_a, lower_b, upper_b))
            elif theirs_value == keysym:
                client_only += 1
            elif (ours_value == keysym) and (keysym not in defined) and (0x100 <= keysym <= 0xFFFF):
                xlib_gaps += 1
            else:
                wrong.append("0x%x: client %x %x, xlib %x %x" % (keysym, lower_a, upper_a, lower_b, upper_b))
    check("case of every keysym against Xlib", (len(ours) == len(theirs)) and (len(ours) > 0) and not wrong,
          "%d keysyms; %d cases that only the client changes, %d of Xlib's in keysyms that do not exist, %d wrong%s" %
          (len(ours), client_only, xlib_gaps, len(wrong), "".join("\n      " + line for line in wrong[:12])))


def events_checked(test, display, authority):
    """Real keys and buttons, sent through XTEST by xdotool, as the events mode decodes and translates them."""
    env = environment(display, authority)
    process = subprocess.Popen([test, "events", "200", "100"], env=env, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, text=True)
    window = process.stdout.readline().split()[1]
    time.sleep(0.5)
    script = [["xdotool", "windowfocus", "--sync", window], ["xdotool", "type", "--delay", "20", "aA1!"],
              ["xdotool", "key", "Return", "ctrl+a", "shift+Tab", "BackSpace"],
              ["xdotool", "mousemove", "--window", window, "30", "40"], ["xdotool", "click", "1"],
              ["xdotool", "click", "4"]]
    for words in script:
        run(words, env)
    time.sleep(0.5)
    output = process.communicate(input="", timeout=30)[0]
    presses = [line for line in output.splitlines() if line.startswith("event 2 ")]
    pairs = [(re.search(r"keysym (0x[0-9a-f]+|0)", line).group(1), line.split("text")[1].split()) for line in presses]
    # the keys pressed, the modifiers among them included, with the keysym and the text of each
    wanted = [("0x61", ["61"]), ("0x41", ["41"]), ("0x31", ["31"]), ("0x21", ["21"]), ("0xff0d", ["0d"]),
              ("0x61", ["01"]), ("0xfe20", []), ("0xff08", ["08"])]
    seen = [pair for pair in pairs if pair[0] not in ("0xffe1", "0xffe3")]
    check("key events through XTEST", seen == wanted, "seen %s" % seen)
    moved = any(line.startswith("event 6 ") and " x 30 y 40 " in line for line in output.splitlines())
    check("motion event at 30, 40", moved)
    button = [line for line in output.splitlines() if line.startswith("event 4 ")]
    check("button events 1 and 4", [line.split()[3] for line in button] == ["1", "4"], "seen %s" % button)


def main():
    if len(sys.argv) != 5:
        sys.exit("usage: x11_wire_test.py <x11_wire_test> <x11_xlib_keys> <x11_xlib_case> <keysymdef.h>")
    test, reference, case_reference, keysymdef = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4]
    case_checked(test, case_reference, keysymdef)
    for tool in ("Xvfb", "xauth", "xdpyinfo", "xwd", "xdotool"):
        if shutil.which(tool) is None:
            sys.exit("the check needs %s" % tool)
    number = free_display()
    display = ":%d" % number
    folder = tempfile.mkdtemp(prefix="x11_wire_test_")
    authority = os.path.join(folder, "authority")
    wrong = os.path.join(folder, "wrong")
    cookie = secrets.token_hex(16)
    for path, value in ((authority, cookie), (wrong, secrets.token_hex(16))):
        subprocess.run(["xauth", "-f", path, "add", display, "MIT-MAGIC-COOKIE-1", value], check=True,
                       env={"PATH": os.environ.get("PATH", "")})
    # a screen wider than the widest image of the checks, which xwd reads only where it is on the screen
    server = subprocess.Popen(["Xvfb", display, "-screen", "0", "4352x1024x24", "-auth", authority, "-listen", "tcp"],
                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                              env={"PATH": os.environ.get("PATH", "")})
    try:
        for _ in range(100):
            if os.path.exists("/tmp/.X11-unix/X%d" % number):
                break
            time.sleep(0.05)
        time.sleep(0.3)
        displays_checked(test, number, authority)
        code, out = run([test, "connect"], environment(display, wrong))
        check("a cookie that the server does not hold is refused", code == 2, out.strip())
        no_display = dict(os.environ)
        no_display.pop("DISPLAY", None)
        no_display["XAUTHORITY"] = authority
        code, out = run([test, "connect"], no_display)
        check("no DISPLAY opens nothing", code == 2, out.strip())
        screen_checked(test, display, authority)
        keys_checked(test, reference, display, authority)
        window_checked(test, environment(display, authority), 64, 32)
        window_checked(test, environment(display, authority), 1280, 800)
        window_checked(test, environment(display, authority), 4096, 3)
        copy_checked(test, environment(display, authority), 64, 32)
        copy_checked(test, environment(display, authority), 640, 400)
        code, out = run([test, "calls"], environment(display, authority))
        check("requests with replies", code == 0, "\n      ".join([""] + out.strip().splitlines()))
        events_checked(test, display, authority)
    finally:
        server.send_signal(signal.SIGTERM)
        server.wait(timeout=10)
        shutil.rmtree(folder, ignore_errors=True)
    # the line that harness.py run counts the checks of a suite from
    print("%d checks, %d failed" % (len(CHECKS), len(FAILURES)))
    sys.exit(1 if FAILURES else 0)


main()
