// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_panels.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_panels.c
//
// Its cases come from the first suite test_references.
//
// test_references.c: the tree lists the references of a name by file, and the callers of a function, each with its
// line. A file's row closes and opens its references, and a reference's row names its place. The tree finds the
// definition in effect. A rename writes the name in every file's view. The rename refuses a new name that is no name.
// A place on no name gives nothing
#include "ui/cli/src/code/references.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/servers/servers_panels_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_shape_text[] = "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n";

static const char s_area_text[] = "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n";

static const char s_use_text[] =
    "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n";

static char s_tree[CLI_PATH_MAX_LEN];

static char s_why[CLI_ERR_MSG_MAX_LEN];

static VerbaLinea s_err_msg;

static int s_begun;

// the tree made once: a git repository of three C files under src
static void tree_begun(void)
{
    if (s_begun)
    {
        return;
    }
    s_begun = 1;
    cli_unity_folder("build/harness/references_tree", s_tree);
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    char src[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "src", .joined = src);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src);
    cli_unity_file(s_tree, "src/shape.h", s_shape_text);
    cli_unity_file(s_tree, "src/area.c", s_area_text);
    cli_unity_file(s_tree, "src/use.c", s_use_text);
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = s_tree);
    // the tree's declarations read on the walk's thread, waited for as the window waits for them
    EMBED_CALL(cli_symbols_root.tree_walk, CliSymbolsRootCfg, .root = s_tree);
    CliWake pause = CLI_WAKE_INIT;
    const unsigned long long last_ms = cli_clock_milliseconds() + 10000ULL;
    while (cli_tree_unwalked() && (cli_clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(cli_tree_unwalked(), "the tree is walked");
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    tree_begun();
    cli_references_end();
}

void tearDown(void)
{
    cli_references_end();
}

void test_the_definition_is_the_declaration_the_hover_shows_first(void)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    TEST_ASSERT_EQUAL_INT(1, cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                                .path = "src/use.c",
                                                                                .line = 3u,
                                                                                .name = "area",
                                                                                .path_out = path,
                                                                                .line_out = &line,
                                                                                .col_out = &col}));
    TEST_ASSERT_EQUAL_STRING("src/area.c", path);
    TEST_ASSERT_EQUAL_UINT64(1ULL, line);
    TEST_ASSERT_EQUAL_UINT64(4ULL, col);
    TEST_ASSERT_EQUAL_INT(0, cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                                .path = "src/use.c",
                                                                                .line = 3u,
                                                                                .name = "nowhere",
                                                                                .path_out = path,
                                                                                .line_out = &line,
                                                                                .col_out = &col}));
}

// ---- the snippet's text, the list's scroll, its items and their rank ----

// the text that the snippet `snippet` inserts
static const char *snippet_text(const char *snippet)
{
    static char s_inserted[256];
    VerbaLinea out = {s_inserted, sizeof(s_inserted), 0ULL};
    panels_snippet_write(&(PanelsCtx){.text = snippet, .length = CLI_UNITY_LENGTH(snippet), .out = &out});
    (void)mmgr_line_finish(&out);
    return s_inserted;
}

void test_a_snippet_inserts_its_placeholders_and_first_choices_and_its_escaped_bytes(void)
{
    TEST_ASSERT_EQUAL_STRING("plain", snippet_text("plain"));
    TEST_ASSERT_EQUAL_STRING("a$b", snippet_text("a\\$b"));
    TEST_ASSERT_EQUAL_STRING("end\\", snippet_text("end\\"));
    // a bare stop gives nothing, at the end too
    TEST_ASSERT_EQUAL_STRING("xy", snippet_text("x$1y"));
    TEST_ASSERT_EQUAL_STRING("x", snippet_text("x$"));
    TEST_ASSERT_EQUAL_STRING("z", snippet_text("${1}z"));
    TEST_ASSERT_EQUAL_STRING("", snippet_text("${x}"));
    // a placeholder gives its text, the stops inside it theirs, and its escaped bytes themselves
    TEST_ASSERT_EQUAL_STRING("phz", snippet_text("${1:ph}z"));
    TEST_ASSERT_EQUAL_STRING("abcd", snippet_text("${1:a${2:b}c}d"));
    TEST_ASSERT_EQUAL_STRING("a}bc", snippet_text("${1:a\\}b}c"));
    TEST_ASSERT_EQUAL_STRING("a$bc", snippet_text("${1:a$b}c"));
    // a placeholder the text ends inside gives what it has
    TEST_ASSERT_EQUAL_STRING("ab", snippet_text("${1:ab"));
    TEST_ASSERT_EQUAL_STRING("a\\", snippet_text("${1:a\\"));
    TEST_ASSERT_EQUAL_STRING("a$", snippet_text("${1:a$"));
    TEST_ASSERT_EQUAL_STRING("a", snippet_text("${1:a${"));
    TEST_ASSERT_EQUAL_STRING("a", snippet_text("${1:a${2:"));
    // choices give the first, where the text ends inside them too
    TEST_ASSERT_EQUAL_STRING("onex", snippet_text("${1|one,two|}x"));
    TEST_ASSERT_EQUAL_STRING("one", snippet_text("${1|one"));
}

// the first row displayed for the row chosen `chosen` of `count`, the first row `first` before
static unsigned int scrolled(unsigned int chosen, unsigned int first, unsigned int count)
{
    PanelsListHead head = {0};
    head.chosen = chosen;
    head.first = first;
    head.count = count;
    panels_completion_scrolled(&(PanelsCtx){.head = &head});
    return head.first;
}

void test_the_list_scrolls_as_far_as_the_row_chosen_needs_and_no_further(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, scrolled(2u, 5u, 30u));
    TEST_ASSERT_EQUAL_UINT(6u, scrolled(15u, 0u, 30u));
    TEST_ASSERT_EQUAL_UINT(4u, scrolled(5u, 4u, 30u));
    TEST_ASSERT_EQUAL_UINT(20u, scrolled(29u, 0u, 30u));
    // a list of no more rows than it displays shows its first
    TEST_ASSERT_EQUAL_UINT(0u, scrolled(3u, 3u, 8u));
}

// the list's cell, its head kept apart as the panels keep it
static const CarcerMovableEntry *s_list;
static PanelsListHead s_head;

static void list_begun(void)
{
    if (s_list == NULL)
    {
        s_list = g_platform_guard->movable_buf_alloc(sizeof(PanelsCompletion), g_cli_servers_owner);
        TEST_ASSERT_NOT_NULL(s_list);
    }
    memor.set(&(MemoriaCfg){.dst = &s_head, .val = 0, .bytes = sizeof(s_head)});
}

// an item of `label` put on the list, its type, detail and insert short
static int item_put(const char *label)
{
    return panels_item_put(&(PanelsCtx){.list = s_list,
                                        .head = &s_head,
                                        .text = label,
                                        .length = CLI_UNITY_LENGTH(label),
                                        .type = "fn",
                                        .detail = "d",
                                        .insert = "alpha()",
                                        .insert_length = 7u});
}

// the item at `at` read out of the list's cell
static PanelsItem item_at(unsigned int at)
{
    PanelsItem item;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_list,
                            .offset = offsetof(PanelsCompletion, item) + ((unsigned long long)at * sizeof(item)),
                            .dst = &item,
                            .bytes = sizeof(item)});
    return item;
}

void test_an_item_goes_on_the_list_where_its_texts_have_room_and_leaves_the_text_as_it_was_where_not(void)
{
    list_begun();
    TEST_ASSERT_TRUE(item_put("Alpha"));
    TEST_ASSERT_EQUAL_UINT(1u, s_head.items);
    TEST_ASSERT_EQUAL_UINT(5u, item_at(0u).label_length);
    TEST_ASSERT_EQUAL_UINT(7u, item_at(0u).insert_length);
    // the put cuts a label past its max to it, and an insert of no bytes puts its end only
    static char s_long[CLI_PANELS_LABEL_MAX + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'L', .bytes = sizeof(s_long) - 1u});
    TEST_ASSERT_TRUE(panels_item_put(&(PanelsCtx){.list = s_list,
                                                  .head = &s_head,
                                                  .text = s_long,
                                                  .length = sizeof(s_long) - 1u,
                                                  .type = "",
                                                  .detail = "",
                                                  .insert = "",
                                                  .insert_length = 0u}));
    TEST_ASSERT_EQUAL_UINT(CLI_PANELS_LABEL_MAX - 1u, item_at(1u).label_length);
    TEST_ASSERT_EQUAL_UINT(0u, item_at(1u).insert_length);
    // an item with no label goes on with none
    TEST_ASSERT_TRUE(item_put(""));
    TEST_ASSERT_EQUAL_UINT(0u, item_at(2u).label_length);
    // Each of the five texts that finds no room fails the put, and the text stays as it was. The label takes 6
    // bytes, its lowered label 6, the type 3, the detail 2 and the insert 8
    static const unsigned long long s_room[5] = {5ULL, 11ULL, 14ULL, 16ULL, 24ULL};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        const unsigned int items = s_head.items;
        s_head.text_used = CLI_PANELS_TEXT_MAX - s_room[at];
        TEST_ASSERT_FALSE(item_put("Alpha"));
        TEST_ASSERT_EQUAL_UINT64(CLI_PANELS_TEXT_MAX - s_room[at], s_head.text_used);
        TEST_ASSERT_EQUAL_UINT(items, s_head.items);
    }
    s_head.text_used = CLI_PANELS_TEXT_MAX - 25ULL;
    TEST_ASSERT_TRUE(item_put("Alpha"));
    // a full list takes no item
    s_head.items = CLI_PANELS_ITEMS_MAX;
    TEST_ASSERT_FALSE(item_put("Alpha"));
}

// the list's items ranked for `prefix`, the head written back into the cell first and read back after
static void ranked_for(const char *prefix)
{
    VerbaLinea typed = {s_head.prefix, sizeof(s_head.prefix), 0ULL};
    mmgr_line_put(&typed, prefix);
    s_head.prefix_length = mmgr_line_finish(&typed);
    VerbaLinea lowered = {s_head.lowered, sizeof(s_head.lowered), 0ULL};
    mmgr_line_put(&lowered, prefix);
    (void)mmgr_line_finish(&lowered);
    EMBED_CALL(cli_text_size_from.lower, CliTextSizeFromCfg, .size = s_head.prefix_length, .text_out = s_head.lowered);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_list, .src = &s_head, .bytes = sizeof(s_head)});
    panels_completion_rank(&(PanelsCtx){.list = s_list});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_list, .dst = &s_head, .bytes = sizeof(s_head)});
}

// the item ranked `at`
static unsigned int ranked_at(unsigned int at)
{
    unsigned int item = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_list,
                            .offset = offsetof(PanelsCompletion, ranked) + ((unsigned long long)at * sizeof(item)),
                            .dst = &item,
                            .bytes = sizeof(item)});
    return item;
}

void test_the_items_rank_by_how_their_labels_hold_the_prefix_then_by_length_then_by_bytes(void)
{
    list_begun();
    // 0 "pre_c" and 1 "pre_a" start with it, 2 "PRE_b" starts with it in any case, 3 "xpre" holds it, 4 "pxrxe" holds
    // its characters in order. 5 "zz" is shorter than it, 6 "abc" holds none of it, 7 "pre_aa" is longer and 8 "pre_a"
    // is 1 again
    static const char *const s_labels[9] = {"pre_c", "pre_a", "PRE_b", "xpre", "pxrxe", "zz", "abc", "pre_aa", "pre_a"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        TEST_ASSERT_TRUE(item_put(s_labels[at]));
    }
    ranked_for("pre");
    TEST_ASSERT_EQUAL_UINT(7u, s_head.count);
    TEST_ASSERT_EQUAL_UINT(5u, item_at(0u).score);
    TEST_ASSERT_EQUAL_UINT(4u, item_at(2u).score);
    TEST_ASSERT_EQUAL_UINT(3u, item_at(3u).score);
    TEST_ASSERT_EQUAL_UINT(2u, item_at(4u).score);
    TEST_ASSERT_EQUAL_UINT(0u, item_at(5u).score);
    TEST_ASSERT_EQUAL_UINT(0u, item_at(6u).score);
    TEST_ASSERT_TRUE((ranked_at(0u) == 1u) || (ranked_at(0u) == 8u));
    TEST_ASSERT_EQUAL_UINT(0u, ranked_at(2u));
    TEST_ASSERT_EQUAL_UINT(7u, ranked_at(3u));
    TEST_ASSERT_EQUAL_UINT(2u, ranked_at(4u));
    TEST_ASSERT_EQUAL_UINT(3u, ranked_at(5u));
    TEST_ASSERT_EQUAL_UINT(4u, ranked_at(6u));
    // the row chosen stays on its item as the rank changes, and no prefix ranks every item
    s_head.chosen = 4u;
    ranked_for("");
    TEST_ASSERT_EQUAL_UINT(9u, s_head.count);
    TEST_ASSERT_EQUAL_UINT(2u, ranked_at(s_head.chosen));
    // a prefix that no item answers ranks none, and the row chosen goes to the first
    ranked_for("qqq");
    TEST_ASSERT_EQUAL_UINT(0u, s_head.count);
    TEST_ASSERT_EQUAL_UINT(0u, s_head.chosen);
}

// whether the byte `byte` is a byte of a word
static int word_byte(char byte)
{
    const char text[2] = {byte, '\0'};
    return panels_word_byte(&(PanelsCtx){.text = text});
}

void test_a_word_holds_letters_digits_underscores_dollars_and_bytes_past_ascii(void)
{
    TEST_ASSERT_TRUE(word_byte('a'));
    TEST_ASSERT_TRUE(word_byte('5'));
    TEST_ASSERT_TRUE(word_byte('_'));
    TEST_ASSERT_TRUE(word_byte('$'));
    TEST_ASSERT_TRUE(word_byte((char)0x80));
    TEST_ASSERT_FALSE(word_byte('-'));
}
