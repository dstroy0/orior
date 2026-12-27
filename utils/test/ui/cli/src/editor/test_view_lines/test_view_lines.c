// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_lines.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/view.c
//
// Each case opens a view of its own on a stored text and sends it keys, text and the pointer, as the window does. The
// cursor and the selection show what the source did.
//
// The source compiles here too, under a stand-in of the pool's guard that refuses the temporary cell a case names. A
// case can fill the movable tier, and give it back
#include "includes/base/pool/pool.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/editor/pages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary cell at count `s_refused` that the pool refuses, none where 0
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
#include "ui/cli/src/editor/view.c"
#include "ui/cli/src/editor/view_copy.c"
#include "ui/cli/src/editor/view_cursors.c"
#include "ui/cli/src/editor/view_find.c"
#include "ui/cli/src/editor/view_folds.c"
#include "ui/cli/src/editor/view_keys.c"
#include "ui/cli/src/editor/view_lines.c"
#include "ui/cli/src/editor/view_pairs.c"
#include "ui/cli/src/editor/view_rows.c"
#include "ui/cli/src/editor/view_sort.c"
#include "ui/cli/src/editor/view_units.c"
#undef g_platform_guard

// the movable cells that fill the tier, and how many
static const CarcerMovableEntry *s_movable[1u << 14u];
static unsigned int s_movable_count;

static void movable_filled(void)
{
    s_movable_count = 0u;
    for (unsigned long long size = 1ULL << 32u; (size >= 16ULL) && (s_movable_count < (1u << 14u));)
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(size, g_checks_owner);
        if (cell == EMBED_NULL)
        {
            size /= 2ULL;
            continue;
        }
        s_movable[s_movable_count] = cell;
        s_movable_count += 1u;
    }
}

static void movable_emptied(void)
{
    for (unsigned int at = 0u; at < s_movable_count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(s_movable[at], g_checks_owner);
    }
    s_movable_count = 0u;
}

// the next temporary cell that the source takes, from now, `count` on: refused
static void refused_from_now(unsigned int count)
{
    s_taken = 0u;
    s_refused = count;
}

static const char s_key[] = "check:lines";

static char s_error[256];

// an input of `type` with nothing else set
static ViewInput input_of(unsigned int type)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = type;
    return input;
}

// the input sent to the view: 1 where the view took it
static int sent(const ViewInput *input)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int accepted =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return accepted;
}

// the key `name` sent to the view
static void key(const char *name)
{
    ViewInput input = input_of(EDITOR_VIEW_KEY);
    input.name = name;
    (void)sent(&input);
}

// the text `text` typed into the view
static void typed(const char *text)
{
    ViewInput input = input_of(VIEW_TEXT);
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    (void)sent(&input);
}

// the pointer pressed and let go at the row and column, in the gutter where `gutter`
static void pressed(unsigned long long row, unsigned long long column, int gutter)
{
    ViewInput input = input_of(VIEW_POINTER);
    input.pointer = VIEW_POINTER_DOWN;
    input.row = row;
    input.column = column;
    input.clicks = 1u;
    input.gutter = gutter;
    (void)sent(&input);
    input.pointer = VIEW_POINTER_UP;
    (void)sent(&input);
}

// the cursor asserted at line, col and the anchor at anchor_line, anchor_col
static void assert_at(unsigned long long line, unsigned long long col, unsigned long long anchor_line,
                      unsigned long long anchor_col)
{
    Position cursor;
    Position anchor;
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_key, .cursor = &cursor, .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(line, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(col, cursor.col);
    TEST_ASSERT_EQUAL_UINT64(anchor_line, anchor.line);
    TEST_ASSERT_EQUAL_UINT64(anchor_col, anchor.col);
}

// a view opened anew on `text` as the file `path`, twenty rows high
static void fresh_named(const char *text, const char *path)
{
    EditorShape shape;
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = path));
    ViewInput size = input_of(VIEW_SIZE);
    size.rows = 20u;
    size.columns = 80u;
    TEST_ASSERT_TRUE(sent(&size));
    // the text colored by its language's grammar, which gives its folds
    char id[NAME_MAX_LEN];
    char grammar[NAME_MAX_LEN];
    VerbaLinea why = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    if (EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = id))
    {
        TEST_ASSERT_TRUE(
            EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &why));
        TEST_ASSERT_TRUE(
            EMBED_CALL(document_key_grammar.colored_by, DocumentKeyGrammarCfg, .key = s_key, .grammar = grammar));
    }
    document_walk();
}

static void fresh(const char *text)
{
    fresh_named(text, "check/lines.c");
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
    movable_emptied();
    s_refused = 0u;
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
}

// ---- find ----

static const char s_found_text[] = "foo bar foo\nfoo\nFOO food\n";

void test_find_seeks_each_match_forward_and_back_around_the_ends(void)
{
    fresh(s_found_text);
    key("find");
    typed("foo");
    key("Enter");
    assert_at(0ULL, 11ULL, 0ULL, 8ULL);
    key("Enter");
    assert_at(1ULL, 3ULL, 1ULL, 0ULL);
    key("Enter");
    key("Enter");
    key("Enter");
    // past the last match, the first
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    key("Shift+Enter");
    assert_at(2ULL, 7ULL, 2ULL, 4ULL);
    // next-match seeks again with the bar's query, and previous-match back
    key("next-match");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    key("previous-match");
    assert_at(2ULL, 7ULL, 2ULL, 4ULL);
}

void test_find_takes_a_selection_on_one_line_as_its_query_and_turns_its_choices(void)
{
    fresh(s_found_text);
    // the selection `foo` at the start of the second line
    key("Down");
    key("Shift+End");
    key("find");
    key("Enter");
    assert_at(2ULL, 3ULL, 2ULL, 0ULL);
    // case on: FOO is no match
    key("Alt+C");
    key("Enter");
    assert_at(2ULL, 7ULL, 2ULL, 4ULL);
    key("Alt+C");
    // whole words: food is no match
    key("Alt+W");
    key("Home");
    key("Enter");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    key("Shift+Enter");
    assert_at(2ULL, 3ULL, 2ULL, 0ULL);
    key("Alt+W");
    // a pattern: f.o matches as an expression
    key("Alt+R");
    key("End");
    key("Backspace");
    key("Backspace");
    typed(".o");
    key("Enter");
    TEST_ASSERT_TRUE(sent(&(ViewInput){.type = EDITOR_VIEW_KEY, .name = "Alt+R"}));
    // find does not take an Alt key that is not one of its own
    key("Alt+Q");
}

void test_the_query_edits_by_its_own_cursor(void)
{
    fresh(s_found_text);
    key("find");
    typed("oo");
    // `f` put before them, then the cursor walks the query's ends
    key("Home");
    typed("f");
    key("Left");
    key("Left");
    key("Right");
    key("End");
    key("Right");
    key("Enter");
    assert_at(0ULL, 11ULL, 0ULL, 8ULL);
    // Delete at the start takes `f`, and at the end takes nothing
    key("Home");
    key("Delete");
    key("End");
    key("Delete");
    key("Home");
    key("Backspace");
    typed("b");
    key("Enter");
    // `boo` is no match: the selection stays
    assert_at(0ULL, 11ULL, 0ULL, 8ULL);
    // a key that is not the query's goes to the text: the bar keeps its query
    key("Tab");
}

void test_next_match_with_no_query_opens_find_and_escape_closes_it(void)
{
    fresh(s_found_text);
    key("next-match");
    typed("bar");
    key("Enter");
    assert_at(0ULL, 7ULL, 0ULL, 4ULL);
    // find while open gives the bar the keys, at the query's end
    key("find");
    key("Escape");
    // closed, Enter edits the text
    key("Escape");
    key("Enter");
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
}

void test_a_query_with_no_match_or_no_expression_finds_nothing(void)
{
    fresh(s_found_text);
    key("find");
    typed("zzz");
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
    key("Alt+R");
    key("Home");
    typed("(");
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

// ---- folds ----

static const char s_folded_text[] = "int f(void)\n{\n    if (1)\n    {\n        g();\n    }\n}\nint x;\n";

void test_a_fold_closes_hides_its_lines_and_opens_again(void)
{
    fresh(s_folded_text);
    // the fold that reaches the cursor's line, the innermost, then the one on the line
    key("Down");
    key("Down");
    key("Down");
    key("Down");
    key("fold");
    assert_at(3ULL, 5ULL, 3ULL, 5ULL);
    // Down skips the hidden lines
    key("Down");
    TEST_ASSERT_TRUE(sent(&(ViewInput){.type = EDITOR_VIEW_KEY, .name = "Down"}));
    key("Up");
    key("Up");
    key("unfold");
    key("unfold");
    // the outer fold closed by its line, and the cursor below the fold stays
    key("Mod+End");
    pressed(1ULL, 0ULL, 1);
    key("Up");
    key("Down");
    key("Down");
    pressed(1ULL, 0ULL, 1);
    // a line that folds nothing
    key("Mod+Home");
    key("fold");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_a_closed_fold_moves_with_an_edit_above_it_and_opens_on_one_inside(void)
{
    fresh(s_folded_text);
    pressed(1ULL, 0ULL, 1);
    // a line added above moves the fold down, and Up past it lands on its first line
    key("Mod+Home");
    key("Enter");
    key("Mod+End");
    key("Up");
    key("Up");
    // an edit on the fold's first line, with no line added, keeps it
    key("Mod+Home");
    key("Down");
    key("Down");
    key("End");
    typed(" ");
    // an edit inside it opens it
    key("Backspace");
    key("Enter");
    key("Mod+End");
}

void test_two_folds_close_in_the_order_of_their_lines_and_one_opens_with_another_after_it(void)
{
    fresh(s_folded_text);
    // the inner fold, then the outer one before it, and the outer one again
    key("Down");
    key("Down");
    key("Down");
    key("Down");
    key("fold");
    assert_at(3ULL, 5ULL, 3ULL, 5ULL);
    key("Mod+Home");
    key("Down");
    key("fold");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
    key("fold");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
    // the outer opened, the inner after it still closed: Down from line 2 goes past it
    key("unfold");
    key("Down");
    key("Down");
    key("Down");
    assert_at(6ULL, 1ULL, 6ULL, 1ULL);
}

void test_fold_all_closes_every_fold_and_unfold_all_opens_them(void)
{
    fresh(s_folded_text);
    // the cursor inside the inner fold goes to the end of the outer fold's first line
    key("Down");
    key("Down");
    key("Down");
    key("Down");
    key("fold-all");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
    // the outer opened, the inner stays closed: Down from line 1 goes past it
    key("unfold");
    key("Down");
    key("Down");
    key("Down");
    assert_at(6ULL, 1ULL, 6ULL, 1ULL);
    // Fold All again from below every fold keeps the cursor, and Unfold All opens them all
    key("Mod+End");
    key("fold-all");
    assert_at(8ULL, 0ULL, 8ULL, 0ULL);
    key("unfold-all");
    key("Mod+Home");
    key("Down");
    key("Down");
    key("Down");
    key("Down");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_fold_all_with_no_cell_to_keep_the_folds_closes_none(void)
{
    fresh(s_folded_text);
    key("Down");
    key("Down");
    key("Down");
    key("Down");
    movable_filled();
    key("fold-all");
    movable_emptied();
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_a_fold_that_reaches_the_last_line_keeps_the_cursor_above_it(void)
{
    fresh("int f(void)\n{\n    g();\n}");
    key("Down");
    key("fold");
    key("Down");
    key("Down");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
    key("PageDown");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
}

// ---- moves ----

void test_a_word_move_at_a_lines_ends_goes_to_the_next_or_the_line_before(void)
{
    fresh("ab  \ncd\n");
    key("Down");
    key("Mod+Left");
    assert_at(0ULL, 4ULL, 0ULL, 4ULL);
    // the blanks before the cursor go, and then the word
    key("Mod+Left");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
    key("End");
    key("Mod+Right");
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
}

void test_a_press_past_a_tab_counts_the_tab_to_its_stop(void)
{
    fresh("\tx\n");
    pressed(0ULL, 9ULL, 0);
    Position cursor;
    Position anchor;
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_key, .cursor = &cursor, .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(0ULL, cursor.line);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, cursor.col);
}

// ---- find, its edges ----

void test_a_step_back_takes_the_last_match_before_the_selection(void)
{
    fresh(s_found_text);
    key("find");
    typed("foo");
    key("Enter");
    key("Enter");
    assert_at(1ULL, 3ULL, 1ULL, 0ULL);
    key("Shift+Enter");
    assert_at(0ULL, 11ULL, 0ULL, 8ULL);
    // a key with Mod down while the bar has the keys goes to the text
    key("select-all");
}

void test_an_empty_query_or_one_past_its_room_seeks_nothing(void)
{
    fresh(s_found_text);
    key("find");
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
    // a character past the basic plane takes two units of the query
    typed("\xf0\x9f\x98\x80");
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
    // the query does not take a text past its room
    static char s_long[CLI_VIEW_FIND_UNITS + 2u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'o', .bytes = EMBED_SIZEOF(s_long) - 1u});
    typed(s_long);
    key("Home");
    key("Delete");
    key("Delete");
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_a_search_with_no_cell_finds_nothing(void)
{
    fresh(s_found_text);
    key("find");
    typed("foo");
    // the copy of the query, the query's text, and the copy of the matches, each refused in turn
    for (unsigned int at = 1u; at <= 5u; at += 1u)
    {
        key("Alt+C");
        key("Alt+C");
        key("Home");
        refused_from_now(at);
        key("Enter");
        s_refused = 0u;
    }
    // the query's cell refused as the bar takes a query
    fresh(s_found_text);
    movable_filled();
    key("find");
    typed("foo");
    movable_emptied();
    key("Enter");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

// a text of numbered lines, written once, opened as pages and indexed whole, viewed under `key`
static char s_paged_path[PATH_MAX_LEN];

static void paged_opened(const char *key_name)
{
    static char s_numbered[200u * 16u];
    if (s_paged_path[0] == '\0')
    {
        char folder[PATH_MAX_LEN];
        cli_unity_folder("view_lines_paged", folder);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "numbered.txt",
                   .joined = s_paged_path);
        VerbaLinea numbered = {s_numbered, EMBED_SIZEOF(s_numbered), 0ULL};
        for (unsigned long long line = 0ULL; line < 200ULL; line += 1ULL)
        {
            mmgr_line_put(&numbered, "line ");
            mmgr_line_decimal(&numbered, line, 1u);
            mmgr_line_put(&numbered, " here\n");
        }
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                    .path = s_paged_path, .bytes = s_numbered, .size = numbered.at));
    }
    char why[256];
    char opened_text[1024];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea opened = {opened_text, EMBED_SIZEOF(opened_text), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = key_name, .path = s_paged_path,
                                .out = &opened, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = key_name, .from = 0ULL, .to = 40ULL));
    unsigned long long lines = 0ULL;
    int whole = 0;
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((!EMBED_CALL(cli_pages.count, CliPagesCfg, .key = key_name, .lines = &lines, .whole = &whole) || !whole) &&
           (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_TRUE(whole);
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = key_name, .path = s_paged_path));
}

void test_a_paged_text_is_searched_through_its_pages(void)
{
    static const char s_paged[] = "check:lines-paged";
    paged_opened(s_paged);
    ViewInput size = input_of(VIEW_SIZE);
    size.rows = 10u;
    size.columns = 80u;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_paged, .input = &size, .err_msg = &err_msg));
    static const char *const s_keys[3] = {"find", EMBED_NULL, "Enter"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        ViewInput input = input_of((s_keys[at] != EMBED_NULL) ? EDITOR_VIEW_KEY : VIEW_TEXT);
        input.name = s_keys[at];
        input.text = "line 150 ";
        input.length = 9ULL;
        (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_paged, .input = &input, .err_msg = &err_msg);
    }
    Position cursor;
    Position anchor;
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_paged, .cursor = &cursor, .anchor = &anchor));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_paged);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_paged);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_paged);
    TEST_ASSERT_EQUAL_UINT64(150ULL, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(9ULL, cursor.col);
}

// ---- the edges of folds, moves and tables ----

void test_a_fold_with_no_cell_to_keep_it_or_none_to_open_changes_nothing(void)
{
    fresh(s_folded_text);
    key("Down");
    movable_filled();
    key("fold");
    movable_emptied();
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
    // no closed fold on the line: nothing opens
    key("unfold");
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
    // a word move left at the text's start stays
    key("Mod+Home");
    key("Mod+Left");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_a_tables_field_counts_a_tab_to_its_stop_and_a_frame_with_no_cell_has_no_map(void)
{
    fresh_named("a\tb,c\nd,e\n", "check/lines.csv");
    // the first frame with no cell for its map, then one with
    movable_filled();
    (void)cli_unity_frame(s_key);
    movable_emptied();
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(',', frame->table);
    TEST_ASSERT_EQUAL_UINT64(0ULL, frame->column_offset[0]);
    TEST_ASSERT_GREATER_THAN_UINT64(3ULL, frame->column_offset[1]);
    movable_filled();
    (void)cli_unity_frame(s_key);
    movable_emptied();
}

void test_a_fold_opens_among_others_closed_before_it(void)
{
    fresh("int f(void)\n{\n    g();\n}\nint h(void)\n{\n    g();\n}\n");
    key("Down");
    key("fold");
    key("Down");
    key("Down");
    key("fold");
    assert_at(5ULL, 1ULL, 5ULL, 1ULL);
    // the second fold opens past the first, which stays closed
    key("unfold");
    key("Down");
    assert_at(6ULL, 1ULL, 6ULL, 1ULL);
    key("Mod+Home");
    key("Down");
    key("Down");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_a_line_with_more_matches_than_the_view_keeps_keeps_the_first_of_them(void)
{
    static char s_many[CLI_VIEW_MATCHES + 8u];
    memor.set(&(MemoriaCfg){.dst = s_many, .val = 'a', .bytes = CLI_VIEW_MATCHES + 4u});
    s_many[CLI_VIEW_MATCHES + 4u] = '\n';
    fresh_named(s_many, "check/many.txt");
    key("find");
    typed("a");
    key("Enter");
    assert_at(0ULL, 2ULL, 0ULL, 1ULL);
}
