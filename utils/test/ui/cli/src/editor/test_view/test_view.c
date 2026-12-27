// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/view.c
//
// Its cases come from the first suites test_view and test_view_edits.
//
// test_view.c: a view opened on a stored text holds the cursor and the selection. The keys move the cursor by
// characters, words, lines, the line's ends and pages, and Shift makes the selection longer. Text typed replaces the
// selection. Backspace, Delete, Enter and Tab edit.
//
// Undo and redo step the text back and forth, and a run of typed text is one step. The pointer puts the cursor and
// drags a selection, and a double click selects the word. The view follows the cursor, and the frame carries the rows
// in view, the cursor, the anchor and the lines' runs. Each case opens its own view
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/program/machine/state.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/edits.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view_edits.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:view";

static const char s_key2[] = "check:words";

static const char s_paged[] = "check:paged";

static const char s_text[] = "int main\n{\n    return 0;\n}\n";

static const char s_words_text[] = "alpha beta\nalp gamma\n";

static char s_out[1u << 16u];

static char s_error[256];

static int s_folder_created;

static char s_folder[PATH_MAX_LEN];

static char s_numbered_path[PATH_MAX_LEN];

static char s_numbered[300 * 16];

static ViewInput view_key(const char *name)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = EDITOR_VIEW_KEY;
    input.name = name;
    return input;
}

static ViewInput view_text(const char *text)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = VIEW_TEXT;
    input.text = text;
    input.length = CLI_UNITY_LENGTH(text);
    return input;
}

static ViewInput view_size(unsigned int rows)
{
    ViewInput input = view_key("");
    input.type = VIEW_SIZE;
    input.rows = rows;
    input.columns = 80u;
    return input;
}

// the input sent to the view `key`, asserted accepted
static void input_sent_to(const char *key, const ViewInput *input)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    const int accepted =
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, s_error);
}

// the input sent to the view, asserted accepted
static void input_sent(const ViewInput *input)
{
    input_sent_to(s_key, input);
}

// a key sent to the view, asserted accepted
static void key(const NameCfg *args)
{
    const ViewInput input = view_key(args->name);
    input_sent(&input);
}

// a key sent `count` times
static void key_times(const char *name, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(key, NameCfg, .name = name);
    }
}

// text typed into the view, asserted accepted
static void typed(const char *text)
{
    const ViewInput input = view_text(text);
    input_sent(&input);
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

// the lines the document gives asserted to read as the text the context holds
static void lines_match(const EachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the text's lines from `first` to before `last` asserted to read as `required`, joined by "\n"
static void assert_reads(unsigned long long first, unsigned long long last, const char *required)
{
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.lines_each, DocumentKeyCfg, .key = s_key, .first = first,
                                .last = last - 1ULL, .each = lines_match, .context = (void *)required));
}

// how many lines the text has
static unsigned long long lines_now(void)
{
    EditorShape shape;
    return EMBED_CALL(document_text.shape, DocumentTextCfg, .key = s_key, .shape = &shape) ? shape.lines : 0ULL;
}

// the whole text asserted to read as `required`, its lines joined by "\n"
static void assert_full_text(const char *required)
{
    assert_reads(0ULL, lines_now(), required);
}

// a view opened anew on `text` as the file `path`, its language the plugin's by the extension, sized twenty rows
static void fresh_named(const char *text, const char *path)
{
    EditorShape shape;
    const ViewInput size = view_size(20u);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = text,
                                .size = CLI_UNITY_LENGTH(text), .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = path));
    input_sent(&size);
}

// a view opened anew on `text`, as a file of the C plugin's language
static void fresh(const char *text)
{
    fresh_named(text, "check/view.c");
}

// a second text stored and viewed, its cursor pressed to after `alp` on the second line
static void words_view(void)
{
    const ViewInput sized = {VIEW_SIZE, EMBED_NULL, EMBED_NULL, 0ULL, 0u, 0ULL, 0ULL, 0u, 0, 0ULL, 10u, 40u, 0};
    const ViewInput pressed = {VIEW_POINTER, EMBED_NULL, EMBED_NULL, 0ULL, VIEW_POINTER_DOWN, 1ULL, 3ULL, 1u, 0,
                               0ULL,         0u,         0u,         0};
    const ViewInput released = {VIEW_POINTER, EMBED_NULL, EMBED_NULL, 0ULL, VIEW_POINTER_UP, 1ULL, 3ULL, 1u, 0,
                                0ULL,         0u,         0u,         0};
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key2, .text = s_words_text,
                                .size = EMBED_SIZEOF(s_words_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key2, .path = "check/words.txt"));
    input_sent_to(s_key2, &sized);
    input_sent_to(s_key2, &pressed);
    input_sent_to(s_key2, &released);
}

// the place of the view under `key` among the views, -1 where none is
static int place_of(const char *key)
{
    int place = -1;
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        char named[NAME_MAX_LEN];
        if (editor_view_key(&(ViewAtCfg){.at = at, .key_out = named}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = named, .other = key, .cap = NAME_MAX_LEN}))
        {
            // a place among the views is far inside what an int represents
            place = (int)at;
        }
    }
    return place;
}

// the test fixture: a file of 300 numbered lines, written once per process. The pages open it with a branch over it,
// index it, and show it in a view ten rows high
static void paged_view(void)
{
    const ViewInput size = view_size(10u);
    char err_text[256];
    VerbaLinea err_msg = {err_text, EMBED_SIZEOF(err_text), 0ULL};
    VerbaLinea opened = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    unsigned long long lines = 0ULL;
    int whole = 0;
    if (!s_folder_created)
    {
        VerbaLinea numbered = {s_numbered, EMBED_SIZEOF(s_numbered), 0ULL};
        s_folder_created = 1;
        cli_unity_folder("view", s_folder);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "numbered.txt",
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
    TEST_ASSERT_TRUE(EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = s_paged, .from = 0ULL, .to = 40ULL));
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((!EMBED_CALL(cli_pages.count, CliPagesCfg, .key = s_paged, .lines = &lines, .whole = &whole) || !whole) &&
           (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_TRUE(whole);
    TEST_ASSERT_EQUAL_UINT64(301ULL, lines);
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_paged, .path = s_numbered_path));
    input_sent_to(s_paged, &size);
}

// the paged view closed and its text released
static void paged_closed(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = s_paged);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_paged);
    EMBED_CALL(cli_pages.release, CliPagesCfg, .key = s_paged);
}

// a key sent to the paged view, asserted accepted
static void paged_key(const char *name)
{
    const ViewInput input = view_key(name);
    input_sent_to(s_paged, &input);
}

// how the save of the paged view ended, after the wait for it
static ViewSaveState paged_save_ended(void)
{
    char why[512];
    ViewSaveState state = VIEW_SAVE_GOES_ON;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while ((state == VIEW_SAVE_GOES_ON) && (clock_milliseconds() < until))
    {
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        state = EMBED_CALL(view_save_table.state, ViewSaveCfg, .key = s_paged, .err_msg = &err_msg);
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    return state;
}

static ViewSaveState paged_save_begun(void)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(view_save_table.begin, ViewSaveCfg, .key = s_paged, .full = s_numbered_path, .err_msg = &err_msg);
}

static void paged_text_put(const char *text)
{
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_input_table.input, ViewInputCfg, .key = s_paged,
                   .input = &(ViewInput){.type = VIEW_REPLACE, .text = text, .length = CLI_UNITY_LENGTH(text)},
                   .err_msg = &err_msg));
}

void test_a_save_on_a_worker_puts_the_save_point_where_it_began(void)
{
    paged_view();
    TEST_ASSERT_FALSE(EMBED_CALL(view_table.modified, ViewCfg, .key = s_paged));
    paged_text_put("one ");
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.modified, ViewCfg, .key = s_paged));
    TEST_ASSERT_EQUAL_INT(VIEW_SAVE_GOES_ON, paged_save_begun());
    TEST_ASSERT_EQUAL_INT(VIEW_SAVE_DONE, paged_save_ended());
    TEST_ASSERT_FALSE(EMBED_CALL(view_table.modified, ViewCfg, .key = s_paged));
    // An edit before the end of the save leaves the text changed, and its undo comes back to the save point. The pause
    // ends the step of the edit before the save, which an edit joins by its time alone
    paged_text_put("two ");
    TEST_ASSERT_EQUAL_INT(VIEW_SAVE_GOES_ON, paged_save_begun());
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx,
               .milliseconds = (unsigned int)VIEW_JOINED + 50u);
    paged_key("Enter");
    TEST_ASSERT_EQUAL_INT(VIEW_SAVE_DONE, paged_save_ended());
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.modified, ViewCfg, .key = s_paged));
    paged_key("undo");
    TEST_ASSERT_FALSE(EMBED_CALL(view_table.modified, ViewCfg, .key = s_paged));
    paged_closed();
    // the file as the other cases read it
    TEST_ASSERT_TRUE(platform_file_written(s_numbered_path, s_numbered, CLI_UNITY_LENGTH(s_numbered)));
}

// the paged cursor asserted at line, col, the anchor there too
static void assert_paged_at(unsigned long long line, unsigned long long col)
{
    Position cursor;
    Position anchor;
    TEST_ASSERT_TRUE(
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = s_paged, .cursor = &cursor, .anchor = &anchor));
    TEST_ASSERT_EQUAL_UINT64(line, cursor.line);
    TEST_ASSERT_EQUAL_UINT64(col, cursor.col);
    TEST_ASSERT_EQUAL_UINT64(line, anchor.line);
    TEST_ASSERT_EQUAL_UINT64(col, anchor.col);
}

static void view_set_up(void)
{
    cli_unity_begun();
}

static void view_tear_down(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
}

// what the views last passed the watcher: the moment and its key and path, and the last frame's view
static char s_watched[256];

static ViewDrawn s_drawn;

static void watched_put(const char *moment, const char *key, const char *path)
{
    VerbaLinea line = {s_watched, EMBED_SIZEOF(s_watched), 0ULL};
    mmgr_line_put(&line, moment);
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, key);
    if (path != EMBED_NULL)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, path);
    }
    (void)mmgr_line_finish(&line);
}

static void watched_drawn(const ViewDrawn *drawn)
{
    s_drawn = *drawn;
    watched_put("drawn", drawn->key, EMBED_NULL);
}

static void watched_opened(const char *key, const char *path)
{
    watched_put("opened", key, path);
}

static void watched_closing(const char *key)
{
    watched_put("closing", key, EMBED_NULL);
}

void test_the_view_displayed_and_the_one_displayed_before_it_are_known_by_their_places(void)
{
    fresh_named(s_text, "check/view.c");
    const int first = place_of(s_key);
    TEST_ASSERT_TRUE(first >= 0);
    view_show(&(ViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(first, editor_view_displayed());
    words_view();
    const int second = place_of(s_key2);
    TEST_ASSERT_TRUE((second >= 0) && (second != first));
    view_show(&(ViewAtCfg){.at = (unsigned int)second});
    TEST_ASSERT_EQUAL_INT(second, editor_view_displayed());
    TEST_ASSERT_EQUAL_INT(first, editor_view_last());
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
}

void test_the_split_holds_a_view_beside_the_one_displayed_and_the_two_trade_places(void)
{
    fresh_named(s_text, "check/view.c");
    const int first = place_of(s_key);
    words_view();
    const int second = place_of(s_key2);
    view_show(&(ViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(-1, view_beside());
    view_beside_show(&(ViewAtCfg){.at = (unsigned int)second});
    TEST_ASSERT_EQUAL_INT(second, view_beside());
    TEST_ASSERT_EQUAL_INT(first, editor_view_displayed());
    view_beside_swap();
    TEST_ASSERT_EQUAL_INT(second, editor_view_displayed());
    TEST_ASSERT_EQUAL_INT(first, view_beside());
    // the view of the second split, shown, trades places with the one on display
    view_show(&(ViewAtCfg){.at = (unsigned int)first});
    TEST_ASSERT_EQUAL_INT(first, editor_view_displayed());
    TEST_ASSERT_EQUAL_INT(second, view_beside());
    view_beside_close();
    TEST_ASSERT_EQUAL_INT(-1, view_beside());
    // the close of the view on display gives the keys to the view of the second split, and the split shuts
    view_beside_show(&(ViewAtCfg){.at = (unsigned int)second});
    view_show(&(ViewAtCfg){.at = (unsigned int)first});
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    TEST_ASSERT_EQUAL_INT(place_of(s_key2), editor_view_displayed());
    TEST_ASSERT_EQUAL_INT(-1, view_beside());
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
}

void test_a_table_frame_positions_each_field_at_its_column_offset(void)
{
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const ViewFrame *const frame = cli_unity_frame(s_key);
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
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_TRUE(EMBED_CALL(view_row.position_at, ViewRowCfg, .key = s_key, .row = 0ULL, .column = 6ULL,
                                .line = &line, .col = &col));
    TEST_ASSERT_EQUAL_UINT64(3ULL, col);
    TEST_ASSERT_TRUE(EMBED_CALL(view_row.position_at, ViewRowCfg, .key = s_key, .row = 0ULL, .column = 8ULL,
                                .line = &line, .col = &col));
    TEST_ASSERT_EQUAL_UINT64(5ULL, col);
}

void test_a_quoted_field_contains_the_delimiter_as_a_character(void)
{
    fresh_named("a,\"x,y\",c\nlonger,b,c", "check/table.csv");
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(',', frame->table);
    TEST_ASSERT_EQUAL_UINT32('"', frame->table_quote);
    TEST_ASSERT_EQUAL_UINT32(3u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(7ULL, frame->column_offset[1]);
    TEST_ASSERT_EQUAL_UINT64(13ULL, frame->column_offset[2]);
}

void test_a_table_s_column_widths_are_measured_over_every_line_as_it_opens(void)
{
    const ViewInput size = view_size(1u);
    // the frame of a one-row view holds the rows past it too, three lines of five, and the widest field is on the last
    fresh_named("a\tb\nx\ty\nx\ty\nx\ty\nlonger\tc", "check/table.tsv");
    input_sent(&size);
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(1u + VIEW_ROWS_PAST, frame->count);
    TEST_ASSERT_EQUAL_UINT32(2u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(7ULL, frame->column_offset[1]);
}

void test_a_table_frame_carries_the_offset_past_its_last_column(void)
{
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT32(3u, frame->column_count);
    TEST_ASSERT_EQUAL_UINT64(10ULL, frame->column_offset[3]);
}

void test_a_column_input_sets_that_column_s_width(void)
{
    ViewInput input = view_key("");
    input.type = VIEW_COLUMN;
    input.column = 0ULL;
    input.columns = 10u;
    fresh_named("a\tbb\tc\nxxxx\ty\tz", "check/table.tsv");
    input_sent(&input);
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_UINT64(11ULL, frame->column_offset[1]);
    TEST_ASSERT_EQUAL_UINT64(14ULL, frame->column_offset[2]);
    input.columns = 2u;
    input_sent(&input);
    const ViewFrame *const narrowed = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(narrowed);
    TEST_ASSERT_EQUAL_UINT64(3ULL, narrowed->column_offset[1]);
}

void test_the_watcher_is_passed_each_view_opened_each_frame_made_and_each_view_closing(void)
{
    static const ViewWatcher s_watcher = {watched_drawn, watched_opened, watched_closing};
    view_watch(&(ViewAtCfg){.watcher = &s_watcher});
    fresh_named("one\ntwo\nthree", "check/watched.c");
    TEST_ASSERT_EQUAL_STRING("opened check:view check/watched.c", s_watched);
    key_times("Down", 1u);
    const ViewFrame *const frame = cli_unity_frame(s_key);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_EQUAL_STRING("drawn check:view", s_watched);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_drawn.cursor.line);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_drawn.top);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_drawn.lines);
    TEST_ASSERT_EQUAL_UINT(20u, s_drawn.rows);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    TEST_ASSERT_EQUAL_STRING("closing check:view", s_watched);
    view_watch(&(ViewAtCfg){.watcher = EMBED_NULL});
}

void test_a_views_name_is_the_last_part_of_its_files_path(void)
{
    fresh_named("a", "check/sub\\named.txt");
    unsigned int at = 0u;
    char key[NAME_MAX_LEN];
    while ((at < editor_view_count()) && editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key, .cap = NAME_MAX_LEN}))
    {
        at += 1u;
    }
    char path[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_STRING("named.txt", view_name_at(&(ViewAtCfg){.at = at, .path_out = path}));
    TEST_ASSERT_NULL(view_name_at(&(ViewAtCfg){.at = editor_view_count(), .path_out = path}));
}

void test_a_view_opened_with_no_path_is_a_panes_and_is_among_no_tabs(void)
{
    fresh_named("a", "check/named.txt");
    const unsigned int before = editor_view_count();
    EditorShape shape;
    TEST_ASSERT_TRUE(
        EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key2, .text = "pane", .size = 4u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key2, .path = ""));
    TEST_ASSERT_EQUAL_UINT(before, editor_view_count());
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}));
        TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key2, .cap = NAME_MAX_LEN}));
    }
    view_show(&(ViewAtCfg){.at = before - 1u});
    TEST_ASSERT_EQUAL_INT((int)before - 1, editor_view_displayed());
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = (unsigned int)editor_view_displayed(), .key_out = key}));
    TEST_ASSERT_TRUE(cellul.eq(&(CatenaFinitaCfg){.src = key, .other = s_key, .cap = NAME_MAX_LEN}));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
}

void test_a_view_does_not_open_on_a_text_not_stored(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(view_table.open, ViewCfg, .key = "check:none", .path = ""));
}

void test_the_word_at_a_position_is_the_word_the_position_touches(void)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    char word[64];
    words_view();
    const int found =
        EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 7ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = EMBED_SIZEOF(word));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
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
        EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 10ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = EMBED_SIZEOF(word));
    const int found_first =
        EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = s_key2, .line_value = 0ULL, .col_value = 5ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = EMBED_SIZEOF(word));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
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
        EMBED_CALL(editor_view_line.word_at, ViewLineCfg, .key = s_key2, .line_value = 2ULL, .col_value = 0ULL,
                   .from = &from, .to = &to, .word_text = word, .capacity = EMBED_SIZEOF(word));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
    TEST_ASSERT_FALSE(found);
}

void test_a_row_and_a_cell_from_the_views_top_position_a_line_and_a_column(void)
{
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    words_view();
    const int positioned = EMBED_CALL(view_row.position_at, ViewRowCfg, .key = s_key2, .row = 1ULL, .column = 7ULL,
                                      .line = &line, .col = &col);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(positioned);
    TEST_ASSERT_EQUAL_UINT64(1ULL, line);
    TEST_ASSERT_EQUAL_UINT64(7ULL, col);
}

void test_a_cell_end_the_lines_end_positions_its_end(void)
{
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    words_view();
    const int positioned = EMBED_CALL(view_row.position_at, ViewRowCfg, .key = s_key2, .row = 0ULL, .column = 40ULL,
                                      .line = &line, .col = &col);
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(positioned);
    TEST_ASSERT_EQUAL_UINT64(0ULL, line);
    TEST_ASSERT_EQUAL_UINT64(10ULL, col);
}

void test_the_prefix_is_the_word_before_the_cursor(void)
{
    unsigned long long from = 0ULL;
    char word[64];
    words_view();
    const int found = EMBED_CALL(editor_view_from.prefix, ViewFromCfg, .key = s_key2, .from = &from, .prefix = word,
                                 .capacity = EMBED_SIZEOF(word));
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key2);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key2);
    TEST_ASSERT_TRUE(found);
    TEST_ASSERT_EQUAL_UINT64(0ULL, from);
    TEST_ASSERT_EQUAL_STRING("alp", word);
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

void test_the_keys_of_a_command_sent_to_the_view_run_nothing_as_the_catalog_gives_it_the_id(void)
{
    fresh_named("x y", "check/view.html");
    EMBED_CALL(key, NameCfg, .name = "Mod+A");
    EMBED_CALL(key, NameCfg, .name = "Mod+/");
    EMBED_CALL(key, NameCfg, .name = "Mod+Shift+K");
    assert_full_text("x y");
    assert_at(0ULL, 0ULL, 0ULL, 0ULL);
}

void test_replace_all_puts_the_replace_text_over_every_match_and_undo_takes_it_back_in_one_step(void)
{
    fresh("foo bar foo\nfoo");
    EMBED_CALL(key, NameCfg, .name = "replace");
    typed("foo");
    // Tab moves the keys from the query to the replace field
    EMBED_CALL(key, NameCfg, .name = "Tab");
    typed("x");
    EMBED_CALL(key, NameCfg, .name = "replace-all");
    assert_full_text("x bar x\nx");
    EMBED_CALL(key, NameCfg, .name = "undo");
    assert_full_text("foo bar foo\nfoo");
}

void test_replace_one_selects_a_match_then_replaces_it_and_selects_the_next(void)
{
    fresh("foo bar foo\nfoo");
    EMBED_CALL(key, NameCfg, .name = "replace");
    typed("foo");
    EMBED_CALL(key, NameCfg, .name = "Tab");
    typed("ab");
    // Enter in the replace field is Replace One. The selection is no match. It thus only selects the next
    EMBED_CALL(key, NameCfg, .name = "Enter");
    assert_full_text("foo bar foo\nfoo");
    assert_at(0ULL, 11ULL, 0ULL, 8ULL);
    EMBED_CALL(key, NameCfg, .name = "replace-one");
    assert_full_text("foo bar ab\nfoo");
    assert_at(1ULL, 3ULL, 1ULL, 0ULL);
    // where the query holds text, Replace gives the keys to the replace field, and Find to the query
    EMBED_CALL(key, NameCfg, .name = "find");
    typed("d");
    EMBED_CALL(key, NameCfg, .name = "replace");
    EMBED_CALL(key, NameCfg, .name = "replace-all");
    assert_full_text("foo bar ab\nfoo");
}

void test_comment_wraps_the_selection_in_a_languages_block_marks(void)
{
    fresh_named("x y", "check/view.html");
    EMBED_CALL(key, NameCfg, .name = "select-all");
    EMBED_CALL(key, NameCfg, .name = "comment");
    assert_full_text("<!-- x y -->");
    assert_at(0ULL, 8ULL, 0ULL, 5ULL);
}

void test_comment_over_a_wrapped_selection_removes_the_marks_and_the_space_inside_each(void)
{
    fresh_named("x y", "check/view.html");
    EMBED_CALL(key, NameCfg, .name = "select-all");
    EMBED_CALL(key, NameCfg, .name = "comment");
    EMBED_CALL(key, NameCfg, .name = "select-all");
    EMBED_CALL(key, NameCfg, .name = "comment");
    assert_full_text("x y");
    assert_at(0ULL, 3ULL, 0ULL, 0ULL);
    EMBED_CALL(key, NameCfg, .name = "undo");
    assert_full_text("<!-- x y -->");
}

void test_left_and_backspace_past_a_line_end_come_back_a_cell_each(void)
{
    view_past_ends_set(&(ViewAtCfg){.on = 1});
    fresh("ab");
    EMBED_CALL(key, NameCfg, .name = "End");
    key_times("Right", 4u);
    EMBED_CALL(key, NameCfg, .name = "Left");
    EMBED_CALL(key, NameCfg, .name = "Backspace");
    typed("x");
    view_past_ends_set(&(ViewAtCfg){.on = 0});
    assert_full_text("ab  x");
}

void test_sticky_rows_and_the_fill_width_are_switched_for_every_view(void)
{
    TEST_ASSERT_TRUE(view_sticky());
    view_sticky_set(&(ViewAtCfg){.on = 0});
    TEST_ASSERT_FALSE(view_sticky());
    view_sticky_set(&(ViewAtCfg){.on = 1});
    TEST_ASSERT_EQUAL_UINT64(0ULL, view_fill());
    view_fill_set(&(ViewAtCfg){.columns = 72ULL});
    TEST_ASSERT_EQUAL_UINT64(72ULL, view_fill());
    view_fill_set(&(ViewAtCfg){.columns = 0ULL});
}

void test_a_pages_edits_are_written_to_the_paged_text(void)
{
    static const Edit s_edit[1] = {{{0u, 0u}, {0u, 0u}, "x", 1u}};
    const Edit *const changes[1] = {s_edit};
    const unsigned int edits[1] = {1u};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    paged_view();
    TEST_ASSERT_TRUE(EMBED_CALL(document_out.paged_edit, DocumentOutCfg, .key = s_paged, .changes = changes,
                                .edits = edits, .count_u32 = 1u, .err_msg = &err_msg));
    const ViewFrame *const frame = cli_unity_frame(s_paged);
    TEST_ASSERT_NOT_NULL(frame);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(7ULL, frame->row[0].length);
    TEST_ASSERT_EQUAL_MEMORY("xline 0", frame->bytes + frame->row[0].text, 7u);
    paged_closed();
}

void test_the_session_saves_the_open_views_paths_and_restores_them_from_the_folders_entries(void)
{
    char home[PATH_MAX_LEN];
    char restored_key[NAME_MAX_LEN] = "";
    paged_view();
    cli_unity_folder("view_session_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    view_session_save(&(ViewAtCfg){.root = s_folder});
    paged_closed();
    const unsigned int before = editor_view_count();
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = home, .owner = g_text_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    view_session_restore(s_folder, &entries, 20u, 80u);
    state_entries_release(&(StateEntriesCfg){.entries = &entries, .owner = g_text_owner});
    TEST_ASSERT_EQUAL_UINT(before + 1u, editor_view_count());
    for (unsigned int at = 0u; at < editor_view_count(); at += 1u)
    {
        char path[PATH_MAX_LEN];
        if (view_path_at(&(ViewAtCfg){.at = at, .path_out = path}) &&
            EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = path, .size = CLI_UNITY_LENGTH(path),
                       .suffix = "numbered.txt"))
        {
            (void)editor_view_key(&(ViewAtCfg){.at = at, .key_out = restored_key});
        }
    }
    TEST_ASSERT_NOT_EQUAL_MESSAGE(0, restored_key[0], "the numbered file's view is open again");
    EMBED_CALL(view_table.close, ViewCfg, .key = restored_key);
}

// ---- the cases of the first suite test_view_edits ----

static const char view_edits_s_key[] = "view_edits_check";

static const char view_edits_s_text[] = "alpha\nbeta\ngamma\n";

static char s_why[ERR_MSG_MAX_LEN];

static void view_edits_set_up(void)
{
    cli_unity_begun();
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = view_edits_s_key,
                                .text = view_edits_s_text, .size = EMBED_SIZEOF(view_edits_s_text) - 1u,
                                .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = view_edits_s_key, .path = "check/edits.txt"));
}

static void view_edits_tear_down(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = view_edits_s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = view_edits_s_key);
}

// the text the document gives asserted to read as the text the context holds
static void text_matches(const EachTextLengthCfg *args)
{
    CLI_TEST_ASSERT_TEXT((const char *)args->context, args->text, args->length);
}

// the whole text asserted to read as `required`
static void text_is(const char *required)
{
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = view_edits_s_key, .each = text_matches,
                                .context = (void *)required));
}

// the key `name` sent to the view
static void keyed(const char *name)
{
    ViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = EMBED_SIZEOF(input)});
    input.type = EDITOR_VIEW_KEY;
    input.name = name;
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = view_edits_s_key, .input = &input,
                                .err_msg = &err_msg));
}

// the view closed and opened again on `text`, `size` bytes
static void reopened(const char *text, unsigned long long size)
{
    view_edits_tear_down();
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = view_edits_s_key, .text = text,
                                .size = size, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = view_edits_s_key, .path = "check/edits.txt"));
}

// the view tidied as the two switches ask
static void tidied(int trim, int final_newline)
{
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_tidy_table.tidy, CliViewTidyCfg, .key = view_edits_s_key, .trim = trim,
                                .final_newline = final_newline, .err_msg = &err_msg));
}

void test_a_tidy_takes_the_blanks_off_the_lines_ends_and_puts_a_line_end_after_the_last_as_one_step(void)
{
    static const char s_untidy[] = "alpha  \nbeta\t\ngamma";
    reopened(s_untidy, EMBED_SIZEOF(s_untidy) - 1u);
    tidied(1, 1);
    text_is("alpha\nbeta\ngamma\n");
    keyed("undo");
    text_is(s_untidy);
}

void test_trim_alone_retains_a_last_line_without_a_line_end(void)
{
    static const char s_untidy[] = "alpha \nbeta";
    reopened(s_untidy, EMBED_SIZEOF(s_untidy) - 1u);
    tidied(1, 0);
    text_is("alpha\nbeta");
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_view[] = {
    "test_a_cell_end_the_lines_end_positions_its_end",
    "test_a_cell_in_a_table_column_maps_to_the_field_at_that_cell",
    "test_a_column_input_sets_that_column_s_width",
    "test_a_pages_edits_are_written_to_the_paged_text",
    "test_a_position_at_a_words_end_touches_it",
    "test_a_quoted_field_contains_the_delimiter_as_a_character",
    "test_a_row_and_a_cell_from_the_views_top_position_a_line_and_a_column",
    "test_a_table_frame_carries_the_offset_past_its_last_column",
    "test_a_table_frame_positions_each_field_at_its_column_offset",
    "test_a_table_s_column_widths_are_measured_over_every_line_as_it_opens",
    "test_a_view_does_not_open_on_a_text_not_stored",
    "test_a_view_opened_with_no_path_is_a_panes_and_is_among_no_tabs",
    "test_a_views_name_is_the_last_part_of_its_files_path",
    "test_an_empty_line_has_no_word",
    "test_comment_over_a_wrapped_selection_removes_the_marks_and_the_space_inside_each",
    "test_end_finds_the_lines_end_through_the_pages",
    "test_left_and_backspace_past_a_line_end_come_back_a_cell_each",
    "test_mod_end_moves_to_the_paged_texts_last_line",
    "test_mod_slash_wraps_the_selection_in_a_languages_block_marks",
    "test_sticky_rows_and_the_fill_width_are_switched_for_every_view",
    "test_the_prefix_is_the_word_before_the_cursor",
    "test_the_session_saves_the_open_views_paths_and_restores_them_from_the_folders_entries",
    "test_the_split_holds_a_view_beside_the_one_displayed_and_the_two_trade_places",
    "test_the_view_displayed_and_the_one_displayed_before_it_are_known_by_their_places",
    "test_the_watcher_is_passed_each_view_opened_each_frame_made_and_each_view_closing",
    "test_the_word_at_a_position_is_the_word_the_position_touches",
    EMBED_NULL};
static const char *const s_fixture_view_edits[] = {
    "test_a_tidy_takes_the_blanks_off_the_lines_ends_and_puts_a_line_end_after_the_last_as_one_step",
    "test_trim_alone_retains_a_last_line_without_a_line_end", EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_view))
    {
        view_set_up();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_view))
    {
        view_tear_down();
    }
    if (fixture_holds(s_fixture_view_edits))
    {
        view_edits_tear_down();
    }
}
