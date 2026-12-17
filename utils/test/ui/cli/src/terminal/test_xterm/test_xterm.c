// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_xterm.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/terminal/xterm.c
//
// Most cases read output onto an xterm whose text the document store holds, and read its rows back as units. A few
// page the text over a file of the case. A stand-in guard refuses a temporary cell of one size
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/terminal/xterm.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

// the source compiled here, with the test's guard
#define g_platform_guard s_test_guard
#include "embed_types.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/terminal/keys.h"
#include "ui/cli/src/terminal/shells.h"
#include "ui/cli/src/terminal/terminal_tabs.h"
#include "ui/cli/src/terminal/xterm.c"
#undef g_platform_guard

// the xterm, the key of its text, and whether the store or the pages hold a text under the key
static CliTerminalXterm s_xterm;
static const char s_key[] = "xterm_mirror";
static int s_stored;
static int s_paged;
// the suite's folder, which the paged text's file lies in, and the folder that an OSC 7 names
static char s_folder[CLI_PATH_MAX_LEN];
static int s_folder_made;
static char s_reported[64];
// the line ends that make a text, and a row read back: its bytes and its units
static char s_lines[2048];
static char s_text[512];
static unsigned short s_units[256];
static unsigned long long s_units_count;

static void xterm_set_up(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_reported[0] = '\0';
    if (!s_folder_made)
    {
        s_folder_made = 1;
        cli_unity_folder("xterm_mirror", s_folder);
    }
}

static void xterm_tear_down(void)
{
    if (s_stored)
    {
        EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
        s_stored = 0;
    }
    if (s_paged)
    {
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_key);
        s_paged = 0;
    }
}

// a text of `lines` empty lines stored under s_key, and the xterm opened on it `columns` wide and `rows` tall. It has
// `history` lines above its screen, and s_reported takes the folder an OSC 7 names
static void open_over(unsigned int columns, unsigned int rows, unsigned long long history, unsigned int lines)
{
    TEST_ASSERT_LESS_OR_EQUAL_UINT(sizeof(s_lines), lines);
    memor.set(&(MemoriaCfg){.dst = s_lines, .val = '\n', .bytes = lines - 1u});
    CliShape shape = {0ULL, 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = s_lines,
                                .size = lines - 1u, .shape = &shape));
    s_stored = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = columns,
                                .rows = rows, .key = s_key, .paged = 0, .history = history, .folder = s_reported,
                                .folder_size = sizeof(s_reported)));
}

// the xterm opened `columns` wide and `rows` tall on a stored text of `rows` empty lines
static void open_screen(unsigned int columns, unsigned int rows)
{
    open_over(columns, rows, 0ULL, rows);
}

// the `size` bytes at `bytes` written to a file of the suite's folder, and the file opened as the paged text s_key.
// The xterm opens on it `columns` wide and `rows` tall, once its index is whole
static void open_paged(const char *bytes, unsigned long long size, unsigned int columns, unsigned int rows)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "paged.log", .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = bytes, .size = size));
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_key, .path = path, .out = &shape,
                                .err_msg = &err_msg));
    s_paged = 1;
    s_stored = 1;
    // the index of so small a file is whole at once or soon after. A wait past ten seconds is a failure, not a hang
    int whole = 0;
    unsigned long long counted = 0ULL;
    static CliWake s_index_pause;
    const unsigned long long index_last_ms = cli_clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_key, .lines = &counted, .whole = &whole) && !whole &&
           (cli_clock_milliseconds() < index_last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_index_pause, .milliseconds_u64 = 1ULL);
    }
    TEST_ASSERT_TRUE_MESSAGE(whole, "the index of the paged file is whole within ten seconds");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = s_key, .from = 0ULL, .to = ~0ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = columns,
                                .rows = rows, .key = s_key, .paged = 1, .history = 0ULL));
}

// `text`, a C string, read onto the xterm
static void put(const char *text)
{
    EMBED_CALL(cli_terminal_xterm_write, CliTerminalXtermBytesCfg, .xterm = &s_xterm,
               .bytes = (const unsigned char *)text, .size = CLI_UNITY_LENGTH(text));
}

// the units of the text's line `line` into s_units, and into s_text as bytes with a 0 after them. A unit of ASCII is
// its byte, U+FFFD is '?', a surrogate '{' or '}', and any other '#'. Returns s_text
static const char *line_raw(unsigned long long line)
{
    unsigned long long count = 0ULL;
    unsigned short *const units = EMBED_CALL(cli_terminal_xterm_line_units_alloc, CliTerminalXtermLineCfg,
                                             .xterm_read = &s_xterm, .line = line, .count = &count);
    TEST_ASSERT_LESS_THAN_UINT64(sizeof(s_text), count);
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned short unit = units[at];
        s_units[at] = unit;
        s_text[at] = (unit < 0x80u)                             ? (char)unit
                     : (unit == 0xfffdu)                        ? '?'
                     : ((unit >= 0xd800u) && (unit <= 0xdbffu)) ? '{'
                     : ((unit >= 0xdc00u) && (unit <= 0xdfffu)) ? '}'
                                                                : '#';
    }
    s_text[count] = '\0';
    s_units_count = count;
    g_platform_guard->buf_release(units, g_cli_terminal_owner);
    return s_text;
}

// row `y` of the screen as line_raw reads it, its sequences among its characters
static const char *row_raw(unsigned int y)
{
    return line_raw(s_xterm.base + y);
}

// row `y` of the screen as row_raw reads it, with its sequences left out
static const char *row(unsigned int y)
{
    (void)row_raw(y);
    const unsigned long long size = EMBED_CALL(cli_terminal_xterm_plain, CliTerminalXtermPlainCfg,
                                               .bytes = (unsigned char *)s_text, .size = s_units_count);
    s_text[size] = '\0';
    return s_text;
}

// the number of the text's lines, as the xterm counts them
static unsigned long long text_lines(void)
{
    return EMBED_CALL(xterm_text_lines, XtermCtx, .xterm_read = &s_xterm);
}

// the cursor asserted at column `x` and row `y`
static void cursor_at(unsigned int x, unsigned int y)
{
    TEST_ASSERT_EQUAL_UINT(x, s_xterm.cursor.x);
    TEST_ASSERT_EQUAL_UINT(y, s_xterm.cursor.y);
}

// the answer for the shell asserted as `text`, and then emptied
static void answer_is(const char *text)
{
    CLI_TEST_ASSERT_TEXT(text, (const char *)s_xterm.answer, s_xterm.answer_size);
    s_xterm.answer_size = 0u;
}

// four rows of ten columns that read A, B, C and D
static void four_rows(void)
{
    open_screen(10u, 4u);
    put("A\r\nB\r\nC\r\nD");
}

// ---- characters, rows and wraps ----

void test_characters_fill_rows_and_wrap_or_stop_at_the_last_column(void)
{
    open_screen(10u, 3u);
    put("ab\r\ncd");
    TEST_ASSERT_EQUAL_STRING("ab", row(0u));
    TEST_ASSERT_EQUAL_STRING("cd", row(1u));
    put("\r\n0123456789xy");
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_STRING("cd", row(0u));
    TEST_ASSERT_EQUAL_STRING("0123456789", row(1u));
    TEST_ASSERT_EQUAL_STRING("xy", row(2u));
    cursor_at(2u, 2u);
    // with wrap off, the characters past the last column go, and the next one takes the last column
    put("\x1b[?7l\rABCDEFGHIJKL");
    TEST_ASSERT_EQUAL_STRING("ABCDEFGHIJ", row(2u));
    TEST_ASSERT_TRUE(s_xterm.cursor.wrap_pending);
    put("Z");
    TEST_ASSERT_EQUAL_STRING("ABCDEFGHIZ", row(2u));
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_xterm.history);
    cursor_at(9u, 2u);
}

void test_a_style_goes_before_its_characters_and_back_after_them(void)
{
    open_screen(20u, 2u);
    put("\x1b[31mred\x1b[0m ok");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;31mred\x1b[0m ok", row_raw(0u));
    TEST_ASSERT_EQUAL_STRING("red ok", row(0u));
    // a plain character over the red ones puts the red back after it
    put("\r\x1b[1CE");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;31mr\x1b[0mE\x1b[0;31md\x1b[0m ok", row_raw(0u));
    TEST_ASSERT_EQUAL_STRING("rEd ok", row(0u));
}

void test_spaces_fill_a_row_out_to_a_far_column(void)
{
    open_screen(100u, 2u);
    put("\x1b[1;80HZ");
    char spaces[81];
    memor.set(&(MemoriaCfg){.dst = spaces, .val = ' ', .bytes = 79u});
    spaces[79] = 'Z';
    spaces[80] = '\0';
    TEST_ASSERT_EQUAL_STRING(spaces, row(0u));
}

void test_bytes_of_utf_8_read_whole_cut_or_ill_formed(void)
{
    open_screen(10u, 2u);
    // a character that two writes cut, of two bytes and of three, then four bytes and three in one run
    put("\xc3");
    put("\xa9");
    put("\xe2\x82");
    put("\xac");
    put("\xf0\x9f\x98\x80\xe2\x82\xac");
    TEST_ASSERT_EQUAL_STRING("##{}#", row(0u));
    TEST_ASSERT_EQUAL_HEX16(0xe9u, s_units[0]);
    TEST_ASSERT_EQUAL_HEX16(0x20acu, s_units[1]);
    TEST_ASSERT_EQUAL_HEX16(0xd83du, s_units[2]);
    TEST_ASSERT_EQUAL_HEX16(0xde00u, s_units[3]);
    TEST_ASSERT_EQUAL_HEX16(0x20acu, s_units[4]);
    cursor_at(4u, 0u);
    // a character cut by a byte that does not continue it, then bytes that lead none, a rubout and a bell
    put("\x1b[2;1H\xc3"
        "a\xc0\xf5\x80\x7f\x07\xe2"
        "AB\xc3\r");
    TEST_ASSERT_EQUAL_STRING("?a????AB?", row(1u));
    cursor_at(0u, 1u);
}

// ---- erases ----

void test_erase_in_line_takes_out_or_blanks_columns(void)
{
    open_screen(10u, 4u);
    put("abcdef\r\nabcdef\r\nabcdef\r\nabcdef");
    put("\x1b[1;3H\x1b[K");
    TEST_ASSERT_EQUAL_STRING("ab", row(0u));
    put("\x1b[2;3H\x1b[1K");
    TEST_ASSERT_EQUAL_STRING("   def", row(1u));
    put("\x1b[3;3H\x1b[2K");
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    put("\x1b[4;3H\x1b[2X");
    TEST_ASSERT_EQUAL_STRING("ab  ef", row(3u));
    // an erase past the row's characters, or on an empty row, changes nothing
    const unsigned long long edits = s_xterm.edits;
    put("\x1b[4;9H\x1b[K\x1b[3;1H\x1b[K");
    TEST_ASSERT_EQUAL_STRING("ab  ef", row(3u));
    TEST_ASSERT_EQUAL_UINT64(edits, s_xterm.edits);
}

void test_an_erase_puts_back_the_style_after_it(void)
{
    open_screen(20u, 2u);
    put("\x1b[31ma\x1b[0mbc");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;31ma\x1b[0mbc", row_raw(0u));
    put("\r\x1b[2X");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;31m  \x1b[0mc", row_raw(0u));
}

void test_an_erase_of_many_columns_writes_its_blanks_in_runs(void)
{
    open_screen(150u, 2u);
    char text[141];
    memor.set(&(MemoriaCfg){.dst = text, .val = 'x', .bytes = 140u});
    text[140] = '\0';
    put(text);
    put("\r\x1b[135X");
    memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = 135u});
    TEST_ASSERT_EQUAL_STRING(text, row(0u));
}

void test_an_erase_before_a_sequence_leaves_the_sequence_to_set_the_style(void)
{
    open_screen(10u, 2u);
    put("ab\x1b[31mcd\r\x1b[2X");
    TEST_ASSERT_EQUAL_STRING("  \x1b[0;31mcd", row_raw(0u));
}

void test_inserted_blanks_past_a_run_go_in_runs(void)
{
    open_screen(100u, 2u);
    put("abc\r\x1b[70@");
    char text[74];
    memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = 70u});
    memor.cpy(&(MemoriaCfg){.dst = text + 70, .src = "abc", .bytes = 4u});
    TEST_ASSERT_EQUAL_STRING(text, row(0u));
}

void test_a_character_before_a_sequence_leaves_the_sequence_to_set_the_style(void)
{
    open_screen(10u, 2u);
    put("a\x1b[31mb\x1b[0m\rX");
    TEST_ASSERT_EQUAL_STRING("X\x1b[0;31mb", row_raw(0u));
    // a mark alone differs from the plain style, and Y takes the column of b
    put("\x1b[1mY");
    TEST_ASSERT_EQUAL_STRING("X\x1b[0;1mY", row_raw(0u));
    // so does a background alone
    put("\x1b[2;1H\x1b[0;44mQ");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;44mQ", row_raw(1u));
}

void test_a_text_shorter_than_the_screen_takes_out_no_line_past_its_end(void)
{
    open_over(10u, 4u, 0ULL, 2u);
    put("\x1b[3;4r\x1b[3;1H\x1b[S");
    TEST_ASSERT_EQUAL_UINT64(3ULL, text_lines());
}

void test_a_region_from_the_top_row_scrolls_alone(void)
{
    four_rows();
    put("\x1b[1;2r\x1b[2;1H\n");
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_STRING("B", row(0u));
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("C", row(2u));
    put("\x1b[9T");
    TEST_ASSERT_EQUAL_STRING("", row(0u));
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("C", row(2u));
}

void test_erase_in_display_clears_from_the_cursor_on(void)
{
    open_screen(10u, 4u);
    put("ab\r\ncd\r\nef\r\ngh\x1b[2;2H\x1b[J");
    TEST_ASSERT_EQUAL_STRING("ab", row(0u));
    TEST_ASSERT_EQUAL_STRING("c", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    TEST_ASSERT_EQUAL_STRING("", row(3u));
}

void test_erase_in_display_clears_up_to_the_cursor(void)
{
    open_screen(10u, 4u);
    put("ab\r\ncd\r\nef\r\ngh\x1b[3;1H\x1b[1J");
    TEST_ASSERT_EQUAL_STRING("", row(0u));
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING(" f", row(2u));
    TEST_ASSERT_EQUAL_STRING("gh", row(3u));
}

void test_erase_in_display_clears_all_or_nothing(void)
{
    open_screen(10u, 4u);
    put("ab\r\ncd\r\nef\r\ngh\x1b[5J");
    TEST_ASSERT_EQUAL_STRING("gh", row(3u));
    put("\x1b[2J");
    for (unsigned int y = 0u; y < 4u; y += 1u)
    {
        TEST_ASSERT_EQUAL_STRING("", row(y));
    }
    cursor_at(2u, 3u);
}

void test_erase_in_display_3_takes_out_the_history(void)
{
    open_screen(10u, 2u);
    put("1\r\n2\r\n3");
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_xterm.history);
    put("\x1b[3J");
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(2ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("2", row(0u));
    TEST_ASSERT_EQUAL_STRING("3", row(1u));
}

// ---- lines, regions and scrolls ----

void test_lines_go_in_and_out_at_the_cursor_row(void)
{
    four_rows();
    put("\x1b[2;1H\x1b[L");
    TEST_ASSERT_EQUAL_STRING("A", row(0u));
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("B", row(2u));
    TEST_ASSERT_EQUAL_STRING("C", row(3u));
    put("\x1b[M");
    TEST_ASSERT_EQUAL_STRING("B", row(1u));
    TEST_ASSERT_EQUAL_STRING("C", row(2u));
    TEST_ASSERT_EQUAL_STRING("", row(3u));
    // nine lines at the third row are the two rows from it to the screen's foot
    put("\x1b[3;1H\x1b[9L");
    TEST_ASSERT_EQUAL_STRING("B", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    TEST_ASSERT_EQUAL_STRING("", row(3u));
    TEST_ASSERT_EQUAL_UINT64(4ULL, text_lines());
}

void test_a_line_outside_the_region_takes_no_insert(void)
{
    four_rows();
    put("\x1b[2;3r");
    cursor_at(0u, 0u);
    put("\x1b[L\x1b[4;2H\x1b[M");
    TEST_ASSERT_EQUAL_STRING("A", row(0u));
    TEST_ASSERT_EQUAL_STRING("D", row(3u));
    cursor_at(1u, 3u);
}

void test_the_region_scrolls_up_and_down_alone(void)
{
    four_rows();
    put("\x1b[2;3r\x1b[2;1H\x1b[S");
    TEST_ASSERT_EQUAL_STRING("A", row(0u));
    TEST_ASSERT_EQUAL_STRING("C", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    TEST_ASSERT_EQUAL_STRING("D", row(3u));
    put("\x1b[T");
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("C", row(2u));
    // nine lines are the region's two
    put("\x1b[9S");
    TEST_ASSERT_EQUAL_STRING("A", row(0u));
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    TEST_ASSERT_EQUAL_STRING("D", row(3u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(4ULL, text_lines());
}

void test_a_line_feed_and_a_reverse_index_scroll_the_region_at_its_edges(void)
{
    four_rows();
    put("\x1b[2;3r\x1b[2;1Hm\x1b[3;1Hn\x1b[3;1H\n");
    TEST_ASSERT_EQUAL_STRING("n", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(2u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    put("\x1b[2;1H\x1bM");
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    TEST_ASSERT_EQUAL_STRING("n", row(2u));
    TEST_ASSERT_EQUAL_STRING("D", row(3u));
    // below the region, a reverse index moves up a row, and a line feed at the last row stays
    put("\x1b[4;1H\x1bM");
    cursor_at(0u, 2u);
    put("\x1b[4;1H\n");
    cursor_at(0u, 3u);
    // above the region, a reverse index at the top row stays
    put("\x1b[1;1H\x1bM");
    cursor_at(0u, 0u);
    TEST_ASSERT_EQUAL_STRING("A", row(0u));
}

void test_the_region_reads_its_bounds_and_falls_back_to_the_screen(void)
{
    open_screen(10u, 4u);
    put("\x1b[2;3r");
    TEST_ASSERT_EQUAL_UINT(1u, s_xterm.top);
    TEST_ASSERT_EQUAL_UINT(2u, s_xterm.bottom);
    put("\x1b[0;0r");
    TEST_ASSERT_EQUAL_UINT(0u, s_xterm.top);
    TEST_ASSERT_EQUAL_UINT(3u, s_xterm.bottom);
    put("\x1b[2;99r");
    TEST_ASSERT_EQUAL_UINT(1u, s_xterm.top);
    TEST_ASSERT_EQUAL_UINT(3u, s_xterm.bottom);
    put("\x1b[3;2r");
    TEST_ASSERT_EQUAL_UINT(0u, s_xterm.top);
    TEST_ASSERT_EQUAL_UINT(3u, s_xterm.bottom);
}

// ---- the cursor ----

void test_cursor_moves_hold_to_the_screen(void)
{
    open_screen(10u, 6u);
    put("\x1b[4;5H");
    cursor_at(4u, 3u);
    put("\x1b[2A");
    cursor_at(4u, 1u);
    put("\x1b[5A");
    cursor_at(4u, 0u);
    put("\x1b[3B");
    cursor_at(4u, 3u);
    put("\x1b[9B");
    cursor_at(4u, 5u);
    put("\x1b[3C");
    cursor_at(7u, 5u);
    put("\x1b[20C");
    cursor_at(9u, 5u);
    put("\x1b[4D");
    cursor_at(5u, 5u);
    put("\x1b[9D");
    cursor_at(0u, 5u);
    put("\x1b[3;4H\x1b[E");
    cursor_at(0u, 3u);
    put("\x1b[9E");
    cursor_at(0u, 5u);
    put("\x1b[1;4H\x1b[4;4H\x1b[2F");
    cursor_at(0u, 1u);
    put("\x1b[9F");
    cursor_at(0u, 0u);
    put("\x1b[3G");
    cursor_at(2u, 0u);
    put("\x1b[5`");
    cursor_at(4u, 0u);
    put("\x1b[3d");
    cursor_at(4u, 2u);
    put("\x1b[3;0f");
    cursor_at(0u, 2u);
    put("\x1b[99;99H");
    cursor_at(9u, 5u);
    put("\x1b[H");
    cursor_at(0u, 0u);
    // a number of more than nine digits is its first nine
    put("\x1b[1234567890C");
    cursor_at(9u, 0u);
}

void test_cursor_moves_outside_the_region_reach_the_screen_edges(void)
{
    open_screen(10u, 4u);
    put("\x1b[2;3r\x1b[4;1H\x1b[A");
    cursor_at(0u, 2u);
    put("\x1b[4;1H\x1b[B");
    cursor_at(0u, 3u);
    put("\x1b[1;1H\x1b[A");
    cursor_at(0u, 0u);
    put("\x1b[1;1H\x1b[9B");
    cursor_at(0u, 2u);
    // below the region, a move up stops at the region's top
    put("\x1b[4;1H\x1b[2A");
    cursor_at(0u, 1u);
}

void test_control_characters_move_the_cursor(void)
{
    open_screen(20u, 4u);
    put("\b");
    cursor_at(0u, 0u);
    put("\x1b[1;4H\b");
    cursor_at(2u, 0u);
    put("\t");
    cursor_at(8u, 0u);
    put("\t\t");
    cursor_at(19u, 0u);
    put("\x0b");
    cursor_at(19u, 1u);
    put("\x0c\r");
    cursor_at(0u, 2u);
}

void test_the_cursor_saved_comes_back_with_its_style(void)
{
    open_screen(10u, 4u);
    put("\x1b[2;3H\x1b[31m\x1b[s\x1b[0m\x1b[H\x1b[u");
    cursor_at(2u, 1u);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 1u, s_xterm.cursor.style.foreground);
    put("\x1b[3;4H\x1b"
        "7\x1b[0m\x1b[H\x1b"
        "8");
    cursor_at(3u, 2u);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 1u, s_xterm.cursor.style.foreground);
}

void test_escapes_index_and_reset_the_screen(void)
{
    four_rows();
    put("\x1b[2;3H\x1b"
        "D");
    cursor_at(2u, 2u);
    put("\x1b"
        "E");
    cursor_at(0u, 3u);
    put("\x1b[2;1H\x1bM");
    cursor_at(0u, 0u);
    // an escape the xterm does not know changes nothing
    put("\x1bZ");
    cursor_at(0u, 0u);
    put("\x1b[4;5H\x1b[31m\x1b[?7l\x1b"
        "c");
    cursor_at(0u, 0u);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DEFAULT, s_xterm.cursor.style.foreground);
    TEST_ASSERT_TRUE(s_xterm.wraps);
    for (unsigned int y = 0u; y < 4u; y += 1u)
    {
        TEST_ASSERT_EQUAL_STRING("", row(y));
    }
}

// ---- columns in and out ----

void test_inserted_blanks_cut_the_row_at_its_last_column(void)
{
    open_screen(8u, 2u);
    put("abcdef\r\x1b[2C\x1b[3@");
    TEST_ASSERT_EQUAL_STRING("ab   cde", row(0u));
    cursor_at(2u, 0u);
    // blanks at a column past the row's characters change nothing
    put("\x1b[2;5H\x1b[2@");
    TEST_ASSERT_EQUAL_STRING("", row(1u));
}

void test_insert_mode_writes_before_the_column_and_cuts_the_row(void)
{
    open_screen(8u, 2u);
    put("abcdef\x1b[4h\rX");
    TEST_ASSERT_TRUE(s_xterm.inserts);
    TEST_ASSERT_EQUAL_STRING("Xabcdef", row(0u));
    put("YZ");
    TEST_ASSERT_EQUAL_STRING("XYZabcde", row(0u));
    put("\x1b[2;1Hq");
    TEST_ASSERT_EQUAL_STRING("q", row(1u));
    // another mode than 4 leaves insert mode as it is
    put("\x1b[20l");
    TEST_ASSERT_TRUE(s_xterm.inserts);
    put("\x1b[4l");
    TEST_ASSERT_FALSE(s_xterm.inserts);
}

void test_deleted_characters_close_the_row_and_keep_the_style(void)
{
    open_screen(8u, 2u);
    put("abcdef\r\x1b[1C\x1b[2P");
    TEST_ASSERT_EQUAL_STRING("adef", row(0u));
    put("\x1b[9P");
    TEST_ASSERT_EQUAL_STRING("a", row(0u));
    put("\x1b[2;1Ha\x1b[31mbc\r\x1b[2P");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;31mc", row_raw(1u));
    put("\x1b[0m\x1b[2;1H\x1b[31mxy\x1b[0mz\r\x1b[2P");
    TEST_ASSERT_EQUAL_STRING("\x1b[0mz", row_raw(1u));
}

// ---- the second screen and the size ----

void test_the_second_screen_comes_and_goes(void)
{
    open_screen(10u, 2u);
    put("main\x1b[?1049h");
    TEST_ASSERT_TRUE(s_xterm.second);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(4ULL, text_lines());
    put("\x1b[Halt\x1b[?1049h");
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_STRING("alt", row(0u));
    // a line feed at the second screen's foot sends no line to the history
    put("\x1b[2;1H\n");
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_STRING("", row(1u));
    put("\x1b[?1049l");
    TEST_ASSERT_FALSE(s_xterm.second);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(2ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("main", row(0u));
    cursor_at(4u, 0u);
    put("\x1b[?47l");
    TEST_ASSERT_EQUAL_UINT64(2ULL, text_lines());
}

void test_a_resize_of_the_second_screen_moves_its_rows_with_the_main_screen(void)
{
    open_screen(10u, 2u);
    put("main\x1b[?1047h\x1b[Hz");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 4u));
    TEST_ASSERT_EQUAL_UINT64(4ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(8ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("z", row(0u));
    // the second screen sends no row to the history, and the cursor below its new foot moves up to it
    put("\x1b[4;1H");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 3u));
    cursor_at(0u, 2u);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(6ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("z", row(0u));
    TEST_ASSERT_EQUAL_STRING("main", line_raw(0ULL));
    // a reset leaves the second screen
    put("\x1b"
        "c");
    TEST_ASSERT_FALSE(s_xterm.second);
    TEST_ASSERT_EQUAL_UINT64(3ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("", row(0u));
}

void test_a_resize_keeps_the_cursor_row_and_sends_the_top_to_history(void)
{
    open_screen(10u, 4u);
    put("1\r\n2\r\n3\r\n4");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 2u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_STRING("3", row(0u));
    TEST_ASSERT_EQUAL_STRING("4", row(1u));
    cursor_at(1u, 1u);
    // the same size changes nothing
    s_xterm.moved = 0;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 2u));
    TEST_ASSERT_FALSE(s_xterm.moved);
    // fewer columns hold the cursor at the last, and a size below two is two
    put("\x1b[2;9H");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 5u, .rows = 2u));
    cursor_at(4u, 1u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 1u, .rows = 0u));
    TEST_ASSERT_EQUAL_UINT(2u, s_xterm.columns);
    TEST_ASSERT_EQUAL_UINT(2u, s_xterm.rows);
    cursor_at(1u, 1u);
}

void test_a_resize_with_the_cursor_at_the_top_cuts_the_foot(void)
{
    open_screen(10u, 4u);
    put("1\r\n2\r\n3\r\n4\x1b[H");
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 2u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(2ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("1", row(0u));
    TEST_ASSERT_EQUAL_STRING("2", row(1u));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 4u));
    TEST_ASSERT_EQUAL_UINT64(4ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("2", row(1u));
    TEST_ASSERT_EQUAL_STRING("", row(3u));
}

void test_a_resize_past_a_run_of_lines_puts_them_in_runs(void)
{
    open_screen(10u, 2u);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 70u));
    TEST_ASSERT_EQUAL_UINT64(70ULL, text_lines());
}

void test_an_init_below_two_columns_and_rows_is_two_of_each(void)
{
    open_over(1u, 0u, 0ULL, 2u);
    TEST_ASSERT_EQUAL_UINT(2u, s_xterm.columns);
    TEST_ASSERT_EQUAL_UINT(2u, s_xterm.rows);
    TEST_ASSERT_EQUAL_UINT(1u, s_xterm.bottom);
}

void test_a_trim_takes_history_from_the_top_in_runs(void)
{
    open_over(10u, 10u, 1090ULL, 1100u);
    // a trim marks the xterm moved only where it takes a line
    s_xterm.moved = 0;
    TEST_ASSERT_EQUAL_UINT64(
        0ULL, EMBED_CALL(cli_terminal_xterm_trim, CliTerminalXtermRetainCfg, .xterm = &s_xterm, .retain = 2000ULL));
    TEST_ASSERT_FALSE(s_xterm.moved);
    TEST_ASSERT_EQUAL_UINT64(
        1090ULL, EMBED_CALL(cli_terminal_xterm_trim, CliTerminalXtermRetainCfg, .xterm = &s_xterm, .retain = 0ULL));
    TEST_ASSERT_TRUE(s_xterm.moved);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(10ULL, text_lines());
}

void test_a_trim_of_more_history_than_the_text_holds_empties_it(void)
{
    open_over(10u, 2u, 5ULL, 3u);
    TEST_ASSERT_EQUAL_UINT64(
        5ULL, EMBED_CALL(cli_terminal_xterm_trim, CliTerminalXtermRetainCfg, .xterm = &s_xterm, .retain = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, text_lines());
}

// ---- modes, answers and strings ----

void test_private_modes_turn_on_and_off(void)
{
    open_screen(10u, 2u);
    put("\x1b[?1;7;25;2004l");
    TEST_ASSERT_FALSE(s_xterm.application_cursor);
    TEST_ASSERT_FALSE(s_xterm.wraps);
    TEST_ASSERT_FALSE(s_xterm.cursor_displayed);
    TEST_ASSERT_FALSE(s_xterm.bracketed_paste);
    put("\x1b[?1;7;25;2004;9999h");
    TEST_ASSERT_TRUE(s_xterm.application_cursor);
    TEST_ASSERT_TRUE(s_xterm.wraps);
    TEST_ASSERT_TRUE(s_xterm.cursor_displayed);
    TEST_ASSERT_TRUE(s_xterm.bracketed_paste);
    // a private sequence other than a set or a reset changes no mode
    put("\x1b[?1s");
    TEST_ASSERT_TRUE(s_xterm.application_cursor);
}

void test_answers_report_the_device_and_the_cursor(void)
{
    open_screen(10u, 4u);
    put("\x1b[c");
    answer_is("\x1b[?1;2c");
    put("\x1b[>c\x1b[=c\x1b[>q");
    answer_is("\x1b[>0;0;0c\x1b[>0;0;0c");
    put("\x1b[5n\x1b[3;4H\x1b[6n\x1b[7n");
    answer_is("\x1b[0n\x1b[3;4R");
}

void test_an_answer_past_its_room_goes_unwritten(void)
{
    open_screen(10u, 4u);
    for (unsigned int at = 0u; at < 43u; at += 1u)
    {
        put("\x1b[6n");
    }
    TEST_ASSERT_EQUAL_UINT(252u, s_xterm.answer_size);
    put("\x1b[c");
    TEST_ASSERT_EQUAL_UINT(252u, s_xterm.answer_size);
}

void test_controls_with_marks_or_bytes_between_change_nothing(void)
{
    open_screen(10u, 2u);
    put("ab\x1b[1 q\x1b[!p\x1b[>q\x1b[5z\x1b[1\x7f"
        "C");
    TEST_ASSERT_EQUAL_STRING("ab", row(0u));
    cursor_at(2u, 0u);
    TEST_ASSERT_EQUAL_UINT(0u, s_xterm.answer_size);
}

void test_a_control_sequence_reads_an_escape_or_a_control_character_inside_it(void)
{
    open_screen(10u, 2u);
    put("ab\x1b[5\x1b[1C");
    cursor_at(3u, 0u);
    put("\x1b[\r2C");
    cursor_at(2u, 0u);
}

void test_osc_7_names_the_folder_the_shell_is_in(void)
{
    open_screen(10u, 2u);
    put("\x1b]7;file://host/home/me\x07");
    TEST_ASSERT_EQUAL_STRING("/home/me", s_reported);
    TEST_ASSERT_TRUE(s_xterm.folder_reported);
    TEST_ASSERT_TRUE(s_xterm.folder_known);
    put("\x1b]7;file://h/tmp/a%20b%4A%4a%zz%4\x1b\\");
    TEST_ASSERT_EQUAL_STRING("/tmp/a bJJ%zz%4", s_reported);
    put("\x1b]7;/plain\x07");
    TEST_ASSERT_EQUAL_STRING("/plain", s_reported);
    // a title, a command too short and one not 7 leave the folder as it is
    put("\x1b]0;title\x07\x1b]7\x07\x1b]72x\x07");
    TEST_ASSERT_EQUAL_STRING("/plain", s_reported);
    // a file URL with no path past its host names no folder
    put("\x1b]7;file://host\x07");
    TEST_ASSERT_EQUAL_STRING("", s_reported);
}

void test_a_folder_too_long_for_its_room_or_with_no_room_is_unnamed(void)
{
    char small[4] = "abc";
    CliShape shape = {0ULL, 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = "\n", .size = 1u,
                                .shape = &shape));
    s_stored = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u,
                                .rows = 2u, .key = s_key, .paged = 0, .history = 0ULL, .folder = small,
                                .folder_size = sizeof(small)));
    put("\x1b]7;/long/path\x07");
    TEST_ASSERT_EQUAL_STRING("", small);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u,
                                .rows = 2u, .key = s_key, .paged = 0, .history = 0ULL, .folder = NULL,
                                .folder_size = 0ULL));
    put("\x1b]7;/x\x07");
    TEST_ASSERT_FALSE(s_xterm.folder_reported);
}

void test_strings_and_character_sets_write_nothing(void)
{
    open_screen(10u, 2u);
    put("\x1bP1$r\x07q\x1b\\ok\x1b(Bc\x1b)0\x1b*0\x1b+0");
    TEST_ASSERT_EQUAL_STRING("okc", row(0u));
    // an escape that breaks a command begins what it begins
    put("\x1b]0;t\x1b[2Cz");
    TEST_ASSERT_EQUAL_STRING("okc  z", row(0u));
    // a command past the room for it keeps its first bytes
    char text[4108];
    memor.cpy(&(MemoriaCfg){.dst = text, .src = "\x1b]0;", .bytes = 4u});
    memor.set(&(MemoriaCfg){.dst = text + 4, .val = 'x', .bytes = 4100u});
    text[4104] = '\x07';
    text[4105] = '\0';
    put(text);
    TEST_ASSERT_EQUAL_UINT(CLI_TERMINAL_COMMAND_MAX, s_xterm.command_size);
    TEST_ASSERT_EQUAL_STRING("okc  z", row(0u));
}

// ---- the text's refusals ----

void test_a_text_that_refuses_an_edit_takes_no_more(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u,
                                .rows = 2u, .key = "xterm_absent", .paged = 0, .history = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, text_lines());
    put("a");
    TEST_ASSERT_TRUE(s_xterm.refused);
    put("b");
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.edits);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_terminal_xterm_resize, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u, .rows = 3u));
}

void test_an_xterm_with_no_text_writes_nowhere(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u,
                                .rows = 2u, .key = NULL, .paged = 0, .history = 0ULL));
    put("a");
    TEST_ASSERT_FALSE(s_xterm.refused);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_xterm.edits);
    TEST_ASSERT_EQUAL_STRING("", row(0u));
}

void test_a_refused_cell_reads_as_no_units(void)
{
    open_screen(10u, 2u);
    put("abc");
    s_refused_size = 3u * sizeof(unsigned short);
    TEST_ASSERT_EQUAL_STRING("", row(0u));
}

// ---- a paged text ----

void test_a_paged_text_reads_its_lines_as_units(void)
{
    static const char s_file[] = "\xf0\x9f\x98\x80x\xffy\n\n";
    open_paged(s_file, sizeof(s_file) - 1u, 10u, 3u);
    TEST_ASSERT_EQUAL_UINT64(3ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("{}x?y", line_raw(0ULL));
    TEST_ASSERT_EQUAL_HEX16(0xd83du, s_units[0]);
    TEST_ASSERT_EQUAL_HEX16(0xde00u, s_units[1]);
    TEST_ASSERT_EQUAL_STRING("", line_raw(1ULL));
    TEST_ASSERT_EQUAL_STRING("", line_raw(9ULL));
    put("\x1b[2;1Hab");
    TEST_ASSERT_EQUAL_STRING("ab", row(1u));
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_xterm.edits);
}

void test_a_form_of_no_character_goes_into_a_paged_text_as_u_fffd(void)
{
    static const char s_file[] = "\n";
    open_paged(s_file, sizeof(s_file) - 1u, 20u, 2u);
    // an overlong NUL, a surrogate, a code point past U+10FFFF and an overlong of four bytes, then a surrogate cut
    put("\xe0\x80\x80|\xed\xa0\x80|\xf4\x90\x80\x80|\xf0\x80\x80\x80|\xed");
    put("\xa0\x80|\xf0\x9f\x98\x80");
    TEST_ASSERT_EQUAL_STRING("?|?|?|?|?|{}", row_raw(0u));
}

void test_a_paged_text_whose_cell_is_refused_reads_as_no_units(void)
{
    static const char s_file[] = "abc\n";
    open_paged(s_file, sizeof(s_file) - 1u, 10u, 2u);
    s_refused_size = 3u * sizeof(unsigned short);
    TEST_ASSERT_EQUAL_STRING("", line_raw(0ULL));
}

void test_a_key_with_no_pages_has_no_lines(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_init, CliTerminalXtermSizeCfg, .xterm = &s_xterm, .columns = 10u,
                                .rows = 2u, .key = "xterm_unpaged", .paged = 1, .history = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, text_lines());
    TEST_ASSERT_EQUAL_STRING("", line_raw(0ULL));
}

// ---- sequences and styles read from units and bytes ----

// the units an escape sequence at `at` of the C string `text` takes, read from its bytes
static unsigned long long sequence_bytes(const char *text, unsigned long long at)
{
    return EMBED_CALL(xterm_sequence_units, XtermCtx, .bytes = (const unsigned char *)text,
                      .units_count = CLI_UNITY_LENGTH(text), .at = at);
}

void test_a_sequence_takes_its_units_or_the_rest_of_them(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, sequence_bytes("ab", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(0ULL, sequence_bytes("ab", 5ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, sequence_bytes("\x1b", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, sequence_bytes("\x1bX", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(2ULL, sequence_bytes("\x1b[", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(3ULL, sequence_bytes("\x1b[1", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, sequence_bytes("\x1b[1\x01", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(4ULL, sequence_bytes("\x1b[1\x7f", 0ULL));
    TEST_ASSERT_EQUAL_UINT64(6ULL, sequence_bytes("a\x1b[1;2mb", 1ULL));
    static const unsigned short s_sgr[] = {0x1bu, '[', '1', 'm', 'x'};
    TEST_ASSERT_EQUAL_UINT64(
        4ULL, EMBED_CALL(xterm_sequence_units, XtermCtx, .units = s_sgr, .units_count = 5ULL, .at = 0ULL));
}

void test_a_character_takes_one_unit_or_a_surrogate_pair(void)
{
    static const unsigned short s_units_read[] = {0xd83du, 0xde00u, 0xd83du, 'a', 0xd83du, 0xe000u, 'b', 0xd83du};
    TEST_ASSERT_EQUAL_UINT64(1ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = NULL, .at = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(
        2ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = s_units_read, .units_count = 8ULL, .at = 0ULL));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = s_units_read, .units_count = 8ULL, .at = 2ULL));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = s_units_read, .units_count = 8ULL, .at = 4ULL));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = s_units_read, .units_count = 8ULL, .at = 6ULL));
    TEST_ASSERT_EQUAL_UINT64(
        1ULL, EMBED_CALL(xterm_character_units, XtermCtx, .units = s_units_read, .units_count = 8ULL, .at = 7ULL));
    // past the row's characters, a column ends where they end
    TEST_ASSERT_EQUAL_UINT64(
        8ULL, EMBED_CALL(xterm_column_end, XtermCtx, .units = s_units_read, .units_count = 8ULL, .x = 20u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(cli_terminal_xterm_column_unit, CliTerminalXtermUnitsCfg,
                                              .units = s_units_read, .count = 8ULL, .column = 1u));
}

// the cursor's style after the SGR `text` from the plain style
static CliTerminalStyle style_of(const char *text)
{
    put("\x1b[0m");
    put(text);
    return s_xterm.cursor.style;
}

void test_sgr_sets_each_mark_and_color(void)
{
    open_screen(10u, 2u);
    CliTerminalStyle style = style_of("\x1b[31;;1m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DEFAULT, style.foreground);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_BOLD, style.marks);
    style = style_of("\x1b[1;2;3;4;7;9m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_BOLD | CLI_TERMINAL_DIM | CLI_TERMINAL_ITALIC | CLI_TERMINAL_UNDERLINE |
                                CLI_TERMINAL_INVERSE | CLI_TERMINAL_STRIKE,
                            style.marks);
    style = style_of("\x1b[1;2;3;4;7;9;22;23;24;25;27;29m");
    TEST_ASSERT_EQUAL_HEX32(0u, style.marks);
    style = style_of("\x1b[91;42m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 9u, style.foreground);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 2u, style.background);
    style = style_of("\x1b[103;39m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 11u, style.background);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DEFAULT, style.foreground);
    style = style_of("\x1b[44;49m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DEFAULT, style.background);
    style = style_of("\x1b[38;5;200;48;2;1;2;300m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 200u, style.foreground);
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DIRECT | 0x0102ffu, style.background);
    style = style_of("\x1b[38;2;;10;20;30m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DIRECT | 0x0a141eu, style.foreground);
    // a color with no type keeps the one before it, and an index past the numbers is 0
    style = style_of("\x1b[32;38m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 2u, style.foreground);
    style = style_of("\x1b[38;5m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED, style.foreground);
    // a direct color with no parts is black, and colons part numbers as semicolons do
    style = style_of("\x1b[38;2m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_DIRECT, style.foreground);
    style = style_of("\x1b[38:5:1m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_COLOR_INDEXED | 1u, style.foreground);
    // past XTERM_NUMBERS numbers, the digits go into the last
    style = style_of("\x1b[;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;1m");
    TEST_ASSERT_EQUAL_HEX32(CLI_TERMINAL_BOLD, style.marks);
}

void test_every_style_the_xterm_writes_goes_back_into_a_row(void)
{
    open_screen(30u, 2u);
    put("\x1b[1;2;3;4;7;9;38;2;255;255;255;48;2;255;255;255ma\x1b[0;38;5;200;45mb\x1b[0;95;100mc");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;1;2;3;4;7;9;38;2;255;255;255;48;2;255;255;255ma"
                             "\x1b[0;38;5;200;45mb\x1b[0;95;100mc",
                             row_raw(0u));
}

// ---- a line's plain text and spans ----

static char s_plain[64];
static unsigned long long s_plain_size;
static CliTerminalXtermSpan s_span[4];

// the line `text` read into at max `plain_capacity` plain bytes and at max `capacity` spans: the spans' count
static unsigned int spans_cut(const char *text, unsigned long long plain_capacity, unsigned int capacity)
{
    s_plain_size = 0ULL;
    return EMBED_CALL(cli_terminal_xterm_spans, CliTerminalXtermSpansCfg, .text = text, .size = CLI_UNITY_LENGTH(text),
                      .plain_out = s_plain, .plain_capacity = plain_capacity, .plain_size_out = &s_plain_size,
                      .spans_out = s_span, .spans_capacity = capacity);
}

// the line `text` read into the plain bytes and at max `capacity` spans: the spans' count
static unsigned int spans_of(const char *text, unsigned int capacity)
{
    return spans_cut(text, sizeof(s_plain), capacity);
}

// the span at `at` asserted to start at `offset`, run `length` bytes, and carry `color` and `bold`
static void span_is(unsigned int at, unsigned int offset, unsigned int length, unsigned int color, int bold)
{
    TEST_ASSERT_EQUAL_UINT(offset, s_span[at].offset);
    TEST_ASSERT_EQUAL_UINT(length, s_span[at].length);
    TEST_ASSERT_EQUAL_UINT(color, s_span[at].color);
    TEST_ASSERT_EQUAL_INT(bold, s_span[at].bold);
}

void test_a_line_without_a_sequence_is_its_text_with_no_span(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, spans_of("plain words", 4u));
    CLI_TEST_ASSERT_TEXT("plain words", s_plain, s_plain_size);
}

void test_a_color_and_its_reset_are_one_span_without_the_escape_bytes(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, spans_of("ok \x1b[31mred\x1b[0m after", 4u));
    CLI_TEST_ASSERT_TEXT("ok red after", s_plain, s_plain_size);
    span_is(0u, 3u, 3u, 1u, 0);
}

void test_bold_a_bright_color_and_a_change_of_color_are_a_span_each(void)
{
    TEST_ASSERT_EQUAL_UINT(3u, spans_of("\x1b[1mB\x1b[0m\x1b[92mG\x1b[34mb\x1b[39m.", 4u));
    CLI_TEST_ASSERT_TEXT("BGb.", s_plain, s_plain_size);
    span_is(0u, 0u, 1u, CLI_TERMINAL_SPAN_PLAIN, 1);
    span_is(1u, 1u, 1u, 10u, 0);
    span_is(2u, 2u, 1u, 4u, 0);
}

void test_a_wide_or_direct_color_is_plain(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, spans_of("\x1b[38;5;200mw\x1b[38;2;1;2;3md\x1b[0m", 4u));
    CLI_TEST_ASSERT_TEXT("wd", s_plain, s_plain_size);
}

void test_a_line_is_cut_at_the_plain_bytes_passed_in(void)
{
    TEST_ASSERT_EQUAL_UINT(1u, spans_cut("\x1b[31mabcdef", 4ULL, 4u));
    CLI_TEST_ASSERT_TEXT("abcd", s_plain, s_plain_size);
    span_is(0u, 0u, 4u, 1u, 0);
}

void test_spans_part_where_the_color_breaks_off(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, spans_of("\x1b[31ma\x1b[0mb\x1b[31mc", 4u));
    CLI_TEST_ASSERT_TEXT("abc", s_plain, s_plain_size);
    TEST_ASSERT_EQUAL_UINT(0u, s_span[0].offset);
    TEST_ASSERT_EQUAL_UINT(2u, s_span[1].offset);
    TEST_ASSERT_EQUAL_UINT(1u, s_span[1].color);
    // past the spans' room, a span goes unwritten
    TEST_ASSERT_EQUAL_UINT(1u, spans_of("\x1b[31ma\x1b[32mb", 1u));
    // an escape alone, a sequence other than an SGR, and a number of ten digits change no style
    TEST_ASSERT_EQUAL_UINT(0u, spans_of("a\x1b"
                                        "b\x1b[1Ac\x1b[1234567890md",
                                        4u));
    CLI_TEST_ASSERT_TEXT("abcd", s_plain, s_plain_size);
    TEST_ASSERT_EQUAL_UINT(1u, spans_of("\x1b[;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;1mX", 4u));
    TEST_ASSERT_TRUE(s_span[0].bold);
    // a run of one color is one span, and bold over the same color is another
    TEST_ASSERT_EQUAL_UINT(2u, spans_of("\x1b[31mab\x1b[1mc", 4u));
    TEST_ASSERT_EQUAL_UINT(2u, s_span[0].length);
    TEST_ASSERT_EQUAL_UINT(1u, s_span[1].color);
    TEST_ASSERT_TRUE(s_span[1].bold);
    // a color past the sixteen is plain, a byte between the numbers counts for none, and colons part them
    TEST_ASSERT_EQUAL_UINT(2u, spans_of("\x1b[38;5;200mw\x1b[ 1mx\x1b[38:5:2my", 4u));
    CLI_TEST_ASSERT_TEXT("wxy", s_plain, s_plain_size);
    TEST_ASSERT_EQUAL_UINT(1u, s_span[0].offset);
    TEST_ASSERT_EQUAL_UINT(CLI_TERMINAL_SPAN_PLAIN, s_span[0].color);
    TEST_ASSERT_TRUE(s_span[0].bold);
    TEST_ASSERT_EQUAL_UINT(2u, s_span[1].offset);
    TEST_ASSERT_EQUAL_UINT(2u, s_span[1].color);
}

// the pieces a walk of plain text gives, put together with a '|' after each
static char s_pieces[64];
static VerbaLinea s_pieces_line;

static void piece_put(const CliEachTextLengthCfg *args)
{
    (void)mmgr_line_put_n(&s_pieces_line, args->text, (size_t)args->length);
    mmgr_line_ch(&s_pieces_line, '|');
}

// the plain pieces of the C string `text`, each followed by a '|'
static const char *pieces_of(const char *text)
{
    s_pieces_line = (VerbaLinea){s_pieces, sizeof(s_pieces), 0ULL};
    EMBED_CALL(cli_terminal_xterm_plain_each, CliTerminalXtermPlainEachCfg, .text = text,
               .size = CLI_UNITY_LENGTH(text), .each = piece_put, .context = NULL);
    (void)mmgr_line_finish(&s_pieces_line);
    return s_pieces;
}

void test_plain_text_walks_in_the_pieces_between_sequences(void)
{
    TEST_ASSERT_EQUAL_STRING("a|bc|", pieces_of("a\x1b[31mbc\x1b[0m"));
    TEST_ASSERT_EQUAL_STRING("z|", pieces_of("\x1b[1mz"));
    TEST_ASSERT_EQUAL_STRING("xy|", pieces_of("xy"));
    TEST_ASSERT_EQUAL_STRING("", pieces_of("\x1b[1m"));
}

// ---- the cases of the first suite test_terminal ----

static CliTerminalXterm terminal_s_xterm;

static char terminal_s_text[1024];

// the key of the text the xterm writes into, and the folder and the file the text pages over. Then whether a text
// is under the key
static const char *const terminal_s_key = "terminal-check";

static char terminal_s_folder[CLI_PATH_MAX_LEN];

static char s_path[CLI_PATH_MAX_LEN];

static int s_folder_created;

static int terminal_s_stored;

// the lines the text under terminal_s_key holds, as the pages count them
static unsigned long long terminal_text_lines(void)
{
    unsigned long long lines = 0ULL;
    int whole = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.count, CliPagesCfg, .key = terminal_s_key, .lines = &lines, .whole = &whole));
    return lines;
}

// the xterm opened `columns` wide and `rows` tall. It writes into a text of `rows` empty lines and no history. The
// text pages over a file of the suite's folder, and its key is terminal_s_key
static void xterm_open(unsigned int columns, unsigned int rows)
{
    char lines[64];
    TEST_ASSERT_LESS_OR_EQUAL_UINT(sizeof(lines), rows);
    for (unsigned int at = 0u; (at + 1u) < rows; at += 1u)
    {
        lines[at] = '\n';
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = terminal_s_folder, .relative = "xterm.log",
               .joined = s_path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_path,
                                .bytes = lines, .size = rows - 1u));
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = terminal_s_key, .path = s_path,
                                .out = &shape, .err_msg = &err_msg));
    terminal_s_stored = 1;
    // the index of so small a file is whole at once or soon after. A wait past ten seconds is a failure, not a hang
    int whole = 0;
    unsigned long long counted = 0ULL;
    static CliWake s_index_pause;
    const unsigned long long index_last_ms = cli_clock_milliseconds() + 10000ULL;
    while (EMBED_CALL(cli_pages.count, CliPagesCfg, .key = terminal_s_key, .lines = &counted, .whole = &whole) &&
           !whole && (cli_clock_milliseconds() < index_last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_index_pause, .milliseconds_u64 = 1ULL);
    }
    TEST_ASSERT_TRUE_MESSAGE(whole, "the index of the xterm's file is whole within ten seconds");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = terminal_s_key, .from = 0ULL,
                                .to = ~0ULL));
    TEST_ASSERT_EQUAL_UINT64(rows, terminal_text_lines());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_size.init, CliTerminalXtermSizeCfg, .xterm = &terminal_s_xterm,
                                .columns = columns, .rows = rows, .key = terminal_s_key, .paged = 1, .history = 0ULL));
}

// the bytes of the line `line` of the paged text under `key` into terminal_s_text, as many as terminal_s_text fits and
// ended by a 0: their count
static unsigned long long terminal_line_raw(const char *key, unsigned long long line)
{
    const char *start = NULL;
    unsigned long long count = 0ULL;
    char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = key, .from = line,
                                  .to = line + 1ULL, .line = &start, .count = &count, .owner = g_checks_owner);
    const unsigned long long size = ((cell != NULL) && (count != 0ULL))
                                        ? cellul.len(&(CatenaFinitaCfg){.src = start, .cap = CLI_POOL_BYTES})
                                        : 0ULL;
    const unsigned long long fits = (size < (sizeof(terminal_s_text) - 1u)) ? size : (sizeof(terminal_s_text) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = terminal_s_text, .src = start, .bytes = fits});
    terminal_s_text[fits] = '\0';
    g_platform_guard->buf_release(cell, g_checks_owner);
    return fits;
}

// the bytes of the line `line` of the text under `key` into terminal_s_text, those past ASCII as '?'. As many as
// terminal_s_text fits, and a 0 after them: their count
static unsigned long long line_bytes(const char *key, unsigned long long line)
{
    const unsigned long long fits = terminal_line_raw(key, line);
    for (unsigned long long at = 0ULL; at < fits; at += 1ULL)
    {
        // a byte read as unsigned is the same byte
        terminal_s_text[at] = ((unsigned char)terminal_s_text[at] < 128u) ? terminal_s_text[at] : '?';
    }
    return fits;
}

// the file the xterm's text pages over, read whole into terminal_s_text, and a 0 after it: its bytes
static unsigned long long file_text(void)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = s_path,
                                                  .size_pointer = &size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    const unsigned long long fits = (size < (sizeof(terminal_s_text) - 1u)) ? size : (sizeof(terminal_s_text) - 1u);
    memor.cpy(&(MemoriaCfg){.dst = terminal_s_text, .src = bytes, .bytes = fits});
    terminal_s_text[fits] = '\0';
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_checks_owner);
    return fits;
}

// the xterm's text written through to its file
static void text_written_through(void)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char shape_text[128];
    VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
    const int saved =
        EMBED_CALL(cli_pages_path.save, CliPagesPathCfg, .key = terminal_s_key, .out = &shape, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(saved, why);
}

// the line `line` of the text under terminal_s_key as it is, its sequences among its characters, into terminal_s_text
static const char *xterm_line_text(unsigned long long line)
{
    (void)line_bytes(terminal_s_key, line);
    return terminal_s_text;
}

// the characters of the line `line` of the text under `key` into terminal_s_text, the sequences among them and the
// blanks at its end left out
static const char *line_characters(const char *key, unsigned long long line)
{
    // the bytes read as unsigned are the same bytes
    unsigned long long size = EMBED_CALL(cli_terminal_xterm_plain, CliTerminalXtermPlainCfg,
                                         .bytes = (unsigned char *)terminal_s_text, .size = line_bytes(key, line));
    while ((size > 0ULL) && (terminal_s_text[size - 1ULL] == ' '))
    {
        size -= 1ULL;
    }
    terminal_s_text[size] = '\0';
    return terminal_s_text;
}

// `text`, a C string, read onto the xterm
static void xterm_put(const char *text)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
    EMBED_CALL(cli_terminal_xterm_bytes.write, CliTerminalXtermBytesCfg, .xterm = &terminal_s_xterm,
               .bytes = (const unsigned char *)text, .size = size);
}

// the characters of row `y` of the screen drawn on, the sequences among them and the blanks at its end left out
static const char *xterm_row_text(unsigned int y)
{
    return line_characters(terminal_s_key, terminal_s_xterm.base + y);
}

static void terminal_set_up(void)
{
    cli_unity_begun();
    if (!s_folder_created)
    {
        s_folder_created = 1;
        cli_unity_folder("terminal", terminal_s_folder);
    }
}

static void terminal_tear_down(void)
{
    if (terminal_s_stored)
    {
        EMBED_CALL(cli_document.release, CliDocumentCfg, .key = terminal_s_key);
        EMBED_CALL(cli_pages.release, CliPagesCfg, .key = terminal_s_key);
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = s_path);
        terminal_s_stored = 0;
    }
}

void test_what_the_xterm_writes_is_in_the_texts_file_once_written_through(void)
{
    xterm_open(10u, 3u);
    xterm_put("ab\r\ncd");
    text_written_through();
    TEST_ASSERT_EQUAL_UINT64(6ULL, file_text());
    TEST_ASSERT_EQUAL_STRING("ab\ncd\n", terminal_s_text);
    // the text goes on from the file as it is
    xterm_put("\r\nef");
    TEST_ASSERT_EQUAL_STRING("ef", xterm_row_text(2u));
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_text_lines());
}

void test_the_history_beyond_the_lines_retained_is_taken_out_of_the_texts_head(void)
{
    xterm_open(10u, 2u);
    xterm_put("1\r\n2\r\n3\r\n4\r\n5");
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(cli_terminal_xterm_retain.trim, CliTerminalXtermRetainCfg,
                                              .xterm = &terminal_s_xterm, .retain = 1ULL));
    TEST_ASSERT_EQUAL_UINT64(1ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(1ULL, terminal_s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("3", xterm_line_text(0ULL));
    TEST_ASSERT_EQUAL_STRING("4", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(cli_terminal_xterm_retain.trim, CliTerminalXtermRetainCfg,
                                              .xterm = &terminal_s_xterm, .retain = 1ULL));
}

void test_characters_land_at_the_cursor_and_a_return_and_a_feed_start_the_next_line(void)
{
    xterm_open(10u, 4u);
    xterm_put("ab\r\ncd");
    TEST_ASSERT_EQUAL_STRING("ab", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_STRING("cd", xterm_row_text(1u));
    TEST_ASSERT_EQUAL_UINT(2u, terminal_s_xterm.cursor.x);
    TEST_ASSERT_EQUAL_UINT(1u, terminal_s_xterm.cursor.y);
}

void test_the_16_colors_and_bold_are_written_before_their_characters_and_a_reset_takes_them_off(void)
{
    xterm_open(10u, 2u);
    xterm_put("\x1b[31;1mX\x1b[0mY\x1b[94mZ");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;1;31mX\x1b[0mY\x1b[0;94mZ", xterm_line_text(0ULL));
    TEST_ASSERT_EQUAL_STRING("XYZ", xterm_row_text(0u));
}

void test_the_256_colors_and_direct_colors_are_read_an_empty_color_space_among_them(void)
{
    xterm_open(10u, 2u);
    xterm_put("\x1b[38;5;200mA\x1b[48;2;1;2;3mB\x1b[38:2::4:5:6mC");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;38;5;200mA\x1b[0;38;5;200;48;2;1;2;3mB\x1b[0;38;2;4;5;6;48;2;1;2;3mC",
                             xterm_line_text(0ULL));
}

void test_characters_written_over_others_put_the_style_after_them_back_where_characters_follow(void)
{
    xterm_open(10u, 2u);
    xterm_put("\x1b[32mabc\r\x1b[0mX");
    TEST_ASSERT_EQUAL_STRING("X\x1b[0;32mbc", xterm_line_text(0ULL));
    TEST_ASSERT_EQUAL_STRING("Xbc", xterm_row_text(0u));
    // the same column written over again in a color leaves one sequence before it and none behind
    xterm_put("\r\x1b[33mY\r\x1b[33mZ");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;33mZ\x1b[0;32mbc", xterm_line_text(0ULL));
}

void test_characters_deleted_take_the_sequences_before_them_and_leave_the_style_after_them(void)
{
    xterm_open(10u, 2u);
    xterm_put("\x1b[31mab\x1b[32mcd\x1b[0me\r\x1b[2P");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;32mcd\x1b[0me", xterm_line_text(0ULL));
    xterm_put("\x1b[C\x1b[P");
    TEST_ASSERT_EQUAL_STRING("\x1b[0;32mc\x1b[0me", xterm_line_text(0ULL));
}

void test_a_column_is_found_past_the_sequences_and_a_line_read_without_them(void)
{
    xterm_open(10u, 2u);
    xterm_put("\x1b[31mab\x1b[0mc");
    unsigned long long count = 0ULL;
    unsigned short *const units = EMBED_CALL(cli_terminal_xterm_line.units_alloc, CliTerminalXtermLineCfg,
                                             .xterm_read = &terminal_s_xterm, .line = 0ULL, .count = &count);
    TEST_ASSERT_NOT_NULL(units);
    TEST_ASSERT_EQUAL_UINT64(14ULL, count);
    static const unsigned long long s_places[4] = {7ULL, 8ULL, 13ULL, 14ULL};
    for (unsigned int column = 0u; column < 4u; column += 1u)
    {
        TEST_ASSERT_EQUAL_UINT64(s_places[column], EMBED_CALL(cli_terminal_xterm_column_unit, CliTerminalXtermUnitsCfg,
                                                              .units = units, .count = count, .column = column));
    }
    g_platform_guard->buf_release(units, g_cli_terminal_owner);
    TEST_ASSERT_EQUAL_STRING("abc", xterm_row_text(0u));
}

void test_where_the_cursor_is_is_answered_after_it_is_placed(void)
{
    xterm_open(10u, 5u);
    xterm_put("\x1b[3;5H\x1b[6n");
    TEST_ASSERT_EQUAL_UINT(4u, terminal_s_xterm.cursor.x);
    TEST_ASSERT_EQUAL_UINT(2u, terminal_s_xterm.cursor.y);
    TEST_ASSERT_EQUAL_UINT(6u, terminal_s_xterm.answer_size);
    TEST_ASSERT_EQUAL_MEMORY("\x1b[3;5R", terminal_s_xterm.answer, 6u);
}

void test_a_line_is_erased_from_the_cursor_to_its_end(void)
{
    xterm_open(10u, 2u);
    xterm_put("abcdef\x1b[3G\x1b[K");
    TEST_ASSERT_EQUAL_STRING("ab", xterm_row_text(0u));
}

void test_lines_scrolled_off_the_main_screen_join_the_history_and_a_clear_of_it_takes_them_out(void)
{
    xterm_open(10u, 3u);
    xterm_put("1\r\n2\r\n3\r\n4\r\n5");
    TEST_ASSERT_EQUAL_STRING("3", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_UINT64(2ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(2ULL, terminal_s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(5ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("1", xterm_line_text(0ULL));
    TEST_ASSERT_EQUAL_STRING("2", xterm_line_text(1ULL));
    xterm_put("\x1b[3J");
    TEST_ASSERT_EQUAL_UINT64(0ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("3", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_STRING("5", xterm_row_text(2u));
}

void test_the_second_screen_is_drawn_on_after_the_main_one_and_left_with_the_main_screen_as_it_was(void)
{
    xterm_open(10u, 3u);
    xterm_put("main\x1b[?1049h");
    TEST_ASSERT_TRUE(terminal_s_xterm.second);
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(6ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("", xterm_row_text(0u));
    xterm_put("full\x1b[?1049l");
    TEST_ASSERT_FALSE(terminal_s_xterm.second);
    TEST_ASSERT_EQUAL_UINT64(0ULL, terminal_s_xterm.base);
    TEST_ASSERT_EQUAL_UINT64(3ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("main", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, terminal_s_xterm.history);
}

void test_the_folder_a_shell_reports_in_osc_7_is_written_as_a_path_ended_by_a_bell_or_a_string_terminator(void)
{
    char folder[16];
    xterm_open(10u, 2u);
    terminal_s_xterm.folder = folder;
    terminal_s_xterm.folder_size = sizeof(folder);
    TEST_ASSERT_FALSE(terminal_s_xterm.folder_known);
    xterm_put("\x1b]7;file://host/d/x%20y\x07");
    TEST_ASSERT_TRUE(terminal_s_xterm.folder_reported);
    TEST_ASSERT_TRUE(terminal_s_xterm.folder_known);
    TEST_ASSERT_EQUAL_STRING("/d/x y", folder);
    xterm_put("\x1b]7;file://host/e\x1b\\");
    TEST_ASSERT_EQUAL_STRING("/e", folder);
    // a path alone is as it is, and one past the folder's bytes leaves it empty
    xterm_put("\x1b]7;/f/g\x07");
    TEST_ASSERT_EQUAL_STRING("/f/g", folder);
    xterm_put("\x1b]7;file://host/a/long/folder/path\x07");
    TEST_ASSERT_EQUAL_STRING("", folder);
    TEST_ASSERT_EQUAL_STRING("", xterm_row_text(0u));
}

void test_a_character_at_the_last_column_wraps_the_next_onto_the_next_line(void)
{
    xterm_open(4u, 3u);
    xterm_put("abcde");
    TEST_ASSERT_EQUAL_STRING("abcd", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_STRING("e", xterm_row_text(1u));
}

void test_lines_inserted_and_deleted_stay_inside_the_region(void)
{
    xterm_open(10u, 4u);
    xterm_put("a\r\nb\r\nc\r\nd\x1b[2;3r\x1b[2;1H\x1b[L");
    TEST_ASSERT_EQUAL_STRING("a", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_STRING("", xterm_row_text(1u));
    TEST_ASSERT_EQUAL_STRING("b", xterm_row_text(2u));
    TEST_ASSERT_EQUAL_STRING("d", xterm_row_text(3u));
    xterm_put("\x1b[M\x1b[M");
    TEST_ASSERT_EQUAL_STRING("", xterm_row_text(1u));
    TEST_ASSERT_EQUAL_STRING("", xterm_row_text(2u));
    TEST_ASSERT_EQUAL_STRING("d", xterm_row_text(3u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(4ULL, terminal_text_lines());
}

void test_a_smaller_xterm_sends_the_lines_above_the_cursor_to_the_history(void)
{
    xterm_open(10u, 4u);
    xterm_put("1\r\n2\r\n3\r\n4");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_terminal_xterm_size.resize, CliTerminalXtermSizeCfg, .xterm = &terminal_s_xterm,
                                .columns = 3u, .rows = 2u));
    TEST_ASSERT_EQUAL_STRING("3", xterm_row_text(0u));
    TEST_ASSERT_EQUAL_STRING("4", xterm_row_text(1u));
    TEST_ASSERT_EQUAL_UINT(1u, terminal_s_xterm.cursor.y);
    TEST_ASSERT_EQUAL_UINT64(2ULL, terminal_s_xterm.history);
    TEST_ASSERT_EQUAL_UINT64(4ULL, terminal_text_lines());
    TEST_ASSERT_EQUAL_STRING("1", xterm_line_text(0ULL));
    TEST_ASSERT_EQUAL_STRING("2", xterm_line_text(1ULL));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_xterm[] = {
    "test_a_character_before_a_sequence_leaves_the_sequence_to_set_the_style",
    "test_a_character_takes_one_unit_or_a_surrogate_pair",
    "test_a_color_and_its_reset_are_one_span_without_the_escape_bytes",
    "test_a_control_sequence_reads_an_escape_or_a_control_character_inside_it",
    "test_a_folder_too_long_for_its_room_or_with_no_room_is_unnamed",
    "test_a_form_of_no_character_goes_into_a_paged_text_as_u_fffd",
    "test_a_key_with_no_pages_has_no_lines",
    "test_a_line_feed_and_a_reverse_index_scroll_the_region_at_its_edges",
    "test_a_line_is_cut_at_the_plain_bytes_passed_in",
    "test_a_line_outside_the_region_takes_no_insert",
    "test_a_line_without_a_sequence_is_its_text_with_no_span",
    "test_a_paged_text_reads_its_lines_as_units",
    "test_a_paged_text_whose_cell_is_refused_reads_as_no_units",
    "test_a_refused_cell_reads_as_no_units",
    "test_a_region_from_the_top_row_scrolls_alone",
    "test_a_resize_keeps_the_cursor_row_and_sends_the_top_to_history",
    "test_a_resize_of_the_second_screen_moves_its_rows_with_the_main_screen",
    "test_a_resize_past_a_run_of_lines_puts_them_in_runs",
    "test_a_resize_with_the_cursor_at_the_top_cuts_the_foot",
    "test_a_sequence_takes_its_units_or_the_rest_of_them",
    "test_a_style_goes_before_its_characters_and_back_after_them",
    "test_a_text_shorter_than_the_screen_takes_out_no_line_past_its_end",
    "test_a_text_that_refuses_an_edit_takes_no_more",
    "test_a_trim_of_more_history_than_the_text_holds_empties_it",
    "test_a_trim_takes_history_from_the_top_in_runs",
    "test_a_wide_or_direct_color_is_plain",
    "test_an_answer_past_its_room_goes_unwritten",
    "test_an_erase_before_a_sequence_leaves_the_sequence_to_set_the_style",
    "test_an_erase_of_many_columns_writes_its_blanks_in_runs",
    "test_an_erase_puts_back_the_style_after_it",
    "test_an_init_below_two_columns_and_rows_is_two_of_each",
    "test_an_xterm_with_no_text_writes_nowhere",
    "test_answers_report_the_device_and_the_cursor",
    "test_bold_a_bright_color_and_a_change_of_color_are_a_span_each",
    "test_bytes_of_utf_8_read_whole_cut_or_ill_formed",
    "test_characters_fill_rows_and_wrap_or_stop_at_the_last_column",
    "test_control_characters_move_the_cursor",
    "test_controls_with_marks_or_bytes_between_change_nothing",
    "test_cursor_moves_hold_to_the_screen",
    "test_cursor_moves_outside_the_region_reach_the_screen_edges",
    "test_deleted_characters_close_the_row_and_keep_the_style",
    "test_erase_in_display_3_takes_out_the_history",
    "test_erase_in_display_clears_all_or_nothing",
    "test_erase_in_display_clears_from_the_cursor_on",
    "test_erase_in_display_clears_up_to_the_cursor",
    "test_erase_in_line_takes_out_or_blanks_columns",
    "test_escapes_index_and_reset_the_screen",
    "test_every_style_the_xterm_writes_goes_back_into_a_row",
    "test_insert_mode_writes_before_the_column_and_cuts_the_row",
    "test_inserted_blanks_cut_the_row_at_its_last_column",
    "test_inserted_blanks_past_a_run_go_in_runs",
    "test_lines_go_in_and_out_at_the_cursor_row",
    "test_osc_7_names_the_folder_the_shell_is_in",
    "test_plain_text_walks_in_the_pieces_between_sequences",
    "test_private_modes_turn_on_and_off",
    "test_sgr_sets_each_mark_and_color",
    "test_spaces_fill_a_row_out_to_a_far_column",
    "test_spans_part_where_the_color_breaks_off",
    "test_strings_and_character_sets_write_nothing",
    "test_the_cursor_saved_comes_back_with_its_style",
    "test_the_region_reads_its_bounds_and_falls_back_to_the_screen",
    "test_the_region_scrolls_up_and_down_alone",
    "test_the_second_screen_comes_and_goes",
    NULL};
static const char *const s_fixture_terminal[] = {
    "test_what_the_xterm_writes_is_in_the_texts_file_once_written_through",
    "test_the_history_beyond_the_lines_retained_is_taken_out_of_the_texts_head",
    "test_characters_land_at_the_cursor_and_a_return_and_a_feed_start_the_next_line",
    "test_the_16_colors_and_bold_are_written_before_their_characters_and_a_reset_takes_them_off",
    "test_the_256_colors_and_direct_colors_are_read_an_empty_color_space_among_them",
    "test_characters_written_over_others_put_the_style_after_them_back_where_characters_follow",
    "test_characters_deleted_take_the_sequences_before_them_and_leave_the_style_after_them",
    "test_a_column_is_found_past_the_sequences_and_a_line_read_without_them",
    "test_where_the_cursor_is_is_answered_after_it_is_placed",
    "test_a_line_is_erased_from_the_cursor_to_its_end",
    "test_lines_scrolled_off_the_main_screen_join_the_history_and_a_clear_of_it_takes_them_out",
    "test_the_second_screen_is_drawn_on_after_the_main_one_and_left_with_the_main_screen_as_it_was",
    "test_the_folder_a_shell_reports_in_osc_7_is_written_as_a_path_ended_by_a_bell_or_a_string_terminator",
    "test_a_character_at_the_last_column_wraps_the_next_onto_the_next_line",
    "test_lines_inserted_and_deleted_stay_inside_the_region",
    "test_a_smaller_xterm_sends_the_lines_above_the_cursor_to_the_history",
    NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_xterm))
    {
        xterm_set_up();
    }
    if (fixture_holds(s_fixture_terminal))
    {
        terminal_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_xterm))
    {
        xterm_tear_down();
    }
    if (fixture_holds(s_fixture_terminal))
    {
        terminal_tear_down();
    }
}
