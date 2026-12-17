// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_symbols_complete.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/symbols_complete.c
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/code/symbols_tree.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the tree's branch of a file, its copy and its declarations, and the leaves of the line under edit with
// their text. They also take the text of the names passed on, which a case begins with no cell

// the branch of the file, CLI_BRANCHES_MAX for none, the branch read, and whether the pool refuses its copy's cell
static unsigned int s_file;
static CliTreeBranch s_branch;
static int s_copy_refused;
// the declarations of the branch's copy, as places in its texts
static CliDeclaration s_declared[8];
// the leaves of the line under edit, their count, and whether their read fails
static CliLeaf s_leaves[8];
static unsigned int s_leaf_count;
static int s_leaves_refused;
// whether the text of the names passed on begins with no cell
static int s_text_refused;
// the max of the text of the names passed on where the case sets one, 0 for the source's
static unsigned long long s_text_max;

static unsigned int branch_get_given(const CliSymbolsTreePathCfg *args)
{
    (void)args;
    return s_file;
}

static const CliSymbolsTreePathNs s_test_path = {.branch_get = branch_get_given, .branch_exists = cli_branch_exists};

static void branch_read_given(const CliSymbolsTreeAtCfg *args)
{
    *args->branch_out = s_branch;
}

static const CliSymbolsTreeAtNs s_test_at = {.branch_read = branch_read_given, .branch_write = cli_branch_write};

static char *copy_alloc_given(void)
{
    return s_copy_refused ? NULL : g_platform_guard->temporary_buf_alloc(4096u, g_cli_code_owner);
}

static const CliDeclaration *declarations_given(const CliSymbolsTreeBranchScratchCfg *args)
{
    (void)args;
    return s_declared;
}

static const CliSymbolsTreeBranchScratchNs s_test_scratch = {.branch_copy_path = cli_branch_copy_path,
                                                             .branch_copy_declarations = declarations_given};

static int leaves_given(const CliSymbolsPathCtx *args)
{
    if (s_leaves_refused)
    {
        return 0;
    }
    args->read->text = args->text;
    args->read->leaf = g_platform_guard->temporary_buf_alloc(sizeof(s_leaves), g_cli_leaves_owner);
    memor.cpy(&(MemoriaCfg){.dst = args->read->leaf, .src = s_leaves, .bytes = sizeof(s_leaves)});
    args->read->count = s_leaf_count;
    return 1;
}

static const CliSymbolsPathNsTable s_test_leaves = {.leaves_save = leaves_given,
                                                    .leaves_declare = cli_symbols_leaves_declare,
                                                    .leaves_temporary = cli_symbols_leaves_temporary};

static const char *leaf_text_given(const CliSymbolsReadLeafCtx *args)
{
    const CliLeaf *const leaf = &args->read_read->leaf[args->leaf];
    *args->length_pointer = leaf->to - leaf->from;
    return args->read_read->text + leaf->from;
}

static const CliSymbolsReadLeafNs s_test_leaf_text = {.leaf_text = leaf_text_given};

static void text_begun_given(PlatformText *text, unsigned long long max, unsigned int place, int tier)
{
    // a place past the table's gives no cell, as a pool with none to give
    platform_text_begun(text, (s_text_max != 0ULL) ? s_text_max : max,
                        s_text_refused ? (unsigned int)platform_place_count : place, tier);
}

// the source compiled here, with the test's tree, leaves and text
#define cli_symbols_tree_path s_test_path
#define cli_symbols_tree_at s_test_at
#define cli_branch_copy_alloc copy_alloc_given
#define cli_symbols_tree_branch_scratch s_test_scratch
#define cli_symbols_path_internal s_test_leaves
#define cli_symbols_read_leaf_internal s_test_leaf_text
#define platform_text_begun text_begun_given
#include "ui/cli/src/code/symbols_complete.c"
#undef cli_symbols_tree_path
#undef cli_symbols_tree_at
#undef cli_branch_copy_alloc
#undef cli_symbols_tree_branch_scratch
#undef cli_symbols_path_internal
#undef cli_symbols_read_leaf_internal
#undef platform_text_begun

// the branch's texts in a movable cell, as the tree keeps them: each name and type with a zero after
static const char s_texts[] = "alpha\0function\0alp\0macro\0al\0type\0beta\0variable";
static const CarcerMovableEntry *s_cell;
// the names offered, each its name and type, one after another, and how many
static char s_offered[1024];
static unsigned int s_offers;

static void offered(const CliDeclaredCfg *args)
{
    VerbaLinea line = {s_offered, sizeof(s_offered), CLI_UNITY_LENGTH(s_offered)};
    mmgr_line_put_n(&line, args->name, args->length);
    mmgr_line_ch(&line, ':');
    mmgr_line_put(&line, args->type);
    mmgr_line_ch(&line, ' ');
    (void)mmgr_line_finish(&line);
    s_offers += 1u;
}

// a leaf of the line from `from` to `to`, what it is
static void leaf_put(unsigned long long from, unsigned long long to, unsigned long long is)
{
    s_leaves[s_leaf_count] = (CliLeaf){from, to, is, 0u, 0u, 0u, 0u};
    s_leaf_count += 1u;
}

void setUp(void)
{
    cli_unity_begun();
    if (s_cell == NULL)
    {
        s_cell = g_platform_guard->movable_buf_alloc(sizeof(s_texts), g_cli_code_owner);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_cell, .src = s_texts, .bytes = sizeof(s_texts)});
    }
    s_file = 7u;
    s_branch = (CliTreeBranch){0};
    s_branch.cell = s_cell;
    s_branch.bytes = sizeof(s_texts);
    s_branch.used = 1;
    s_branch.count = 5u;
    // alpha, a function; alp, a macro; al, a type; beta, a variable; and alpha again
    s_declared[0] = (CliDeclaration){0u, 5u, 6u, 1u};
    s_declared[1] = (CliDeclaration){15u, 3u, 19u, 2u};
    s_declared[2] = (CliDeclaration){25u, 2u, 28u, 3u};
    s_declared[3] = (CliDeclaration){33u, 4u, 38u, 4u};
    s_declared[4] = (CliDeclaration){0u, 5u, 6u, 5u};
    s_copy_refused = 0;
    s_leaf_count = 0u;
    s_leaves_refused = 0;
    s_text_refused = 0;
    s_text_max = 0ULL;
    s_offered[0] = '\0';
    s_offers = 0u;
}

void tearDown(void)
{
}

// ---- the names that complete the word typed ----

// The text of the cases: a first line, then the line under edit. On it, the word alp typed, a sign and a local alpaca.
// Then a parameter alpine, a plain name alpx, the name alpha again, and a comment that holds a name
static const char s_text[] = "first line\n  alp + alpaca alpine alpx alpha // alpo";

// the leaves of the line under edit
static void line_leaves(void)
{
    leaf_put(2u, 5u, CLI_LEAF_NAME);
    leaf_put(6u, 7u, 0ULL);
    leaf_put(8u, 14u, CLI_LEAF_NAME | CLI_LEAF_LOCAL);
    leaf_put(15u, 21u, CLI_LEAF_NAME | CLI_LEAF_PARAMETER);
    leaf_put(22u, 26u, CLI_LEAF_NAME);
    leaf_put(27u, 32u, CLI_LEAF_NAME);
    leaf_put(33u, 40u, CLI_LEAF_NAME | CLI_LEAF_COMMENT);
}

// the names that complete the word at the column `col` of the line `line` of s_text: whether the call worked
static int completed(unsigned int line, unsigned int col)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return cli_symbols_complete(&(CliSymbolsPathTextSizeCfg){.path = "a.c",
                                                             .text = s_text,
                                                             .size = sizeof(s_text) - 1u,
                                                             .each_declared = offered,
                                                             .line = line,
                                                             .col = col,
                                                             .err_msg = &err_msg});
}

void test_the_names_that_begin_with_the_word_typed_come_from_the_branch_then_the_line_each_once(void)
{
    line_leaves();
    TEST_ASSERT_TRUE(completed(1u, 5u));
    TEST_ASSERT_EQUAL_STRING("alpha:function alp:macro alpaca:local alpine:parameter alpx: ", s_offered);
}

void test_a_place_on_no_name_offers_every_name_and_a_line_past_the_text_none_of_its_own(void)
{
    // the place on the sign: no word typed, and every name goes once
    line_leaves();
    TEST_ASSERT_TRUE(completed(1u, 7u));
    TEST_ASSERT_EQUAL_STRING("alpha:function alp:macro al:type beta:variable alpaca:local alpine:parameter alpx: ",
                             s_offered);
    // a line past the text's end has no leaves, and the branch alone offers
    s_offered[0] = '\0';
    s_offers = 0u;
    s_leaf_count = 0u;
    TEST_ASSERT_TRUE(completed(9u, 0u));
    TEST_ASSERT_EQUAL_UINT(4u, s_offers);
}

void test_a_file_with_no_branch_or_no_copy_or_no_leaves_offers_what_it_has(void)
{
    line_leaves();
    // no branch, a branch not in use, and a copy the pool refuses: the line alone offers
    s_file = CLI_BRANCHES_MAX;
    TEST_ASSERT_TRUE(completed(1u, 5u));
    TEST_ASSERT_EQUAL_STRING("alpaca:local alpine:parameter alpx: alpha: ", s_offered);
    s_file = 7u;
    s_branch.used = 0;
    s_offered[0] = '\0';
    TEST_ASSERT_TRUE(completed(1u, 5u));
    s_branch.used = 1;
    s_copy_refused = 1;
    s_offered[0] = '\0';
    TEST_ASSERT_TRUE(completed(1u, 5u));
    TEST_ASSERT_EQUAL_STRING("alpaca:local alpine:parameter alpx: alpha: ", s_offered);
    // no leaves: no word typed, and the branch alone offers
    s_copy_refused = 0;
    s_leaves_refused = 1;
    s_offered[0] = '\0';
    TEST_ASSERT_TRUE(completed(1u, 5u));
    TEST_ASSERT_EQUAL_STRING("alpha:function alp:macro al:type beta:variable ", s_offered);
}

void test_no_cell_for_the_names_passed_on_offers_none_and_says_why(void)
{
    line_leaves();
    s_text_refused = 1;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_FALSE(cli_symbols_complete(&(CliSymbolsPathTextSizeCfg){.path = "a.c",
                                                                        .text = s_text,
                                                                        .size = sizeof(s_text) - 1u,
                                                                        .each_declared = offered,
                                                                        .line = 1u,
                                                                        .col = 5u,
                                                                        .err_msg = &err_msg}));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(cli_message("symbols-complete.not-enough-memory-completions"), why);
    TEST_ASSERT_EQUAL_UINT(0u, s_offers);
}

void test_names_past_the_room_of_those_passed_on_go_again_and_a_place_in_a_comment_types_no_word(void)
{
    // a room of a few bytes for the names passed on: past it, a name already passed on goes again
    line_leaves();
    s_text_max = 8ULL;
    TEST_ASSERT_TRUE(completed(1u, 5u));
    TEST_ASSERT_EQUAL_STRING("alpha:function alp:macro alpha:function alpaca:local alpine:parameter alpx: alpha: ",
                             s_offered);
    // a place in a comment that holds a name types no word, and every name goes
    s_text_max = 0ULL;
    s_offered[0] = '\0';
    s_offers = 0u;
    TEST_ASSERT_TRUE(completed(1u, 36u));
    TEST_ASSERT_EQUAL_UINT(7u, s_offers);
    // a place at the first byte of a leaf is in no word
    s_offers = 0u;
    TEST_ASSERT_TRUE(completed(1u, 6u));
    TEST_ASSERT_EQUAL_UINT(7u, s_offers);
}
