// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_panels.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_panels.c
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/develop/servers/servers_internal.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/plugins/plugins.h"
#include "ui/cli/src/code/references.h"
#include "ui/cli/src/remote/remote_symbols.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the view shown and its places, words, path and cursor. They also take a document
// of the case's own lines and runs, and the worker. Last, they take the files' languages, the tree's declarations and
// the pool's next movable cell. Where s_stand is 0, each calls the tree's own, and the first suite's case runs as it
// did

// whether the stand-ins answer
static int s_stand;
// the view shown, -1 for none, and whether the stand-ins find a row's place, a word, a path and a cursor
static int s_displayed;
static int s_place_found;
static unsigned long long s_place_line;
static unsigned long long s_place_col;
static const char *s_word;
static int s_path_found;
static int s_cursor_found;
// the worker: how many jobs it took, and whether it takes the next
static unsigned int s_jobs;
static int s_job_refused;
// the files' language, EMBED_NULL where the case knows none, and the language of a declaration's file, EMBED_NULL where
// its file opens in none
static const char *s_language;
static const char *s_found_language;
// the declarations that the tree finds, each its name, type, path, line and text, and whether the tree still walks
#define STAND_FOUND 8u
static EachFoundCfg s_found[STAND_FOUND];
static unsigned int s_founds;
static int s_walking;
// whether the pool refuses its next movable cell
static int s_movable_refused;

static int displayed_given(void)
{
    return s_stand ? s_displayed : editor_view_displayed();
}

static int key_given(const ViewAtCfg *args)
{
    if (!s_stand)
    {
        return editor_view_key(args);
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->key_out, .src = "view", .cap = NAME_MAX_LEN});
    return 1;
}

static int place_given(const ViewRowCfg *args)
{
    if (!s_stand)
    {
        return view_position_at(args);
    }
    *args->line = s_place_line;
    *args->col = s_place_col;
    return s_place_found;
}

static const ViewRowNs s_test_row = {.position_at = place_given};

static int word_given(const ViewLineCfg *args)
{
    if (!s_stand)
    {
        return view_word_at(args);
    }
    if (s_word == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->word_text, .src = s_word, .cap = args->capacity});
    *args->from = args->col_value;
    *args->to = args->col_value + CLI_UNITY_LENGTH(s_word);
    return 1;
}

static const ViewLineNs s_test_line = {.word_at = word_given};

static int path_given(const ViewPathTypeCfg *args)
{
    if (!s_stand)
    {
        return view_path(args);
    }
    if (!s_path_found)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "src/use.c", .cap = PATH_MAX_LEN});
    return 1;
}

static const ViewPathTypeNs s_test_path = {.path = path_given};

static int cursor_given(const ViewCursorCfg *args)
{
    if (!s_stand)
    {
        return view_cursor(args);
    }
    args->cursor->line = s_place_line;
    args->cursor->col = s_place_col;
    return s_cursor_found;
}

static const ViewCursorNs s_test_cursor = {.cursor = cursor_given};

// The document: its lines, and each line's runs, each a first column and a name. The names are 1 for a parameter, 2
// for a local and 3 for a function's head, and the document has none where s_names is 0
#define STAND_LINES 8u
#define STAND_RUNS 4u
typedef struct
{
    const char *text;
    unsigned int runs;
    unsigned int column[STAND_RUNS];
    unsigned int name[STAND_RUNS];
    // whether each unit of the line is a character of three bytes in UTF-8
    int wide;
} StandLine;
static StandLine s_lines[STAND_LINES];
static unsigned int s_names;
static int s_walked;
static int s_line_read;

static unsigned int names_count_given(const DocumentNamesCfg *args)
{
    return s_stand ? s_names : document_names_count(args);
}

static unsigned int name_place_given(const DocumentNamesCfg *args)
{
    if (!s_stand)
    {
        return document_name_place(args);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = "identifier.parameter", .cap = POOL_BYTES}))
    {
        return 1u;
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = "identifier.local", .cap = POOL_BYTES}) ? 2u : 3u;
}

static const DocumentNamesNs s_test_names = {
    .count = names_count_given, .read = document_name_read, .place = name_place_given};

static int runs_walk_given(const DocumentRunsCfg *args)
{
    return s_stand ? s_walked : document_runs_walk(args);
}

static const DocumentRunsNs s_test_runs = {.runs_walk = runs_walk_given};

static unsigned int line_runs_given(const DocumentLineRunCfg *args)
{
    if (!s_stand)
    {
        return document_line_runs(args);
    }
    return (args->line < STAND_LINES) ? s_lines[args->line].runs : 0u;
}

static int line_run_given(const DocumentLineRunCfg *args)
{
    if (!s_stand)
    {
        return document_line_run(args);
    }
    const StandLine *const line = &s_lines[args->line];
    *args->column = line->column[args->run];
    if (args->name != EMBED_NULL)
    {
        *args->name = line->name[args->run];
    }
    return 1;
}

static const DocumentLineRunNs s_test_line_runs = {.count = line_runs_given, .read = line_run_given};

static unsigned long long line_units_given(const DocumentLineUnitsCfg *args)
{
    if (!s_stand)
    {
        return document_line_units(args);
    }
    const char *const text =
        ((args->line < STAND_LINES) && (s_lines[args->line].text != EMBED_NULL)) ? s_lines[args->line].text : "";
    const unsigned long long length = CLI_UNITY_LENGTH(text);
    *args->count = length;
    for (unsigned long long at = 0ULL; (args->dst != EMBED_NULL) && (at < args->capacity); at += 1ULL)
    {
        args->dst[at] =
            s_lines[args->line].wide ? (unsigned short)0x4E00u : (unsigned short)(unsigned char)text[args->from + at];
    }
    return length;
}

static const DocumentLineUnitsNs s_test_line_units = {.line_units = line_units_given,
                                                      .head_line_units = document_head_line_units};

static int lines_read_given(const DocumentKeyCfg *args)
{
    if (!s_stand)
    {
        return document_lines_read(args);
    }
    if (!s_line_read)
    {
        return 0;
    }
    mmgr_line_put(args->out, s_lines[args->first].text);
    return 1;
}

static const DocumentKeyNs s_test_key = {
    .lines_read = lines_read_given, .lines_each = document_lines_each, .text_each = document_text_each};

// the worker: the job run at once on the caller's thread, where the case lets it take one
static int later_given(const ServersRunCtx *args)
{
    if (!s_stand)
    {
        return servers_later(args);
    }
    s_jobs += 1u;
    if (s_job_refused)
    {
        return 0;
    }
    args->run(&(ServersJobCfg){.job = args->job, .size = args->size});
    return 1;
}

static const ServersRunNs s_test_later = {.later = later_given};

static int language_given(const PluginsLanguagesPathCfg *args)
{
    if (!s_stand)
    {
        return plugins_language_for(args);
    }
    const char *const language =
        cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = "src/use.c", .cap = POOL_BYTES}) ? s_language
                                                                                                  : s_found_language;
    if (language == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = NAME_MAX_LEN});
    return 1;
}

static const PluginsLanguagesPathNs s_test_language = {.language_for = language_given,
                                                       .grammar_of = plugins_grammar_of};

static int declarations_given(const SymbolsQueryMaxCfg *args)
{
    if (!s_stand)
    {
        return code_tree_declarations_each(args);
    }
    for (unsigned int at = 0u; at < s_founds; at += 1u)
    {
        EachFoundCfg found = s_found[at];
        found.context = args->context;
        args->each(&found);
    }
    return s_walking;
}

static const SymbolsQueryMaxNs s_test_declarations = {.tree_declarations_each = declarations_given};

// whether orior runs in the remote mode, where the far imp gives the declarations, and how many it asked for
static int s_remote;
static unsigned int s_remote_asks;

static int remote_given(void)
{
    return s_stand ? s_remote : command_line_remote();
}

static int remote_declarations_given(const SymbolsQueryMaxCfg *args)
{
    if (!s_stand)
    {
        return cli_remote_symbols_declarations(args);
    }
    s_remote_asks += 1u;
    return declarations_given(args);
}

// whether a worker waits for a free entry of the hover's ring, set as it begins the wait
static embed_atomic_u32 s_waiting;

static void wait_given(const WakeCtx *args)
{
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_waiting, 1u);
    system_calls_wake_wait_seen(args);
}

static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// The test's guard: the pool's, which refuses its next movable cell where the case asks
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    if (s_movable_refused)
    {
        s_movable_refused = 0;
        return EMBED_NULL;
    }
    return g_platform_guard->movable_buf_alloc(size, owner);
}

// the source compiled here, with the test's view, document, worker, languages, declarations and guard
#define editor_view_displayed displayed_given
#define editor_view_key key_given
#define view_row s_test_row
#define editor_view_line s_test_line
#define view_path_type s_test_path
#define view_cursor_table s_test_cursor
#define document_names s_test_names
#define document_runs s_test_runs
#define document_line_run_table s_test_line_runs
#define document_line s_test_line_units
#define document_key s_test_key
#define servers_run_internal s_test_later
#define plugins_languages_path s_test_language
#define symbols_query_max s_test_declarations
// whether the first reading of the tree still runs
static int s_unwalked;

static int unwalked_given(void)
{
    return s_stand ? s_unwalked : tree_unwalked();
}

#define tree_unwalked unwalked_given
#define g_platform_guard s_test_guard
#define wake_internal s_test_wake
#define command_line_remote remote_given
#define cli_remote_symbols_declarations remote_declarations_given
#include "ui/cli/src/servers/servers_panels.c"
#undef editor_view_displayed
#undef editor_view_key
#undef view_row
#undef editor_view_line
#undef view_path_type
#undef view_cursor_table
#undef document_names
#undef document_runs
#undef document_line_run_table
#undef document_line
#undef document_key
#undef servers_run_internal
#undef plugins_languages_path
#undef symbols_query_max
#undef tree_unwalked
#undef g_platform_guard
#undef wake_internal
#undef command_line_remote
#undef cli_remote_symbols_declarations

static const char s_shape_text[] = "#ifndef SHAPE_H\n#define SHAPE_H\nint area(int side);\n#define SIDES 4\n#endif\n";

static const char s_area_text[] = "#include \"shape.h\"\nint area(int n)\n{\n    return n * n * SIDES;\n}\n";

static const char s_use_text[] =
    "#include \"shape.h\"\nint total(int n)\n{\n    int w = area(n) + SIDES;\n    return w + area(1);\n}\n";

static char s_tree[PATH_MAX_LEN];

static char s_why[ERR_MSG_MAX_LEN];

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
    char src[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "src", .joined = src);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = src);
    cli_unity_file(s_tree, "src/shape.h", s_shape_text);
    cli_unity_file(s_tree, "src/area.c", s_area_text);
    cli_unity_file(s_tree, "src/use.c", s_use_text);
    const char *const add[2] = {"add", "-A"};
    cli_unity_git(s_tree, add, 2u);
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = s_tree);
    // the tree's declarations read on the walk's thread, waited for as the window waits for them
    EMBED_CALL(symbols_root.tree_walk, SymbolsRootCfg, .root = s_tree);
    Wake pause = WAKE_INIT;
    const unsigned long long last_ms = clock_milliseconds() + 10000ULL;
    while (tree_unwalked() && (clock_milliseconds() < last_ms))
    {
        (void)EMBED_CALL(wake_internal.wake_wait_for, WakeCtx, .wake = &pause, .milliseconds_u64 = 5ULL);
    }
    TEST_ASSERT_FALSE_MESSAGE(tree_unwalked(), "the tree is walked");
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.movable_buf_alloc = movable_given;
    s_stand = 0;
    s_displayed = -1;
    s_place_found = 0;
    s_place_line = 0ULL;
    s_place_col = 0ULL;
    s_word = EMBED_NULL;
    s_path_found = 0;
    s_cursor_found = 0;
    s_jobs = 0u;
    s_job_refused = 0;
    s_language = EMBED_NULL;
    s_found_language = EMBED_NULL;
    s_founds = 0u;
    s_walking = 0;
    s_unwalked = 0;
    s_movable_refused = 0;
    s_remote = 0;
    s_remote_asks = 0u;
    memor.set(&(MemoriaCfg){.dst = s_lines, .val = 0, .bytes = EMBED_SIZEOF(s_lines)});
    s_names = 0u;
    s_walked = 1;
    s_line_read = 1;
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    tree_begun();
    cli_references_end();
}

void tearDown(void)
{
    cli_references_end();
}

void test_the_definition_is_the_declaration_the_hover_shows_first(void)
{
    char path[PATH_MAX_LEN];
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
    VerbaLinea out = {s_inserted, EMBED_SIZEOF(s_inserted), 0ULL};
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
    if (s_list == EMBED_NULL)
    {
        s_list = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(PanelsCompletion), g_servers_owner);
        TEST_ASSERT_NOT_NULL(s_list);
    }
    memor.set(&(MemoriaCfg){.dst = &s_head, .val = 0, .bytes = EMBED_SIZEOF(s_head)});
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
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_list,
        .offset = EMBED_OFFSETOF(PanelsCompletion, item) + ((unsigned long long)at * EMBED_SIZEOF(item)),
        .dst = &item,
        .bytes = EMBED_SIZEOF(item)});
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
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'L', .bytes = EMBED_SIZEOF(s_long) - 1u});
    TEST_ASSERT_TRUE(panels_item_put(&(PanelsCtx){.list = s_list,
                                                  .head = &s_head,
                                                  .text = s_long,
                                                  .length = EMBED_SIZEOF(s_long) - 1u,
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
    VerbaLinea typed = {s_head.prefix, EMBED_SIZEOF(s_head.prefix), 0ULL};
    mmgr_line_put(&typed, prefix);
    s_head.prefix_length = mmgr_line_finish(&typed);
    VerbaLinea lowered = {s_head.lowered, EMBED_SIZEOF(s_head.lowered), 0ULL};
    mmgr_line_put(&lowered, prefix);
    (void)mmgr_line_finish(&lowered);
    EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .size = s_head.prefix_length, .text_out = s_head.lowered);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_list, .src = &s_head, .bytes = EMBED_SIZEOF(s_head)});
    panels_completion_rank(&(PanelsCtx){.list = s_list});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_list, .dst = &s_head, .bytes = EMBED_SIZEOF(s_head)});
}

// the item ranked `at`
static unsigned int ranked_at(unsigned int at)
{
    unsigned int item = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_list,
        .offset = EMBED_OFFSETOF(PanelsCompletion, ranked) + ((unsigned long long)at * EMBED_SIZEOF(item)),
        .dst = &item,
        .bytes = EMBED_SIZEOF(item)});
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

// ---- the pointer, the hover's ask, its job and its answers, and the declarations it reads ----

// the pointer moved to the row `row` and the cell `column`, on the text where `in_text`, on the hover where `on_hover`
static void pointed(int in_text, unsigned long long row, unsigned long long column, int on_hover)
{
    servers_panels_pointer(
        &(ServersPanelsPointerCfg){.in_text = in_text, .row = row, .column = column, .on_hover = on_hover});
}

// the panels as a case begins: the tree the case's, the pointer off the text and no hover
static void panels_given(void)
{
    s_stand = 1;
    panels_hover_ring_positioned();
    panels_hover_answers_taken(&(PanelsCtx){.at = 0u});
    servers_panels_hide();
    s_cli_servers_panels.root = s_tree;
    s_cli_servers_panels.pointer_in_text = 0;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_waiting, 0u);
}

void test_the_hover_lingers_where_the_pointer_leaves_its_word_and_stays_where_it_comes_back(void)
{
    panels_given();
    // with no view shown, the pointer is off the text and asks nothing
    pointed(1, 1ULL, 2ULL, 0);
    TEST_ASSERT_FALSE(s_cli_servers_panels.pointer_in_text);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_due_ms);
    // on the text, a move sets the hover's time, and a pointer at rest keeps it
    s_displayed = 0;
    pointed(1, 1ULL, 2ULL, 0);
    const unsigned long long due = s_cli_servers_panels.hover_due_ms;
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, due);
    pointed(1, 1ULL, 2ULL, 0);
    TEST_ASSERT_EQUAL_UINT64(due, s_cli_servers_panels.hover_due_ms);
    // a hover on the word of line 3 from 4 to 8: the pointer on it keeps it, and off it starts the linger once
    s_cli_servers_panels.hover_displayed = 1;
    s_cli_servers_panels.hover_line = 3ULL;
    s_cli_servers_panels.hover_from = 4ULL;
    s_cli_servers_panels.hover_to = 8ULL;
    s_place_found = 1;
    s_place_line = 3ULL;
    s_place_col = 5ULL;
    pointed(1, 1ULL, 3ULL, 0);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    s_place_col = 20ULL;
    pointed(1, 1ULL, 4ULL, 0);
    const unsigned long long hide = s_cli_servers_panels.hover_hide_ms;
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, hide);
    pointed(1, 1ULL, 5ULL, 0);
    TEST_ASSERT_EQUAL_UINT64(hide, s_cli_servers_panels.hover_hide_ms);
    // the pointer on the hover's box keeps it
    pointed(1, 1ULL, 5ULL, 1);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    // a unit before the word, another line, a place past the word, and no place are each off it
    s_place_col = 2ULL;
    pointed(1, 1ULL, 6ULL, 0);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    s_cli_servers_panels.hover_hide_ms = 0ULL;
    s_place_col = 5ULL;
    s_place_line = 4ULL;
    pointed(1, 1ULL, 7ULL, 0);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    s_cli_servers_panels.hover_hide_ms = 0ULL;
    s_place_line = 3ULL;
    s_place_col = 9ULL;
    pointed(1, 1ULL, 8ULL, 0);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    s_cli_servers_panels.hover_hide_ms = 0ULL;
    s_place_found = 0;
    pointed(1, 1ULL, 9ULL, 0);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_hide_ms);
    // off the text, the pointer asks nothing and leaves its place
    pointed(0, 7ULL, 7ULL, 0);
    TEST_ASSERT_EQUAL_UINT64(9ULL, s_cli_servers_panels.pointer_column);
}

// a declaration that the tree finds: its name, type, path, line and text
static void found_put(const char *name, const char *path, unsigned int line, const char *text)
{
    s_found[s_founds] = (EachFoundCfg){.name = name,
                                       .name_length = CLI_UNITY_LENGTH(name),
                                       .type = "function",
                                       .path = path,
                                       .text = text,
                                       .text_length = CLI_UNITY_LENGTH(text),
                                       .line = line};
    s_founds += 1u;
}

// the hover asked for at the pointer's cell on the word `word`, and its answers taken
static void hover_asked(const char *word)
{
    s_displayed = 0;
    s_place_found = 1;
    s_word = word;
    s_path_found = 1;
    s_cli_servers_panels.pointer_in_text = 1;
    s_cli_servers_panels.hover_displayed = 0;
    panels_hover_ask(&(PanelsCtx){.at = 0u});
    panels_hover_answers_taken(&(PanelsCtx){.at = 0u});
}

void test_the_hover_asks_a_worker_for_the_words_declarations_and_shows_the_answer(void)
{
    panels_given();
    // no view, no tree, and the pointer on the hover's word ask nothing
    panels_hover_ask(&(PanelsCtx){.at = 0u});
    s_displayed = 0;
    s_cli_servers_panels.root = EMBED_NULL;
    panels_hover_ask(&(PanelsCtx){.at = 0u});
    s_cli_servers_panels.root = s_tree;
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
    // no place, and a place with no word, hide the hover
    s_cli_servers_panels.hover_displayed = 1;
    panels_hover_ask(&(PanelsCtx){.at = 0u});
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
    hover_asked(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
    // a word whose declarations the tree finds shows them, one apart from the next
    s_language = "c";
    s_found_language = "c";
    found_put("area", "src/area.c", 1u, "int area(int n)");
    found_put("area", "src/shape.h", 2u, "int area(int side);");
    hover_asked("area");
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    TEST_ASSERT_TRUE(s_cli_servers_panels.hover_displayed);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_cli_servers_panels.hover_text,
                                                        .cap = EMBED_SIZEOF(s_cli_servers_panels.hover_text),
                                                        .other = "int area(int n)",
                                                        .other_cap = POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_cli_servers_panels.hover_text,
                                                        .cap = EMBED_SIZEOF(s_cli_servers_panels.hover_text),
                                                        .other = CLI_PANELS_HOVER_BETWEEN,
                                                        .other_cap = POOL_BYTES}));
    // the pointer at rest on the word asks no more
    s_place_col = 1ULL;
    s_cli_servers_panels.hover_line = 0ULL;
    s_cli_servers_panels.hover_from = 0ULL;
    s_cli_servers_panels.hover_to = 8ULL;
    panels_hover_ask(&(PanelsCtx){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    // a view with no path asks all the same, and a worker that takes no job sets no time to take it
    s_path_found = 0;
    s_job_refused = 1;
    s_cli_servers_panels.hover_take_ms = 0ULL;
    hover_asked("area");
    TEST_ASSERT_EQUAL_UINT(2u, s_jobs);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_take_ms);
}

void test_the_hover_keeps_to_its_files_language_its_word_and_its_max_of_declarations(void)
{
    panels_given();
    s_language = "c";
    s_found_language = "python";
    // a file in another language, a file in none, another name and a name past a word's room give nothing
    found_put("area", "src/other.py", 1u, "def area(n):");
    s_found_language = EMBED_NULL;
    found_put("area", "src/none.txt", 1u, "area");
    found_put("areas", "src/area.c", 1u, "int areas(int n)");
    static char s_long_name[CLI_PANELS_WORD + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long_name, .val = 'a', .bytes = EMBED_SIZEOF(s_long_name) - 1u});
    found_put(s_long_name, "src/area.c", 1u, "int area(int n)");
    hover_asked("area");
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
    // where the case knows no language of the hovered file, any file's declaration counts, cut to a line's max. The
    // hover shows CLI_PANELS_HOVER_DECLARATIONS of them at most
    s_language = EMBED_NULL;
    s_founds = 0u;
    static char s_long_text[CLI_PANELS_LINE_MAX + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long_text, .val = 't', .bytes = EMBED_SIZEOF(s_long_text) - 1u});
    for (unsigned int at = 0u; at < CLI_PANELS_HOVER_DECLARATIONS + 1u; at += 1u)
    {
        found_put("area", "src/area.c", at, (at == 0u) ? s_long_text : "int area(int n)");
    }
    hover_asked("area");
    TEST_ASSERT_TRUE(s_cli_servers_panels.hover_displayed);
    unsigned int parts = 1u;
    for (const char *at = s_cli_servers_panels.hover_text;
         (at = cellul.find(&(CatenaFinitaCfg){
              .src = at, .cap = CLI_PANELS_HOVER_MAX, .other = CLI_PANELS_HOVER_BETWEEN, .other_cap = POOL_BYTES})) !=
         EMBED_NULL;
         at += 1)
    {
        parts += 1u;
    }
    TEST_ASSERT_EQUAL_UINT(CLI_PANELS_HOVER_DECLARATIONS, parts);
}

void test_a_hover_answer_lands_only_for_the_ask_that_still_runs_and_asks_again_while_the_tree_walks(void)
{
    panels_given();
    // a job of fewer bytes than a hover's job, and an answer whose cell the pool refuses, land nothing
    panels_hover_job(&(ServersJobCfg){.job = "", .size = 1u});
    s_movable_refused = 1;
    hover_asked("area");
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
    // an answer of nothing while the tree still walks asks again after a rest
    s_walking = 1;
    s_cli_servers_panels.hover_due_ms = 0ULL;
    hover_asked("nothing");
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, s_cli_servers_panels.hover_due_ms);
    // the view thread drops an answer to an ask that the pointer left
    s_walking = 0;
    s_founds = 0u;
    found_put("area", "src/area.c", 1u, "int area(int n)");
    s_job_refused = 1;
    hover_asked("area");
    s_job_refused = 0;
    PanelsHoverJob job = {s_cli_servers_panels.hover_ask + 7ULL, "area", "view", "src/use.c", 0ULL, 0ULL, 4ULL};
    panels_hover_job(&(ServersJobCfg){.job = &job, .size = EMBED_SIZEOF(job)});
    panels_hover_answers_taken(&(PanelsCtx){.at = 0u});
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
}

// The fifth answer of a worker, which waits for a free entry of the ring of four; and whether it landed
static embed_atomic_u32 s_fifth_landed;

static void fifth_answered(void *context)
{
    (void)context;
    PanelsHoverJob job = {s_cli_servers_panels.hover_ask, "area", "view", "src/use.c", 0ULL, 0ULL, 4ULL};
    panels_hover_job(&(ServersJobCfg){.job = &job, .size = EMBED_SIZEOF(job)});
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_fifth_landed, 1u);
}

void test_a_worker_waits_for_a_free_entry_of_the_hover_ring_until_the_view_thread_takes_one(void)
{
    panels_given();
    found_put("area", "src/area.c", 1u, "int area(int n)");
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_fifth_landed, 0u);
    PanelsHoverJob job = {s_cli_servers_panels.hover_ask, "area", "view", "src/use.c", 0ULL, 0ULL, 4ULL};
    for (unsigned int at = 0u; at < (1u << PANELS_HOVER_RING_SHIFT); at += 1u)
    {
        panels_hover_job(&(ServersJobCfg){.job = &job, .size = EMBED_SIZEOF(job)});
    }
    static Thread s_fifth;
    s_fifth = (Thread){fifth_answered, EMBED_NULL, PLATFORM_PRIORITY_WORK};
    TEST_ASSERT_TRUE(EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_fifth));
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_ADD_32(&s_waiting, 0u) == 0u) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_waiting, 0u));
    // the view thread takes the four, and the fifth lands after them
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_ADD_32(&s_fifth_landed, 0u) == 0u) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        panels_hover_answers_taken(&(PanelsCtx){.at = 0u});
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_fifth_landed, 0u));
    panels_hover_answers_taken(&(PanelsCtx){.at = 0u});
    TEST_ASSERT_TRUE(s_cli_servers_panels.hover_displayed);
}

void test_the_caret_asks_the_hover_at_its_place_and_a_definition_needs_a_root_and_a_name(void)
{
    panels_given();
    // with no view, or no cursor, the caret asks nothing
    servers_panels_caret_hover();
    s_displayed = 0;
    servers_panels_caret_hover();
    TEST_ASSERT_EQUAL_UINT(0u, s_jobs);
    // with no tree, the caret's ask hides the hover
    s_cursor_found = 1;
    s_cli_servers_panels.root = EMBED_NULL;
    s_cli_servers_panels.hover_displayed = 1;
    servers_panels_caret_hover();
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
    s_cli_servers_panels.root = s_tree;
    s_word = "area";
    servers_panels_caret_hover();
    TEST_ASSERT_EQUAL_UINT(1u, s_jobs);
    // a definition needs a tree and a name
    char path[PATH_MAX_LEN];
    unsigned long long line = 0ULL;
    unsigned long long col = 0ULL;
    TEST_ASSERT_FALSE(cli_references_definition(&(CliReferencesPlaceCfg){.root = EMBED_NULL,
                                                                         .path = "src/use.c",
                                                                         .name = "area",
                                                                         .path_out = path,
                                                                         .line_out = &line,
                                                                         .col_out = &col}));
    TEST_ASSERT_FALSE(cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                         .path = "src/use.c",
                                                                         .name = EMBED_NULL,
                                                                         .path_out = path,
                                                                         .line_out = &line,
                                                                         .col_out = &col}));
    TEST_ASSERT_FALSE(cli_references_definition(&(CliReferencesPlaceCfg){
        .root = s_tree, .path = "src/use.c", .name = "", .path_out = path, .line_out = &line, .col_out = &col}));
    // In the course of the tree's first reading the call comes back at once, and its caller asks again later
    s_walking = 1;
    s_unwalked = 1;
    const unsigned long long begun = clock_milliseconds();
    TEST_ASSERT_EQUAL_INT(-1, cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                                                 .path = "src/use.c",
                                                                                 .name = "area",
                                                                                 .path_out = path,
                                                                                 .line_out = &line,
                                                                                 .col_out = &col}));
    TEST_ASSERT_TRUE(clock_milliseconds() - begun < 2000ULL);
    // a later walk has the names of the first reading, and the call searches them again
    s_unwalked = 0;
    TEST_ASSERT_FALSE(cli_references_definition(&(CliReferencesPlaceCfg){
        .root = s_tree, .path = "src/use.c", .name = "area", .path_out = path, .line_out = &line, .col_out = &col}));
}

// the line `at` of the document: its text and its runs, each a first column and a name
static void line_put(unsigned int at, const char *text, unsigned int runs, const unsigned int *column,
                     const unsigned int *name)
{
    s_lines[at].text = text;
    s_lines[at].runs = runs;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        s_lines[at].column[run] = column[run];
        s_lines[at].name[run] = name[run];
    }
}

// the definition of `name` asked for at the line `line` of src/use.c: whether the call finds one, its line into
// `line_out`
static int defined_at(const char *name, unsigned int line, unsigned long long *line_out)
{
    char path[PATH_MAX_LEN];
    unsigned long long col = 0ULL;
    return cli_references_definition(&(CliReferencesPlaceCfg){.root = s_tree,
                                                              .path = "src/use.c",
                                                              .line = line,
                                                              .name = name,
                                                              .key = "view",
                                                              .path_out = path,
                                                              .line_out = line_out,
                                                              .col_out = &col});
}

void test_a_parameter_or_a_local_is_its_own_declaration_up_to_its_functions_head(void)
{
    panels_given();
    s_names = 3u;
    // line 0 "f(a)": the head f, the parameter a and the bracket. Line 1 "g(c)" is the head of another function above.
    // Line 2 "b = a;": the local b. Line 3 "q": a run past its line and a parameter at the line's end
    static const unsigned int s_head_columns[3] = {0u, 2u, 3u};
    static const unsigned int s_head_names[3] = {3u, 1u, 0u};
    static const unsigned int s_local_columns[2] = {0u, 1u};
    static const unsigned int s_local_names[2] = {2u, 0u};
    static const unsigned int s_edge_columns[2] = {9u, 0u};
    static const unsigned int s_edge_names[2] = {2u, 1u};
    line_put(0u, "g(c)", 3u, s_head_columns, s_head_names);
    line_put(1u, "f(a)", 3u, s_head_columns, s_head_names);
    line_put(2u, "b = a;", 2u, s_local_columns, s_local_names);
    line_put(3u, "q", 2u, s_edge_columns, s_edge_names);
    unsigned long long line = 0ULL;
    TEST_ASSERT_TRUE(defined_at("a", 2u, &line));
    TEST_ASSERT_EQUAL_UINT64(1ULL, line);
    TEST_ASSERT_TRUE(defined_at("b", 3u, &line));
    TEST_ASSERT_EQUAL_UINT64(2ULL, line);
    TEST_ASSERT_TRUE(defined_at("q", 3u, &line));
    TEST_ASSERT_EQUAL_UINT64(3ULL, line);
    // the walk stops at the head: c is the other function's, and the tree has none
    TEST_ASSERT_FALSE(defined_at("c", 2u, &line));
    // the hover shows the declaration's line as code, with its type and place
    hover_asked(EMBED_NULL);
    s_place_line = 2ULL;
    s_place_col = 4ULL;
    hover_asked("a");
    TEST_ASSERT_TRUE(s_cli_servers_panels.hover_displayed);
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_cli_servers_panels.hover_text,
                                                        .cap = EMBED_SIZEOF(s_cli_servers_panels.hover_text),
                                                        .other = "parameter `src/use.c:2`",
                                                        .other_cap = POOL_BYTES}));
    // a line the document cannot read, and runs the document cannot walk, give no declaration of their own
    s_line_read = 0;
    TEST_ASSERT_FALSE(defined_at("b", 3u, &line));
    s_line_read = 1;
    s_walked = 0;
    TEST_ASSERT_FALSE(defined_at("b", 3u, &line));
}

// a long document: a function's head with its parameter on line 0, and the word asked for far below
static char s_long_run[CLI_PANELS_WORD + 16u];

void test_the_walk_reads_its_lines_a_chunk_at_a_time_and_no_further_than_its_max(void)
{
    panels_given();
    s_names = 3u;
    static const unsigned int s_columns[3] = {0u, 2u, 3u};
    static const unsigned int s_names_of[3] = {3u, 1u, 0u};
    line_put(0u, "f(a)", 3u, s_columns, s_names_of);
    // a run longer than a word's room is no word
    memor.set(&(MemoriaCfg){.dst = s_long_run, .val = 'r', .bytes = EMBED_SIZEOF(s_long_run) - 1u});
    static const unsigned int s_long_columns[1] = {0u};
    static const unsigned int s_long_names[1] = {2u};
    line_put(1u, s_long_run, 1u, s_long_columns, s_long_names);
    unsigned long long line = 0ULL;
    TEST_ASSERT_TRUE(defined_at("a", 100u, &line));
    TEST_ASSERT_EQUAL_UINT64(0ULL, line);
    TEST_ASSERT_FALSE(defined_at(s_long_run, 2u, &line));
    // a word past the walk's max of lines finds no parameter that far up
    TEST_ASSERT_FALSE(defined_at("a", 600u, &line));
}

void test_a_run_past_its_line_or_past_a_words_bytes_is_no_word(void)
{
    panels_given();
    s_names = 3u;
    // line 0 "z": a local whose next run starts past the line's end. Line 1: a local of 100 units of three bytes each,
    // which pass a word's bytes in UTF-8
    static const unsigned int s_past_columns[2] = {0u, 5u};
    static const unsigned int s_past_names[2] = {2u, 0u};
    line_put(0u, "z", 2u, s_past_columns, s_past_names);
    static char s_wide_text[101];
    memor.set(&(MemoriaCfg){.dst = s_wide_text, .val = 'w', .bytes = 100u});
    static const unsigned int s_wide_columns[2] = {0u, 100u};
    line_put(1u, s_wide_text, 2u, s_wide_columns, s_past_names);
    s_lines[1].wide = 1;
    unsigned long long line = 0ULL;
    TEST_ASSERT_FALSE(defined_at("z", 0u, &line));
    TEST_ASSERT_FALSE(defined_at("w", 1u, &line));
}

void test_a_declaration_with_a_name_past_a_words_room_shows_nothing_in_the_files_own_language(void)
{
    panels_given();
    s_language = "c";
    s_found_language = "c";
    static char s_long_name[CLI_PANELS_WORD + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long_name, .val = 'a', .bytes = EMBED_SIZEOF(s_long_name) - 1u});
    found_put(s_long_name, "src/area.c", 1u, "int area(int n)");
    // another name in the same language shows nothing either
    found_put("areas", "src/area.c", 1u, "int areas(int n)");
    hover_asked("area");
    TEST_ASSERT_FALSE(s_cli_servers_panels.hover_displayed);
}

void test_in_the_remote_mode_the_far_imp_gives_the_hovers_declarations(void)
{
    panels_given();
    s_remote = 1;
    found_put("area", "src/area.c", 1u, "int area(int n)");
    hover_asked("area");
    TEST_ASSERT_EQUAL_UINT(1u, s_remote_asks);
    TEST_ASSERT_TRUE(s_cli_servers_panels.hover_displayed);
}
