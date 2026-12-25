// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// entry_names_check.c: the names that the bridge writes (entry_names.h), on both sides of ENGINE_NAMES_WINDOWS.
// The script builds the check once with the Windows map and once without it. With the map, each name of the check
// and each name of one byte 1 to 127 among other bytes must hold no byte that Windows refuses. No part may end in a
// dot or a space, save a part of one dot. Cygwin's reverse must read each name back to the crystal's bytes, and the
// named cases must give their bytes as written here. Without the map, every name must stay as it is.
//
//     utils/test/includes/compute/entry/entry_names_check.sh
#include "../../../../../includes/compute/entry/entry_names.h"
#include "../../../../../includes/platform/platform.h"

#define CHECK_NAME_BYTES 64u

static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static unsigned long long check_length(const char *text)
{
    unsigned long long length = 0ULL;
    while (text[length] != '\0')
    {
        length += 1ULL;
    }
    return length;
}

// the bridge's name into `out`. The return is its length
static unsigned long long check_placed(const char *name, unsigned long long length, unsigned char *out)
{
    unsigned long long written = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        written += engine_name_placed(name, length, at, out + written);
    }
    return written;
}

// 1 where Windows refuses `byte` anywhere in a name
static int check_refused(unsigned char byte)
{
    return (byte < 0x20u) || (byte == '<') || (byte == '>') || (byte == ':') || (byte == '"') || (byte == '|') ||
           (byte == '?') || (byte == '*');
}

// Cygwin's reverse: U+F000 plus a byte that Windows refuses, or a dot or a space, is that byte. It writes the name
// back into `out` and returns its length
static unsigned long long check_reversed(const unsigned char *placed, unsigned long long length, char *out)
{
    unsigned long long written = 0ULL;
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const int three = ((at + 2ULL) < length) && (placed[at] == 0xEFu) && ((placed[at + 1ULL] & 0xFEu) == 0x80u) &&
                          ((placed[at + 2ULL] & 0xC0u) == 0x80u);
        const unsigned char byte =
            three ? (unsigned char)(((placed[at + 1ULL] & 1u) << 6u) | (placed[at + 2ULL] & 0x3Fu)) : 0u;
        const int mapped = three && (check_refused(byte) || (byte == '.') || (byte == ' '));
        out[written] = mapped ? (char)byte : (char)placed[at];
        written += 1ULL;
        at += mapped ? 3ULL : 1ULL;
    }
    return written;
}

// 1 where Windows takes the written name. It holds no byte that Windows refuses. No part ends in a dot or a space,
// save "."
static int check_taken(const unsigned char *placed, unsigned long long length)
{
    int taken = 1;
    unsigned long long part = 0ULL;
    for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
    {
        const int end = (at == length) || (placed[at] == '/') || (placed[at] == '\\');
        taken = taken && ((at == length) || !check_refused(placed[at]));
        const int lone_dot = ((at - part) == 1ULL) && (placed[part] == '.');
        const int trails = end && (at > part) && ((placed[at - 1ULL] == '.') || (placed[at - 1ULL] == ' '));
        taken = taken && !(trails && !lone_dot);
        part = end ? (at + 1ULL) : part;
    }
    return taken;
}

static int check_same(const unsigned char *one, unsigned long long one_length, const char *other,
                      unsigned long long other_length)
{
    int same = one_length == other_length;
    for (unsigned long long at = 0ULL; same && (at < one_length); at += 1ULL)
    {
        same = one[at] == (unsigned char)other[at];
    }
    return same;
}

// The name as the bridge writes it against `expected`. With the map, Windows must take it, and it must
// read back
static int check_name(const char *name, const char *expected)
{
    const unsigned long long length = check_length(name);
    unsigned char placed[3u * CHECK_NAME_BYTES] = {0u};
    char back[3u * CHECK_NAME_BYTES] = {0};
    const unsigned long long written = check_placed(name, length, placed);
    const char *const wanted = ENGINE_NAMES_WINDOWS ? expected : name;
    int passed = check_same(placed, written, wanted, check_length(wanted));
    if (ENGINE_NAMES_WINDOWS)
    {
        const unsigned long long reversed = check_reversed(placed, written, back);
        passed =
            passed && check_taken(placed, written) && check_same((const unsigned char *)back, reversed, name, length);
    }
    return passed;
}

// Each byte 1 to 127 inside a part, at the end of a part, at the start of a name and alone. Each must give a name
// that Windows takes and that reads back, with the map. Without it each name must stay as it is
static int check_every_byte(void)
{
    int passed = 1;
    for (unsigned int byte = 1u; byte < 128u; byte += 1u)
    {
        const char shapes[4][4] = {{'a', (char)byte, 'z', '\0'},
                                   {'a', (char)byte, '/', 'z'},
                                   {(char)byte, '/', 'z', '\0'},
                                   {(char)byte, '\0', '\0', '\0'}};
        const unsigned long long lengths[4] = {3ULL, 4ULL, 3ULL, 1ULL};
        for (unsigned int shape = 0u; shape < 4u; shape += 1u)
        {
            unsigned char placed[3u * CHECK_NAME_BYTES] = {0u};
            char back[3u * CHECK_NAME_BYTES] = {0};
            const unsigned long long written = check_placed(shapes[shape], lengths[shape], placed);
            const unsigned long long reversed = check_reversed(placed, written, back);
            const int same = check_same(placed, written, shapes[shape], lengths[shape]);
            passed = passed && (ENGINE_NAMES_WINDOWS
                                    ? (check_taken(placed, written) &&
                                       check_same((const unsigned char *)back, reversed, shapes[shape], lengths[shape]))
                                    : same);
        }
    }
    return passed;
}

int program_main(int count, char **words)
{
    (void)count;
    (void)words;
    check_line("colon", "the raw.pixls.us DNG's name",
               check_name("Blackmagic_(16:9).dng", "Blackmagic_(16\xEF\x80\xBA"
                                                   "9).dng"));
    check_line("colon", "a colon after a letter names no drive",
               check_name("C:file", "C\xEF\x80\xBA"
                                    "file"));
    check_line("refused", "each of <>\"|?*",
               check_name("a<b>c\"d|e?f*g", "a\xEF\x80\xBC"
                                            "b\xEF\x80\xBE"
                                            "c\xEF\x80\xA2"
                                            "d\xEF\x81\xBC"
                                            "e\xEF\x80\xBF"
                                            "f\xEF\x80\xAA"
                                            "g"));
    check_line("refused", "a control byte",
               check_name("a\x01"
                          "b",
                          "a\xEF\x80\x81"
                          "b"));
    check_line("ends", "a dot that ends a name", check_name("dir/b.", "dir/b\xEF\x80\xAE"));
    check_line("ends", "a space that ends a part", check_name("a /b", "a\xEF\x80\xA0/b"));
    check_line("ends", "a dot that ends a part before a backslash", check_name("a.\\b", "a\xEF\x80\xAE\\b"));
    check_line("kept", "a part of one dot", check_name("./a", "./a"));
    check_line("kept", "a dot inside a part", check_name("a.b/c.d", "a.b/c.d"));
    check_line("kept", "a plain path", check_name("0/0/0/0/0", "0/0/0/0/0"));
    check_line("kept", "UTF-8 past 0x7F", check_name("\xC3\xA9t\xC3\xA9.tif", "\xC3\xA9t\xC3\xA9.tif"));
    check_line("every byte", "1 to 127 in four places of a name", check_every_byte());

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, ENGINE_NAMES_WINDOWS ? "  entry_names_check, Windows: " : "  entry_names_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
