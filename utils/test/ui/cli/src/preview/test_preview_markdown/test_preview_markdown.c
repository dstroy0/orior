// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_preview_markdown.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/preview_markdown.c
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
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PREVIEW_WIDTH 600

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the item `at` of `items`, read out of its cell
static CliPreviewItem item_of(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewItem item = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_ITEM_AT(at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
    return item;
}

// the block `at` of `items`, read out of its cell
static CliPreviewBlock block_of(const CliPreviewItems *items, unsigned int at)
{
    CliPreviewBlock block = {0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = items->cell, .offset = CLI_PREVIEW_BLOCK_AT(items, at), .dst = &block, .bytes = EMBED_SIZEOF(block)});
    return block;
}

// whether the `length` bytes at `at` of the text of `items` read `text`
static int text_reads(const CliPreviewItems *items, unsigned int at, unsigned int length, const char *text)
{
    return g_platform_guard->movable_buf_compare(
               &(CarcerMovableCfg){.cell = items->text_cell, .offset = at, .src = text, .bytes = length}) == 0;
}

// the item of `items` that is a run of text reading `text` whole: a copy of its row, located until the next is read,
// or EMBED_NULL where none is
static const CliPreviewItem *run_reading(const CliPreviewItems *items, const char *text)
{
    static CliPreviewItem s_run;
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        s_run = item_of(items, at);
        if ((s_run.type == CLI_PREVIEW_ITEM_TEXT) && (s_run.length == length) &&
            text_reads(items, s_run.text, s_run.length, text))
        {
            return &s_run;
        }
    }
    return EMBED_NULL;
}

// how many items of `items` are of the type `type` with the role `role` and the stroke `stroke`
static unsigned int items_of(const CliPreviewItems *items, unsigned int type, unsigned int role, unsigned int stroke)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < items->items; at += 1u)
    {
        const CliPreviewItem item = item_of(items, at);
        count += ((item.type == type) && (item.role == role) && (item.stroke == stroke)) ? 1u : 0u;
    }
    return count;
}

// `text` arranged into `items`, PREVIEW_WIDTH wide
static void positioned(const char *text, CliPreviewItems *items)
{
    *items = (CliPreviewItems){0};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_markdown.layout, CliPreviewMarkdownCfg, .text = text,
                                        .length = CLI_UNITY_LENGTH(text), .width_px = PREVIEW_WIDTH, .items = items));
}

// the cells of `items` released
static void released(CliPreviewItems *items)
{
    if (items->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->cell, g_preview_owner);
    }
    if (items->text_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(items->text_cell, g_preview_owner);
    }
    *items = (CliPreviewItems){0};
}

void test_markdown_positions_every_block_as_items_sorted_by_top(void)
{
    static const char s_text[] = "# Title\n"
                                 "\n"
                                 "A *word* and **strong** and ~~gone~~ with [a link](other.md) here.\n"
                                 "\n"
                                 "- one\n"
                                 "- two\n"
                                 "\n"
                                 "1. first\n"
                                 "2. second\n"
                                 "\n"
                                 "- [x] done\n"
                                 "- [ ] open\n"
                                 "\n"
                                 "> quoted\n"
                                 "\n"
                                 "```c\n"
                                 "fenced\n"
                                 "```\n"
                                 "\n"
                                 "    indented\n"
                                 "\n"
                                 "| a | b |\n"
                                 "|---|---|\n"
                                 "| 1 | 2 |\n"
                                 "\n"
                                 "---\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    const CliPreviewItem *const title = run_reading(&items, "Title");
    TEST_ASSERT_NOT_NULL(title);
    TEST_ASSERT_EQUAL_UINT(26u, title->size);
    TEST_ASSERT_TRUE((title->flags & CLI_PREVIEW_BOLD) != 0u);
    TEST_ASSERT_EQUAL_INT(1, block_of(&items, 0u).heading);
    TEST_ASSERT_EQUAL_UINT(0u, block_of(&items, 0u).line);
    TEST_ASSERT_TRUE((run_reading(&items, "word")->flags & CLI_PREVIEW_ITALIC) != 0u);
    TEST_ASSERT_TRUE((run_reading(&items, "strong")->flags & CLI_PREVIEW_BOLD) != 0u);
    TEST_ASSERT_TRUE((run_reading(&items, "gone")->flags & CLI_PREVIEW_STRIKE) != 0u);
    const CliPreviewItem *const link = run_reading(&items, "a link");
    TEST_ASSERT_NOT_NULL(link);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ROLE_LINK, link->role);
    TEST_ASSERT_TRUE((link->flags & CLI_PREVIEW_UNDERLINE) != 0u);
    TEST_ASSERT_EQUAL_UINT(8u, link->link_length);
    TEST_ASSERT_TRUE(text_reads(&items, link->link, link->link_length, "other.md"));
    TEST_ASSERT_EQUAL_UINT(2u, run_reading(&items, "word")->line);
    TEST_ASSERT_EQUAL_UINT(0u, run_reading(&items, "here.")->flags);
    // the bullets two discs, the numbers runs, the tasks a box each, the checked one lit with its tick
    TEST_ASSERT_EQUAL_UINT(2u, items_of(&items, CLI_PREVIEW_ITEM_BOX, CLI_PREVIEW_ROLE_TEXT, CLI_PREVIEW_ROLE_NONE));
    TEST_ASSERT_NOT_NULL(run_reading(&items, "1."));
    TEST_ASSERT_NOT_NULL(run_reading(&items, "2."));
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_BOX, CLI_PREVIEW_ROLE_SIGNAL, CLI_PREVIEW_ROLE_LINE));
    TEST_ASSERT_EQUAL_UINT(2u,
                           items_of(&items, CLI_PREVIEW_ITEM_SEGMENT, CLI_PREVIEW_ROLE_TEXT, CLI_PREVIEW_ROLE_NONE));
    TEST_ASSERT_NOT_NULL(run_reading(&items, "done"));
    TEST_ASSERT_NOT_NULL(run_reading(&items, "open"));
    // the quote's bar and its text quieter
    TEST_ASSERT_EQUAL_UINT(1u, items_of(&items, CLI_PREVIEW_ITEM_BOX, CLI_PREVIEW_ROLE_LINE, CLI_PREVIEW_ROLE_NONE));
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ROLE_QUIET, run_reading(&items, "quoted")->role);
    // the code, fenced and indented, in the code face on its ground
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_FACE_CODE, run_reading(&items, "fenced")->face);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_FACE_CODE, run_reading(&items, "indented")->face);
    TEST_ASSERT_EQUAL_UINT(16u, run_reading(&items, "fenced")->line);
    TEST_ASSERT_TRUE(items_of(&items, CLI_PREVIEW_ITEM_BOX, CLI_PREVIEW_ROLE_CODE_GROUND, CLI_PREVIEW_ROLE_NONE) >= 3u);
    // the table: its head bold, its cells on borders
    TEST_ASSERT_TRUE((run_reading(&items, "a")->flags & CLI_PREVIEW_BOLD) != 0u);
    TEST_ASSERT_EQUAL_UINT(0u, run_reading(&items, "1")->flags & CLI_PREVIEW_BOLD);
    // the table's four cells' borders and the open task's box
    TEST_ASSERT_EQUAL_UINT(5u, items_of(&items, CLI_PREVIEW_ITEM_BOX, CLI_PREVIEW_ROLE_NONE, CLI_PREVIEW_ROLE_LINE));
    // the rules: two under the title, one at the end
    TEST_ASSERT_EQUAL_UINT(2u, items_of(&items, CLI_PREVIEW_ITEM_RULE, CLI_PREVIEW_ROLE_LINE, CLI_PREVIEW_ROLE_NONE));
    // every block in the source's order, by line and by top, its item first, and every item at or under its block
    int top = 0;
    for (unsigned int at = 0u; at < items.blocks; at += 1u)
    {
        const CliPreviewBlock block = block_of(&items, at);
        TEST_ASSERT_TRUE(block.top >= top);
        TEST_ASSERT_TRUE((at == 0u) || (block.line >= block_of(&items, at - 1u).line));
        TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ITEM_BLOCK, item_of(&items, block.item).type);
        top = block.top;
    }
    int block_top = 0;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        block_top = (item.type == CLI_PREVIEW_ITEM_BLOCK) ? item.y : block_top;
        TEST_ASSERT_TRUE(item.y >= block_top);
    }
    TEST_ASSERT_TRUE(items.height > top);
    released(&items);
}

void test_markdown_cells_are_the_size_of_what_they_carry(void)
{
    static const char s_text[] = "One [two](a.md) three\n\nfour [five](b.md)\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    unsigned int bytes = 0u;
    unsigned int link = 0xffffffffu;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        const CliPreviewItem item = item_of(&items, at);
        bytes += (item.type == CLI_PREVIEW_ITEM_TEXT) ? item.length : 0u;
        if ((item.link_length != 0u) && (item.link != link))
        {
            bytes += item.link_length;
            link = item.link;
        }
    }
    TEST_ASSERT_EQUAL_UINT(items.text_bytes, bytes);
    TEST_ASSERT_EQUAL_UINT(2u, items.blocks);
    TEST_ASSERT_EQUAL_UINT64(CLI_PREVIEW_ITEM_AT(items.items), items.block_at);
    CliPreviewItems more = items;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_preview_markdown.layout, CliPreviewMarkdownCfg, .text = "six\n",
                                        .length = 4ULL, .first_line = 4u, .width_px = PREVIEW_WIDTH, .items = &more));
    TEST_ASSERT_EQUAL_UINT(items.items + 2u, more.items);
    TEST_ASSERT_EQUAL_UINT(3u, more.blocks);
    TEST_ASSERT_EQUAL_UINT(4u, block_of(&more, 2u).line);
    TEST_ASSERT_TRUE(block_of(&more, 2u).top >= items.height);
    TEST_ASSERT_NOT_NULL(run_reading(&more, "two"));
    TEST_ASSERT_NOT_NULL(run_reading(&more, "six"));
    released(&more);
}

void test_a_bare_address_is_a_link_to_its_last_punctuation(void)
{
    // the address ends at the blank, its full stop left off and run with the words after it, and `www.` takes
    // `http://` before it
    static const char s_text[] = "see www.example.com. now\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    const CliPreviewItem *const link = run_reading(&items, "www.example.com");
    TEST_ASSERT_NOT_NULL(link);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ROLE_LINK, link->role);
    TEST_ASSERT_EQUAL_UINT(22u, link->link_length);
    TEST_ASSERT_TRUE(text_reads(&items, link->link, link->link_length, "http://www.example.com"));
    const CliPreviewItem *const after = run_reading(&items, ". now");
    TEST_ASSERT_NOT_NULL(after);
    TEST_ASSERT_EQUAL_UINT(0u, after->flags);
    TEST_ASSERT_EQUAL_UINT(0u, after->link_length);
    released(&items);
}

void test_an_address_that_runs_script_is_no_link(void)
{
    static const char s_text[] = "[x](javascript:alert) [y]( JavaScript:alert) [z](vbscript:do) [w](data:text/html,a) "
                                 "[safe](https://orior.test)\n";
    CliPreviewItems items;
    positioned(s_text, &items);
    unsigned int links = 0u;
    for (unsigned int at = 0u; at < items.items; at += 1u)
    {
        links += (item_of(&items, at).link_length != 0u) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, links);
    // the four labels whose addresses run script are as one run of plain text
    TEST_ASSERT_NOT_NULL(run_reading(&items, "x y z w"));
    TEST_ASSERT_EQUAL_UINT(0u, run_reading(&items, "x y z w")->link_length);
    TEST_ASSERT_EQUAL_UINT(CLI_PREVIEW_ROLE_LINK, run_reading(&items, "safe")->role);
    released(&items);
}

// ---- the less common marks ----

void test_a_setext_heading_takes_the_line_above_its_rule(void)
{
    CliPreviewItems items;
    positioned("Title\n=====\n\nSub\n---\n\ntext\n", &items);
    TEST_ASSERT_NOT_NULL(run_reading(&items, "Title"));
    TEST_ASSERT_NOT_NULL(run_reading(&items, "Sub"));
    released(&items);
}

void test_an_escape_a_code_span_and_an_unclosed_tick_read_as_their_text(void)
{
    CliPreviewItems items;
    positioned("a \\*b\\* c\n\nx `` a ` b `` y ` spaced ` z\n\n`unclosed and \\q\n", &items);
    TEST_ASSERT_GREATER_THAN_UINT(0u, items.items);
    released(&items);
}

void test_an_image_an_autolink_and_a_bracket_that_is_neither(void)
{
    CliPreviewItems items;
    positioned("![alt](https://example.com/a.png)\n\n<https://example.com/x> <mailto:a@example.com> <not one> "
               "<http://x.org/a b>\n",
               &items);
    TEST_ASSERT_GREATER_THAN_UINT(0u, items.items);
    released(&items);
}

void test_a_word_wider_than_its_line_a_control_character_and_a_tab_in_code_fit(void)
{
    static char s_text[1024];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    for (unsigned int at = 0u; at < 300u; at += 1u)
    {
        mmgr_line_ch(&line, (char)('a' + (at % 26u)));
    }
    mmgr_line_put(&line, " end \x01 caf\xc3\xa9\n\n```\na\tb\n```\n\n    c\td\n");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    CliPreviewItems items;
    positioned(s_text, &items);
    TEST_ASSERT_GREATER_THAN_UINT(1u, items.items);
    released(&items);
}

void test_a_layout_with_no_cell_for_its_items_positions_nothing(void)
{
    static const CarcerMovableEntry *s_held[1u << 14u];
    unsigned int held = 0u;
    for (unsigned long long size = 1ULL << 32u; (size >= 16ULL) && (held < (1u << 14u));)
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(size, g_checks_owner);
        if (cell == EMBED_NULL)
        {
            size /= 2ULL;
            continue;
        }
        s_held[held] = cell;
        held += 1u;
    }
    CliPreviewItems items = {0};
    const int laid = EMBED_CALL(cli_preview_markdown.layout, CliPreviewMarkdownCfg, .text = "# a\n\nb\n",
                                .length = 7ULL, .width_px = PREVIEW_WIDTH, .items = &items);
    for (unsigned int at = 0u; at < held; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(s_held[at], g_checks_owner);
    }
    released(&items);
    TEST_ASSERT_FALSE(laid);
}
