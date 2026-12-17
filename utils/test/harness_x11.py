# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness_x11.py: the harness's hands on an X11 display, the counterpart of harness_win32.py. Each call has the name,
the arguments and the answer of the Windows call that does the same job. Thus a caller takes one module or the other
by the system, and calls it the same way (harness_window.screen()).

The module speaks the X11 core protocol over the display's socket itself, as the window's own x11_wire.c does, with
no Xlib. It needs nothing past Python's standard library and an X server. Two extensions of the server answer what the
core protocol cannot. X-Resource names the process that owns a window, as GetWindowThreadProcessId does. RandR names
the monitors and their areas. Xvfb has both.

A key goes to the window as an event of its own queue, as harness_win32.keys_sent posts its messages. The event
carries the modifiers down in its state, the window needs no focus, and nothing reaches another window. A character
that no key of the keyboard types gets a spare keycode for as long as it takes to type it, as xdotool does.

The calls processes, image_path, alive and ended read /proc. Thus they answer as Windows' do."""

import os
import signal
import socket
import struct
import time

# the screen's rows and their PNG, shared with the Windows side
from harness_png import png_written, rows_of_bgra, rows_scaled  # noqa: F401

# the core requests that this module makes, by their opcodes in the protocol's own table
GET_WINDOW_ATTRIBUTES, CONFIGURE_WINDOW, GET_GEOMETRY, QUERY_TREE = 3, 12, 14, 15
INTERN_ATOM, GET_ATOM_NAME, GET_PROPERTY, SEND_EVENT = 16, 17, 20, 25
TRANSLATE_COORDINATES, GET_INPUT_FOCUS, GET_IMAGE, QUERY_EXTENSION = 40, 43, 73, 98
CHANGE_KEYBOARD_MAPPING, GET_KEYBOARD_MAPPING, GET_MODIFIER_MAPPING = 100, 101, 119
KEY_PRESS, KEY_RELEASE, CLIENT_MESSAGE = 2, 3, 33
# the minor opcodes of the two extensions: X-Resource's QueryVersion and QueryClientIds, RandR's QueryVersion and
# GetMonitors
XRES_QUERY_VERSION, XRES_QUERY_CLIENT_IDS, XRES_CLIENT_ID_PID_MASK = 0, 4, 2
RANDR_QUERY_VERSION, RANDR_GET_MONITORS = 0, 42
MAP_STATE_VIEWABLE = 2
Z_PIXMAP = 2
# ConfigureWindow's value bits, and the stack mode that puts a window above its siblings
CONFIG_X, CONFIG_Y, CONFIG_STACK_MODE, STACK_ABOVE = 0x01, 0x02, 0x40, 0
SUBSTRUCTURE_MASKS = 0x00180000
SHIFT_MASK, CONTROL_MASK = 0x01, 0x04
# the modifier bits by their index in GetModifierMapping's table: Shift, Lock, Control, then Mod1 to Mod5
MODIFIER_BITS = [1 << index for index in range(8)]


class XError(Exception):
    """An error of the server for one request: its code and the request's opcodes."""


class Display:
    """One connection to an X server, with its first screen."""

    def __init__(self, name=None):
        name = name or os.environ.get("DISPLAY", "")
        if not name:
            raise SystemExit("DISPLAY names no X server: run under xvfb-run, or name the display")
        host, _, rest = name.rpartition(":")
        self.number = rest.split(".")[0]
        if host in ("", "unix"):
            self.sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
            self.sock.connect("/tmp/.X11-unix/X%s" % self.number)
        else:
            self.sock = socket.create_connection((host, 6000 + int(self.number)))
        self.sequence = 0
        self.atoms = {}
        self.extensions = {}
        self._setup(host)

    def _cookie(self, host):
        """The MIT-MAGIC-COOKIE-1 for this display from the authority file, or None where it holds none."""
        path = os.environ.get("XAUTHORITY") or os.path.join(os.path.expanduser("~"), ".Xauthority")
        try:
            raw = open(path, "rb").read()
        except OSError:
            return None
        here = socket.gethostname().encode()
        at = 0
        while at + 2 <= len(raw):
            family = struct.unpack_from(">H", raw, at)[0]
            at += 2
            fields = []
            for _ in range(4):
                length = struct.unpack_from(">H", raw, at)[0]
                fields.append(raw[at + 2 : at + 2 + length])
                at += 2 + length
            address, number, kind, data = fields
            local = family in (256, 65535) and (family == 65535 or address == here or host not in ("", "unix"))
            if kind == b"MIT-MAGIC-COOKIE-1" and number.decode() == self.number and local:
                return data
        return None

    def _setup(self, host):
        cookie = self._cookie(host)
        auth_name = b"MIT-MAGIC-COOKIE-1" if cookie else b""
        auth_data = cookie or b""
        head = struct.pack("<BxHHHHxx", 0x6C, 11, 0, len(auth_name), len(auth_data))
        self.sock.sendall(head + _padded(auth_name) + _padded(auth_data))
        status, reason_length, _, _, length = struct.unpack("<BBHHH", self._read(8))
        body = self._read(length * 4)
        if status != 1:
            # a refusal's reason comes first in its body, its length in the second byte of the head
            reason = body[:reason_length] if status == 0 else body
            raise SystemExit("the X server refused the connection: %s" % reason.decode("latin-1", "replace").strip("\x00"))
        (self.id_base, self.id_mask, vendor_length, formats, self.image_order) = (
            struct.unpack_from("<I", body, 4)[0], struct.unpack_from("<I", body, 8)[0],
            struct.unpack_from("<H", body, 16)[0], body[21], body[22])
        self.min_keycode, self.max_keycode = body[26], body[27]
        at = 32 + _pad(vendor_length)
        self.bits_per_pixel = {}
        for _ in range(formats):
            self.bits_per_pixel[body[at]] = body[at + 1]
            at += 8
        self.root, = struct.unpack_from("<I", body, at)
        self.width, self.height = struct.unpack_from("<HH", body, at + 20)
        self.depth = body[at + 38]

    def _read(self, count):
        out = b""
        while len(out) < count:
            part = self.sock.recv(count - len(out))
            if not part:
                raise SystemExit("the X server closed the connection")
            out += part
        return out

    def request(self, opcode, data, body, reply=True):
        """One request sent, and its reply's 32 bytes and the rest read where it has one. An event read on the way
        passes. An error for this request raises XError."""
        message = struct.pack("<BBH", opcode, data, (4 + len(body) + 3) // 4) + _padded(body)
        self.sock.sendall(message)
        self.sequence = (self.sequence + 1) & 0xFFFF
        if not reply:
            return None
        return self._answer(self.sequence, opcode)

    def _answer(self, wanted, opcode):
        while True:
            head = self._read(32)
            kind, sequence = head[0], struct.unpack_from("<H", head, 2)[0]
            if kind == 0:
                if sequence == wanted:
                    raise XError("X error %d of request %d" % (head[1], opcode))
                continue
            if kind == 1:
                extra = self._read(struct.unpack_from("<I", head, 4)[0] * 4)
                if sequence == wanted:
                    return head + extra
                continue
            # an event, as the MappingNotify that every client gets after a change of the keyboard

    def synced(self):
        """Every request before this one done, and an error of one of them raised: a round trip through
        GetInputFocus."""
        self.request(GET_INPUT_FOCUS, 0, b"")

    def atom(self, name):
        if name not in self.atoms:
            encoded = name.encode()
            answer = self.request(INTERN_ATOM, 0, struct.pack("<HH", len(encoded), 0) + encoded)
            self.atoms[name] = struct.unpack_from("<I", answer, 8)[0]
        return self.atoms[name]

    def atom_name(self, atom):
        answer = self.request(GET_ATOM_NAME, 0, struct.pack("<I", atom))
        length = struct.unpack_from("<H", answer, 8)[0]
        return answer[32 : 32 + length].decode("latin-1")

    def extension(self, name):
        """The major opcode of the extension `name`, or 0 where the server has none."""
        if name not in self.extensions:
            encoded = name.encode()
            answer = self.request(QUERY_EXTENSION, 0, struct.pack("<HH", len(encoded), 0) + encoded)
            self.extensions[name] = answer[9] if answer[8] else 0
        return self.extensions[name]

    def property(self, window, name, kind=0):
        """(format, bytes) of a window's property, or (0, b"") where it has none."""
        answer = self.request(GET_PROPERTY, 0, struct.pack("<IIIII", window, self.atom(name), kind, 0, 65536))
        form, length = answer[1], struct.unpack_from("<I", answer, 16)[0]
        return form, answer[32 : 32 + length * max(form, 8) // 8]

    def attributes(self, window):
        """(map state, override redirect) of a window."""
        answer = self.request(GET_WINDOW_ATTRIBUTES, 0, struct.pack("<I", window))
        return answer[26], answer[27]

    def tree(self, window):
        """(parent, children bottom to top) of a window."""
        answer = self.request(QUERY_TREE, 0, struct.pack("<I", window))
        parent, count = struct.unpack_from("<I", answer, 12)[0], struct.unpack_from("<H", answer, 16)[0]
        return parent, list(struct.unpack_from("<%dI" % count, answer, 32))

    def send(self, window, event, mask=0):
        """`event`, 32 bytes, sent to `window`. With no mask it goes to the client that made the window."""
        self.request(SEND_EVENT, 0, struct.pack("<II", window, mask) + event, reply=False)


def _pad(count):
    return (count + 3) & ~3


def _padded(data):
    return data + b"\x00" * (_pad(len(data)) - len(data))


_display = None


def _x():
    global _display
    if _display is None:
        _display = Display()
    return _display


def owner(window):
    """The process id of the client that made `window`, as the server knows it through X-Resource, or 0."""
    x = _x()
    major = x.extension("X-Resource")
    if not major:
        raise SystemExit("the X server has no X-Resource extension, which names a window's process")
    if not getattr(x, "xres_ready", False):
        x.request(major, XRES_QUERY_VERSION, struct.pack("<BBxx", 1, 2))
        x.xres_ready = True
    answer = x.request(major, XRES_QUERY_CLIENT_IDS, struct.pack("<III", 1, window, XRES_CLIENT_ID_PID_MASK))
    count = struct.unpack_from("<I", answer, 8)[0]
    at = 32
    for _ in range(count):
        _client, mask, length = struct.unpack_from("<III", answer, at)
        if mask & XRES_CLIENT_ID_PID_MASK and length >= 4:
            return struct.unpack_from("<I", answer, at + 12)[0]
        at += 12 + length
    return 0


def _title(window):
    form, data = _x().property(window, "_NET_WM_NAME")
    if form == 8 and data:
        return data.decode("utf-8", "replace")
    form, data = _x().property(window, "WM_NAME")
    return data.decode("latin-1") if form == 8 else ""


def _transient_for(window):
    form, data = _x().property(window, "WM_TRANSIENT_FOR")
    return struct.unpack_from("<I", data)[0] if form == 32 and len(data) >= 4 else 0


def _top_levels():
    """Each viewable top-level window that is no override-redirect window, top to bottom. That is a child of the root,
    or the child that a window manager's frame holds. An override-redirect window is the counterpart of a tool window: the
    pointer's surface is one."""
    x = _x()
    found = []
    for child in reversed(x.tree(x.root)[1]):
        try:
            state, override = x.attributes(child)
            if state != MAP_STATE_VIEWABLE or override:
                continue
            if _x().property(child, "WM_STATE")[0] or _title(child):
                found.append(child)
                continue
            # a frame of a window manager holds the window that the client made
            for inner in reversed(x.tree(child)[1]):
                if x.attributes(inner)[0] == MAP_STATE_VIEWABLE:
                    found.append(inner)
        except XError:
            continue
    return found


def main_window(process_id):
    """(window, title) of a process's main window: its viewable top-level window that is transient for no other, or
    (0, "") where it has none yet."""
    for window in _top_levels():
        try:
            if owner(window) == process_id and not _transient_for(window):
                return window, _title(window)
        except XError:
            continue
    return 0, ""


def titled_window(process_id, wanted):
    """(window, title) of a process's viewable window whose title is `wanted`, owned or not, or (0, "")."""
    for window in _top_levels():
        try:
            if owner(window) == process_id and _title(window) == wanted:
                return window, wanted
        except XError:
            continue
    return 0, ""


def windows_of(process_id):
    """Each viewable top-level window of a process that is no override-redirect window, top to bottom."""
    found = []
    for window in _top_levels():
        try:
            if owner(window) == process_id:
                found.append(window)
        except XError:
            continue
    return found


def _closed(window):
    """`window` asked to close as its close box asks it: WM_DELETE_WINDOW in a WM_PROTOCOLS message."""
    x = _x()
    event = struct.pack("<BBHII", CLIENT_MESSAGE, 32, 0, window, x.atom("WM_PROTOCOLS"))
    event += struct.pack("<5I", x.atom("WM_DELETE_WINDOW"), 0, 0, 0, 0)
    x.send(window, event)


def dialogs_closed(process_id):
    """Each viewable dialog of the system that a process opened, asked to close as its close box asks it. On X11 such
    a dialog belongs to another client, as the desktop portal's picker does, and is transient for a window of the
    process. The count of them."""
    ours = set(windows_of(process_id))
    found = []
    for window in _top_levels():
        try:
            if _transient_for(window) in ours and owner(window) != process_id:
                found.append(window)
        except XError:
            continue
    for window in found:
        _closed(window)
    if found:
        _x().synced()
    return len(found)


def _frame(window):
    """The window, or the frame of a window manager that holds it: the ancestor that is a child of the root."""
    x = _x()
    while True:
        parent = x.tree(window)[0]
        if parent in (0, x.root):
            return window
        window = parent


def window_rect(handle):
    """(left, top, right, bottom) of a window with its frame, on the screen."""
    x = _x()
    frame = _frame(handle)
    answer = x.request(TRANSLATE_COORDINATES, 0, struct.pack("<IIhh", frame, x.root, 0, 0))
    left, top = struct.unpack_from("<hh", answer, 12)
    geometry = x.request(GET_GEOMETRY, 0, struct.pack("<I", frame))
    width, height, border = struct.unpack_from("<HHH", geometry, 16)
    return left, top, left + width + 2 * border, top + height + 2 * border


def window_moved(handle, left, top):
    """The window moved so its frame's corner is at (left, top), its size kept."""
    _configure(_frame(handle), CONFIG_X | CONFIG_Y, [left, top])


def _configure(window, mask, values):
    x = _x()
    body = struct.pack("<IHxx", window, mask) + b"".join(struct.pack("<i", value) for value in values)
    x.request(CONFIGURE_WINDOW, 0, body, reply=False)
    x.synced()


def window_topmost(handle):
    """The window put above every other window. A window manager also gets _NET_WM_STATE_ABOVE, which keeps it there.
    The window that has the focus keeps it."""
    x = _x()
    event = struct.pack("<BBHII", CLIENT_MESSAGE, 32, 0, handle, x.atom("_NET_WM_STATE"))
    event += struct.pack("<5I", 1, x.atom("_NET_WM_STATE_ABOVE"), 0, 1, 0)
    x.send(x.root, event, SUBSTRUCTURE_MASKS)
    _configure(_frame(handle), CONFIG_STACK_MODE, [STACK_ABOVE])


def window_raised(handle):
    """The window put above every other window. The window that has the focus keeps it."""
    _configure(_frame(handle), CONFIG_STACK_MODE, [STACK_ABOVE])


def displays():
    """{monitor name: (left, top, right, bottom) of its area}, every monitor as RandR names it. A server without
    RandR 1.5 has one area, the screen, under the name `screen`."""
    x = _x()
    major = x.extension("RANDR")
    if major:
        version = x.request(major, RANDR_QUERY_VERSION, struct.pack("<II", 1, 5))
        if struct.unpack_from("<II", version, 8) >= (1, 5):
            answer = x.request(major, RANDR_GET_MONITORS, struct.pack("<IBxxx", x.root, 1))
            count = struct.unpack_from("<I", answer, 12)[0]
            areas = {}
            at = 32
            for _ in range(count):
                name, _primary, _automatic, outputs, left, top, width, height = struct.unpack_from("<IBBHhhHH", answer, at)
                areas[x.atom_name(name)] = (left, top, left + width, top + height)
                at += 24 + 4 * outputs
            if areas:
                return areas
    return {"screen": (0, 0, x.width, x.height)}


def display_names():
    """The monitors' names in RandR's order, the first the one that --monitor 1 names."""
    return list(displays())


def screen_pixels(left, top, width, height, handle=None):
    """The screen's pixels from (left, top), width by height, as rows of RGB bytes. With a window's `handle`, the
    window's own pixels from its top-left. X11 keeps no copy of a covered window. Thus a part that another window
    covers reads as the screen shows it."""
    x = _x()
    if handle:
        return rows_of_bgra(width, height, _image(handle, 0, 0, width, height))
    try:
        return rows_of_bgra(width, height, _image(x.root, left, top, width, height))
    except XError:
        # A rootless server, as XWayland under a Wayland desktop, has no picture of its root: each window keeps its
        # own. The area is then each viewable top-level window's picture laid over the next, bottom to top, on black.
        # A window of the Wayland desktop itself is no X window, and is not in it
        return rows_of_bgra(width, height, _composed(left, top, width, height))


def _image(drawable, left, top, width, height):
    """The BGRA bytes of a drawable's area, 4 a pixel in LSB order."""
    x = _x()
    answer = x.request(GET_IMAGE, Z_PIXMAP, struct.pack("<IhhHHI", drawable, left, top, width, height, 0xFFFFFFFF))
    depth = answer[1]
    if x.bits_per_pixel.get(depth) != 32 or x.image_order != 0:
        raise SystemExit("the screen's depth %d reads as %s bits a pixel; this reads 32 in LSB order" %
                         (depth, x.bits_per_pixel.get(depth)))
    return answer[32 : 32 + width * height * 4]


def _composed(left, top, width, height):
    """The area's BGRA bytes from the viewable top-level windows, bottom to top, each clipped to the area."""
    canvas = bytearray(width * height * 4)
    for window in reversed(_top_levels()):
        try:
            frame = _frame(window)
            w_left, w_top, w_right, w_bottom = window_rect(window)
            x0, y0 = max(left, w_left), max(top, w_top)
            x1, y1 = min(left + width, w_right), min(top + height, w_bottom)
            if x0 >= x1 or y0 >= y1:
                continue
            part = _image(frame, x0 - w_left, y0 - w_top, x1 - x0, y1 - y0)
        except XError:
            continue
        span = (x1 - x0) * 4
        for row in range(y1 - y0):
            at = ((y0 - top + row) * width + (x0 - left)) * 4
            canvas[at : at + span] = part[row * span : (row + 1) * span]
    return bytes(canvas)


# keysyms of the keys that the window names, as harness_win32's KEY_NAMES holds its virtual keys
KEYSYMS = {"Left": 0xFF51, "Up": 0xFF52, "Right": 0xFF53, "Down": 0xFF54, "Home": 0xFF50, "End": 0xFF57,
           "PageUp": 0xFF55, "PageDown": 0xFF56, "Insert": 0xFF63, "Delete": 0xFFFF, "Backspace": 0xFF08,
           "Tab": 0xFF09, "Enter": 0xFF0D, "Escape": 0xFF1B, "Space": 0x0020, "Clear": 0xFF0B, "Pause": 0xFF13,
           "CapsLock": 0xFFE5, "NumLock": 0xFF7F, "ScrollLock": 0xFF14, "PrintScreen": 0xFF61, "ContextMenu": 0xFF67,
           "Shift": 0xFFE1, "Control": 0xFFE3, "Ctrl": 0xFFE3, "Alt": 0xFFE9, "Win": 0xFFEB, "Meta": 0xFFEB,
           "Super": 0xFFEB, "NumpadMultiply": 0xFFAA, "NumpadAdd": 0xFFAB, "NumpadSeparator": 0xFFAC,
           "NumpadSubtract": 0xFFAD, "NumpadDecimal": 0xFFAE, "NumpadDivide": 0xFFAF, "NumpadEnter": 0xFF8D,
           "BrowserBack": 0x1008FF26, "BrowserForward": 0x1008FF27, "BrowserRefresh": 0x1008FF29,
           "BrowserStop": 0x1008FF28, "BrowserSearch": 0x1008FF1B, "BrowserFavorites": 0x1008FF30,
           "BrowserHome": 0x1008FF18, "VolumeMute": 0x1008FF12, "VolumeDown": 0x1008FF11, "VolumeUp": 0x1008FF13,
           "MediaNext": 0x1008FF17, "MediaPrevious": 0x1008FF16, "MediaStop": 0x1008FF15,
           "MediaPlayPause": 0x1008FF14, "LaunchMail": 0x1008FF19, "LaunchMedia": 0x1008FF32,
           "LaunchApp1": 0x1008FF4A, "LaunchApp2": 0x1008FF4B,
           ";": 0x3B, "=": 0x3D, ",": 0x2C, "-": 0x2D, ".": 0x2E, "/": 0x2F, "`": 0x60, "[": 0x5B, "\\": 0x5C,
           "]": 0x5D, "'": 0x27}
for _number in range(1, 25):
    KEYSYMS["F%d" % _number] = 0xFFBE + _number - 1
for _digit in range(10):
    KEYSYMS["Numpad%d" % _digit] = 0xFFB0 + _digit
    KEYSYMS[str(_digit)] = 0x30 + _digit
for _letter in range(26):
    KEYSYMS[chr(0x41 + _letter)] = 0x61 + _letter
# a Windows virtual key by its number, as a chord can name one, read as the keysym of the same key
VIRTUAL_KEYS = {0x25: 0xFF51, 0x26: 0xFF52, 0x27: 0xFF53, 0x28: 0xFF54, 0x24: 0xFF50, 0x23: 0xFF57, 0x21: 0xFF55,
                0x22: 0xFF56, 0x2D: 0xFF63, 0x2E: 0xFFFF, 0x08: 0xFF08, 0x09: 0xFF09, 0x0D: 0xFF0D, 0x1B: 0xFF1B,
                0x20: 0x20, 0x10: 0xFFE1, 0x11: 0xFFE3, 0x12: 0xFFE9, 0x5B: 0xFFEB, 0x5C: 0xFFEC, 0x5D: 0xFF67}
VIRTUAL_KEYS.update({0x70 + number: 0xFFBE + number for number in range(24)})
VIRTUAL_KEYS.update({0x60 + digit: 0xFFB0 + digit for digit in range(10)})
VIRTUAL_KEYS.update({0x30 + digit: 0x30 + digit for digit in range(10)})
VIRTUAL_KEYS.update({0x41 + letter: 0x61 + letter for letter in range(26)})
# the modifiers a chord names before its key, each by the keysym of its left key
MODIFIER_OF = {"Mod": 0xFFE3, "Ctrl": 0xFFE3, "Control": 0xFFE3, "Alt": 0xFFE9, "Shift": 0xFFE1, "Win": 0xFFEB,
               "Meta": 0xFFEB, "Super": 0xFFEB}


def _keyboard():
    """(keysyms per keycode, {keycode: its keysyms}, {keycode: its modifier bit}) of the server's keyboard."""
    x = _x()
    count = x.max_keycode - x.min_keycode + 1
    answer = x.request(GET_KEYBOARD_MAPPING, 0, struct.pack("<BBxx", x.min_keycode, count))
    per = answer[1]
    syms = struct.unpack_from("<%dI" % (count * per), answer, 32)
    table = {x.min_keycode + code: syms[code * per : (code + 1) * per] for code in range(count)}
    modifiers = x.request(GET_MODIFIER_MAPPING, 0, b"")
    per_modifier = modifiers[1]
    bits = {}
    for index in range(8):
        for keycode in modifiers[32 + index * per_modifier : 32 + (index + 1) * per_modifier]:
            if keycode:
                bits[keycode] = MODIFIER_BITS[index]
    return per, table, bits


def _keycode(table, keysym):
    """(keycode, Shift needed) of the key that types `keysym` with no modifier past Shift, or (0, False)."""
    for keycode, syms in sorted(table.items()):
        if syms and syms[0] == keysym:
            return keycode, False
    for keycode, syms in sorted(table.items()):
        if len(syms) > 1 and syms[1] == keysym:
            return keycode, True
    return 0, False


def _keysym_of(character):
    point = ord(character)
    return point if (0x20 <= point <= 0x7E) or (0xA0 <= point <= 0xFF) else 0x01000000 | point


def _chord(name):
    """(modifier keysyms, the key's keysym or None) of a chord, as harness_win32's _chord reads it. A character that
    no key types alone, or with Shift, is None, and goes as a character."""
    if name == "+":
        head, key = "", "+"
    elif name.endswith("++"):
        head, key = name[:-2], "+"
    else:
        head, _, key = name.rpartition("+")
    parts = head.split("+") if head else []
    modifiers = []
    for part in parts:
        if part not in MODIFIER_OF:
            raise SystemExit("no modifier is named %s in %s" % (part, name))
        modifiers.append(MODIFIER_OF[part])
    if key in KEYSYMS and len(key) > 1:
        return modifiers, KEYSYMS[key]
    if key.lower().startswith("0x") and len(key) > 2:
        virtual = int(key, 16) & 0xFF
        if virtual not in VIRTUAL_KEYS:
            raise SystemExit("no key of X11 stands for the virtual key %s" % key)
        return modifiers, VIRTUAL_KEYS[virtual]
    if len(key) == 1 and modifiers and key.upper() in KEYSYMS and key.isalnum():
        # a character or a digit in a chord is its key, the case the chord's Shift gives it
        return modifiers, KEYSYMS[key.upper()]
    if len(key) == 1:
        return modifiers, _keysym_of(key)
    raise SystemExit("no key is named %s" % name)


def _key_event(kind, keycode, window, state):
    x = _x()
    return struct.pack("<BBHIIIIhhhhHBx", kind, keycode, 0, 0, x.root, window, 0, 0, 0, 0, 0, state, 1)


def _pressed(window, keycodes_and_bits, keycode, state_before):
    """The modifiers down in order, the key down and up with every one of them in its state, then the modifiers up."""
    x = _x()
    state = state_before
    for modifier_code, bit in keycodes_and_bits:
        x.send(window, _key_event(KEY_PRESS, modifier_code, window, state))
        state |= bit
    x.send(window, _key_event(KEY_PRESS, keycode, window, state))
    x.synced()
    # the window translates the key while it reads it down
    time.sleep(0.03)
    x.send(window, _key_event(KEY_RELEASE, keycode, window, state))
    for modifier_code, bit in reversed(keycodes_and_bits):
        state &= ~bit
        x.send(window, _key_event(KEY_RELEASE, modifier_code, window, state))
    x.synced()


def keys_sent(handle, names, repeats=0):
    """The keys `names` pressed in the window as the keyboard presses them. Each is a chord that the window names, as
    Mod+Shift+Z, F5 or Right. It can also be a Windows virtual key by its number, as 0x5B, or one character.

    The modifiers go down first, each a key event, and the key's event carries them all in its state. The modifiers go
    up after it. A character that no key types alone or with Shift goes as the character itself. So does one in a
    chord whose key no keyboard key holds.

    Each event goes to the window's own queue. The window needs no focus, and nothing reaches another window."""
    if repeats:
        raise SystemExit("the repeats of a key held down go to the window on Windows alone")
    _per, table, bits = _keyboard()
    for name in names:
        modifiers, keysym = _chord(name)
        keycode, shifted = _keycode(table, keysym)
        if not keycode:
            chars_sent(handle, name if len(name) == 1 else (name.rpartition("+")[2] or "+"))
            continue
        held = []
        for modifier in modifiers + ([0xFFE1] if shifted and 0xFFE1 not in modifiers else []):
            modifier_code, _ = _keycode(table, modifier)
            if not modifier_code:
                raise SystemExit("the keyboard holds no key for the modifier %#x" % modifier)
            held.append((modifier_code, bits.get(modifier_code, 0)))
        _pressed(handle, held, keycode, 0)
    return True


def chars_sent(handle, text):
    """Each character of `text` typed into the window. A character that a key of the keyboard types, alone or with
    Shift, goes on that key, as a person types it. Any other goes on a spare keycode, one that holds no keysym. It
    stays there for as long as its press takes, and the keycode is spare again after. The window reads the keyboard again after the
    MappingNotify that each change brings."""
    x = _x()
    per, table, bits = _keyboard()
    spare = 0
    for character in text:
        keysym = _keysym_of(character)
        keycode, shifted = _keycode(table, keysym)
        if keycode:
            shift = _keycode(table, 0xFFE1)[0]
            _pressed(handle, [(shift, bits.get(shift, SHIFT_MASK))] if shifted else [], keycode, 0)
            time.sleep(0.005)
            continue
        spare = spare or next((code for code, syms in sorted(table.items(), reverse=True) if not any(syms)), 0)
        if not spare:
            raise SystemExit("the keyboard holds no spare keycode to type a character with")
        x.request(CHANGE_KEYBOARD_MAPPING, 1, struct.pack("<BBxx", spare, per) +
                  struct.pack("<%dI" % per, *([keysym, keysym] + [0] * (per - 2))), reply=False)
        x.synced()
        # the window reads the keyboard again only once its MappingNotify comes before the key
        time.sleep(0.05)
        _pressed(handle, [], spare, 0)
        time.sleep(0.05)
    if spare:
        x.request(CHANGE_KEYBOARD_MAPPING, 1, struct.pack("<BBxx", spare, per) +
                  struct.pack("<%dI" % per, *([0] * per)), reply=False)
        x.synced()
    return True


def client_size(handle):
    """(width, height) of a window, which draws its own frame."""
    geometry = _x().request(GET_GEOMETRY, 0, struct.pack("<I", handle))
    return struct.unpack_from("<HH", geometry, 16)


def mouse_reported(handle, x, y):
    """One report of a mouse over x, y of the window, sent to its queue as a motion. The window does its own hit test
    on X11. The system's cursor does not move."""
    pointer_moved(handle, [(x, y)], 0.0)


# each key that the harness presses by name, with its keysym, as harness_win32's KEY_NAMES holds its virtual keys
KEY_NAMES = {name: (keysym, 0) for name, keysym in KEYSYMS.items()}


def processes():
    """Every process running: (id, parent id, program file name)."""
    found = []
    for entry in os.listdir("/proc"):
        if not entry.isdigit():
            continue
        try:
            with open("/proc/%s/stat" % entry, encoding="latin-1") as stat:
                text = stat.read()
        except OSError:
            continue
        name = text[text.index("(") + 1 : text.rindex(")")]
        parent = int(text[text.rindex(")") + 2 :].split()[1])
        try:
            name = os.path.basename(os.readlink("/proc/%s/exe" % entry))
        except OSError:
            pass
        found.append((int(entry), parent, name))
    return found


def image_path(process_id):
    """The full path of a process's program, or an empty string where the system does not answer for the process."""
    try:
        return os.readlink("/proc/%d/exe" % process_id)
    except OSError:
        return ""


def alive(process_id):
    try:
        os.kill(process_id, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def ended(process_id, wait_ms=5000):
    """The process ended and waited for. True where it no longer runs."""
    try:
        os.kill(process_id, signal.SIGKILL)
    except ProcessLookupError:
        return True
    until = time.time() + wait_ms / 1000
    while time.time() < until:
        try:
            if os.waitpid(process_id, os.WNOHANG)[0] == process_id:
                return True
        except ChildProcessError:
            pass
        if not alive(process_id) or _zombie(process_id):
            return True
        time.sleep(0.02)
    return not alive(process_id)


def _zombie(process_id):
    try:
        with open("/proc/%d/stat" % process_id, encoding="latin-1") as stat:
            text = stat.read()
        return text[text.rindex(")") + 2] == "Z"
    except OSError:
        return False


# the pointer's events, by their codes, and the buttons by their numbers: the wheel is buttons 4 to 7, a notch a press
BUTTON_PRESS, BUTTON_RELEASE, MOTION_NOTIFY = 4, 5, 6
BUTTONS = {"left": (1, 0x100), "middle": (2, 0x200), "right": (3, 0x400)}
WHEEL_DELTA = 120
# the units of a notch that the wheel turned short of a whole one, by window and direction, kept for the next turn
_wheel_kept = {}


def _pointer_event(kind, window, x, y, state, button=0):
    """A pointer event at x, y of `window`, its place on the screen with it."""
    d = _x()
    answer = d.request(TRANSLATE_COORDINATES, 0, struct.pack("<IIhh", window, d.root, x, y))
    root_x, root_y = struct.unpack_from("<hh", answer, 12)
    return struct.pack("<BBHIIIIhhhhHBx", kind, button, 0, 0, d.root, window, 0, root_x, root_y, x, y, state, 1)


def pointer_sent(handle, x, y, down, up, moved=(), button="left", held=()):
    """A press of `button`, left, right or middle, at x, y of the window, sent to its queue where `down`. Then the moves
    `moved` with the button down, and the release where `up`."""
    if held:
        raise SystemExit("modifiers held through a click go to the window on Windows alone")
    d = _x()
    number, held = BUTTONS[button]
    if down:
        d.send(handle, _pointer_event(BUTTON_PRESS, handle, x, y, 0, number))
    for to_x, to_y in moved:
        time.sleep(0.02)
        d.send(handle, _pointer_event(MOTION_NOTIFY, handle, to_x, to_y, held))
        x, y = to_x, to_y
    if up:
        time.sleep(0.02)
        d.send(handle, _pointer_event(BUTTON_RELEASE, handle, x, y, held, number))
    d.synced()


def pointer_moved(handle, places, pause):
    """The pointer moved over the window through `places`, with no button down, `pause` seconds between one and the
    next."""
    d = _x()
    for at, (x, y) in enumerate(places):
        if at:
            time.sleep(pause)
        d.send(handle, _pointer_event(MOTION_NOTIFY, handle, x, y, 0))
    d.synced()


def _notches(handle, x, y, count, button):
    d = _x()
    for _ in range(count):
        d.send(handle, _pointer_event(BUTTON_PRESS, handle, x, y, 0, button))
        d.send(handle, _pointer_event(BUTTON_RELEASE, handle, x, y, 0, button))
    d.synced()


def wheel_sent(handle, x, y, rows):
    """The wheel turned at x, y of the window by `rows` notches, toward the reader where positive. On X11 that is
    buttons 5 and 4, a press and a release a notch."""
    _notches(handle, x, y, abs(rows), 5 if rows > 0 else 4)
    return True


def wheel_units_sent(handle, x, y, units, across=False):
    """The wheel turned at x, y of the window by `units` of WHEEL_DELTA's 120 a notch, toward the reader where
    positive. X11's core protocol carries the wheel in whole notches alone. Thus a part of a notch waits with the
    window's units. The turns that follow make a whole one, as a free wheel's notches come on X11. `across` turns
    the sideways wheel, to the right where positive: buttons 7 and 6."""
    key = (handle, across)
    total = _wheel_kept.get(key, 0) + units
    whole = int(total / WHEEL_DELTA)
    _wheel_kept[key] = total - whole * WHEEL_DELTA
    if across:
        _notches(handle, x, y, abs(whole), 7 if whole > 0 else 6)
    else:
        _notches(handle, x, y, abs(whole), 5 if whole > 0 else 4)
    return True


def _xtest(kind, detail, x=0, y=0):
    """One input of the system's own devices through XTEST, as a person's mouse gives it. That is a motion to x, y of
    the screen (relative where `detail` is 1), or a button's press or release."""
    d = _x()
    major = d.extension("XTEST")
    if not major:
        raise SystemExit("the X server has no XTEST extension, which moves the system's own pointer")
    # a place on the screen is whole pixels: a hand's path computes it in fractions
    d.request(major, 2, struct.pack("<BBxxIIxxxxxxxxhhxxxxxxxB", kind, detail, 0, d.root if kind == MOTION_NOTIFY else 0,
                                    int(round(x)), int(round(y)), 0), reply=False)
    d.synced()


def cursor_set(x, y):
    """The system's own cursor moved to the screen point x, y, as a person's mouse moves it."""
    _xtest(MOTION_NOTIFY, 0, x, y)


def mouse_nudged(dx, dy):
    """The system's mouse moved by dx, dy, as the device sends a motion: XTEST's relative motion."""
    _xtest(MOTION_NOTIFY, 1, dx, dy)


def cursor_click(x, y):
    """The system's own cursor moved to the screen point x, y, and its left button pressed and let go there, as the
    mouse does. The input goes to the window under the cursor."""
    cursor_set(x, y)
    _xtest(BUTTON_PRESS, 1)
    _xtest(BUTTON_RELEASE, 1)


def process_tree(root_id):
    """The process and every process under it, ids, the root first."""
    every = processes()
    tree = [root_id]
    at = 0
    while at < len(tree):
        tree.extend(child for child, parent, _ in every if parent == tree[at] and child != tree[at] and child not in tree)
        at += 1
    return tree


def _stat(process_id):
    """The fields of /proc/<id>/stat after the program's name, or None."""
    try:
        with open("/proc/%d/stat" % process_id, encoding="latin-1") as stat:
            text = stat.read()
    except OSError:
        return None
    return text[text.rindex(")") + 2 :].split()


def processor_seconds(process_id):
    """The processor time that a process used, user and kernel, in seconds. None where the system does not answer for
    the process."""
    fields = _stat(process_id)
    if fields is None:
        return None
    # utime and stime, the 14th and 15th fields of stat, the 12th and 13th after the name and the state
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")


def thread_count(process_id):
    """The threads a process runs; 0 where it runs none."""
    fields = _stat(process_id)
    return int(fields[17]) if fields else 0


def handle_count(process_id):
    """The files a process holds open, the counterpart of Windows' handles. None where the system does not answer for
    the process."""
    try:
        return len(os.listdir("/proc/%d/fd" % process_id))
    except OSError:
        return None


def system_times():
    """(idle, kernel, user) seconds every processor of the system spent; the kernel time holds the idle time, as
    Windows counts it."""
    with open("/proc/stat", encoding="latin-1") as stat:
        fields = [int(word) for word in stat.readline().split()[1:]]
    tick = os.sysconf("SC_CLK_TCK")
    user, nice, system, idle, iowait, irq, softirq = fields[:7]
    return (idle + iowait) / tick, (system + irq + softirq + idle + iowait) / tick, (user + nice) / tick


def in_job(process_id):
    """(asked, in a job) for a process. On POSIX the counterpart of a job is the process group that a start makes.
    A detached program gets one. The process then sits in a group other than its parent's."""
    try:
        parent = int(_stat(process_id)[1])
        return True, os.getpgid(process_id) != os.getpgid(parent)
    except (OSError, TypeError, ValueError):
        return False, False


PAGE_BYTES = os.sysconf("SC_PAGE_SIZE")
# a region's state and type by Windows' numbers, as the window's commands read them. A region with no access keeps
# address space alone. It is the counterpart of a reserved one
MEM_COMMIT, MEM_RESERVE = 0x1000, 0x2000
MEM_PRIVATE, MEM_MAPPED, MEM_IMAGE = 0x20000, 0x40000, 0x1000000


def _maps(process_id):
    """Each line of /proc/<id>/maps: (start, end, permissions, path)."""
    found = []
    try:
        with open("/proc/%d/maps" % process_id, encoding="latin-1") as maps:
            for line in maps:
                parts = line.split(None, 5)
                start, end = (int(one, 16) for one in parts[0].split("-"))
                found.append((start, end, parts[1], parts[5].strip() if len(parts) > 5 else ""))
    except OSError:
        return []
    return found


def regions(process_id):
    """Every region of a process's address space: (base, allocation base, bytes, state, type, protect), as
    harness_win32.regions gives them. A file with execute rights in some region is an image. Each other file is a
    mapped file, and the rest is private. A file's regions share the allocation base of its first region. The protect is the
    region's permissions as /proc writes them."""
    lines = _maps(process_id)
    images = {path for _, _, perms, path in lines if path.startswith("/") and "x" in perms}
    first = {}
    found = []
    for start, end, perms, path in lines:
        filed = path.startswith("/")
        kind = MEM_IMAGE if path in images else MEM_MAPPED if filed else MEM_PRIVATE
        base = first.setdefault(path, start) if filed else start
        state = MEM_RESERVE if perms.startswith("---") else MEM_COMMIT
        found.append((start, base, end - start, state, kind, perms))
    return found


def mapped_names(process_id, addresses):
    """{address: the path of the file mapped there}, for each of `addresses` that a file backs."""
    named = {}
    for start, end, _perms, path in _maps(process_id):
        for address in addresses:
            if start <= address < end and path.startswith("/"):
                named[address] = path
    return named


def memory(process_id):
    """(private resident bytes, resident bytes, private bytes charged) of a process. They are the counterparts of
    Windows' private working set, working set and commit. smaps_rollup sums them: Private_Clean and Private_Dirty, Rss,
    and Anonymous with Swap. None where the system does not answer for the process."""
    fields = {}
    try:
        with open("/proc/%d/smaps_rollup" % process_id, encoding="latin-1") as rollup:
            for line in rollup:
                parts = line.split()
                if len(parts) >= 2 and parts[0].endswith(":") and parts[1].isdigit():
                    fields[parts[0][:-1]] = int(parts[1]) * 1024
    except OSError:
        return None
    private = fields.get("Private_Clean", 0) + fields.get("Private_Dirty", 0)
    return private, fields.get("Rss", 0), fields.get("Anonymous", 0) + fields.get("Swap", 0)


def resident_pages(process_id):
    """The virtual addresses of every page that a process holds resident, from bit 63 of each page's word in
    /proc/<id>/pagemap. The owner may read that bit with no further rights. Empty where the system does not answer."""
    pages = []
    try:
        with open("/proc/%d/pagemap" % process_id, "rb") as pagemap:
            for start, end, perms, _path in _maps(process_id):
                if perms.startswith("---"):
                    continue
                pagemap.seek((start // PAGE_BYTES) * 8)
                words = pagemap.read(((end - start) // PAGE_BYTES) * 8)
                for at in range(len(words) // 8):
                    if words[at * 8 + 7] & 0x80:
                        pages.append(start + at * PAGE_BYTES)
    except OSError:
        return []
    return pages


def gpu_engine_seconds(process_id):
    """The seconds that the GPU's 3D engine spent on a process's work. Its driver counts them for each open file of
    the GPU: drm-engine-render in /proc/<id>/fdinfo. That is the counterpart of Windows' GPU Engine counters of the 3D
    engine. The sum takes each client once, by its drm-client-id. None where the process holds no such file."""
    clients = {}
    try:
        names = os.listdir("/proc/%d/fdinfo" % process_id)
    except OSError:
        return None
    for name in names:
        try:
            with open("/proc/%d/fdinfo/%s" % (process_id, name), encoding="latin-1") as info:
                fields = dict(line.split(":", 1) for line in info if ":" in line)
        except OSError:
            continue
        if "drm-engine-render" in fields and "drm-client-id" in fields:
            clients[fields["drm-client-id"].strip()] = int(fields["drm-engine-render"].split()[0])
    return sum(clients.values()) / 1e9 if clients else None


def thread_seconds(process_id):
    """{thread id: (its name, the processor seconds it used)} of every thread of a process, from /proc/<id>/task."""
    found = {}
    try:
        tasks = os.listdir("/proc/%d/task" % process_id)
    except OSError:
        return found
    tick = os.sysconf("SC_CLK_TCK")
    for task in tasks:
        try:
            with open("/proc/%d/task/%s/stat" % (process_id, task), encoding="latin-1") as stat:
                text = stat.read()
        except OSError:
            continue
        name = text[text.index("(") + 1 : text.rindex(")")]
        fields = text[text.rindex(")") + 2 :].split()
        found[int(task)] = (name, (int(fields[11]) + int(fields[12])) / tick)
    return found
