// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_fill_docstring.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/fill_docstring.c
//
// Each case fills the paragraph of a docstring around a line and reads the edit. The fill's own helpers are real. The
// pool's temporary cells are a stand-in that refuses the one a case names
#include "ui/cli/src/editor/fill_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the pool's temporary cells, the one at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/editor/fill_docstring.c"
#undef g_platform_guard

// ---- the fixture ----

static char s_out_buf[1024];
static VerbaLinea s_out;
static CliFilled s_filled;
static TextEdit s_edit;

// the paragraph around line `at` of `text` filled to `width`, its lines into an out of `capacity` bytes: what the call
// answers. The edit's text ends with a 0
static int filled(const char *text, unsigned int at, unsigned int width, unsigned long long capacity)
{
    const unsigned long long size = CLI_UNITY_LENGTH(text);
    CliFillLine line = {0ULL, 0ULL, 0u};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_fill_text_size_internal.line_at, CliFillTextSizeCtx, .text = text, .size = size,
                                .index = at, .line = &line));
    s_out = (VerbaLinea){s_out_buf, capacity, 0ULL};
    s_filled = (CliFilled){&s_out, 0ULL, 0u};
    memor.set(&(MemoriaCfg){.dst = &s_edit, .val = 0, .bytes = EMBED_SIZEOF(s_edit)});
    const int done = cli_fill_docstring(&(CliFillTextCtx){
        .text = text, .size = size, .filled = &s_filled, .width = width, .edit = &s_edit, .at = &line});
    (void)mmgr_line_finish(&s_out);
    return done;
}

// whether the edit replaces lines `first` to `last`, to the column `col`, with `text`
static void assert_edit(unsigned int first, unsigned int last, unsigned int col, const char *text)
{
    TEST_ASSERT_EQUAL_UINT(first, s_edit.from.line);
    TEST_ASSERT_EQUAL_UINT(0u, s_edit.from.col);
    TEST_ASSERT_EQUAL_UINT(last, s_edit.to.line);
    TEST_ASSERT_EQUAL_UINT(col, s_edit.to.col);
    TEST_ASSERT_EQUAL_PTR(s_out_buf, s_edit.text);
    CLI_TEST_ASSERT_TEXT(text, s_edit.text, s_edit.size);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
}

void tearDown(void)
{
}

// ---- cli_fill_docstring ----

void test_a_paragraph_after_the_opening_quotes_fills_under_their_indent(void)
{
    static const char s_text[] = "def f():\n    \"\"\"One two three four five six.\n    seven eight\n    \"\"\"\n";
    TEST_ASSERT_TRUE(filled(s_text, 2u, 30u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(1u, 2u, 15u, "    \"\"\"One two three four five\n    six. seven eight");
}

void test_a_paragraph_after_a_blank_line_ends_with_the_closing_quotes(void)
{
    static const char s_text[] = "def f():\n    \"\"\"Sum.\n\n    alpha beta\n    gamma delta\"\"\"\n";
    TEST_ASSERT_TRUE(filled(s_text, 4u, 40u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(3u, 4u, 18u, "    alpha beta gamma delta\"\"\"");
}

void test_closing_quotes_past_the_margin_send_the_last_word_down(void)
{
    static const char s_text[] = "x = 1\n\"\"\"alpha beta gamma\"\"\"\n";
    TEST_ASSERT_TRUE(filled(s_text, 1u, 12u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(1u, 1u, 22u, "\"\"\"alpha\nbeta\ngamma\"\"\"");
    TEST_ASSERT_TRUE(filled(s_text, 1u, 30u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(1u, 1u, 22u, "\"\"\"alpha beta gamma\"\"\"");
}

void test_closing_quotes_after_one_word_or_past_the_room_stay_where_they_are(void)
{
    static const char s_one[] = "\"\"\"supercalifragilistic\"\"\"\n";
    TEST_ASSERT_TRUE(filled(s_one, 0u, 10u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(0u, 0u, 26u, "\"\"\"supercalifragilistic\"\"\"");
    // the word sent down would pass the out's room, which the call marks full
    static const char s_two[] = "\"\"\"ab cd\"\"\"\n";
    TEST_ASSERT_TRUE(filled(s_two, 0u, 8u, 8u));
    TEST_ASSERT_FALSE(mmgr_line_ok(&s_out));
}

void test_a_docstring_in_single_quotes_after_another_string_is_found(void)
{
    static const char s_text[] = "s = \"\"\"a b\"\"\"\nt = '''c ''' + '''d e'''\n'''x \"\"\" y'''\n";
    TEST_ASSERT_TRUE(filled(s_text, 2u, 40u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(2u, 2u, 13u, "'''x \"\"\" y'''");
}

void test_a_line_in_no_docstring_or_blank_or_the_quotes_alone_is_not_filled(void)
{
    static const char s_text[] = "x = 1\n\"\"\"\nalpha\n\n\"\"\"\ny = 2\n";
    TEST_ASSERT_FALSE(filled(s_text, 0u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_FALSE(filled(s_text, 1u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_FALSE(filled(s_text, 3u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_FALSE(filled(s_text, 5u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_TRUE(filled(s_text, 2u, 40u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(2u, 2u, 5u, "alpha");
}

void test_a_docstring_that_never_closes_is_not_filled(void)
{
    static const char s_text[] = "\"\"\"open\nmore words\n";
    TEST_ASSERT_FALSE(filled(s_text, 1u, 40u, EMBED_SIZEOF(s_out_buf)));
}

void test_a_paragraph_that_runs_to_the_last_line_of_a_text_with_no_line_end_fills(void)
{
    static const char s_text[] = "\"\"\"\nalpha beta\ngamma\"\"\"";
    TEST_ASSERT_TRUE(filled(s_text, 1u, 40u, EMBED_SIZEOF(s_out_buf)));
    assert_edit(1u, 2u, 8u, "alpha beta gamma\"\"\"");
}

void test_a_paragraph_whose_cell_the_pool_refuses_is_not_filled(void)
{
    static const char s_text[] = "\"\"\"alpha beta\"\"\"\n";
    s_refused = 1u;
    TEST_ASSERT_FALSE(filled(s_text, 0u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_out.at);
}

void test_a_closing_line_with_text_after_its_quotes_is_not_filled(void)
{
    // filled, the text would go inside the string and the quotes again after it: `"""alpha beta""" # noqa"""`
    static const char s_text[] = "\"\"\"alpha beta\"\"\"  # noqa\n";
    TEST_ASSERT_FALSE(filled(s_text, 0u, 40u, EMBED_SIZEOF(s_out_buf)));
    TEST_ASSERT_EQUAL_UINT(0u, s_edit.size);
    // the cell of the fill went back
    TEST_ASSERT_TRUE(filled("\"\"\"alpha beta\"\"\"\n", 0u, 40u, EMBED_SIZEOF(s_out_buf)));
}
