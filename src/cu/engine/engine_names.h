// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// engine_names.h: the name that a member of a parent takes on the file system the bridge writes to. A crystal holds
// each member's name as its source had it. Windows refuses some characters in a name that Linux takes. The Windows
// bridge thus writes each of them as the character U+F000 plus its value, as Cygwin and WSL do. Those tools read the
// name back as the crystal holds it, and the map loses no character
#ifndef ENGINE_NAMES_H
#define ENGINE_NAMES_H

// 1 where the bridge writes names for Windows. A check of the map sets it on any host
#ifndef ENGINE_NAMES_WINDOWS
#if defined(_WIN32)
#define ENGINE_NAMES_WINDOWS 1
#else
#define ENGINE_NAMES_WINDOWS 0
#endif
#endif

// 1 where `byte` parts a member's name. The slash and the backslash both do, as the bridge refuses ".." between either
static inline int engine_name_parts(char byte)
{
    return (byte == '/') || (byte == '\\');
}

// The bytes that the file system takes for the byte at `at` of the member name `name` of `length` bytes, into `out`,
// and their count. On Windows a byte that Windows refuses counts 3: the UTF-8 of U+F000 plus the byte. Windows
// refuses a control byte, one of <>:"|?*, and a dot or a space that ends a part. A part of one dot stays, as Cygwin
// keeps it. Where the map is off, or for any other byte, the byte is itself
static inline unsigned int engine_name_placed(const char *name, unsigned long long length, unsigned long long at,
                                              unsigned char out[3])
{
    const unsigned char byte = (unsigned char)name[at];
    const int ends_part = ((at + 1ULL) == length) || engine_name_parts(name[at + 1ULL]);
    const int starts_part = (at == 0ULL) || engine_name_parts(name[at - 1ULL]);
    const int refused = (byte < 0x20u) || (byte == '<') || (byte == '>') || (byte == ':') || (byte == '"') ||
                        (byte == '|') || (byte == '?') || (byte == '*') ||
                        (ends_part && ((byte == ' ') || ((byte == '.') && !starts_part)));
    const int mapped = ENGINE_NAMES_WINDOWS && refused;
    // U+F000 plus a byte under 0x80 is 0xEF, then 0x80 with the byte's top bit, then 0x80 with its low 6 bits
    out[0] = mapped ? 0xEFu : byte;
    out[1] = (unsigned char)(0x80u | (byte >> 6u));
    out[2] = (unsigned char)(0x80u | (byte & 0x3Fu));
    return mapped ? 3u : 1u;
}

#endif
