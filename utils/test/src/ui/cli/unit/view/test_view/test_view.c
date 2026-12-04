// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view.c: a view opened on a stored text holds the cursor and the selection. The keys move the cursor by
// characters, words, lines, the line's ends and pages, and Shift makes the selection longer. Text typed replaces the
// selection. Backspace, Delete, Enter and Tab edit.
//
// Undo and redo step the text back and forth, and a run of typed text is one step. The pointer puts the cursor and
// drags a selection, and a double click selects the word. The view follows the cursor, and the frame carries the rows
// in view, the cursor, the anchor and the lines' runs. Each case opens its own view
#include "../../../../../../../../ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:view";
static const char s_key2[] = "check:words";
static const char s_paged[] = "check:paged";
static const char s_text[] = "int main\n{\n    return 0;\n}\n";
static const char s_words_text[] = "alpha beta\nalp gamma\n";

static char s_out[1u << 16u];
static char s_error[256];
static int s_folder_created;
static char s_folder[CLI_PATH_MAX_LEN];
static char s_numbered_path[CLI_PATH_MAX_LEN];
static char s_numbered[300 * 16];

static CliViewInput view_key(const char *name)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_KEY;
    input.name = name;
    return input;
}

static CliViewInput view_text(const char *text)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_TEXT;
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    return input;
}

static CliViewInput view_pointer(unsigned int pointer, unsigned long long row, unsigned long long column,
                                 unsigned int clicks, int shift)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_POINTER;
    input.pointer = pointer;
    input.row = row;
    input.column = column;
    input.clicks = clicks;
    input.shift = shift;
    return input;
}

static CliViewInput view_size(unsigned int rows)
{
    CliViewInput input = view_key("");
    input.type = CLI_VIEW_SIZE;
    input.rows = rows;
    input.columns = 80u;
    return input;
}

// the input sent to the view `key`, asserted accepted
static void input_sent_to(const char *key, const CliViewInput *input)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int accepted =
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, s_error);
}

// the input sent to the view, asserted accepted
static void input_sent(const CliViewInput *input)
{
    input_sent_to(s_key, input);
}

// a key sent to the view, asserted accepted
static void key(const CliNameCfg *args)
{
    const CliViewInput input = view_key(args->name);
    input_sent(&input);
}

// a key sent `count` times
static void key_times(const char *name, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(key, CliNameCfg, .name = name);
    }
}

// text typed into the view, asserted accepted
static void typed(const char *text)
{
    const CliViewInput input = view_text(text);
    input_sent(&input);
}

// the cursor asserted at line, col and the anchor at anchor_line, anchor_col
static void assert_at(unsigned long long line, unsigned long long col, unsigned long long anchor_line,
                      unsigned long long anchor_col)
{
    CliPosition cursor;
    CliPosition anchor;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_key, .cursor = &cursor, .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(line, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(col, cursor.col);
    TEST_ASSERT_EQUAL_UINT64(anchor_line, anchor.line);
    TEST_ASSERT_EQUAL_UINT64(anchor_col, anchor.col);
}

// the lines the document gives asserted to read as the text the context holds
static void lines_match(const CliEachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the text's lines from `first` to before `last` asserted to read as `required`, joined by "\n"
static void assert_reads(unsigned long long first, unsigned long long last, const char *required)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = s_key, .first = first,
                                .last = last - 1ULL, .each = lines_match, .context = (void *)required));
}

// how many lines the text has
static unsigned long long lines_now(void)
{
    CliShape shape;
    return EMBED_CALL(cli_document_text.shape, CliDocumentTextCfg, .key = s_key, .shape = &shape) ? shape.lines : 0ULL;
}

// the whole text asserted to read as `required`, its lines joined by "\n"
static void assert_full_text(const char *required)
{
    assert_reads(0ULL, lines_now(), required);
}

// a view opened anew on `text` as the file `path`, its language the plugin's by the extension, sized twenty rows
static void fresh_named(const char *text, const char *path)
{
    CliShape shape;
    const CliViewInput size = view_size(20u);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = path));
    input_sent(&size);
}

// a view opened anew on `text`, as a file of the C plugin's language
static void fresh(const char *text)
{
    fresh_named(text, "check/view.c");
}

// a new view on `text`, `rows` rows high. The C plugin's grammar colors it as it colors the branch of a file, and its
// regions become folding ranges
static void colored_view(const char *text, unsigned int rows)
{
    char id[CLI_NAME_MAX_LEN];
    char grammar[CLI_NAME_MAX_LEN];
    const CliViewInput size = view_size(rows);
    VerbaLinea why = {s_error, sizeof(s_error), 0ULL};
    fresh_named(text, "check/view.c");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                .path = "check/view.c", .id_out = id));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_plugins_id_key.grammar_store, CliPluginsIdKeyCfg, .id = id, .key = grammar, .err_msg = &why));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_key_grammar.colored_by, CliDocumentKeyGrammarCfg, .key = s_key,
                                .grammar = grammar));
    cli_document_walk();
    input_sent(&size);
}

// the C text's view, sized three rows
static void main_view(void)
{
    colored_view(s_text, 3u);
}

// the C view with `(void)` typed after main, the cursor after it
static void main_typed(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    typed("(void)");
}

// the C view with the cursor at the start of its third line
static void main_at_line_two(void)
{
    main_view();
    key_times("Down", 2u);
}

// the C view with `(void)` typed and the region opened on its second line folded, the cursor at that line's end
static void main_folded(void)
{
    main_typed();
    cli_document_walk();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Home");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+[");
}

// a second text stored and viewed, its cursor pressed to after `alp` on the second line
static void words_view(void)
{
    const CliViewInput sized = {CLI_VIEW_SIZE, NULL, NULL, 0ULL, 0u, 0ULL, 0ULL, 0u, 0, 0ULL, 10u, 40u, 0};
    const CliViewInput pressed = {
        CLI_VIEW_POINTER, NULL, NULL, 0ULL, CLI_VIEW_POINTER_DOWN, 1ULL, 3ULL, 1u, 0, 0ULL, 0u, 0u, 0};
    const CliViewInput released = {
        CLI_VIEW_POINTER, NULL, NULL, 0ULL, CLI_VIEW_POINTER_UP, 1ULL, 3ULL, 1u, 0, 0ULL, 0u, 0u, 0};
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key2, .text = s_words_text,
                                .size = sizeof(s_words_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key2, .path = "check/words.txt"));
    input_sent_to(s_key2, &sized);
    input_sent_to(s_key2, &pressed);
    input_sent_to(s_key2, &released);
}

// the place of the view under `key` among the views, -1 where none is
static int place_of(const char *key)
{
    int place = -1;
    for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
    {
        char named[CLI_NAME_MAX_LEN];
        if (cli_view_key(&(CliViewAtCfg){.at = at, .key_out = named}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = named, .other = key, .cap = CLI_NAME_MAX_LEN}))
        {
            // a place among the views is far inside what an int represents
            place = (int)at;
        }
    }
    return place;
}

void test_the_view_displayed_and_the_one_displayed_before_it_are_known_by_their_places(void)
{
    fresh_named(s_text, "check/view.c");
    const int first = place_of(s_key);
    TEST_ASSERT_TRUE(first >= 0);
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(first, cli_view_displayed());
    words_view();
    const int second = place_of(s_key2);
    TEST_ASSERT_TRUE((second >= 0) && (second != first));
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)second});
    TEST_ASSERT_EQUAL_INT(second, cli_view_displayed());
    TEST_ASSERT_EQUAL_INT(first, cli_view_last());
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
}

void test_the_split_holds_a_view_beside_the_one_displayed_and_the_two_trade_places(void)
{
    fresh_named(s_text, "check/view.c");
    const int first = place_of(s_key);
    words_view();
    const int second = place_of(s_key2);
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(-1, cli_view_beside());
    cli_view_beside_show(&(CliViewAtCfg){.at = (unsigned int)second});
    TEST_ASSERT_EQUAL_INT(second, cli_view_beside());
    TEST_ASSERT_EQUAL_INT(first, cli_view_displayed());
    cli_view_beside_swap();
    TEST_ASSERT_EQUAL_INT(second, cli_view_displayed());
    TEST_ASSERT_EQUAL_INT(first, cli_view_beside());
    // the view of the second split, shown, trades places with the one on display
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(first, cli_view_displayed());
    TEST_ASSERT_EQUAL_INT(second, cli_view_beside());
    cli_view_beside_close();
    TEST_ASSERT_EQUAL_INT(-1, cli_view_beside());
    // the close of the view on display gives the keys to the view of the second split, and the split shuts
    cli_view_beside_show(&(CliViewAtCfg){.at = (unsigned int)second});
    cli_view_show(&(CliViewAtCfg){.at = (unsigned int)first});
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    TEST_ASSERT_EQUAL_INT(place_of(s_key2), cli_view_displayed());
    TEST_ASSERT_EQUAL_INT(-1, cli_view_beside());
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
}

// the test fixture: a file of 300 numbered lines, written once per process. The pages open it with a branch over it,
// index it, and show it in a view ten rows high
static void paged_view(void)
{
    const CliViewInput size = view_size(10u);
    char err_text[256];
    VerbaLinea err_msg = {err_text, sizeof(err_text), 0ULL};
    VerbaLinea opened = {s_out, sizeof(s_out), 0ULL};
    unsigned long long lines = 0ULL;
    int whole = 0;
    if (!s_folder_created)
    {
        VerbaLinea numbered = {s_numbered, sizeof(s_numbered), 0ULL};
        s_folder_created = 1;
        cli_unity_folder("view", s_folder);
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "numbered.txt",
                   .joined = s_numbered_path);
        for (unsigned long long line = 0ULL; line < 300ULL; line += 1ULL)
        {
            mmgr_line_put(&numbered, "line ");
            mmgr_line_decimal(&numbered, line, 1u);
            mmgr_line_put(&numbered, " here\n");
        }
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                    .path = s_numbered_path, .bytes = s_numbered, .size = numbered.at));
    }
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages_path.open, CliPagesPathCfg, .key = s_paged, .path = s_numbered_path,
                                .out = &opened, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = s_paged, .from = 0ULL, .to = 40ULL));
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    while ((!EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_paged, .lines = &lines, .whole = &whole) || !whole) &&
           (cli_clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_TRUE(whole);
    TEST_ASSERT_EQUAL_UINT64(301ULL, lines);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_paged, .path = s_numbered_path));
    input_sent_to(s_paged, &size);
}

// the paged view closed and its text released
static void paged_closed(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_paged);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_paged);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_paged);
}

// a key sent to the paged view, asserted accepted
static void paged_key(const char *name)
{
    const CliViewInput input = view_key(name);
    input_sent_to(s_paged, &input);
}

// the paged cursor asserted at line, col, the anchor there too
static void assert_paged_at(unsigned long long line, unsigned long long col)
{
    CliPosition cursor;
    CliPosition anchor;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_paged, .cursor = &cursor,
                                .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(line, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(col, cursor.col);
    TEST_ASSERT_EQUAL_UINT64(line, anchor.line);
    TEST_ASSERT_EQUAL_UINT64(col, anchor.col);
}

// the paged view moved to the start of the word `here` on the line before last
static void paged_at_word(void)
{
    paged_view();
    paged_key("Mod+End");
    paged_key("Up");
    paged_key("End");
    paged_key("Mod+Left");
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

void test_a_wheel_moves_the_top_by_its_rows_from_where_it_is_and_stops_at_the_texts_ends(void)
{
    fresh("a\nb\nc\nd\ne\nf");
    CliViewInput wheel = view_key("");
    wheel.type = CLI_VIEW_WHEEL;
    wheel.top = CLI_VIEW_WHEEL_UNBOUND;
    wheel.wheel_rows = 3LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(3ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
    wheel.wheel_rows = -1LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(2ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
    wheel.wheel_rows = -5LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
    wheel.wheel_rows = 50LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(5ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
}

void test_a_wheel_takes_the_top_no_further_down_than_the_line_it_is_bounded_at(void)
{
    fresh("a\nb\nc\nd\ne\nf");
    CliViewInput wheel = view_key("");
    wheel.type = CLI_VIEW_WHEEL;
    wheel.top = 2ULL;
    wheel.wheel_rows = 4LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(2ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
    wheel.wheel_rows = -1LL;
    input_sent(&wheel);
    TEST_ASSERT_EQUAL_UINT64(1ULL, cli_view_top(&(CliViewAtCfg){.key = s_key}));
}

// a text of a short line and a line of 200 characters, the view sized 80 columns
static void wide_view(void)
{
    static char s_wide[3u + 200u + 1u];
    VerbaLinea wide = {s_wide, sizeof(s_wide), 0ULL};
    mmgr_line_put(&wide, "ab\n");
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        mmgr_line_ch(&wide, (char)('a' + (char)(at % 26u)));
    }
    (void)mmgr_line_finish(&wide);
    fresh(s_wide);
}

void test_the_view_follows_the_cursor_across_and_retains_its_cell_in_the_columns(void)
{
    wide_view();
    key_times("Down", 1u);
    EMBED_CALL(key, CliNameCfg, .name = "End");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_TRUE(frame->left > 0ULL);
    TEST_ASSERT_TRUE(frame->left <= 200ULL);
    TEST_ASSERT_TRUE(200ULL < frame->left + 80ULL);
    TEST_ASSERT_EQUAL_UINT64(200ULL, frame->widest);
    EMBED_CALL(key, CliNameCfg, .name = "Home");
    const CliViewFrame *const back = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(back);
    TEST_ASSERT_EQUAL_UINT64(0ULL, back->left);
}

void test_a_slide_puts_the_first_column_and_stops_at_the_widest_line_less_the_columns(void)
{
    wide_view();
    const CliViewFrame *const displayed = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(displayed);
    TEST_ASSERT_EQUAL_UINT64(200ULL, displayed->widest);
    CliViewInput slide = view_key("");
    slide.type = CLI_VIEW_SLIDE;
    slide.column = 30ULL;
    input_sent(&slide);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(30ULL, frame->left);
    TEST_ASSERT_EQUAL_UINT64(30ULL + 80ULL, frame->row[1].length);
    TEST_ASSERT_EQUAL_UINT64(2ULL, frame->row[0].length);
    slide.column = 5000ULL;
    input_sent(&slide);
    const CliViewFrame *const far = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(far);
    TEST_ASSERT_EQUAL_UINT64(200ULL - 80ULL, far->left);
    TEST_ASSERT_EQUAL_UINT64(200ULL, far->row[1].length);
}

void test_a_table_frame_positions_each_field_at_its_column_offset(void)
{
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32('\t', frame->table);
    TEST_ASSERT_EQUAL_UINT32(0u, frame->table_quote);
    TEST_ASSERT_EQUAL_UINT32(3u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(0ULL, frame->column_offset[0]);
    TEST_ASSERT_EQUAL_UINT64(5ULL, frame->column_offset[1]);
    TEST_ASSERT_EQUAL_UINT64(8ULL, frame->column_offset[2]);
    TEST_ASSERT_EQUAL_UINT64(9ULL, frame->widest);
}

void test_a_cell_in_a_table_column_maps_to_the_field_at_that_cell(void)
{
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = s_key, .row = 0ULL, .column = 6ULL,
                                .line = &line, .col = &col));
    TEST_ASSERT_EQUAL_UINT64(3ULL, col);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = s_key, .row = 0ULL, .column = 8ULL,
                                .line = &line, .col = &col));
    TEST_ASSERT_EQUAL_UINT64(5ULL, col);
}

void test_a_quoted_field_contains_the_delimiter_as_a_character(void)
{
    fresh_named("a,\"x,y\",c\nlonger,b,c", "check/table.csv");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(',', frame->table);
    TEST_ASSERT_EQUAL_UINT32('"', frame->table_quote);
    TEST_ASSERT_EQUAL_UINT32(3u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(7ULL, frame->column_offset[1]);
    TEST_ASSERT_EQUAL_UINT64(13ULL, frame->column_offset[2]);
}

void test_a_file_that_is_not_a_table_has_no_column_offsets(void)
{
    fresh(s_text);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(0u, frame->table);
    TEST_ASSERT_EQUAL_UINT32(0u, frame->column_count);
}

void test_a_table_s_column_widths_are_measured_over_every_line_as_it_opens(void)
{
    const CliViewInput size = view_size(1u);
    // the frame of a one-row view holds the rows past it too, three lines of five, and the widest field is on the last
    fresh_named("a\tb\nx\ty\nx\ty\nx\ty\nlonger\tc", "check/table.tsv");
    input_sent(&size);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(1u + CLI_VIEW_ROWS_PAST, frame->count);
    TEST_ASSERT_EQUAL_UINT32(2u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(7ULL, frame->column_offset[1]);
}

void test_a_table_frame_carries_the_offset_past_its_last_column(void)
{
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(3u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(10ULL, frame->column_offset[3]);
}

void test_a_column_input_sets_that_column_s_width(void)
{
    CliViewInput input = view_key("");
    input.type = CLI_VIEW_COLUMN;
    input.column = 0ULL;
    input.columns = 10u;
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    input_sent(&input);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(11ULL, frame->column_offset[1]);
    TEST_ASSERT_EQUAL_UINT64(14ULL, frame->column_offset[2]);
    input.columns = 2u;
    input_sent(&input);
    const CliViewFrame *const narrowed = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(narrowed);
    TEST_ASSERT_EQUAL_UINT64(3ULL, narrowed->column_offset[1]);
}

void test_a_table_s_map_positions_each_field_at_its_column(void)
{
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_TRUE(cli_view_map_place(&(CliViewMapCfg){.key = s_key, .first = 0ULL, .last = 1ULL}));
    unsigned long long from = 0ULL;
    unsigned int count = 0u;
    TEST_ASSERT_TRUE(cli_view_map_lines(&(CliViewMapCfg){.from_out = &from, .count_out = &count}));
    TEST_ASSERT_EQUAL_UINT32(2u, count);
    CliDocumentMapBar bars[4];
    TEST_ASSERT_EQUAL_UINT32(3u, cli_view_map_line_bars(&(CliViewMapCfg){.line = 0ULL, .capacity = 4u, .bars_out = bars}));
    TEST_ASSERT_EQUAL_UINT32(3u, cli_view_map_line_bars(&(CliViewMapCfg){.line = 1ULL, .capacity = 4u, .bars_out = bars}));
    // the second line's bars: its fields at their columns, each as wide as it measures
    static const unsigned int s_bars[3][2] = {{0u, 4u}, {5u, 1u}, {8u, 1u}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT32(s_bars[at][0], bars[at].start);
        TEST_ASSERT_EQUAL_UINT32(s_bars[at][1], bars[at].width);
    }
    // a capacity under the line's bars reads the first of them alone
    TEST_ASSERT_EQUAL_UINT32(2u, cli_view_map_line_bars(&(CliViewMapCfg){.line = 1ULL, .capacity = 2u, .bars_out = bars}));
    TEST_ASSERT_EQUAL_UINT32(0u, cli_view_map_line_bars(&(CliViewMapCfg){.line = 2ULL, .capacity = 4u, .bars_out = bars}));
    cli_view_map_release(&(CliViewMapCfg){.key = NULL});
}

// what the views last passed the watcher: the moment and its key and path, and the last frame's view
static char s_watched[256];
static CliViewDrawn s_drawn;

static void watched_put(const char *moment, const char *key, const char *path)
{
    VerbaLinea line = {s_watched, sizeof(s_watched), 0ULL};
    mmgr_line_put(&line, moment);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, key);
    if (path != NULL)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, path);
    }
    (void)mmgr_line_finish(&line);
}

static void watched_drawn(const CliViewDrawn *drawn)
{
    s_drawn = *drawn;
    watched_put("drawn", drawn->key, NULL);
}

static void watched_opened(const char *key, const char *path)
{
    watched_put("opened", key, path);
}

static void watched_closing(const char *key)
{
    watched_put("closing", key, NULL);
}

void test_the_watcher_is_passed_each_view_opened_each_frame_made_and_each_view_closing(void)
{
    static const CliViewWatcher s_watcher = {watched_drawn, watched_opened, watched_closing};
    cli_view_watch(&(CliViewAtCfg){.watcher = &s_watcher});
    fresh_named("one\ntwo\nthree", "check/watched.c");
    TEST_ASSERT_EQUAL_STRING("opened check:view check/watched.c", s_watched);
    key_times("Down", 1u);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_STRING("drawn check:view", s_watched);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_drawn.cursor.line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_drawn.top);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_drawn.lines);
    TEST_ASSERT_EQUAL_UINT(20u, s_drawn.rows);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    TEST_ASSERT_EQUAL_STRING("closing check:view", s_watched);
    cli_view_watch(&(CliViewAtCfg){.watcher = NULL});
}

void test_a_views_name_is_the_last_part_of_its_files_path(void)
{
    fresh_named("a", "check/sub\\named.txt");
    unsigned int at = 0u;
    char key[CLI_NAME_MAX_LEN];
    while ((at < cli_view_count()) && cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key, .cap = CLI_NAME_MAX_LEN}))
    {
        at += 1u;
    }
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_STRING("named.txt", cli_view_name_at(&(CliViewAtCfg){.at = at, .path_out = path}));
    TEST_ASSERT_NULL(cli_view_name_at(&(CliViewAtCfg){.at = cli_view_count(), .path_out = path}));
}

void test_a_view_opened_with_no_path_is_a_panes_and_is_among_no_tabs(void)
{
    fresh_named("a", "check/named.txt");
    const unsigned int before = cli_view_count();
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key2, .text = "pane", .size = 4u,
                                .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key2, .path = ""));
    TEST_ASSERT_EQUAL_UINT(before, cli_view_count());
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
    {
        TEST_ASSERT_TRUE(cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}));
        TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key2, .cap = CLI_NAME_MAX_LEN}));
    }
    cli_view_show(&(CliViewAtCfg){.at = before - 1u});
    TEST_ASSERT_EQUAL_INT((int)before - 1, cli_view_displayed());
    TEST_ASSERT_TRUE(cli_view_key(&(CliViewAtCfg){.at = (unsigned int)cli_view_displayed(), .key_out = key}));
    TEST_ASSERT_TRUE(cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key, .cap = CLI_NAME_MAX_LEN}));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
}

void test_a_view_does_not_open_on_a_text_not_stored(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = "check:none", .path = ""));
}

void test_the_cursor_begins_at_the_texts_start(void)
{
    main_view();
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_right_moves_a_character(void)
{
    main_view();
    key_times("Right", 3u);
    assert_at(0ULL, 3ULL, 0ULL, 3ULL);
}

void test_end_moves_to_the_lines_end(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    assert_at(0ULL, 8ULL, 0ULL, 8ULL);
}

void test_right_at_the_end_moves_to_the_next_lines_start(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
}

void test_left_at_the_start_moves_to_the_line_befores_end(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Left");
    assert_at(0ULL, 8ULL, 0ULL, 8ULL);
}

void test_down_stores_the_column_as_far_as_the_line_reaches(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
}

void test_down_again_finds_the_column_stored(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Down", 2u);
    assert_at(2ULL, 8ULL, 2ULL, 8ULL);
}

void test_home_moves_to_the_lines_first_character(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Down", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Home");
    assert_at(2ULL, 4ULL, 2ULL, 4ULL);
}

void test_home_again_moves_to_the_lines_start(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Down", 2u);
    key_times("Home", 2u);
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_mod_right_moves_end_the_word(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Right");
    assert_at(2ULL, 10ULL, 2ULL, 10ULL);
}

void test_mod_left_moves_to_the_words_start(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Right");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Left");
    assert_at(2ULL, 4ULL, 2ULL, 4ULL);
}

void test_shift_end_extends_the_selection_to_the_end(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Right");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Left");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+End");
    assert_at(2ULL, 13ULL, 2ULL, 4ULL);
}

void test_left_with_a_selection_goes_to_its_start(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Right");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Left");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+End");
    EMBED_CALL(key, CliNameCfg, .name = "Left");
    assert_at(2ULL, 4ULL, 2ULL, 4ULL);
}

void test_mod_end_moves_to_the_texts_end(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_mod_home_moves_to_the_texts_start(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Home");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_page_down_moves_the_rows_less_one(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "PageDown");
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_down_stops_at_the_last_line(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "PageDown");
    key_times("Down", 3u);
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_text_typed_is_written_at_the_cursor_which_follows_it(void)
{
    main_typed();
    assert_reads(0ULL, 1ULL, "int main(void)");
    assert_at(0ULL, 14ULL, 0ULL, 14ULL);
}

void test_backspace_removes_the_character_before_the_cursor(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    assert_reads(0ULL, 1ULL, "int main(void");
    assert_at(0ULL, 13ULL, 0ULL, 13ULL);
}

void test_undo_restores_the_character_and_the_cursor_after_it(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_reads(0ULL, 1ULL, "int main(void)");
    assert_at(0ULL, 14ULL, 0ULL, 14ULL);
}

void test_undo_removes_the_typing_as_one_step(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_reads(0ULL, 1ULL, "int main");
    assert_at(0ULL, 8ULL, 0ULL, 8ULL);
}

void test_redo_restores_the_typing(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Y");
    assert_reads(0ULL, 1ULL, "int main(void)");
}

// whether the view's text reads modified against its save point
static int modified_now(void)
{
    return EMBED_CALL(cli_view_table.modified, CliViewCfg, .key = s_key);
}

void test_a_view_opens_at_its_save_point_and_an_edit_moves_it_away(void)
{
    fresh(s_text);
    TEST_ASSERT_FALSE_MESSAGE(modified_now(), "a view opens at its save point");
    typed("x");
    TEST_ASSERT_TRUE(modified_now());
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_FALSE_MESSAGE(modified_now(), "undo back to the save point");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Y");
    TEST_ASSERT_TRUE(modified_now());
}

void test_a_save_point_put_marks_the_view_where_it_is(void)
{
    fresh(s_text);
    typed("a");
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    TEST_ASSERT_FALSE(modified_now());
    typed("b");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "a character joined to the saved step moves it past the save point");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "undo takes the whole step back, before the save point");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Y");
    TEST_ASSERT_TRUE(modified_now());
}

void test_a_save_point_on_steps_let_go_is_lost_until_put_again(void)
{
    fresh(s_text);
    EMBED_CALL(key, CliNameCfg, .name = "End");
    typed("a");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    typed("c");
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "the step saved at was let go");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_TRUE(modified_now());
    EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = s_key);
    TEST_ASSERT_FALSE(modified_now());
    EMBED_CALL(cli_view_table.unsaved, CliViewCfg, .key = s_key);
    TEST_ASSERT_TRUE_MESSAGE(modified_now(), "a save point lost reads modified where the view is");
}

void test_enter_breaks_the_line(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_reads(0ULL, 2ULL, "int main(void)\n");
    TEST_ASSERT_EQUAL_UINT64(6ULL, lines_now());
    assert_at(1ULL, 0ULL, 1ULL, 0ULL);
}

void test_backspace_at_a_lines_start_joins_it_to_the_one_before(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
    assert_at(0ULL, 14ULL, 0ULL, 14ULL);
}

void test_delete_at_a_lines_end_joins_the_next_to_it(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    assert_reads(0ULL, 1ULL, "int main(void){");
    assert_at(0ULL, 14ULL, 0ULL, 14ULL);
}

void test_undo_parts_the_joined_lines(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_enter_preserves_the_lines_indentation(void)
{
    main_typed();
    key_times("Down", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Home");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_reads(2ULL, 4ULL, "    \n    return 0;");
    assert_at(3ULL, 4ULL, 3ULL, 4ULL);
}

void test_undo_removes_the_break(void)
{
    main_typed();
    key_times("Down", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Home");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
}

void test_tab_indents_by_a_step(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Tab");
    assert_reads(2ULL, 3ULL, "        return 0;");
    assert_at(2ULL, 4ULL, 2ULL, 4ULL);
}

void test_backspace_in_the_indentation_removes_a_step(void)
{
    main_at_line_two();
    EMBED_CALL(key, CliNameCfg, .name = "Tab");
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    assert_reads(2ULL, 3ULL, "    return 0;");
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_shift_right_extends(void)
{
    main_at_line_two();
    key_times("Shift+Right", 2u);
    assert_at(2ULL, 2ULL, 2ULL, 0ULL);
}

void test_escape_collapses_the_selection(void)
{
    main_at_line_two();
    key_times("Shift+Right", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Escape");
    assert_at(2ULL, 2ULL, 2ULL, 2ULL);
}

void test_text_typed_replaces_the_selection(void)
{
    main_at_line_two();
    key_times("Right", 2u);
    key_times("Shift+Left", 2u);
    typed("\t");
    assert_reads(2ULL, 3ULL, "\t  return 0;");
    assert_at(2ULL, 1ULL, 2ULL, 1ULL);
}

void test_undo_restores_the_selection(void)
{
    main_at_line_two();
    key_times("Right", 2u);
    key_times("Shift+Left", 2u);
    typed("\t");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_reads(2ULL, 3ULL, "    return 0;");
    assert_at(2ULL, 0ULL, 2ULL, 2ULL);
}

void test_mod_a_selects_the_complete_text(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    assert_at(4ULL, 0ULL, 0ULL, 0ULL);
}

void test_delete_removes_the_selection_and_undo_restores_it(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines_now());
    assert_reads(0ULL, 1ULL, "");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    TEST_ASSERT_EQUAL_UINT64(5ULL, lines_now());
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_the_pointer_pressed_positions_the_cursor_at_its_cell(void)
{
    const CliViewInput down = view_pointer(CLI_VIEW_POINTER_DOWN, 2ULL, 6ULL, 1u, 0);
    main_view();
    input_sent(&down);
    assert_at(2ULL, 6ULL, 2ULL, 6ULL);
}

void test_the_pointer_dragged_extends_the_selection(void)
{
    const CliViewInput down = view_pointer(CLI_VIEW_POINTER_DOWN, 2ULL, 6ULL, 1u, 0);
    const CliViewInput dragged = view_pointer(CLI_VIEW_POINTER_MOVED, 2ULL, 10ULL, 1u, 0);
    main_view();
    input_sent(&down);
    input_sent(&dragged);
    assert_at(2ULL, 10ULL, 2ULL, 6ULL);
}

void test_a_double_press_selects_the_word(void)
{
    const CliViewInput twice = view_pointer(CLI_VIEW_POINTER_DOWN, 2ULL, 6ULL, 2u, 0);
    main_view();
    input_sent(&twice);
    assert_at(2ULL, 10ULL, 2ULL, 4ULL);
}

void test_the_pointer_end_a_lines_end_positions_the_cursor_at_its_end(void)
{
    const CliViewInput end = view_pointer(CLI_VIEW_POINTER_DOWN, 0ULL, 40ULL, 1u, 0);
    main_typed();
    input_sent(&end);
    assert_at(0ULL, 14ULL, 0ULL, 14ULL);
}

void test_the_word_at_a_position_is_the_word_the_position_touches(void)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word[64];
    words_view();
    const int found =
        EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 7ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = sizeof(word));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(found);
    TEST_ASSERT_EQUAL_UINT64(6ULL, from);
    TEST_ASSERT_EQUAL_UINT64(10ULL, to);
    TEST_ASSERT_EQUAL_STRING("beta", word);
}

void test_a_position_at_a_words_end_touches_it(void)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word[64];
    words_view();
    const int found =
        EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 10ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = sizeof(word));
    const int found_first =
        EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 5ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = sizeof(word));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(found);
    TEST_ASSERT_TRUE(found_first);
    TEST_ASSERT_EQUAL_UINT64(0ULL, from);
    TEST_ASSERT_EQUAL_UINT64(5ULL, to);
}

void test_an_empty_line_has_no_word(void)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word[64];
    words_view();
    const int found =
        EMBED_CALL(cli_view_line.word_at, CliViewLineCfg, .key = s_key2, .line_value = 2ULL, .col_value = 0ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = sizeof(word));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_FALSE(found);
}

void test_a_row_and_a_cell_from_the_views_top_position_a_line_and_a_column(void)
{
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    words_view();
    const int positioned = EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = s_key2, .row = 1ULL,
                                      .column = 7ULL, .line = &line, .col = &col);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(positioned);
    TEST_ASSERT_EQUAL_UINT64(1ULL, line);
    TEST_ASSERT_EQUAL_UINT64(7ULL, col);
}

void test_a_cell_end_the_lines_end_positions_its_end(void)
{
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    words_view();
    const int positioned = EMBED_CALL(cli_view_row.position_at, CliViewRowCfg, .key = s_key2, .row = 0ULL,
                                      .column = 40ULL, .line = &line, .col = &col);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(positioned);
    TEST_ASSERT_EQUAL_UINT64(0ULL, line);
    TEST_ASSERT_EQUAL_UINT64(10ULL, col);
}

void test_the_prefix_is_the_word_before_the_cursor(void)
{
    unsigned long long from = 0ULL;
    char word[64];
    words_view();
    const int found = EMBED_CALL(cli_view_from.prefix, CliViewFromCfg, .key = s_key2, .from = &from, .prefix = word,
                                 .capacity = sizeof(word));
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(found);
    TEST_ASSERT_EQUAL_UINT64(0ULL, from);
    TEST_ASSERT_EQUAL_STRING("alp", word);
}

void test_a_position_input_moves_the_cursor_to_the_line_and_unit(void)
{
    const CliViewInput positioned = {CLI_VIEW_POSITION, NULL, NULL, 0ULL, 0u, 0ULL, 7ULL, 0u, 0, 0ULL, 0u, 0u, 0};
    CliPosition cursor;
    CliPosition anchor;
    words_view();
    input_sent_to(s_key2, &positioned);
    const int read =
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_key2, .cursor = &cursor, .anchor = &anchor);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(read);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(7ULL, cursor.col);
    TEST_ASSERT_EQUAL_UINT64(7ULL, anchor.col);
}

void test_a_position_end_the_text_is_cut_to_its_last_line_and_that_lines_end(void)
{
    const CliViewInput positioned_far = {CLI_VIEW_POSITION, NULL, NULL, 0ULL, 0u, 9ULL, 90ULL, 0u, 0, 0ULL, 0u, 0u, 0};
    CliPosition cursor;
    CliPosition anchor;
    words_view();
    input_sent_to(s_key2, &positioned_far);
    const int read =
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_key2, .cursor = &cursor, .anchor = &anchor);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(read);
    TEST_ASSERT_EQUAL_UINT64(2ULL, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cursor.col);
}

void test_a_view_served_records_the_servers_path_found_until_it_closes(void)
{
    char full[CLI_PATH_MAX_LEN];
    words_view();
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = s_key2, .full_out = full));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_view_full.served_set, CliViewFullCfg, .key = s_key2, .full = "/tree/check/words.txt"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_full_type.serve, CliViewFullTypeCfg, .key = s_key2, .full_out = full));
    TEST_ASSERT_EQUAL_STRING("/tree/check/words.txt", full);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/words.txt"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/other.txt"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_path_type.path, CliViewPathTypeCfg, .key = s_key2, .path_out = full));
    TEST_ASSERT_EQUAL_STRING("check/words.txt", full);
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key2);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_full.serving, CliViewFullCfg, .full = "/tree/check/words.txt"));
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key2);
}

void test_mod_shift_bracket_folds_the_region_opened_on_the_line_the_cursor_at_its_end(void)
{
    main_folded();
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
}

void test_down_steps_over_the_lines_hidden(void)
{
    main_folded();
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_up_steps_back_over_the_lines_hidden(void)
{
    main_folded();
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Up");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
}

void test_the_frame_carries_the_head_lines_of_the_regions_the_top_line_is_in_as_sticky_rows(void)
{
    main_view();
    const CliViewFrame *const at_top = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(at_top);
    TEST_ASSERT_EQUAL_UINT(0u, at_top->stickies);
    // scroll the view to `return 0;`, inside the folding range that the brace line opens. The head of that range,
    // `int main`, becomes the sticky line. It comes after the displayed rows, with its text and runs
    CliViewInput scroll = view_key("");
    scroll.type = CLI_VIEW_SCROLL;
    scroll.top = 2ULL;
    input_sent(&scroll);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(2ULL, frame->top);
    TEST_ASSERT_EQUAL_UINT(1u, frame->stickies);
    const CliViewFrameRow *const sticky = &frame->row[frame->count];
    TEST_ASSERT_EQUAL_UINT64(0ULL, sticky->number);
    TEST_ASSERT_EQUAL_UINT64(8ULL, sticky->length);
    TEST_ASSERT_EQUAL_MEMORY("int main", frame->bytes + sticky->text, 8u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = frame->key,
                                .line = sticky->number, .mirrored = 1) > 0u);
}

void test_nested_regions_pin_each_head_line_outermost_first(void)
{
    static const char s_nested[] = "int main\n{\n    if (x)\n    {\n        return 0;\n    }\n}\n";
    colored_view(s_nested, 3u);
    CliViewInput scroll = view_key("");
    scroll.type = CLI_VIEW_SCROLL;
    scroll.top = 4ULL;
    input_sent(&scroll);
    const CliViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT(2u, frame->stickies);
    TEST_ASSERT_EQUAL_UINT64(0ULL, frame->row[frame->count].number);
    TEST_ASSERT_EQUAL_UINT64(2ULL, frame->row[frame->count + 1u].number);
}

void test_right_at_the_folded_lines_end_goes_to_the_line_after_the_fold(void)
{
    main_folded();
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_left_after_the_fold_goes_back_to_the_folded_lines_end(void)
{
    main_folded();
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    EMBED_CALL(key, CliNameCfg, .name = "Left");
    assert_at(1ULL, 1ULL, 1ULL, 1ULL);
}

void test_an_opener_typed_adds_its_closer_the_cursor_between_them(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("(");
    assert_reads(4ULL, 5ULL, "()");
    assert_at(4ULL, 1ULL, 4ULL, 1ULL);
}

void test_a_closer_typed_before_itself_steps_over_it(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("(");
    typed(")");
    assert_reads(4ULL, 5ULL, "()");
    assert_at(4ULL, 2ULL, 4ULL, 2ULL);
}

void test_a_quote_typed_adds_its_peer(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("\"");
    assert_reads(4ULL, 5ULL, "\"\"");
    assert_at(4ULL, 1ULL, 4ULL, 1ULL);
}

void test_a_quote_typed_before_its_peer_steps_over_it(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("\"");
    typed("\"");
    assert_reads(4ULL, 5ULL, "\"\"");
    assert_at(4ULL, 2ULL, 4ULL, 2ULL);
}

void test_backspace_between_a_pair_of_quotes_removes_both(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("\"");
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    assert_reads(4ULL, 5ULL, "");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_backspace_between_a_bracket_pair_removes_both(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("(");
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    assert_reads(4ULL, 5ULL, "");
    assert_at(4ULL, 0ULL, 4ULL, 0ULL);
}

void test_an_opener_typed_around_a_selection_wraps_it_the_selection_inside(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Home");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Shift+Left", 6u);
    typed("[");
    assert_reads(0ULL, 1ULL, "int main[(void)]");
    assert_at(0ULL, 15ULL, 0ULL, 9ULL);
}

void test_undo_removes_the_wrap(void)
{
    main_typed();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Home");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Shift+Left", 6u);
    typed("[");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_reads(0ULL, 1ULL, "int main(void)");
}

void test_enter_between_a_pair_moves_the_closer_to_its_own_line_the_cursor_a_step_in(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("{");
    assert_reads(4ULL, 5ULL, "{}");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_reads(4ULL, 7ULL, "{\n    \n}");
    assert_at(5ULL, 4ULL, 5ULL, 4ULL);
}

void test_a_closing_bracket_typed_on_a_blank_prefix_moves_the_prefix_back_a_step(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    typed("{");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    typed("}");
    assert_reads(5ULL, 6ULL, "}");
    assert_at(5ULL, 1ULL, 5ULL, 1ULL);
}

void test_enter_after_an_opener_the_line_leaves_open_indents_the_new_line_a_step(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    typed("f");
    typed("(");
    assert_reads(5ULL, 6ULL, "f()");
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    assert_reads(5ULL, 6ULL, "f(");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_reads(6ULL, 7ULL, "    ");
    assert_at(6ULL, 4ULL, 6ULL, 4ULL);
}

void test_enter_after_a_plain_line_preserves_its_indentation(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+End");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    typed("f");
    typed("(");
    EMBED_CALL(key, CliNameCfg, .name = "Delete");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    typed("x");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_reads(7ULL, 8ULL, "    ");
    assert_at(7ULL, 4ULL, 7ULL, 4ULL);
}

void test_mod_f_reads_a_selection_on_one_line_as_the_query_and_f3_seeks_it_with_find_closed(void)
{
    main_view();
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+Right");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+F");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+W");
    EMBED_CALL(key, CliNameCfg, .name = "Enter");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Escape");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "F3");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
}

void test_a_view_closed_is_removed(void)
{
    main_view();
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_view_cursor_table.cursor, CliViewCursorCfg, .key = s_key, .cursor = NULL, .anchor = NULL));
}

void test_mod_end_moves_to_the_paged_texts_last_line(void)
{
    paged_view();
    paged_key("Mod+End");
    assert_paged_at(300ULL, 0ULL);
    paged_closed();
}

void test_end_finds_the_lines_end_through_the_pages(void)
{
    paged_view();
    paged_key("Mod+End");
    paged_key("Up");
    paged_key("End");
    assert_paged_at(299ULL, 13ULL);
    paged_closed();
}

void test_mod_left_moves_a_word_through_the_pages(void)
{
    paged_at_word();
    assert_paged_at(299ULL, 9ULL);
    paged_closed();
}

void test_enter_breaks_a_paged_line_and_backspace_joins_it(void)
{
    unsigned long long lines = 0ULL;
    int whole = 0;
    paged_at_word();
    paged_key("Enter");
    assert_paged_at(300ULL, 0ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_paged, .lines = &lines, .whole = &whole));
    TEST_ASSERT_EQUAL_UINT64(302ULL, lines);
    paged_key("Backspace");
    assert_paged_at(299ULL, 9ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_paged, .lines = &lines, .whole = &whole));
    TEST_ASSERT_EQUAL_UINT64(301ULL, lines);
    paged_closed();
}

void test_mod_j_joins_the_line_to_the_next_with_one_space_and_undo_restores_it(void)
{
    fresh("a  \n   b\n\nc");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+J");
    assert_full_text("a b\n\nc");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_full_text("a  \n   b\n\nc");
}

void test_join_lines_joins_the_selections_lines_a_blank_line_adding_nothing(void)
{
    fresh("one\n  two\n\nthree");
    key_times("Shift+Down", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "join-lines");
    assert_full_text("one two three");
    assert_at(0ULL, 13ULL, 0ULL, 0ULL);
}

void test_a_blank_line_joined_adds_no_space(void)
{
    fresh("   \nb");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+J");
    assert_full_text("b");
}

void test_the_last_line_joins_nothing(void)
{
    fresh("x\ny");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+J");
    assert_full_text("x\ny");
}

void test_alt_down_moves_the_line_down_the_cursor_with_it(void)
{
    fresh("1\n2\n3\n4");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Down");
    assert_full_text("1\n3\n2\n4");
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_alt_up_moves_the_line_up(void)
{
    fresh("1\n2\n3\n4");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Down");
    key_times("Alt+Up", 2u);
    assert_full_text("2\n1\n3\n4");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_the_first_line_does_not_move_up_and_each_move_is_a_step_of_its_own(void)
{
    fresh("1\n2\n3\n4");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Down");
    key_times("Alt+Up", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Up");
    assert_full_text("2\n1\n3\n4");
    key_times("Mod+Z", 3u);
    assert_full_text("1\n2\n3\n4");
}

void test_a_selection_ending_at_a_lines_start_leaves_that_line_out_and_moves_with_its_line(void)
{
    fresh("1\n2\n3\n4");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Down");
    EMBED_CALL(key, CliNameCfg, .name = "move-line-down");
    assert_full_text("2\n1\n3\n4");
    assert_at(2ULL, 0ULL, 1ULL, 0ULL);
}

void test_shift_alt_down_copies_the_line_down_the_cursor_on_the_copy(void)
{
    fresh("1\n2\n3");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Down");
    assert_full_text("1\n2\n2\n3");
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_alt_shift_up_copies_the_line_up_the_cursor_staying(void)
{
    fresh("1\n2\n3");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Down");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Shift+Up");
    assert_full_text("1\n2\n2\n2\n3");
    assert_at(2ULL, 0ULL, 2ULL, 0ULL);
}

void test_mod_shift_k_deletes_the_line_the_cursor_preserving_its_column(void)
{
    fresh("one\ntwo\nthree");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+K");
    assert_full_text("one\nthree");
    assert_at(1ULL, 3ULL, 1ULL, 3ULL);
}

void test_the_last_line_deleted_removes_the_line_break_before_it(void)
{
    fresh("one\ntwo\nthree");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+K");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+K");
    assert_full_text("one");
    assert_at(0ULL, 3ULL, 0ULL, 3ULL);
}

void test_the_only_line_deleted_leaves_the_text_empty(void)
{
    fresh("one");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+K");
    assert_full_text("");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_mod_bracket_indents_the_line_and_outdents_it(void)
{
    fresh("a\n\nb");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+]");
    assert_full_text("    a\n\nb");
    assert_at(0ULL, 4ULL, 0ULL, 4ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+[");
    assert_full_text("a\n\nb");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_the_lines_selected_indent_a_blank_one_left(void)
{
    fresh("a\n\nb");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+]");
    assert_full_text("    a\n\n    b");
    assert_at(2ULL, 5ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+[");
    assert_full_text("a\n\nb");
    assert_at(2ULL, 1ULL, 0ULL, 0ULL);
}

void test_tab_over_lines_indents_and_shift_tab_outdents(void)
{
    fresh("a\n\nb");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Tab");
    assert_full_text("    a\n\n    b");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Tab");
    assert_full_text("a\n\nb");
}

void test_an_outdent_removes_a_tab(void)
{
    fresh("\tx");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Tab");
    assert_full_text("x");
}

void test_mod_slash_marks_the_filled_lines_at_their_min_indentation(void)
{
    fresh("  a\n\n    b");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+/");
    assert_full_text("  // a\n\n  //   b");
    assert_at(2ULL, 8ULL, 0ULL, 0ULL);
}

void test_mod_slash_removes_the_marks_and_a_space_after_them(void)
{
    fresh("  a\n\n    b");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    key_times("Mod+/", 2u);
    assert_full_text("  a\n\n    b");
    assert_at(2ULL, 5ULL, 0ULL, 0ULL);
}

void test_undo_restores_the_marked_lines_as_one_step(void)
{
    fresh("  a\n\n    b");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    key_times("Mod+/", 2u);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_full_text("  // a\n\n  //   b");
}

void test_the_comment_command_marks_a_cursors_line(void)
{
    fresh("x");
    EMBED_CALL(key, CliNameCfg, .name = "comment");
    assert_full_text("// x");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
}

void test_blank_lines_get_no_mark(void)
{
    fresh("\n\n");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+/");
    assert_full_text("\n\n");
}

void test_mod_slash_wraps_the_selection_in_a_languages_block_marks(void)
{
    fresh_named("x y", "check/view.html");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+/");
    assert_full_text("<!-- x y -->");
    assert_at(0ULL, 8ULL, 0ULL, 5ULL);
}

void test_comment_over_a_wrapped_selection_removes_the_marks_and_the_space_inside_each(void)
{
    fresh_named("x y", "check/view.html");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+/");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "comment");
    assert_full_text("x y");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_full_text("<!-- x y -->");
}

void test_mod_shift_backslash_moves_end_the_bracket_paired_with_the_one_at_the_cursor(void)
{
    fresh("f(a[1]) b");
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+\\");
    assert_at(0ULL, 7ULL, 0ULL, 7ULL);
}

void test_the_bracket_command_works_from_an_inner_bracket(void)
{
    fresh("f(a[1]) b");
    key_times("Right", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "bracket");
    assert_at(0ULL, 6ULL, 0ULL, 6ULL);
}

void test_where_no_bracket_is_the_cursor_stays(void)
{
    fresh("abc");
    EMBED_CALL(key, CliNameCfg, .name = "bracket");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_expand_selection_grows_through_the_word_the_brackets_and_the_complete_text(void)
{
    fresh("f(ab)");
    key_times("Right", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "expand-selection");
    assert_at(0ULL, 4ULL, 0ULL, 2ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Right");
    assert_at(0ULL, 5ULL, 0ULL, 1ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Shift+Right");
    assert_at(0ULL, 5ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Right");
    assert_at(0ULL, 5ULL, 0ULL, 0ULL);
}

void test_shrink_selection_steps_back_to_where_the_cursor_was_and_stays(void)
{
    fresh("f(ab)");
    key_times("Right", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "expand-selection");
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Right");
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Shift+Right");
    EMBED_CALL(key, CliNameCfg, .name = "shrink-selection");
    assert_at(0ULL, 5ULL, 0ULL, 1ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Left");
    assert_at(0ULL, 4ULL, 0ULL, 2ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Alt+Shift+Left");
    assert_at(0ULL, 3ULL, 0ULL, 3ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Shift+Alt+Left");
    assert_at(0ULL, 3ULL, 0ULL, 3ULL);
}

void test_a_selection_moved_since_it_grew_has_no_step_to_undo(void)
{
    fresh("f(ab)");
    key_times("Right", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "expand-selection");
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    EMBED_CALL(key, CliNameCfg, .name = "shrink-selection");
    assert_at(0ULL, 4ULL, 0ULL, 4ULL);
}

void test_mod_enter_opens_a_line_below_at_the_lines_indentation(void)
{
    fresh("  a\nb");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Enter");
    assert_full_text("  a\n  \nb");
    assert_at(1ULL, 2ULL, 1ULL, 2ULL);
}

void test_mod_shift_enter_opens_a_line_above(void)
{
    fresh("  a\nb");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Enter");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Shift+Enter");
    assert_full_text("  a\n  \n  \nb");
    assert_at(1ULL, 2ULL, 1ULL, 2ULL);
}

void test_mod_l_selects_the_line_again_the_next_the_last_to_its_end(void)
{
    fresh("a\nb\nc");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+L");
    assert_at(1ULL, 0ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "Mod+L");
    assert_at(2ULL, 0ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "select-line");
    assert_at(2ULL, 1ULL, 0ULL, 0ULL);
}

void test_mod_backspace_removes_the_word_before_the_cursor(void)
{
    fresh("foo bar");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Backspace");
    assert_full_text("foo ");
    assert_at(0ULL, 4ULL, 0ULL, 4ULL);
}

void test_mod_delete_removes_the_word_after_the_cursor(void)
{
    fresh("foo ");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Delete");
    assert_full_text(" ");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_the_lines_sort_by_the_numbers_in_them_marks_before_digits_before_characters(void)
{
    fresh("b10\nB2\na\n_x\n9");
    EMBED_CALL(key, CliNameCfg, .name = "sort-ascending");
    assert_full_text("_x\n9\na\nB2\nb10");
    assert_at(4ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, CliNameCfg, .name = "sort-descending");
    assert_full_text("b10\nB2\na\n9\n_x");
}

void test_a_small_character_sorts_before_its_capital(void)
{
    fresh("A\na\nb\na");
    EMBED_CALL(key, CliNameCfg, .name = "sort-ascending");
    assert_full_text("a\na\nA\nb");
}

void test_a_selection_sorts_its_own_lines(void)
{
    fresh("c\nb\na\nz");
    key_times("Shift+Down", 3u);
    EMBED_CALL(key, CliNameCfg, .name = "sort-ascending");
    assert_full_text("a\nb\nc\nz");
}

void test_right_at_a_line_end_goes_past_it_and_text_typed_there_comes_after_spaces(void)
{
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 1});
    fresh("ab\ncd");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Right", 3u);
    typed("x");
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 0});
    assert_full_text("ab   x\ncd");
    assert_at(0ULL, 6ULL, 0ULL, 6ULL);
}

void test_left_and_backspace_past_a_line_end_come_back_a_cell_each(void)
{
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 1});
    fresh("ab");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    key_times("Right", 4u);
    EMBED_CALL(key, CliNameCfg, .name = "Left");
    EMBED_CALL(key, CliNameCfg, .name = "Backspace");
    typed("x");
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 0});
    assert_full_text("ab  x");
}

void test_a_move_down_onto_a_short_line_keeps_the_cell_past_its_end(void)
{
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 1});
    fresh("abcdef\nab\nabcdef");
    key_times("Right", 5u);
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    typed("x");
    EMBED_CALL(key, CliNameCfg, .name = "Down");
    cli_view_past_ends_set(&(CliViewAtCfg){.on = 0});
    assert_full_text("abcdef\nab   x\nabcdef");
    assert_at(2ULL, 6ULL, 2ULL, 6ULL);
}

void test_a_line_end_wraps_to_the_next_line_while_the_cursor_stays_in_the_text(void)
{
    fresh("ab\ncd");
    EMBED_CALL(key, CliNameCfg, .name = "End");
    EMBED_CALL(key, CliNameCfg, .name = "Right");
    typed("x");
    assert_full_text("ab\nxcd");
}

void test_the_view_knows_each_command_that_it_runs_by_name_and_no_other(void)
{
    static const char *const s_known[] = {
        "bracket",        "comment",         "copy-line-down", "copy-line-up", "expand-selection", "fill-paragraph",
        "join-lines",     "lower-case",      "move-line-down", "move-line-up", "select-line",      "shrink-selection",
        "sort-ascending", "sort-descending", "title-case",     "unique-lines", "upper-case"};
    for (unsigned int at = 0u; at < (sizeof(s_known) / sizeof(s_known[0])); at += 1u)
    {
        TEST_ASSERT_TRUE_MESSAGE(cli_view_command_known(&(CliViewAtCfg){.key = s_known[at]}), s_known[at]);
    }
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "split-down"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "sort"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "upper-cases"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = ""}));
}

void test_the_duplicate_lines_are_removed_the_first_of_each_stored(void)
{
    fresh("a\nb\na\nc\nb");
    EMBED_CALL(key, CliNameCfg, .name = "unique-lines");
    assert_full_text("a\nb\nc");
}

void test_upper_case_changes_the_word_at_the_cursor(void)
{
    fresh("foo Bar");
    EMBED_CALL(key, CliNameCfg, .name = "upper-case");
    assert_full_text("FOO Bar");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
}

void test_lower_case_and_title_case_change_the_selection(void)
{
    fresh("FOO Bar");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+A");
    EMBED_CALL(key, CliNameCfg, .name = "lower-case");
    assert_full_text("foo bar");
    EMBED_CALL(key, CliNameCfg, .name = "title-case");
    assert_full_text("Foo Bar");
}

void test_a_character_end_ascii_changes_case(void)
{
    fresh("\xc3\xa9t\xc3\xa9");
    EMBED_CALL(key, CliNameCfg, .name = "upper-case");
    assert_full_text("\xc3\x89T\xc3\x89");
}

void test_a_cursor_on_no_word_changes_nothing(void)
{
    fresh(" a");
    EMBED_CALL(key, CliNameCfg, .name = "upper-case");
    assert_full_text(" a");
}

void test_a_key_that_adds_a_cursor_moves_none(void)
{
    fresh("0\n1\n2");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Alt+Down");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_a_name_the_view_has_no_use_for_does_nothing(void)
{
    fresh("0\n1\n2");
    EMBED_CALL(key, CliNameCfg, .name = "no-such-command");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_a_replace_writes_its_text_over_the_span_as_one_step(void)
{
    fresh(s_text);
    CliViewInput input = view_key("");
    input.type = CLI_VIEW_REPLACE;
    input.from = (CliPosition){0ULL, 4ULL};
    input.to = (CliPosition){0ULL, 8ULL};
    input.text = "start";
    input.length = 5ULL;
    input_sent(&input);
    assert_reads(0ULL, 1ULL, "int start");
    EMBED_CALL(key, CliNameCfg, .name = "Mod+Z");
    assert_reads(0ULL, 1ULL, "int main");
}

void test_sticky_rows_and_the_fill_width_are_switched_for_every_view(void)
{
    TEST_ASSERT_TRUE(cli_view_sticky());
    cli_view_sticky_set(&(CliViewAtCfg){.on = 0});
    TEST_ASSERT_FALSE(cli_view_sticky());
    cli_view_sticky_set(&(CliViewAtCfg){.on = 1});
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_view_fill());
    cli_view_fill_set(&(CliViewAtCfg){.columns = 72ULL});
    TEST_ASSERT_EQUAL_UINT64(72ULL, cli_view_fill());
    cli_view_fill_set(&(CliViewAtCfg){.columns = 0ULL});
}

// the words a call passes, each put after the others with a space, and their count
static char s_view_words[1024];
static VerbaLinea s_view_words_line;
static unsigned int s_view_words_count;

static void view_word_noted(const CliEachTextLengthCfg *args)
{
    mmgr_line_put_n(&s_view_words_line, args->text, args->length);
    mmgr_line_ch(&s_view_words_line, ' ');
    s_view_words_count += 1u;
}

void test_a_views_change_is_reported_once_and_its_words_and_map_come_off_the_walk(void)
{
    main_view();
    // the names within the word lines of the cursor, the one the cursor is in left out
    s_view_words_count = 0u;
    s_view_words_line = (VerbaLinea){s_view_words, sizeof(s_view_words), 0ULL};
    cli_view_words_each(&(CliViewWordsCfg){.key = s_key, .each = view_word_noted, .context = NULL});
    (void)mmgr_line_finish(&s_view_words_line);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(1u, s_view_words_count);
    CLI_TEST_ASSERT_CONTAINS("main", s_view_words);
    (void)EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key);
    typed("x");
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_view_table.changed_clear, CliViewCfg, .key = s_key));
    unsigned long long capacity = 0ULL;
    const CarcerMovableEntry *const map =
        EMBED_CALL(cli_document_map.map_alloc, CliDocumentMapCfg, .key = s_key, .first = 0ULL, .last = 4ULL, .tab = 4u,
                   .owner = g_cli_text_owner, .map = NULL, .capacity = &capacity);
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, capacity);
    TEST_ASSERT_NOT_NULL(map);
    CliDocumentMapHead head = {0ULL, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = map, .dst = &head, .bytes = sizeof(head)});
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, head.count);
    TEST_ASSERT_GREATER_THAN_UINT(0u, head.bars);
    (void)g_platform_guard->movable_buf_release(map, g_cli_text_owner);
}

// a fold written after the others as `first-last`, `|` between them
static void fold_recorded(const CliFoldEachCfg *args)
{
    VerbaLinea *const out = args->context;
    mmgr_line_put(out, (out->at > 0ULL) ? "|" : "");
    mmgr_line_decimal(out, args->first, 1u);
    mmgr_line_ch(out, '-');
    mmgr_line_decimal(out, args->last, 1u);
}

void test_the_openers_above_a_line_and_the_texts_folds_come_off_the_coloring(void)
{
    main_view();
    unsigned int opener[4];
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = s_key,
                                          .line = 2u, .opener = opener, .max_u32 = 4u));
    TEST_ASSERT_EQUAL_UINT(1u, opener[0]);
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = "check:none",
                                          .line = 2u, .opener = opener, .max_u32 = 4u));
    char folds[64];
    VerbaLinea line = mmgr_line_over(folds, sizeof(folds));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = s_key,
                                .each_fold_each = fold_recorded, .context = &line));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_TRUE_MESSAGE(cellul.starts(&(CatenaFinitaCfg){.src = folds, .other = "1-", .cap = sizeof(folds)}),
                             folds);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = "check:none",
                                 .each_fold_each = fold_recorded, .context = &line));
}

void test_a_pages_edits_are_written_to_the_paged_text(void)
{
    static const CliEdit s_edit[1] = {{{0u, 0u}, {0u, 0u}, "x", 1u}};
    const CliEdit *const changes[1] = {s_edit};
    const unsigned int edits[1] = {1u};
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    paged_view();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_out.paged_edit, CliDocumentOutCfg, .key = s_paged, .changes = changes,
                                .edits = edits, .count_u32 = 1u, .err_msg = &err_msg));
    const CliViewFrame *const frame = cli_unity_frame(s_paged);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(7ULL, frame->row[0].length);
    TEST_ASSERT_EQUAL_MEMORY("xline 0", frame->bytes + frame->row[0].text, 7u);
    paged_closed();
}

void test_the_session_saves_the_open_views_paths_and_restores_them_from_the_folders_entries(void)
{
    char home[CLI_PATH_MAX_LEN];
    char restored_key[CLI_NAME_MAX_LEN] = "";
    paged_view();
    cli_unity_folder("view_session_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    cli_view_session_save(&(CliViewAtCfg){.root = s_folder});
    paged_closed();
    const unsigned int before = cli_view_count();
    CliStateEntries entries = cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = home, .owner = g_cli_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    cli_view_session_restore(s_folder, &entries, 20u, 80u);
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries, .owner = g_cli_text_owner});
    TEST_ASSERT_EQUAL_UINT(before + 1u, cli_view_count());
    for (unsigned int at = 0u; at < cli_view_count(); at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = path}) &&
            EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = path, .size = CLI_UNITY_LENGTH(path),
                       .suffix = "numbered.txt"))
        {
            (void)cli_view_key(&(CliViewAtCfg){.at = at, .key_out = restored_key});
        }
    }
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, restored_key[0], "the numbered file's view is open again");
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = restored_key);
}
