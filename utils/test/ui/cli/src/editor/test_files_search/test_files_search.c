// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_search.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_search.c
//
// Its cases come from the first suite test_files.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/command_line/commands.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_out[1u << 16u];

static char s_found[1u << 20u];

static char s_needles[64u * 12u];

static char s_root[PATH_MAX_LEN];

static char s_error[1024];

// a file of the tree `root` written at `name`, `size` bytes of `bytes`
static void bytes_written(const char *root, const char *name, const void *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = name, .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                        .bytes = bytes, .size = size),
                             name);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    tree_forgotten();
}

// the tree `s_root` written with `files` files named f00.txt, f01.txt and on, each of `lines` lines the needle is in
static void needle_files_written(unsigned int files, unsigned int lines)
{
    VerbaLinea text = {s_needles, EMBED_SIZEOF(s_needles), 0ULL};
    for (unsigned int at = 0u; at < lines; at += 1u)
    {
        mmgr_line_put(&text, "a needle\n");
    }
    cli_unity_folder("files_search_workers", s_root);
    for (unsigned int file = 0u; file < files; file += 1u)
    {
        char name[8] = {'f', (char)('0' + (file / 10u)), (char)('0' + (file % 10u)), '.', 't', 'x', 't', '\0'};
        bytes_written(s_root, name, s_needles, text.at);
    }
    tree_forgotten();
}

// The tree `s_root` searched for the needle, and the lines it returns counted. Each file's lines come together and
// the files come in their order. The number of the last file among them goes into `last`
static unsigned int needle_lines_found(unsigned int *last)
{
    const CliPatterns none = {0};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_found, EMBED_SIZEOF(s_found), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = s_root,
                                .query = "needle", .how = (CliSearching){0, 0, 0, 0}, .set = &none, .out = &out,
                                .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    unsigned int lines = 0u;
    unsigned int number = 0u;
    for (const char *at = cellul.find(
             &(CatenaFinitaCfg){.src = s_found, .cap = POOL_BYTES, .other = "\"path\":\"f", .other_cap = POOL_BYTES});
         at != EMBED_NULL; at = cellul.find(&(CatenaFinitaCfg){
                               .src = at + 1, .cap = POOL_BYTES, .other = "\"path\":\"f", .other_cap = POOL_BYTES}))
    {
        const unsigned int read = ((unsigned int)(at[9] - '0') * 10u) + (unsigned int)(at[10] - '0');
        TEST_ASSERT_GREATER_OR_EQUAL_UINT(number, read);
        number = read;
        lines += 1u;
    }
    *last = number;
    return lines;
}

void test_a_search_finds_every_line_in_cells_grown_end_their_first_capacity_each_released(void)
{
    char many[100u * 12u];
    const CliPatterns none = {0};
    VerbaLinea lines = {many, EMBED_SIZEOF(many), 0ULL};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    cli_unity_folder("files_search", s_root);
    for (unsigned int at = 0u; at < 100u; at += 1u)
    {
        mmgr_line_put(&lines, "a needle\n");
    }
    bytes_written(s_root, "a.txt", many, lines.at);
    bytes_written(s_root, "b.txt", "no\nthe needle\n", 14ULL);
    tree_forgotten();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = s_root,
                                .query = "needle", .how = (CliSearching){0, 0, 0, 0}, .set = &none, .out = &out,
                                .err_msg = &err_msg));
    (void)mmgr_line_finish(&out);
    unsigned int hits = 0u;
    for (const char *at = cellul.find(
             &(CatenaFinitaCfg){.src = s_out, .cap = POOL_BYTES, .other = "\"line\"", .other_cap = POOL_BYTES});
         at != EMBED_NULL; at = cellul.find(&(CatenaFinitaCfg){
                               .src = at + 1, .cap = POOL_BYTES, .other = "\"line\"", .other_cap = POOL_BYTES}))
    {
        hits += 1u;
    }
    TEST_ASSERT_EQUAL_UINT(101u, hits);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_search_owner));
    TEST_ASSERT_GREATER_THAN_UINT64(64ULL * EMBED_SIZEOF(CliSearchHit), mmgr_owner_high_water(g_search_owner));
}

void test_a_pattern_of_code_matches_each_file_in_its_language(void)
{
    const CliPatterns none = {0};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    cli_unity_folder("files_search_shape", s_root);
    static const char s_a[] = "int f(void)\n{\n    return g(1);\n}\n";
    static const char s_b[] = "int h(void)\n{\n    return g(2) +\n           g(3);\n}\n";
    bytes_written(s_root, "a.c", s_a, EMBED_SIZEOF(s_a) - 1ULL);
    bytes_written(s_root, "b.c", s_b, EMBED_SIZEOF(s_b) - 1ULL);
    tree_forgotten();
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = s_root,
                                        .query = "g($x$)", .how = (CliSearching){0, 0, 0, 1}, .set = &none, .out = &out,
                                        .err_msg = &err_msg),
                             s_error);
    (void)mmgr_line_finish(&out);
    unsigned int hits = 0u;
    for (const char *at = cellul.find(
             &(CatenaFinitaCfg){.src = s_out, .cap = POOL_BYTES, .other = "\"line\"", .other_cap = POOL_BYTES});
         at != EMBED_NULL; at = cellul.find(&(CatenaFinitaCfg){
                               .src = at + 1, .cap = POOL_BYTES, .other = "\"line\"", .other_cap = POOL_BYTES}))
    {
        hits += 1u;
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(3u, hits, s_out);
    // each match stands at its first line and column, each counted from 1, with that line's text
    TEST_ASSERT_NOT_NULL_MESSAGE(
        cellul.find(&(CatenaFinitaCfg){
            .src = s_out, .cap = POOL_BYTES, .other = "\"line\":4,\"col\":12", .other_cap = POOL_BYTES}),
        s_out);
}

void test_workers_searching_many_files_lose_no_line_and_return_them_in_the_order_of_the_files(void)
{
    needle_files_written(64u, 16u);
    for (unsigned int round = 0u; round < 32u; round += 1u)
    {
        unsigned int last = 0u;
        TEST_ASSERT_EQUAL_UINT(64u * 16u, needle_lines_found(&last));
        TEST_ASSERT_EQUAL_UINT(63u, last);
        TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_search_owner));
    }
}

void test_a_search_finding_more_lines_than_it_returns_returns_the_first_in_the_order_of_the_files(void)
{
    needle_files_written(64u, 64u);
    for (unsigned int round = 0u; round < 8u; round += 1u)
    {
        unsigned int last = 0u;
        TEST_ASSERT_EQUAL_UINT(CLI_HITS_MAX, needle_lines_found(&last));
        TEST_ASSERT_EQUAL_UINT((CLI_HITS_MAX - 1u) / 64u, last);
        TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_search_owner));
    }
}

void test_a_search_asked_to_locate_leaves_its_lines_located_by_file(void)
{
    const CliPatterns none = {0};
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    cli_unity_folder("files_located", s_root);
    bytes_written(s_root, "a.txt", "no\nthe needle\n", 14ULL);
    bytes_written(s_root, "b.txt", "a needle\nneedle two\n", 20ULL);
    tree_forgotten();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_root_out_err_msg.search, FilesRootOutErrMsgCfg, .root = s_root,
                                .query = "needle", .how = (CliSearching){0, 0, 0, 0}, .set = &none, .out = &out,
                                .err_msg = &err_msg, .located = 1));
    TEST_ASSERT_EQUAL_UINT(3u, cli_search_located_count());
    TEST_ASSERT_EQUAL_UINT(2u, cli_search_located_files());
    CliStandingLine line;
    TEST_ASSERT_TRUE(cli_search_located_line(&(CliSearchLocatedCfg){.at = 0u, .line_out = &line}));
    TEST_ASSERT_EQUAL_UINT64(2ULL, line.line);
    TEST_ASSERT_EQUAL_UINT64(5ULL, line.col);
    TEST_ASSERT_EQUAL_UINT(0u, line.file);
    char text[64];
    const unsigned long long copied =
        cli_search_located_text(&(CliSearchLocatedCfg){.line = &line, .out = text, .capacity = EMBED_SIZEOF(text)});
    CLI_TEST_ASSERT_TEXT("the needle", text, copied);
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_located_file_first(&(CliSearchLocatedCfg){.file = 0u}));
    TEST_ASSERT_EQUAL_UINT(1u, cli_search_located_file_first(&(CliSearchLocatedCfg){.file = 1u}));
    TEST_ASSERT_EQUAL_UINT(3u, cli_search_located_file_first(&(CliSearchLocatedCfg){.file = 2u}));
    char path[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_STRING("b.txt", cli_search_located_path(&(CliSearchLocatedCfg){.file = 1u, .path_out = path}));
    TEST_ASSERT_FALSE(cli_search_located_line(&(CliSearchLocatedCfg){.at = 3u, .line_out = &line}));
    cli_search_located_free();
    TEST_ASSERT_EQUAL_UINT(0u, cli_search_located_count());
}
