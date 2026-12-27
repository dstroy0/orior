// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_search_pane.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_search_pane.c
//
// The source compiles here, under a stand-in of the pool's guard that refuses the temporary or movable cell a case
// names. Each case begins with the pane as new. The sets come from state saved in the case's own home, and a search
// runs on a tree of the case
#include "includes/base/pool/pool.h"
#include "includes/program/machine/state.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "includes/text/typed.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the temporary and the movable cell at the counts that the pool refuses, none where 0
static unsigned int s_temporary_refused;
static unsigned int s_temporary_taken;
static unsigned int s_movable_refused;
static unsigned int s_movable_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_temporary_taken += 1u;
    return (s_temporary_taken == s_temporary_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    s_movable_taken += 1u;
    return (s_movable_taken == s_movable_refused) ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

#define g_platform_guard s_test_guard
#include "ui/cli/src/editor/files_search_pane.c"
#undef g_platform_guard

// the case's home, its tree, and the times the pane woke
static char s_home[PATH_MAX_LEN];
static char s_tree[PATH_MAX_LEN];
static unsigned int s_woken_count;

static void woken_counted(void)
{
    s_woken_count += 1u;
}

// the pane begun on the state saved in the home: the sets `sets` and the set chosen `chosen`, each EMBED_NULL for none
static void begun(const char *sets, const char *chosen)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(
        state_value_save(&(StateValueCfg){.folder = s_home, .key = "search.sets", .value = sets, .err_msg = &err_msg}));
    TEST_ASSERT_TRUE(state_value_save(
        &(StateValueCfg){.folder = s_home, .key = "search.set", .value = chosen, .err_msg = &err_msg}));
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    cli_search_pane_begin(&(CliSearchPaneCfg){.woken = woken_counted, .entries = &entries});
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

// the set chosen, its name into s_set_name, and how many there are
static char s_set_name[CLI_SEARCH_NAME_MAX + 1u];

static unsigned int set_named(void)
{
    unsigned long long length = 0ULL;
    unsigned int count = 0u;
    const char *const name = cli_search_pane_set(&(CliSearchPaneCfg){.length_out = &length, .count_out = &count});
    memor.cpy(&(MemoriaCfg){.dst = s_set_name, .src = name, .bytes = length});
    s_set_name[length] = '\0';
    return count;
}

// `query` typed in place of the one there, and the search run past its rest on the case's tree
static void searched(const char *query)
{
    while (s_search.query.length > 0ULL)
    {
        (void)cli_search_pane_key(&(CliSearchPaneCfg){.name = "Backspace", .now_ms = 0ULL});
    }
    cli_search_pane_type(&(CliSearchPaneCfg){.text = query, .size = CLI_UNITY_LENGTH(query), .now_ms = 0ULL});
    TEST_ASSERT_TRUE(cli_search_pane_step(&(CliSearchPaneCfg){.root = s_tree, .now_ms = CLI_SEARCH_REST_MS}));
}

// the report of the last search, in a static text
static const char *reported(void)
{
    static char s_report[CLI_SEARCH_REPORT + 1u];
    unsigned long long length = 0ULL;
    const char *const report = cli_search_pane_report(&(CliSearchPaneCfg){.length_out = &length});
    memor.cpy(&(MemoriaCfg){.dst = s_report, .src = report, .bytes = length});
    s_report[length] = '\0';
    return s_report;
}

// the row `at`, in a static row: EMBED_NULL where there is none
static const CliSearchRow *row_at(unsigned int at)
{
    static CliSearchRow s_row;
    return cli_search_pane_row(&(CliSearchPaneCfg){.at = at, .row = &s_row}) ? &s_row : EMBED_NULL;
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_guard.movable_buf_alloc = movable_given;
    s_temporary_refused = 0u;
    s_temporary_taken = 0u;
    s_movable_refused = 0u;
    s_movable_taken = 0u;
    s_woken_count = 0u;
    // the pane as new: its search's cell and its sets given back
    (void)g_platform_guard->movable_buf_release(s_search.cell, g_search_pane_owner);
    (void)g_platform_guard->movable_buf_release(s_search.query.cell, g_search_pane_owner);
    memor.set(&(MemoriaCfg){.dst = &s_search, .val = 0, .bytes = EMBED_SIZEOF(s_search)});
    (void)g_platform_guard->movable_buf_release(s_sets, g_search_pane_owner);
    s_sets = EMBED_NULL;
    s_sets_bytes = 0ULL;
    s_woken = EMBED_NULL;
    EMBED_ATOMIC_STORE(&s_stale, 0u);
    cli_unity_folder("search_pane_home", s_home);
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("ORIOR_HOME", s_home));
    cli_unity_folder("search_pane_tree", s_tree);
    cli_unity_file(s_tree, "a.c", "int foo;\nint food;\n");
    char doc[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "doc", .joined = doc);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = doc));
    cli_unity_file(doc, "b.md", "foo\n");
    cli_unity_file(s_tree, "u.txt", "caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80 x\n");
    // a line of white alone, which its hit keeps none of, and a line whose match is past the text its hit keeps
    cli_unity_file(s_tree, "w.txt", "\xc2\xa0\n");
    static char s_long[400];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = 300u});
    memor.cpy(&(MemoriaCfg){.dst = s_long + 300, .src = "zq\n", .bytes = 4u});
    cli_unity_file(s_tree, "long.txt", s_long);
    // a file of more lines than a search keeps
    static char s_many[((CLI_HITS_MAX + 8u) * 2u) + 1u];
    for (unsigned int at = 0u; at < CLI_HITS_MAX + 8u; at += 1u)
    {
        s_many[at * 2u] = 'm';
        s_many[(at * 2u) + 1u] = '\n';
    }
    cli_unity_file(s_tree, "many.txt", s_many);
}

void tearDown(void)
{
    cli_search_located_free();
}

// ---- the sets ----

static const char s_sets_text[] = "  \nsrc:\n*.c\n\n:\n*.c\n  docs :\n*.md\n"
                                  "a-name-past-the-room-of-a-name-of-a-set-which-is-sixty-four-bytes-and-more:\n*\n";

void test_with_no_sets_the_search_covers_the_whole_tree(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(0u, set_named());
    TEST_ASSERT_EQUAL_STRING(command_line_message("search-pane.whole-project"), s_set_name);
}

void test_the_set_saved_is_chosen_by_its_name_and_the_choice_moves_on_through_each(void)
{
    begun(s_sets_text, "docs");
    TEST_ASSERT_EQUAL_UINT(3u, set_named());
    TEST_ASSERT_EQUAL_STRING("docs", s_set_name);
    // the next set, with its name cut to the room of one, and then the whole tree again
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 1000ULL});
    (void)set_named();
    TEST_ASSERT_EQUAL_UINT64(CLI_SEARCH_NAME_MAX - 1u, CLI_UNITY_LENGTH(s_set_name));
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 1000ULL});
    (void)set_named();
    TEST_ASSERT_EQUAL_STRING(command_line_message("search-pane.whole-project"), s_set_name);
    // the pane saves the choice, and a begin after finds it again
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 1000ULL});
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = s_home, .owner = g_checks_owner});
    cli_search_pane_begin(&(CliSearchPaneCfg){.woken = EMBED_NULL, .entries = &entries});
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    (void)set_named();
    TEST_ASSERT_EQUAL_STRING("src", s_set_name);
    // a choice with no cell to save it in moves on, and changes nothing else
    s_temporary_taken = 0u;
    s_temporary_refused = 2u;
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 1000ULL});
    (void)set_named();
    TEST_ASSERT_EQUAL_STRING("docs", s_set_name);
}

void test_a_saved_set_that_is_not_listed_or_sets_with_no_cell_cover_the_whole_tree(void)
{
    begun(s_sets_text, "gone");
    TEST_ASSERT_EQUAL_UINT(3u, set_named());
    TEST_ASSERT_EQUAL_STRING(command_line_message("search-pane.whole-project"), s_set_name);
    // the cell of the sets' text refused as the pane begins, and as it reads them
    s_temporary_taken = 0u;
    s_temporary_refused = 1u;
    begun(s_sets_text, "docs");
    TEST_ASSERT_EQUAL_UINT(0u, set_named());
    s_movable_taken = 0u;
    s_movable_refused = 1u;
    begun(s_sets_text, "docs");
    TEST_ASSERT_EQUAL_UINT(0u, set_named());
    s_movable_refused = 0u;
    begun(s_sets_text, "docs");
    s_temporary_taken = 0u;
    s_temporary_refused = 1u;
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 1000ULL});
    TEST_ASSERT_EQUAL_UINT(0u, set_named());
}

// ---- the query and its choices ----

void test_the_query_types_and_each_key_and_choice_starts_the_rest(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, cli_search_pane_deadline_ms(&(CliSearchPaneCfg){.now_ms = 0ULL}));
    cli_search_pane_type(&(CliSearchPaneCfg){.text = "fo", .size = 2ULL, .now_ms = 500ULL});
    TEST_ASSERT_EQUAL_UINT64(500ULL + CLI_SEARCH_REST_MS, cli_search_pane_deadline_ms(&(CliSearchPaneCfg){0}));
    // a search waits out its rest
    TEST_ASSERT_FALSE(cli_search_pane_step(&(CliSearchPaneCfg){.root = s_tree, .now_ms = 600ULL}));
    // nothing typed changes nothing
    cli_search_pane_type(&(CliSearchPaneCfg){.text = "", .size = 0ULL, .now_ms = 700ULL});
    TEST_ASSERT_EQUAL_UINT64(500ULL + CLI_SEARCH_REST_MS, cli_search_pane_deadline_ms(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_TRUE(cli_search_pane_key(&(CliSearchPaneCfg){.name = "Backspace", .now_ms = 800ULL}));
    char query[CLI_SEARCH_QUERY_MAX];
    TEST_ASSERT_EQUAL_UINT64(1ULL, cli_search_pane_query(&(CliSearchPaneCfg){.text_out = query}));
    TEST_ASSERT_EQUAL_CHAR('f', query[0]);
    TEST_ASSERT_TRUE(cli_search_pane_key(&(CliSearchPaneCfg){.name = "Enter", .now_ms = 900ULL}));
    TEST_ASSERT_EQUAL_UINT64(900ULL, cli_search_pane_deadline_ms(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_FALSE(cli_search_pane_key(&(CliSearchPaneCfg){.name = "Tab", .now_ms = 900ULL}));
    // each choice turns on, and the code's pattern and the regular expression take each other's place
    static const unsigned int s_choices[4] = {CLI_SEARCH_CASE, CLI_SEARCH_WORD, CLI_SEARCH_REGEX, CLI_SEARCH_SHAPE};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        cli_search_pane_option(&(CliSearchPaneCfg){.which = s_choices[at], .now_ms = 1000ULL});
        TEST_ASSERT_TRUE(cli_search_pane_on(&(CliSearchPaneCfg){.which = s_choices[at]}));
    }
    TEST_ASSERT_FALSE(cli_search_pane_on(&(CliSearchPaneCfg){.which = CLI_SEARCH_REGEX}));
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_REGEX, .now_ms = 1000ULL});
    TEST_ASSERT_FALSE(cli_search_pane_on(&(CliSearchPaneCfg){.which = CLI_SEARCH_SHAPE}));
    // a choice the pane does not know does nothing, and is never on
    cli_search_pane_option(&(CliSearchPaneCfg){.which = 99u, .now_ms = 2000ULL});
    TEST_ASSERT_EQUAL_UINT64(1000ULL - CLI_SEARCH_REST_MS + CLI_SEARCH_REST_MS,
                             cli_search_pane_deadline_ms(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_FALSE(cli_search_pane_on(&(CliSearchPaneCfg){.which = 99u}));
}

// ---- the search ----

void test_a_search_finds_lines_in_files_and_lays_out_a_row_for_each(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("foo");
    // two files, a.c with two lines and doc/b.md with one, in the order the search found them
    TEST_ASSERT_EQUAL_UINT(5u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    CLI_TEST_ASSERT_CONTAINS("3", reported());
    const CliSearchRow *const file = row_at(0u);
    TEST_ASSERT_NOT_NULL(file);
    TEST_ASSERT_EQUAL_UINT(CLI_SEARCH_ROW_FILE, file->type);
    TEST_ASSERT_TRUE(file->open);
    TEST_ASSERT_EQUAL_UINT(2u, file->count);
    CLI_TEST_ASSERT_TEXT("a.c", file->name, file->name_length);
    TEST_ASSERT_EQUAL_UINT64(0ULL, file->folder_length);
    const CliSearchRow *const hit = row_at(1u);
    TEST_ASSERT_EQUAL_UINT(CLI_SEARCH_ROW_HIT, hit->type);
    TEST_ASSERT_EQUAL_UINT64(1ULL, hit->line);
    TEST_ASSERT_EQUAL_UINT64(3ULL, hit->match_length);
    CLI_TEST_ASSERT_TEXT("foo", hit->text + hit->match_at, hit->match_length);
    const CliSearchRow *const doc = row_at(3u);
    TEST_ASSERT_EQUAL_UINT(CLI_SEARCH_ROW_FILE, doc->type);
    TEST_ASSERT_EQUAL_UINT64(3ULL, doc->folder_length);
    TEST_ASSERT_NULL(row_at(5u));
    // a file's lines close and open by its row, and a line's row or one past the rows changes nothing
    cli_search_pane_toggle(&(CliSearchPaneCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(3u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_FALSE(row_at(0u)->open);
    TEST_ASSERT_EQUAL_UINT(CLI_SEARCH_ROW_FILE, row_at(1u)->type);
    cli_search_pane_toggle(&(CliSearchPaneCfg){.at = 2u});
    cli_search_pane_toggle(&(CliSearchPaneCfg){.at = 9u});
    TEST_ASSERT_EQUAL_UINT(3u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    cli_search_pane_toggle(&(CliSearchPaneCfg){.at = 0u});
    TEST_ASSERT_EQUAL_UINT(5u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    // a search in a set that covers C alone
    begun(s_sets_text, "src");
    searched("foo");
    TEST_ASSERT_EQUAL_UINT(3u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
}

void test_a_search_reports_one_result_none_or_more_than_it_shows(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("caf");
    TEST_ASSERT_EQUAL_UINT(2u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    const char *const one = reported();
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', one[0]);
    searched("nothing-here");
    TEST_ASSERT_EQUAL_STRING(command_line_message("files-search-pane.no-results-found"), reported());
    // a file of more lines than the search keeps
    searched("m");
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', reported()[0]);
}

void test_a_regular_expression_matches_its_own_bytes_in_each_line(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    // git searches for a regular expression, in a repository of the tree's own
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_REGEX, .now_ms = 0ULL});
    searched("fo+d?");
    const CliSearchRow *const food = row_at(2u);
    TEST_ASSERT_NOT_NULL(food);
    CLI_TEST_ASSERT_TEXT("food", food->text + food->match_at, food->match_length);
    // characters of two, three and four bytes each count their bytes
    searched("\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80");
    const CliSearchRow *const wide = row_at(1u);
    TEST_ASSERT_NOT_NULL(wide);
    TEST_ASSERT_EQUAL_UINT64(11ULL, wide->match_length);
    // a match of no bytes still shows one, and an expression that does not read says why
    searched("x*");
    TEST_ASSERT_EQUAL_UINT64(1ULL, row_at(1u)->match_length);
    searched("(");
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', reported()[0]);
}

void test_a_code_pattern_matches_to_its_lines_end(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SHAPE, .now_ms = 0ULL});
    searched("int $x$;");
    const CliSearchRow *const line = row_at(1u);
    TEST_ASSERT_NOT_NULL(line);
    TEST_ASSERT_EQUAL_UINT64(line->text_length - line->match_at, line->match_length);
}

void test_a_query_of_blanks_no_tree_or_no_cell_searches_nothing(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("  ");
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    cli_search_pane_type(&(CliSearchPaneCfg){.text = "foo", .size = 3ULL, .now_ms = 0ULL});
    TEST_ASSERT_TRUE(cli_search_pane_step(&(CliSearchPaneCfg){.root = EMBED_NULL, .now_ms = CLI_SEARCH_REST_MS}));
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    // the run's scratch refused, and then the cell of its results
    s_temporary_taken = 0u;
    s_temporary_refused = 1u;
    searched("foo");
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    s_temporary_refused = 0u;
    s_movable_taken = 0u;
    s_movable_refused = 1u;
    searched("foo");
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
}

void test_a_stale_search_runs_again_at_the_next_step_and_wakes_the_pane(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    // a mark before any search wakes the pane and runs nothing
    cli_search_pane_stale(&(CliSearchPaneCfg){0});
    TEST_ASSERT_EQUAL_UINT(1u, s_woken_count);
    TEST_ASSERT_FALSE(cli_search_pane_step(&(CliSearchPaneCfg){.root = s_tree, .now_ms = 0ULL}));
    searched("foo");
    cli_unity_file(s_tree, "a.c", "int foo;\nint food;\nfoo\n");
    cli_search_pane_stale(&(CliSearchPaneCfg){0});
    TEST_ASSERT_TRUE(cli_search_pane_step(&(CliSearchPaneCfg){.root = s_tree, .now_ms = 0ULL}));
    TEST_ASSERT_EQUAL_UINT(6u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    // with no wake, the call sets the mark alone
    s_woken = EMBED_NULL;
    cli_search_pane_stale(&(CliSearchPaneCfg){0});
    TEST_ASSERT_EQUAL_UINT(2u, s_woken_count);
}

// ---- the edges ----

void test_a_match_in_a_line_of_white_or_past_the_text_kept_shows_one_byte(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("\xc2\xa0");
    const CliSearchRow *const white = row_at(1u);
    TEST_ASSERT_NOT_NULL(white);
    TEST_ASSERT_EQUAL_UINT64(0ULL, white->text_length);
    TEST_ASSERT_EQUAL_UINT64(1ULL, white->match_length);
    searched("zq");
    const CliSearchRow *const past = row_at(1u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, past->match_at);
    // the same, read by a regular expression
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_REGEX, .now_ms = 0ULL});
    searched("\xc2\xa0");
    TEST_ASSERT_EQUAL_UINT64(1ULL, row_at(1u)->match_length);
    searched("zq");
    TEST_ASSERT_EQUAL_UINT64(1ULL, row_at(1u)->match_length);
}

void test_a_regular_expression_git_refuses_reports_why_up_to_the_room_of_a_report(void)
{
    const char *const init[2] = {"init", "-q"};
    cli_unity_git(s_tree, init, 2u);
    begun(EMBED_NULL, EMBED_NULL);
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_REGEX, .now_ms = 0ULL});
    // the regular expressions of each system refuse a bracket with no end. The words after the expression are the
    // system's
    searched("[a");
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    CLI_TEST_ASSERT_CONTAINS("'[a'", reported());
    // why past the room of a report leaves it empty
    static char s_long[CLI_SEARCH_REPORT + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[0] = '[';
    searched(s_long);
    TEST_ASSERT_EQUAL_STRING("", reported());
}

void test_a_later_files_lines_close_by_its_own_row(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("foo");
    cli_search_pane_toggle(&(CliSearchPaneCfg){.at = 3u});
    TEST_ASSERT_EQUAL_UINT(4u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
    TEST_ASSERT_FALSE(row_at(3u)->open);
}

void test_an_empty_set_or_a_saved_set_of_no_name_searches_the_whole_tree(void)
{
    // the pane's set before it begins
    TEST_ASSERT_EQUAL_UINT(0u, set_named());
    TEST_ASSERT_EQUAL_STRING(command_line_message("search-pane.whole-project"), s_set_name);
    begun("empty:\nnext:\n*.md\n", "");
    TEST_ASSERT_EQUAL_UINT(2u, set_named());
    TEST_ASSERT_EQUAL_STRING(command_line_message("search-pane.whole-project"), s_set_name);
    begun("empty:\nnext:\n*.md\n", "empty");
    searched("foo");
    TEST_ASSERT_EQUAL_UINT(5u, cli_search_pane_rows(&(CliSearchPaneCfg){0}));
}

void test_a_choice_of_set_with_no_home_is_not_saved(void)
{
    begun(s_sets_text, EMBED_NULL);
    // every variable that names a home taken away for the call, and given back
    static char s_kept[8][PATH_MAX_LEN];
    int had[8] = {0};
    const unsigned int count = (system_facts()->config_folder_count < 8u) ? system_facts()->config_folder_count : 8u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const variable = system_facts()->config_folders[at].variable;
        had[at] = (variable != EMBED_NULL) && (platform_environment(variable, s_kept[at], PATH_MAX_LEN) != 0ULL);
        if (variable != EMBED_NULL)
        {
            (void)platform_environment_set(variable, "");
        }
    }
    (void)platform_environment_set("ORIOR_HOME", "");
    cli_search_pane_option(&(CliSearchPaneCfg){.which = CLI_SEARCH_SET, .now_ms = 0ULL});
    (void)platform_environment_set("ORIOR_HOME", s_home);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const variable = system_facts()->config_folders[at].variable;
        if (variable != EMBED_NULL)
        {
            (void)platform_environment_set(variable, had[at] ? s_kept[at] : "");
        }
    }
    (void)set_named();
    TEST_ASSERT_EQUAL_STRING("src", s_set_name);
}

void test_a_lines_row_read_after_its_lines_went_is_none(void)
{
    begun(EMBED_NULL, EMBED_NULL);
    searched("foo");
    cli_search_located_free();
    TEST_ASSERT_NULL(row_at(1u));
}
