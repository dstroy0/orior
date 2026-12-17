# orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
# SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
"""harness_png.py: rows of RGB pixels, made from a system's raw bytes, scaled, and written as a PNG file. The Windows
side (harness_win32.py) and the X11 side (harness_x11.py) both read the screen into these rows. Thus one file holds
them, and it loads no system library."""

import struct
import zlib


def rows_of_bgra(width, height, raw):
    """Rows of RGB bytes from a bitmap's BGRA bytes, each channel moved by one slice."""
    rgb = bytearray(width * height * 3)
    rgb[0::3] = raw[2::4]
    rgb[1::3] = raw[1::4]
    rgb[2::3] = raw[0::4]
    stride = width * 3
    return [bytes(rgb[row * stride : (row + 1) * stride]) for row in range(height)]


def rows_scaled(rows, scale):
    """The rows drawn `scale` times larger, every pixel kept square."""
    scaled = []
    for row in rows:
        line = b"".join(row[at : at + 3] * scale for at in range(0, len(row), 3))
        scaled.extend([line] * scale)
    return scaled


def png_written(path, rows):
    """Rows of RGB bytes written as a PNG file."""
    height = len(rows)
    width = len(rows[0]) // 3 if rows else 0

    def chunk(type, body):
        return struct.pack(">I", len(body)) + type + body + struct.pack(">I", zlib.crc32(type + body) & 0xFFFFFFFF)

    filtered = b"".join(b"\x00" + row for row in rows)
    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        out.write(chunk(b"IDAT", zlib.compress(filtered, 9)))
        out.write(chunk(b"IEND", b""))
