// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_commands_list.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/command_line/commands_list.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`. The list names every loop once. The words give the leave. A loop
// that has no program reports it and starts no run. An unknown command gets a refusal with the list. The table's whole
// names are those with every type.
//
// The steps run the protocol in order. The cross accepts the base word and no other.
// The readings of a table differ from a pull. nvcc gives the version and the architectures. The query reads its words
// and reports a file that is not there. The writers read their words
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static int s_ready;

// the files of the table at `root`, each empty
static void table_written(const char *root, const char *const *files, unsigned int count)
{
    char table[QUERY_PATH_MAX_LEN];
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = QUERY_TABLE, .joined = table);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = root);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = table);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = table, .relative = files[at], .joined = path);
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                         .size = 0ULL);
    }
}

// the whole names the table contains of `types`, joined by `,`
static const char *joined_names(const char *root, const char *const *types, unsigned int count)
{
    static char s_names[64][QUERY_NAME_MAX_LEN];
    static const char *s_named[64];
    static char s_joined[512];
    const unsigned int named = EMBED_CALL(query_loops_root_types.whole, QueryLoopsRootTypesCfg, .root = root,
                                          .types = types, .type_count = count, .names = s_names, .named = s_named);
    VerbaLinea line = {s_joined, EMBED_SIZEOF(s_joined), 0ULL};
    for (unsigned int at = 0u; at < named; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        mmgr_line_put(&line, s_named[at]);
    }
    (void)mmgr_line_finish(&line);
    return s_joined;
}

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_ready = 1;
}

void tearDown(void)
{
}

void test_the_list_names_every_loop_once(void)
{
    const QueryCommand *commands = EMBED_NULL;
    char ids[256];
    VerbaLinea line = {ids, EMBED_SIZEOF(ids), 0ULL};
    const unsigned int count = EMBED_CALL(query_table.commands, QueryCfg, .root = ".", .commands = &commands);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "," : "");
        mmgr_line_put(&line, commands[at].id);
    }
    CLI_TEST_ASSERT_TEXT("course,tables,decode,query,learn,cross,write,pairs,stick,retention,sweep", ids, line.at);
}

void test_the_tables_complete_names_are_those_with_every_type(void)
{
    static const char *const s_files[9] = {"cu.klm",    "cu.krs",    "sass.klm",  "sass.krs", "c.krs",
                                           "sm_86.khw", "sm_86.kqr", "sm_86.ksc", "sm_89.khw"};
    static const char *const s_languages[2] = {"klm", "krs"};
    static const char *const s_parts[3] = {"khw", "kqr", "ksc"};
    char root[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "build/query_test/whole",
               .joined = root);
    table_written(root, s_files, 9u);
    TEST_ASSERT_EQUAL_STRING("cu,sass", joined_names(root, s_languages, 2u));
    TEST_ASSERT_EQUAL_STRING("sm_86", joined_names(root, s_parts, 3u));
}
