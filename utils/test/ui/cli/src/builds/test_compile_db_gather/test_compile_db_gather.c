// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_compile_db_gather.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/builds/compile_db_gather.c
//
// The cases read the compilers of a database's entries, and of a tree's own database. A compiler or a value in them
// passes a path's room
#include "ui/cli/src/builds/compile_db_internal.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/text/sift.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the source compiled here, to reach the read of a database's entries
#include "ui/cli/src/builds/compile_db_gather.c"

static CliDatabase s_database;
static char s_json[CLI_PATH_MAX_LEN * 8u];

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_database, .val = 0, .bytes = sizeof(s_database)});
}

void tearDown(void)
{
}

// `size` bytes of `byte` put after `line`
static void put_run(VerbaLinea *line, char byte, unsigned int size)
{
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        mmgr_line_ch(line, byte);
    }
}

// a compiler path of `size` bytes, "/" then 'c's, put after `line`
static void put_compiler(VerbaLinea *line, unsigned int size)
{
    mmgr_line_ch(line, '/');
    put_run(line, 'c', size - 1u);
}

// The entries of the database. An arguments array's compiler fills its room, and another's fits. A command's first
// word fills its room. Then a command's words pass the room after a first word that fits
static const char *entries_written(void)
{
    VerbaLinea line = {s_json, sizeof(s_json), 0ULL};
    mmgr_line_put(&line, "[{\"file\":\"a.c\",\"arguments\":[\"");
    put_compiler(&line, CLI_PATH_MAX_LEN);
    mmgr_line_put(&line, "\",\"-c\"]},{\"file\":\"b.c\",\"arguments\":[\"");
    put_compiler(&line, CLI_PATH_MAX_LEN - 1u);
    mmgr_line_put(&line, "\",\"-c\"]},{\"file\":\"c.c\",\"command\":\"");
    put_compiler(&line, CLI_PATH_MAX_LEN);
    mmgr_line_put(&line, " -c c.c\"},{\"file\":\"d.c\",\"command\":\"/usr/bin/cc -c d.c ");
    put_run(&line, 'f', CLI_PATH_MAX_LEN);
    mmgr_line_put(&line, "\"}]");
    (void)mmgr_line_finish(&line);
    return s_json;
}

void test_a_databases_entries_note_each_compiler_that_fits_and_none_past_the_room(void)
{
    static CliGathering s_gather;
    unsigned int root = CLI_JSON_NONE;
    // The case writes the text before it reads its length. A call's arguments come in no set order, and the MSVC
    // target reads them from the last
    const char *const text = entries_written();
    const CliJson *const json = cli_unity_parsed(text, CLI_UNITY_LENGTH(s_json), &root);
    s_gather.json = *json;
    EMBED_CALL(cli_of_entries, CompileDbGatherCtx, .gather = &s_gather, .entries = root, .folder = "/tree/out",
               .database = &s_database);
    TEST_ASSERT_TRUE(s_database.has_folder);
    TEST_ASSERT_EQUAL_STRING("/tree/out", s_database.folder);
    // the first word of a command that fills its room is past it, and the word after it is a flag
    TEST_ASSERT_EQUAL_UINT(2u, s_database.compilers);
    TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = s_database.compiler[0], .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/cc", s_database.compiler[1]);
    // with no folder
    EMBED_CALL(cli_of_entries, CompileDbGatherCtx, .gather = &s_gather, .entries = root, .folder = NULL,
               .database = &s_database);
    TEST_ASSERT_FALSE(s_database.has_folder);
    TEST_ASSERT_EQUAL_STRING("", s_database.folder);
}

void test_a_trees_own_database_notes_no_compiler_that_its_sift_cut(void)
{
    char dir[CLI_PATH_MAX_LEN];
    char out[CLI_PATH_MAX_LEN];
    static CliInputs s_inputs;
    cli_unity_folder("compile_db_gather", dir);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "out", .joined = out);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out));
    cli_unity_file(dir, ".clangd", "CompileFlags:\n  CompilationDatabase: out\n");
    cli_unity_file(out, "compile_commands.json", entries_written());
    EMBED_CALL(cli_compile_db_inputs_internal.compile_inputs, CliCompileDbInputsCtx, .root = dir, .inputs = &s_inputs);
    EMBED_CALL(cli_compile_db_root_internal.compile_gather, CliCompileDbRootCtx, .root = dir, .inputs_read = &s_inputs,
               .database = &s_database);
    TEST_ASSERT_TRUE(s_inputs.own);
    // the sift keeps CLI_PATH_MAX_LEN - 1 bytes of a value. The compiler that fills that is whole. The sift cut the two
    // past it
    TEST_ASSERT_EQUAL_UINT(2u, s_database.compilers);
    TEST_ASSERT_EQUAL_UINT64(CLI_PATH_MAX_LEN - 1u,
                             cellul.len(&(CatenaFinitaCfg){.src = s_database.compiler[0], .cap = CLI_PATH_MAX_LEN}));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/cc", s_database.compiler[1]);
}
