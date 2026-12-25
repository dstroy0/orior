// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_preview.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/cli_preview.c
//
// Its cases come from the first suite test_preview.
//
// test_preview.c: the preview's tables against fixed texts: a path's ending answers its type; the mode reads its word,
// turns off where it is, and is saved and read back; a Markdown text positions its headings, paragraphs, lists, tasks,
// quotes, code, tables, rules, links, emphasis and strike as items sorted by top, its cells the size of what they
// carry; an address that runs script is no link; and over a view bound: the first item a top starts at, the line at a
// top and the top of a line answering each other, the wheel leading the view and the follow leading nothing back, the
// editor's scroll moving the top, the cursor's line marking its block, a press following a link, and a step positioning
// the text again only where it changed
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "ui/cli/src/preview/preview.h"
#include "ui/cli/src/preview/preview_markdown.h"
#include "ui/cli/src/preview/preview_pdf.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the key and the path of the view the preview is bound to, the rectangle it is positioned in, and the clock the steps
// read
#define PREVIEW_KEY "window:notes/readme.md"

#define PREVIEW_PATH "notes/readme.md"

#define PREVIEW_WIDTH 600

#define PREVIEW_HEIGHT 400

static unsigned long long s_now_ms = 1000ULL;

static int s_opened;

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the bound items' item `at`, a copy of its row
static CliPreviewItem bound_item(unsigned int at)
{
    const CliPreviewItem *const row = EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at);
    TEST_ASSERT_NOT_NULL(row);
    return *row;
}

// the view the preview is bound to showing `text`, the mode beside, and a step a look later positioning it
static int bound(const char *text)
{
    EditorShape shape;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(document_text.store, DocumentTextCfg, .text = text,
                                        .size = CLI_UNITY_LENGTH(text), .key = PREVIEW_KEY, .shape = &shape));
    if (!s_opened)
    {
        TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(view_table.open, ViewCfg, .key = PREVIEW_KEY, .path = PREVIEW_PATH));
        s_opened = 1;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const ViewInput sized = {.type = VIEW_SIZE, .rows = 10u, .columns = 80u};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = PREVIEW_KEY, .input = &sized,
                     .err_msg = &err_msg);
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    s_now_ms += CLI_PREVIEW_LOOK_MS;
    return EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = PREVIEW_KEY, .now_ms = s_now_ms,
                      .width_px = PREVIEW_WIDTH, .height_px = PREVIEW_HEIGHT, .scale = 100);
}

// the view's input `input` taken
static void view_input(const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(view_input_table.input, ViewInputCfg, .key = PREVIEW_KEY, .input = input,
                                        .err_msg = &err_msg));
}

// a step a look later
static int stepped(void)
{
    s_now_ms += CLI_PREVIEW_LOOK_MS;
    return EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = PREVIEW_KEY, .now_ms = s_now_ms,
                      .width_px = PREVIEW_WIDTH, .height_px = PREVIEW_HEIGHT, .scale = 100);
}

// the bound items' run reading `text`: its row, or past the last
static unsigned int bound_run(const char *text)
{
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *read = NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &read);
        if ((item->type == CLI_PREVIEW_ITEM_TEXT) && (item->length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = read, .other = text, .bytes = length}) == 0))
        {
            return at;
        }
    }
    return count;
}

// the bound block item of the source line `line`: its row, or past the last
static unsigned int bound_block(unsigned int line)
{
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliPreviewItem *const item = EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at);
        if ((item->type == CLI_PREVIEW_ITEM_BLOCK) && (item->line == line))
        {
            return at;
        }
    }
    return count;
}

// sixty paragraphs, one on every second line
static const char *paragraphs(void)
{
    static char s_text[2048];
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        mmgr_line_put(&text, "Line ");
        mmgr_line_decimal(&text, at, 1u);
        mmgr_line_put(&text, "\n\n");
    }
    (void)mmgr_line_finish(&text);
    return s_text;
}

void test_type_answers_each_ending_and_none_for_others(void)
{
    static const char *const s_paths[] = {"a.md",  "b/c.MARKDOWN", "d.mdown", "e.mkd",  "f.mdx", "g.html",
                                          "h.htm", "i.xhtml",      "j.css",   "k.svg",  "l.mmd", "m.mermaid",
                                          "n.tex", "o.latex",      "p.ltx",   "q.http", "r.rest", "s.PDF"};
    static const unsigned int s_types[] = {
        CLI_PREVIEW_MARKDOWN, CLI_PREVIEW_MARKDOWN, CLI_PREVIEW_MARKDOWN, CLI_PREVIEW_MARKDOWN, CLI_PREVIEW_MARKDOWN,
        CLI_PREVIEW_HTML,     CLI_PREVIEW_HTML,     CLI_PREVIEW_HTML,     CLI_PREVIEW_CSS,      CLI_PREVIEW_SVG,
        CLI_PREVIEW_MERMAID,  CLI_PREVIEW_MERMAID,  CLI_PREVIEW_LATEX,    CLI_PREVIEW_LATEX,    CLI_PREVIEW_LATEX,
        CLI_PREVIEW_REQUESTS, CLI_PREVIEW_REQUESTS, CLI_PREVIEW_PDF};
    for (unsigned int at = 0u; at < sizeof(s_paths) / sizeof(s_paths[0]); at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(s_types[at], EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = s_paths[at]));
    }
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_NONE, EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = "main.c"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_NONE, EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = "md"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_NONE, EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = "notes.md/readme"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_NONE, EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = NULL));
}

void test_the_pages_of_a_pdf_file_go_out_as_a_column_of_pictures(void)
{
    // the suite runs in build/cli_unit, two folders under the tree's top
    static const char s_paper[] = "../../theory/theory/quantum/quantum.pdf";
    CliPreviewItems items = {0};
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_preview_pdf.layout, CliPreviewPdfCfg, .path = "../../README.md",
                                        .items = &items));
    TEST_ASSERT_NULL(items.cell);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_pdf.layout, CliPreviewPdfCfg, .path = s_paper, .items = &items));
    TEST_ASSERT_EQUAL_UINT(20u, items.pages);
    TEST_ASSERT_EQUAL_UINT(20u, items.blocks);
    TEST_ASSERT_EQUAL_UINT(40u, items.items);
    // A4 is 595.28 by 841.89 big points
    TEST_ASSERT_INT_WITHIN(2, 59751, items.page_width);
    TEST_ASSERT_INT_WITHIN(2, 84505, items.page_height);
    TEST_ASSERT_EQUAL_INT(items.page_gap + (20 * (items.page_height + items.page_gap)), items.height);
    CliPreviewItem last = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items.cell, .offset = CLI_PREVIEW_ITEM_AT(39u), .dst = &last, .bytes = sizeof(last)});
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ITEM_PICTURE, last.type);
    TEST_ASSERT_EQUAL_UINT(19u, last.page);
    TEST_ASSERT_EQUAL_INT(items.height - items.page_gap - items.page_height, last.y);
    TEST_ASSERT_EQUAL_INT(1, g_platform_guard->movable_buf_release(items.cell, g_preview_owner) != 0);
    TEST_ASSERT_EQUAL_INT(1, g_platform_guard->movable_buf_release(items.text_cell, g_preview_owner) != 0);
}

void test_mode_reads_its_word_turns_off_where_it_is_and_is_saved(void)
{
    char home[PATH_MAX_LEN];
    cli_unity_folder("preview_home", home);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "alone");
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ALONE, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode = CLI_PREVIEW_BESIDE);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_BESIDE, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode = CLI_PREVIEW_BESIDE);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OFF, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode = CLI_PREVIEW_BESIDE, .mode_word = "alone");
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ALONE, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    StateEntries entries =
        state_entries_alloc(&(StateEntriesCfg){.folder = home, .owner = g_preview_owner});
    TEST_ASSERT_NOT_NULL(entries.cell);
    char mode_text[NAME_MAX_LEN];
    CLI_TEST_ASSERT_TEXT(
        "alone",
        state_entry_value(&(StateEntryCfg){
            .entries = &entries, .key = CLI_PREVIEW_MODE_KEY, .out = mode_text, .capacity = sizeof(mode_text)}),
        5ULL);
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = NULL);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OFF, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    EMBED_CALL(cli_preview.begin, CliPreviewCfg, .entries = &entries);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ALONE, EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = 0ULL));
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

void test_first_starts_at_the_outermost_block_at_a_top(void)
{
    TEST_ASSERT_EQUAL_INT(1, bound("Intro\n\n> one\n>\n> two\n\nOutro\n"));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = 0));
    const unsigned int quote = bound_block(2u);
    const CliPreviewItem quoted = bound_item(quote);
    const unsigned int inner = bound_block(4u);
    const CliPreviewItem deep = bound_item(inner);
    TEST_ASSERT_TRUE(deep.y > quoted.y);
    TEST_ASSERT_EQUAL_UINT(quote, EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = deep.y + 1));
    const unsigned int outro = bound_block(6u);
    const CliPreviewItem last = bound_item(outro);
    TEST_ASSERT_EQUAL_UINT(outro, EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = last.y));
    TEST_ASSERT_EQUAL_INT(EMBED_CALL(cli_preview_item.extent, CliPreviewItemCfg, .at = 0u),
                          last.y + last.height + CLI_PREVIEW_PAD_FOOT);
    TEST_ASSERT_NULL(EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg,
                                .at = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u)));
}

void test_line_at_and_top_of_answer_each_other_between_two_blocks(void)
{
    (void)bound(paragraphs());
    const int second = EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 2ULL);
    const int third = EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 4ULL);
    TEST_ASSERT_TRUE(third > second);
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(cli_preview_scroll.line_at, CliPreviewScrollCfg, .top_px = second));
    const int between = EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 3ULL, .line_fraction = 0u);
    TEST_ASSERT_EQUAL_INT(second + ((third - second) / 2), between);
    unsigned int fraction = 9u;
    TEST_ASSERT_EQUAL_UINT64(3ULL, EMBED_CALL(cli_preview_scroll.line_at, CliPreviewScrollCfg, .top_px = between,
                                              .fraction_out = &fraction));
    TEST_ASSERT_TRUE(fraction < 4096u);
    const int quarter =
        EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 2ULL, .line_fraction = 32768u);
    TEST_ASSERT_EQUAL_UINT64(2ULL, EMBED_CALL(cli_preview_scroll.line_at, CliPreviewScrollCfg, .top_px = quarter,
                                              .fraction_out = &fraction));
    TEST_ASSERT_TRUE((fraction > 28000u) && (fraction < 37000u));
}

void test_the_wheel_leads_the_view_and_the_follow_leads_nothing_back(void)
{
    (void)bound(paragraphs());
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = -40));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = 340));
    const int top = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    TEST_ASSERT_EQUAL_INT(340, top);
    const unsigned long long line = EMBED_CALL(cli_preview_scroll.line_at, CliPreviewScrollCfg, .top_px = top);
    TEST_ASSERT_EQUAL_UINT64(line, editor_view_top(&(ViewAtCfg){.key = PREVIEW_KEY}));
    (void)stepped();
    TEST_ASSERT_EQUAL_INT(top, EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0));
    TEST_ASSERT_EQUAL_UINT64(line, editor_view_top(&(ViewAtCfg){.key = PREVIEW_KEY}));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = 1000000));
    TEST_ASSERT_EQUAL_INT(EMBED_CALL(cli_preview_item.extent, CliPreviewItemCfg, .at = 0u) - PREVIEW_HEIGHT,
                          EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg, .delta_px = -1000000));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0));
}

void test_a_scroll_by_the_editor_moves_the_top_and_none_goes_back(void)
{
    (void)bound(paragraphs());
    const ViewInput scrolled = {.type = VIEW_SCROLL, .top = 40ULL};
    view_input(&scrolled);
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_INT(EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 40ULL),
                          EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0));
    TEST_ASSERT_EQUAL_UINT64(40ULL, editor_view_top(&(ViewAtCfg){.key = PREVIEW_KEY}));
    TEST_ASSERT_EQUAL_INT(0, stepped());
    TEST_ASSERT_EQUAL_UINT64(40ULL, editor_view_top(&(ViewAtCfg){.key = PREVIEW_KEY}));
}

void test_the_cursor_line_marks_its_block(void)
{
    (void)bound(paragraphs());
    const ViewInput placed = {.type = VIEW_POSITION, .row = 5ULL, .column = 0ULL};
    view_input(&placed);
    TEST_ASSERT_EQUAL_INT(1, stepped());
    const unsigned int fourth = bound_block(4u);
    const unsigned int fifth = bound_block(6u);
    TEST_ASSERT_TRUE((bound_item(fourth).flags & CLI_PREVIEW_HERE) != 0u);
    TEST_ASSERT_EQUAL_UINT(0u, bound_item(fifth).flags & CLI_PREVIEW_HERE);
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_preview_mark.mark, CliPreviewMarkCfg, .line = 4ULL));
    const ViewInput moved = {.type = VIEW_POSITION, .row = 6ULL, .column = 0ULL};
    view_input(&moved);
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_UINT(0u, bound_item(fourth).flags & CLI_PREVIEW_HERE);
    TEST_ASSERT_TRUE((bound_item(fifth).flags & CLI_PREVIEW_HERE) != 0u);
}

void test_a_press_follows_its_link_and_elsewhere_nothing(void)
{
    (void)bound("[next](sub/other.md#part) and [up](../top.md) and [here](#heading-two)\n\n## Heading Two\n");
    CliPreviewOpen open;
    const CliPreviewItem next = bound_item(bound_run("next"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OPEN_FILE, EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = next.x + 1,
                                                             .y = next.y + 1, .open_out = &open));
    CLI_TEST_ASSERT_TEXT("notes/sub/other.md", open.path, CLI_UNITY_LENGTH(open.path));
    TEST_ASSERT_EQUAL_INT(0, open.placed);
    const CliPreviewItem up = bound_item(bound_run("up"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OPEN_FILE, EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = up.x + 1,
                                                             .y = up.y + 1, .open_out = &open));
    CLI_TEST_ASSERT_TEXT("top.md", open.path, CLI_UNITY_LENGTH(open.path));
    const CliPreviewItem here = bound_item(bound_run("here"));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OPEN_PLACE, EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg,
                                                              .x = here.x + 1, .y = here.y + 1, .open_out = &open));
    TEST_ASSERT_EQUAL_INT(open.top_px, EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_OPEN_NONE,
                           EMBED_CALL(cli_preview_mark.press, CliPreviewMarkCfg, .x = 1, .y = 1, .open_out = &open));
}

void test_a_step_positions_the_text_again_only_where_it_changed(void)
{
    TEST_ASSERT_EQUAL_INT(1, bound("First\n"));
    TEST_ASSERT_EQUAL_INT(0, stepped());
    TEST_ASSERT_NOT_NULL(EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = bound_run("First")));
    EditorShape shape;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(document_text.store, DocumentTextCfg, .text = "Second\n", .size = 7ULL,
                                        .key = PREVIEW_KEY, .shape = &shape));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = PREVIEW_KEY, .now_ms = s_now_ms + 1ULL,
                                        .width_px = PREVIEW_WIDTH, .height_px = PREVIEW_HEIGHT, .scale = 100));
    TEST_ASSERT_EQUAL_INT(1, stepped());
    TEST_ASSERT_EQUAL_UINT(EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u), bound_run("First"));
    TEST_ASSERT_NOT_NULL(EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = bound_run("Second")));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "off");
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = s_now_ms));
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    TEST_ASSERT_EQUAL_UINT64(s_now_ms + CLI_PREVIEW_LOOK_MS,
                             EMBED_CALL(cli_preview.deadline_ms, CliPreviewCfg, .now_ms = s_now_ms));
}
