// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_menus.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_menus.c
//
// The menus, their rows and the catalog of jobs are stand-ins of the case. So are the tree that a name finds and a
// job's show. The lines the command puts out land in the case's record, each after `|out:` or `|err:`. The pool's
// temporary cells are a stand-in that refuses the one a case names
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/program/command_line/catalog.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/program/command_line/commands.h"
#include "includes/text/messages/messages.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each line put out and each call that the parts took, after a `|`
static char s_said[1u << 14u];

static void said_n(const char *word, const char *text, unsigned long long size)
{
    VerbaLinea line = {s_said, EMBED_SIZEOF(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

static void said(const char *word, const char *text)
{
    said_n(word, text, CLI_UNITY_LENGTH(text));
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    said("out:", args->text);
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    said("err:", args->text);
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    said_n("out:", args->text, args->size);
}

static void err_line_given(const CommandLineTextSizeCtx *args)
{
    said_n("err:", args->text, args->size);
}

// The menus: 1 builds and names its jobs, 2 tests and splits them by subject, and 3 has no group. Each menu's word is
// its title in lower case
static const char *const s_titles[4] = {"", "Build", "Test", "View"};
static const char *const s_words[4] = {"", "build", "test", "view"};
static const char *const s_groups[4] = {"", "build", "test", EMBED_NULL};
static const char *const s_splits[4] = {"", "", "subject", ""};

static void copied(char *out, const char *text)
{
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = CLI_UNITY_LENGTH(text) + 1ULL});
}

static unsigned int menu_groups_given(const CommandsMenuGroupsCfg *args)
{
    if (s_groups[args->menu] == EMBED_NULL)
    {
        return 0u;
    }
    copied(args->groups[0], s_groups[args->menu]);
    if (args->capacity > 1u)
    {
        copied(args->groups[1], "more");
        return 2u;
    }
    return 1u;
}

static void menu_word_given(const CommandsMenuWordCfg *args)
{
    copied(args->word_out, s_words[args->menu]);
}

static void menu_title_given(const CommandsMenuTitleCfg *args)
{
    copied(args->title, s_titles[args->menu]);
}

static void menu_split_given(const CommandsMenuSplitCfg *args)
{
    copied(args->split, s_splits[args->menu]);
}

// the args of a row past the room of its usage line, filled in by setUp
static char s_long_args[(LABEL_MAX_LEN * 4u) + 64u];

// The rows: the list 1 is each menu's own. 2 is the rows under `more`, and 3 the rows under `loop`, which holds itself.
// 4 holds no row
static const CommandLineItem s_top[6] = {
    {.label = "Run", .command = "run", .args = "<file>", .console = 1},
    {.label = "Open", .command = "open", .args = ""},
    {.label = "Width", .command = "width", .args = "<n>", .setting = 1},
    {.label = "More", .command = "more", .args = "", .list = 2u},
    {.label = "Loop", .command = "loop", .args = "", .list = 3u},
    {.label = "Long", .command = "long", .args = s_long_args, .console = 1},
};
static const CommandLineItem s_more[2] = {{.label = "Deep", .command = "deep", .args = "x", .console = 1},
                                          {.label = "Empty", .command = "empty", .args = "", .list = 4u}};
static const CommandLineItem s_loop[1] = {
    {.label = "Loop", .command = "loop", .args = "<end>", .console = 1, .list = 3u}};

static const CommandLineItem *rows_of(unsigned int list, unsigned int *count)
{
    *count = (list == 1u) ? 6u : (list == 2u) ? 2u : (list == 3u) ? 1u : 0u;
    return (list == 1u) ? s_top : (list == 2u) ? s_more : s_loop;
}

// the cells of rows, one for each depth of the chains, and whether the stand-in refuses the next
static CommandLineItem s_cells[12][6];
static unsigned int s_cells_taken;
static int s_items_refused;

static CommandLineItem *items_alloc_given(const MenusCfg *args)
{
    if ((args->count == 0u) || s_items_refused)
    {
        return EMBED_NULL;
    }
    s_cells_taken += 1u;
    return s_cells[s_cells_taken - 1u];
}

static void items_release_given(const MenusCfg *args)
{
    if (args->items != EMBED_NULL)
    {
        s_cells_taken -= 1u;
    }
}

static unsigned int menu_items_count_given(const MenusCfg *args)
{
    (void)args;
    return 6u;
}

static unsigned int menu_items_given(const CommandsMenuCapacityCfg *args)
{
    unsigned int count = 0u;
    const CommandLineItem *const rows = rows_of(1u, &count);
    memor.cpy(&(MemoriaCfg){.dst = args->items, .src = rows, .bytes = count * EMBED_SIZEOF(CommandLineItem)});
    return count;
}

static unsigned int rows_count_given(const MenusCfg *args)
{
    unsigned int count = 0u;
    (void)rows_of(args->list, &count);
    return count;
}

static unsigned int menu_rows_given(const MenusCfg *args)
{
    unsigned int count = 0u;
    const CommandLineItem *const rows = rows_of(args->list, &count);
    memor.cpy(&(MemoriaCfg){.dst = args->items, .src = rows, .bytes = count * EMBED_SIZEOF(CommandLineItem)});
    return count;
}

// The catalog: a build job, three test jobs over two subjects, a job of another group, and a job of `more`. A job's id
// is its place among the names
static const char *const s_names[6] = {"compile", "unit-a", "unit-b", "unit-c", "lint", "extra"};
static const char *const s_subjects[6] = {"", "alpha", "alpha", "beta", "", ""};
static CatalogJob s_jobs[6];
static Catalog s_catalog;

static Catalog *catalog_given(const CommandLineWordCtx *args)
{
    said("catalog:", args->root);
    return &s_catalog;
}

static void job_subject_given(const CommandLineCatalogJobCtx *args)
{
    copied(args->subject, s_subjects[args->job]);
}

static const char *text_at_given(const CatalogTextCfg *args)
{
    TEST_ASSERT_EQUAL_PTR(&s_catalog, args->catalog_read);
    return s_names[args->text_u32];
}

static unsigned int job_by_name_given(const CommandLineCatalogAmongCtx *args)
{
    for (unsigned int at = 0u; at < args->among_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_names[args->among[at]], .other = args->name, .cap = 64u}))
        {
            return args->among[at];
        }
    }
    mmgr_line_put(args->err_msg, "no job ");
    mmgr_line_put(args->err_msg, args->name);
    return CATALOG_NONE;
}

static void job_show_given(const CommandLineRootCtx *args)
{
    said("show:", s_names[args->job]);
    said("root:", args->root);
}

// the tree that a name finds: whether it finds one, and why not
static int s_tree_found;
static const char *s_tree_why;

static int tree_given(const CommandLineNamedCfg *args)
{
    if (!s_tree_found)
    {
        mmgr_line_put(args->err_msg, s_tree_why);
        return 0;
    }
    copied(args->root, "/tree");
    return 1;
}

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

static const CommandLineNsTable s_test_line = {.out = out_given, .err = err_given};
static const CommandLineTextSizeNs s_test_text = {.out_line = out_line_given, .err_line = err_line_given};
static const CommandsMenuGroupsNs s_test_groups = {.menu_groups = menu_groups_given};
static const CommandsMenuWordNs s_test_word = {.menu_word = menu_word_given};
static const CommandsMenuTitleNs s_test_title = {.menu_title = menu_title_given};
static const CommandsMenuSplitNs s_test_split = {.menu_split = menu_split_given};
static const CommandsMenuCapacityNs s_test_capacity = {.menu_items = menu_items_given};
static const CommandLineWordNs s_test_word_internal = {.catalog = catalog_given, .menu_lines = command_line_menu_lines};
static const CommandLineCatalogJobNs s_test_subject = {.job_subject = job_subject_given};
static const CatalogTextNsTable s_test_catalog_text = {.at = text_at_given};
static const CommandLineCatalogAmongNs s_test_among = {.job_by_name = job_by_name_given};
static const CommandLineRootNs s_test_root = {.job_show = job_show_given};
static const CommandLineNamedNs s_test_named = {.tree = tree_given};

#define command_line_internal s_test_line
#define command_line_text_size_internal s_test_text
#define commands_menu_groups s_test_groups
#define commands_menu_word s_test_word
#define commands_menu_title s_test_title
#define commands_menu_split s_test_split
#define commands_menu_capacity s_test_capacity
#define command_line_word_internal s_test_word_internal
#define command_line_catalog_job_internal s_test_subject
#define catalog_text_table s_test_catalog_text
#define command_line_catalog_among_internal s_test_among
#define command_line_root_internal s_test_root
#define command_line_named s_test_named
#define command_line_items_alloc items_alloc_given
#define items_release items_release_given
#define menu_items_count menu_items_count_given
#define command_line_rows_count rows_count_given
#define command_line_menu_rows menu_rows_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/command_line_menus.c"
#undef command_line_internal
#undef command_line_text_size_internal
#undef commands_menu_groups
#undef commands_menu_word
#undef commands_menu_title
#undef commands_menu_split
#undef commands_menu_capacity
#undef command_line_word_internal
#undef command_line_catalog_job_internal
#undef catalog_text_table
#undef command_line_catalog_among_internal
#undef command_line_root_internal
#undef command_line_named
#undef command_line_items_alloc
#undef items_release
#undef menu_items_count
#undef command_line_rows_count
#undef command_line_menu_rows
#undef g_platform_guard

// ---- the fixture ----

// the lines of menu `menu` in the tree `root`: what the call answers
static int lines_of(unsigned int menu, const char *root)
{
    return command_line_menu_lines(&(CommandLineWordCtx){.root = root, .menu = menu});
}

// the job of menu `menu` that `count` words name: what the call answers
static int job_of(unsigned int menu, const char *const *words, unsigned int count)
{
    return command_line_menu_job(&(CommandLineWordsCountMenuCtx){.words = words, .count = count, .menu = menu});
}

// the message `id` of the test menu, with its title, word and the name `name`
static const char *no_name(const char *name)
{
    static char s_text[1024];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "command-line-menus.no-imp-names-what",
                                           .out = &line,
                                           .names = (const char *const[]){"title", "name", "word"},
                                           .values = (const char *const[]){"Test", name, "test"},
                                           .count = 3u});
    (void)mmgr_line_finish(&line);
    return s_text;
}

void setUp(void)
{
    static const char *const s_groups_of[6] = {"build", "test", "test", "test", "lint", "more"};
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_long_args, .val = 'z', .bytes = EMBED_SIZEOF(s_long_args) - 1u});
    s_long_args[EMBED_SIZEOF(s_long_args) - 1u] = '\0';
    s_said[0] = '\0';
    s_cells_taken = 0u;
    s_items_refused = 0;
    s_tree_found = 1;
    s_tree_why = "no tree named";
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    memor.set(&(MemoriaCfg){.dst = s_jobs, .val = 0, .bytes = EMBED_SIZEOF(s_jobs)});
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_jobs[at].id = at;
        s_jobs[at].group = s_groups_of[at];
    }
    memor.set(&(MemoriaCfg){.dst = &s_catalog, .val = 0, .bytes = EMBED_SIZEOF(s_catalog)});
    s_catalog.job = s_jobs;
    s_catalog.jobs = 6u;
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, s_cells_taken);
}

// ---- command_line_menu_jobs ----

void test_a_menus_jobs_are_those_of_its_groups_in_the_catalogs_order(void)
{
    unsigned int jobs[LINE_JOBS];
    TEST_ASSERT_EQUAL_UINT(4u, command_line_menu_jobs(&(CommandLineCatalogMenuCtx){
                                   .catalog = &s_catalog, .menu = 2u, .list_entries = jobs}));
    TEST_ASSERT_EQUAL_UINT(1u, jobs[0]);
    TEST_ASSERT_EQUAL_UINT(2u, jobs[1]);
    TEST_ASSERT_EQUAL_UINT(3u, jobs[2]);
    TEST_ASSERT_EQUAL_UINT(5u, jobs[3]);
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_jobs(&(CommandLineCatalogMenuCtx){
                                   .catalog = &s_catalog, .menu = 3u, .list_entries = jobs}));
}

void test_a_menus_jobs_whose_cell_the_pool_refuses_are_none(void)
{
    unsigned int jobs[LINE_JOBS];
    s_refused = 1u;
    TEST_ASSERT_EQUAL_UINT(0u, command_line_menu_jobs(&(CommandLineCatalogMenuCtx){
                                   .catalog = &s_catalog, .menu = 2u, .list_entries = jobs}));
}

// ---- command_line_menu_lines and menus_chains ----

void test_a_menus_commands_are_written_as_imp_lines_marked_where_they_act_in_the_window(void)
{
    TEST_ASSERT_EQUAL_INT(0, lines_of(3u, "/tree"));
    char expected[4096];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "|out:imp view run <file>|out:imp view open  *|out:imp view width <n>"
                         "|out:imp view more deep x");
    // the chain of `loop` stops at its depth, and writes the row there whole
    mmgr_line_put(&line, "|out:imp view");
    for (unsigned int at = 0u; at <= CLI_MENU_CHAIN_DEPTH; at += 1u)
    {
        mmgr_line_put(&line, " loop");
    }
    mmgr_line_put(&line, "|out:");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING_LEN(expected, s_said, CLI_UNITY_LENGTH(expected) - 5u);
    // the long row passes its line's room, and goes out empty
    const char *const end = s_said + CLI_UNITY_LENGTH(s_said) - 5u;
    TEST_ASSERT_EQUAL_STRING("|out:", end);
}

void test_a_menu_whose_rows_cannot_be_read_writes_none(void)
{
    s_items_refused = 1;
    TEST_ASSERT_EQUAL_INT(0, lines_of(3u, "/tree"));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_menu_of_jobs_names_its_jobs_after_its_commands(void)
{
    TEST_ASSERT_EQUAL_INT(0, lines_of(1u, "/tree"));
    CLI_TEST_ASSERT_CONTAINS("|out:imp build run <file>|", s_said);
    // the menu's two groups name the build job and the job of `more`
    const char *const tail = "|catalog:/tree|out:compile|out:extra";
    const char *const end = s_said + CLI_UNITY_LENGTH(s_said) - CLI_UNITY_LENGTH(tail);
    TEST_ASSERT_EQUAL_STRING(tail, end);
}

void test_a_menu_that_splits_its_jobs_names_each_subject_once(void)
{
    TEST_ASSERT_EQUAL_INT(0, lines_of(2u, "/tree"));
    const char *const end =
        s_said + CLI_UNITY_LENGTH(s_said) - CLI_UNITY_LENGTH("|catalog:/tree|out:alpha|out:beta|out:");
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|out:alpha|out:beta|out:", end);
}

void test_a_menu_of_jobs_with_no_tree_says_there_is_no_project(void)
{
    TEST_ASSERT_EQUAL_INT(NO_CODE, lines_of(1u, EMBED_NULL));
    const char *const why = command_line_message("command-line.no-orior-project-here");
    CLI_TEST_ASSERT_CONTAINS(why, s_said);
    CLI_TEST_ASSERT_NOT_CONTAINS("catalog:", s_said);
}

void test_the_lines_of_a_menu_whose_cell_the_pool_refuses_are_none(void)
{
    s_refused = 1u;
    TEST_ASSERT_EQUAL_INT(0, lines_of(1u, "/tree"));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

// ---- command_line_menu_job ----

void test_a_job_named_is_shown_in_the_tree_that_the_name_finds(void)
{
    const char *const words[1] = {"compile"};
    TEST_ASSERT_EQUAL_INT(0, job_of(1u, words, 1u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|show:compile|root:/tree", s_said);
}

void test_a_job_that_is_not_there_says_why(void)
{
    const char *const words[1] = {"missing"};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(1u, words, 1u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|err:no job missing", s_said);
}

void test_a_menu_of_jobs_with_no_word_lists_its_lines(void)
{
    TEST_ASSERT_EQUAL_INT(0, job_of(1u, EMBED_NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("|out:imp build run <file>|", s_said);
    TEST_ASSERT_EQUAL_INT(0, job_of(2u, EMBED_NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("|out:alpha|out:beta", s_said);
}

void test_a_subject_named_alone_lists_its_jobs_and_with_a_name_shows_one(void)
{
    const char *const subject[1] = {"alpha"};
    TEST_ASSERT_EQUAL_INT(0, job_of(2u, subject, 1u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|out:unit-a|out:unit-b", s_said);
    s_said[0] = '\0';
    const char *const named[2] = {"beta", "unit-c"};
    TEST_ASSERT_EQUAL_INT(0, job_of(2u, named, 2u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|show:unit-c|root:/tree", s_said);
    s_said[0] = '\0';
    const char *const other[2] = {"beta", "unit-a"};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(2u, other, 2u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|err:no job unit-a", s_said);
}

void test_a_subject_that_the_menu_does_not_have_says_what_it_names(void)
{
    const char *const words[1] = {"gamma"};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(2u, words, 1u));
    char expected[1100];
    VerbaLinea line = {expected, EMBED_SIZEOF(expected), 0ULL};
    mmgr_line_put(&line, "|catalog:/tree|err:");
    mmgr_line_put(&line, no_name("gamma"));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_said);
}

void test_a_name_that_finds_no_tree_says_why_and_a_why_past_its_room_goes_out_empty(void)
{
    s_tree_found = 0;
    const char *const words[1] = {"compile"};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(1u, words, 1u));
    TEST_ASSERT_EQUAL_STRING("|err:no tree named", s_said);
    static char s_long[4200];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'w', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    s_tree_why = s_long;
    s_said[0] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(1u, words, 1u));
    TEST_ASSERT_EQUAL_STRING("|err:", s_said);
}

void test_a_subject_or_job_name_past_the_room_of_its_why_goes_out_empty(void)
{
    static char s_long[4200];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'n', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    const char *const subject[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(2u, subject, 1u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|err:", s_said);
    s_said[0] = '\0';
    const char *const job[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(NO_CODE, job_of(1u, job, 1u));
    TEST_ASSERT_EQUAL_STRING("|catalog:/tree|err:", s_said);
}

void test_a_job_whose_cell_the_pool_refuses_is_none(void)
{
    s_refused = 1u;
    const char *const words[1] = {"compile"};
    TEST_ASSERT_EQUAL_INT(0, job_of(1u, words, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}
