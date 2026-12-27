// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_references.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/cli_references.c
//
// Its cases come from the first suite test_references.
//
// test_references.c: the tree lists the references of a name by file, and the callers of a function, each with its
// line. A file's row closes and opens its references, and a reference's row names its place. The tree finds the
// definition in effect. A rename writes the name in every file's view, and refuses a new name that is no name. A
// place on no name gives nothing, and the preview of a place reads the lines around it
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/develop/editor/view.h"
#include "ui/cli/src/code/references.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    tree_begun();
    cli_references_end();
}

void tearDown(void)
{
    cli_references_end();
}

// every view closed
static void views_closed(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

// the search of `args` begun and its end taken: what it found, or -2 where it did not end
static int searched(const CliReferencesPlaceCfg *args)
{
    CliReferencesPlaceCfg asked = *args;
    asked.root = s_tree;
    cli_references_begin(&asked);
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    int found = -2;
    asked.found_out = &found;
    int ended = cli_references_ended(&asked);
    while (!ended && (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
        ended = cli_references_ended(&asked);
    }
    return found;
}

// the references of `area` at its call in use.c found: what the find answered
static int area_found(void)
{
    return searched(&(CliReferencesPlaceCfg){.path = "src/use.c", .line = 3u, .col = 12u, .err_msg = &s_err_msg});
}

void test_the_references_of_a_name_are_listed_by_file(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, area_found(), s_why);
    // three files and four references: a row a file and a row a reference
    TEST_ASSERT_EQUAL_UINT(7u, cli_references_rows());
    CliReferenceRow row;
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(CLI_REFERENCES_ROW_FILE, row.type);
    TEST_ASSERT_TRUE(row.open);
    TEST_ASSERT_EQUAL_UINT64(4ULL, row.folder_length);
    CLI_TEST_ASSERT_TEXT("src/", row.path, row.folder_length);
    unsigned long long length = 0ULL;
    char copied[ERR_MSG_MAX_LEN];
    const char *const report =
        cli_references_report(&(CliReferencesLengthCfg){.length_out = &length, .text_out = copied});
    CLI_TEST_ASSERT_TEXT("4 references to area in 3 files", report, length);
    TEST_ASSERT_FALSE(cli_references_row(&(CliReferencesAtRowCfg){.at = 7u, .row = &row}));
}

void test_a_reference_row_names_its_place_and_marks_the_name(void)
{
    TEST_ASSERT_EQUAL_INT(1, area_found());
    CliReferenceRow row;
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 1u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(CLI_REFERENCES_ROW_PLACE, row.type);
    TEST_ASSERT_EQUAL_UINT64(4ULL, row.match_length);
    CLI_TEST_ASSERT_TEXT("area", row.text + row.match_at, row.match_length);
    TEST_ASSERT_EQUAL_UINT64(row.to - row.col, row.match_length);
    // a press on a reference's row opens its file at its place
    CliReferenceRow pressed;
    TEST_ASSERT_TRUE(cli_references_press(&(CliReferencesAtRowCfg){.at = 1u, .row = &pressed}));
    TEST_ASSERT_EQUAL_UINT64(row.line, pressed.line);
}

void test_the_callers_of_a_function_are_listed_by_file_with_each_callers_line(void)
{
    // the callers of area asked at its definition's line in area.c: total in use.c calls it
    const int found = searched(
        &(CliReferencesPlaceCfg){.path = "src/area.c", .line = 1u, .col = 4u, .callers = 1, .err_msg = &s_err_msg});
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, found, s_why);
    TEST_ASSERT_EQUAL_UINT(2u, cli_references_rows());
    unsigned long long length = 0ULL;
    char copied[ERR_MSG_MAX_LEN];
    const char *const report =
        cli_references_report(&(CliReferencesLengthCfg){.length_out = &length, .text_out = copied});
    CLI_TEST_ASSERT_TEXT("1 caller in 1 file", report, length);
    CliReferenceRow row;
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 1u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(CLI_REFERENCES_ROW_PLACE, row.type);
    TEST_ASSERT_EQUAL_UINT64(1ULL, row.line);
    CLI_TEST_ASSERT_TEXT("int total(int n)", row.text, row.text_length);
    CLI_TEST_ASSERT_TEXT("total", row.text + row.match_at, row.match_length);
    // the report gives the name that the callers call
    char name[NAME_MAX_LEN];
    (void)cli_references_report(&(CliReferencesLengthCfg){.length_out = &length, .text_out = copied, .name_out = name});
    TEST_ASSERT_EQUAL_STRING("area", name);
}

void test_the_lines_around_a_place_are_read_for_its_preview(void)
{
    views_closed();
    CliReferencesPreview preview;
    TEST_ASSERT_EQUAL_INT(1, cli_references_preview(&(CliReferencesPlaceCfg){
                                 .root = s_tree, .path = "src/use.c", .line = 3u, .preview_out = &preview}));
    // the place is near the top. The preview thus starts at the first line and holds the file's six lines
    TEST_ASSERT_EQUAL_UINT64(0ULL, preview.first);
    TEST_ASSERT_EQUAL_UINT(6u, preview.count);
    CLI_TEST_ASSERT_TEXT("    int w = area(n) + SIDES;", preview.text[3], preview.length[3]);
    CLI_TEST_ASSERT_TEXT("}", preview.text[5], preview.length[5]);
    TEST_ASSERT_EQUAL_INT(0, cli_references_preview(&(CliReferencesPlaceCfg){
                                 .root = s_tree, .path = "src/none.c", .line = 0u, .preview_out = &preview}));
    TEST_ASSERT_EQUAL_UINT(0u, preview.count);
}

void test_a_file_row_pressed_closes_and_opens_its_references(void)
{
    TEST_ASSERT_EQUAL_INT(1, area_found());
    CliReferenceRow first;
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 0u, .row = &first}));
    const unsigned int count = first.count;
    CliReferenceRow row;
    TEST_ASSERT_FALSE(cli_references_press(&(CliReferencesAtRowCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(7u - count, cli_references_rows());
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_FALSE(row.open);
    TEST_ASSERT_TRUE(cli_references_row(&(CliReferencesAtRowCfg){.at = 1u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(CLI_REFERENCES_ROW_FILE, row.type);
    TEST_ASSERT_FALSE(cli_references_press(&(CliReferencesAtRowCfg){.at = 0u, .row = &row}));
    TEST_ASSERT_EQUAL_UINT(7u, cli_references_rows());
}

void test_the_table_stays_until_a_search_ends_and_the_last_search_alone_shows(void)
{
    int found = -2;
    CliReferencesPlaceCfg use = {
        .path = "src/use.c", .line = 3u, .col = 12u, .root = s_tree, .err_msg = &s_err_msg, .found_out = &found};
    TEST_ASSERT_FALSE(cli_references_reading());
    TEST_ASSERT_FALSE(cli_references_ended(&use));
    TEST_ASSERT_EQUAL_INT(1, area_found());
    TEST_ASSERT_EQUAL_UINT(7u, cli_references_rows());
    // the search of the callers takes the place of the search of no name, and the rows stay up to its end
    cli_references_begin(&(CliReferencesPlaceCfg){.path = "src/use.c", .line = 2u, .col = 0u, .root = s_tree});
    TEST_ASSERT_TRUE(cli_references_reading());
    TEST_ASSERT_EQUAL_UINT(7u, cli_references_rows());
    TEST_ASSERT_EQUAL_INT(1, searched(&(CliReferencesPlaceCfg){
                                 .path = "src/area.c", .line = 1u, .col = 4u, .callers = 1, .err_msg = &s_err_msg}));
    TEST_ASSERT_EQUAL_UINT(2u, cli_references_rows());
    TEST_ASSERT_FALSE(cli_references_reading());
    // the search of a tree that the window left changes no row
    cli_references_begin(&use);
    use.root = "elsewhere";
    found = -2;
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (cli_references_reading() && (clock_milliseconds() < until))
    {
        TEST_ASSERT_FALSE(cli_references_ended(&use));
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
    TEST_ASSERT_FALSE(cli_references_reading());
    TEST_ASSERT_EQUAL_INT(-2, found);
    TEST_ASSERT_EQUAL_UINT(2u, cli_references_rows());
}

void test_a_place_on_no_name_gives_no_references(void)
{
    TEST_ASSERT_EQUAL_INT(
        0, searched(&(CliReferencesPlaceCfg){.path = "src/use.c", .line = 2u, .col = 0u, .err_msg = &s_err_msg}));
    TEST_ASSERT_EQUAL_UINT(0u, cli_references_rows());
    unsigned long long length = 0ULL;
    char copied[ERR_MSG_MAX_LEN];
    const char *const report =
        cli_references_report(&(CliReferencesLengthCfg){.length_out = &length, .text_out = copied});
    CLI_TEST_ASSERT_TEXT("No references", report, length);
}

void test_a_rename_writes_the_name_in_every_files_view(void)
{
    views_closed();
    const int opened = view_file_open(s_tree, "src/use.c", 20u, 80u, EMBED_NULL, &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_TRUE_MESSAGE(opened >= 0, s_why);
    unsigned int files = 0u;
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(4,
                                  cli_references_rename(&(CliReferencesPlaceCfg){.path = "src/use.c",
                                                                                 .line = 3u,
                                                                                 .col = 12u,
                                                                                 .name = "extent",
                                                                                 .root = s_tree,
                                                                                 .rows = 20u,
                                                                                 .columns = 80u,
                                                                                 .files_out = &files,
                                                                                 .err_msg = &s_err_msg}),
                                  s_why);
    TEST_ASSERT_EQUAL_UINT(3u, files);
    // the save writes the two files with no view and closes them again; use.c stays the view displayed, changed
    TEST_ASSERT_EQUAL_UINT(1u, editor_view_count());
    TEST_ASSERT_EQUAL_INT(0, editor_view_displayed());
    TEST_ASSERT_EQUAL_UINT(0u, cli_references_rows());
    TEST_ASSERT_TRUE(view_file_open(s_tree, "src/area.c", 20u, 80u, EMBED_NULL, &s_err_msg) >= 0);
    TEST_ASSERT_TRUE(view_file_open(s_tree, "src/shape.h", 20u, 80u, EMBED_NULL, &s_err_msg) >= 0);
    char path[PATH_MAX_LEN];
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char key[NAME_MAX_LEN];
        TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = at, .key_out = key}) &&
                         view_path_at(&(ViewAtCfg){.at = at, .path_out = path}));
        const ViewFrame *const frame = cli_unity_frame(key);
        TEST_ASSERT_NOT_NULL(frame);
        const char *const text = frame->bytes;
        int extent_found = 0;
        for (unsigned int row = 0u; row < frame->count; row += 1u)
        {
            const char *const line = text + frame->row[row].text;
            for (unsigned long long col = 0ULL; col + 6ULL <= frame->row[row].length; col += 1ULL)
            {
                extent_found =
                    extent_found || (memor.cmp(&(MemoriaCfg){.src = line + col, .other = "extent", .bytes = 6u}) == 0);
            }
        }
        TEST_ASSERT_TRUE_MESSAGE(extent_found, path);
    }
    views_closed();
}

void test_a_rename_to_no_name_is_refused(void)
{
    unsigned int files = 0u;
    TEST_ASSERT_EQUAL_INT(0, cli_references_rename(&(CliReferencesPlaceCfg){.path = "src/use.c",
                                                                            .line = 3u,
                                                                            .col = 12u,
                                                                            .name = "9x",
                                                                            .root = s_tree,
                                                                            .rows = 20u,
                                                                            .columns = 80u,
                                                                            .files_out = &files,
                                                                            .err_msg = &s_err_msg}));
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_err_msg) > 0ULL);
}
