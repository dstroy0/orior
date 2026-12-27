// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_retention_part.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/develop/runs/retention_part.c
//
// Its cases come from the first suite test_query_retention.
//
// test_query_retention.c: retention: a folder whose newest writer runs is left, the writer's account is read from its
// record, a process of the tree on the part is found however its path is written, the part's allowed use is read,
// folders with runs skip git's and the restored, and the median rate names the runs under half of it
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runs/retention_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_root[QUERY_PATH_MAX_LEN];

static char s_lines[8][1024];

static unsigned int s_line_count;

static QueryPrograms s_programs;

static QueryContext s_context;

static unsigned char s_blob[48];

// a line printed, recorded
static void line_printed(const EachLineSizeCfg *args)
{
    if (s_line_count < 8u)
    {
        VerbaLinea line = {s_lines[s_line_count], EMBED_SIZEOF(s_lines[0]), 0ULL};
        mmgr_line_put_n(&line, args->line, args->size);
        (void)mmgr_line_finish(&line);
        s_line_count += 1u;
    }
}

// a writer's record of 3 records, 1234567 bytes and 2.25 ms, in s_blob
static void account_written(void)
{
    static const unsigned long long s_words[6] = {3ULL, 1234567ULL, 0ULL, 0ULL, 0ULL, 2250000ULL};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            // a byte of the word, the low byte first
            s_blob[(at * 8u) + byte] = (unsigned char)((s_words[at] >> (8u * byte)) & 0xffu);
        }
    }
}

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_programs = query_on_path();
    s_context = (QueryContext){
        s_root, &s_programs, {line_printed, EMBED_NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
    s_line_count = 0u;
    account_written();
}

void tearDown(void)
{
}

void test_a_process_of_the_tree_is_found_with_backslashes(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                .apps = "C:\\Users\\x\\orior-engine\\build\\engine\\orior_cubin_run.exe\n",
                                .root = "C:/Users/x/orior-engine"));
}

void test_a_process_of_the_tree_is_found_in_either_case(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                .apps = "c:/users/x/orior-engine/build/engine/khw_write.exe\n",
                                .root = "C:/Users/x/orior-engine"));
}

void test_another_trees_process_is_not_this_trees(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx,
                                 .apps = "C:\\Users\\x\\other_tree\\build\\engine\\orior_cubin_run.exe\n",
                                 .root = "C:/Users/x/orior-engine"));
}

void test_no_process_is_not_this_trees(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx, .apps = "",
                                 .root = "C:/Users/x/orior-engine"));
}

void test_the_parts_allowed_use_defaults_to_ten(void)
{
    TEST_ASSERT_EQUAL_INT64(
        10LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = EMBED_NULL));
}

void test_the_parts_allowed_use_is_read(void)
{
    TEST_ASSERT_EQUAL_INT64(
        25LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "25"));
}

void test_a_negative_bound_is_read_and_marks_the_part_used(void)
{
    TEST_ASSERT_EQUAL_INT64(
        -1LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "-1"));
}

void test_a_bound_that_is_not_a_number_uses_the_default(void)
{
    TEST_ASSERT_EQUAL_INT64(
        10LL, EMBED_CALL(query_retention_input_internal.part_used_max, QueryRetentionInputCtx, .supplied = "many"));
}

// ---- the programs of a tree of the case ----

// The case's own tree and its programs: the path of each role's program, empty for none. The programs are shell
// scripts of the tree that answer from files beside them
static char s_tree[QUERY_PATH_MAX_LEN];
static char s_smi[QUERY_PATH_MAX_LEN];
static char s_nvcc[QUERY_PATH_MAX_LEN];
static QueryPrograms s_own_programs;
static QueryContext s_own;

static int program_given(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    const char *const path = (args->role == QUERY_ROLE_NVIDIA_SMI) ? s_smi
                             : (args->role == QUERY_ROLE_NVCC)     ? s_nvcc
                                                                   : "";
    if (path[0] == '\0')
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = path, .cap = args->capacity});
    return 1;
}

static const char *run_path_given(void *context)
{
    (void)context;
    return "/usr/bin:/bin";
}

// the file `name` of the tree written with `text`, made a program where `runnable`, its path into `path` where given
static void tree_file(const char *name, const char *text, int runnable, char *path)
{
    char made[QUERY_PATH_MAX_LEN];
    char *const out = (path != EMBED_NULL) ? path : made;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = name, .joined = out);
    char folder[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = out, .out = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = out,
                                .bytes = text, .size = CLI_UNITY_LENGTH(text)));
    if (runnable)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(path_file_internal.file_runnable, PathFileCtx, .path = out));
    }
}

// the tree made anew with its programs, the context on it
static void tree_made(void)
{
    cli_unity_folder("retention_part_tree", s_tree);
    s_smi[0] = '\0';
    s_nvcc[0] = '\0';
    s_own_programs = (QueryPrograms){program_given, run_path_given, EMBED_NULL};
    s_own = (QueryContext){
        s_tree, &s_own_programs, {line_printed, EMBED_NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}}, 0u, ""};
}

// nvidia-smi: the processes on the part from apps.txt, and the part's use from use.txt
static void smi_written(const char *apps, const char *use)
{
    tree_file("smi/apps.txt", apps, 0, EMBED_NULL);
    tree_file("smi/use.txt", use, 0, EMBED_NULL);
    tree_file("smi/nvidia-smi",
              "#!/bin/sh\ncase \"$1\" in\n--query-compute-apps=*) cat \"$(dirname \"$0\")/apps.txt\";;\n"
              "*) cat \"$(dirname \"$0\")/use.txt\";;\nesac\n",
              1, s_smi);
}

// whether the part is free, its why into s_why
static char s_why[QUERY_LINE_MAX_LEN];

static int part_free(void)
{
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int free_now = EMBED_CALL(query_retention_context_err_msg_internal.part_free, QueryRetentionContextErrMsgCtx,
                                    .context = &s_own, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return free_now;
}

void test_a_part_with_no_nvidia_smi_or_one_that_fails_or_is_not_there_is_not_free(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the programs here are shell scripts");
#endif
    tree_made();
    TEST_ASSERT_FALSE(part_free());
    CLI_TEST_ASSERT_CONTAINS("nvidia-smi", s_why);
    tree_file("smi/nvidia-smi", "#!/bin/sh\nexit 1\n", 1, s_smi);
    TEST_ASSERT_FALSE(part_free());
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
    // a program that is not there does not start
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_smi, .src = "/no/such/nvidia-smi", .cap = EMBED_SIZEOF(s_smi)});
    TEST_ASSERT_FALSE(part_free());
    // a tree whose path passes the room of a path holds no process
    static char s_long[QUERY_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'l', .bytes = EMBED_SIZEOF(s_long) - 1u});
    TEST_ASSERT_FALSE(
        EMBED_CALL(query_retention_root_internal.on_the_part, QueryRetentionRootCtx, .apps = "", .root = s_long));
}

void test_a_part_that_runs_the_trees_program_or_is_used_past_its_bound_is_not_free(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the programs here are shell scripts");
#endif
    tree_made();
    TEST_ASSERT_EQUAL_INT(1, platform_environment_set("QRY_PART_USED", "10"));
    char program[QUERY_PATH_MAX_LEN + 8u];
    VerbaLinea line = {program, EMBED_SIZEOF(program), 0ULL};
    mmgr_line_put(&line, s_tree);
    mmgr_line_put(&line, "/bin/run\n");
    (void)mmgr_line_finish(&line);
    smi_written(program, "0\n");
    TEST_ASSERT_FALSE(part_free());
    const char *const tree_why = s_why;
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', tree_why[0]);
    smi_written("", "95\n");
    TEST_ASSERT_FALSE(part_free());
    CLI_TEST_ASSERT_CONTAINS("95", s_why);
    smi_written("", "many\n");
    TEST_ASSERT_FALSE(part_free());
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_why[0]);
    // under its bound on each of its five reads, a second apart: the part is free
    smi_written("", "3\n");
    TEST_ASSERT_TRUE(part_free());
    (void)platform_environment_set("QRY_PART_USED", "");
}

void test_the_runs_of_a_folder_but_the_newest_are_kept_as_their_crystals_where_those_are_smaller(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the programs here are shell scripts");
#endif
    tree_made();
    // The crystal of query1 is smaller than its run, that of query2 no smaller, and query4's does not check. query5 is
    // the newest, which runs
    static char s_run[2048];
    memor.set(&(MemoriaCfg){.dst = s_run, .val = 'r', .bytes = EMBED_SIZEOF(s_run) - 1u});
    static const char *const s_names[4] = {"runs/query1-a.qry", "runs/query2-a.qry", "runs/query4-a.qry",
                                           "runs/query5-a.qry"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        tree_file(s_names[at], s_run, 0, EMBED_NULL);
    }
    tree_file("runs/notes.txt", "not a run", 0, EMBED_NULL);
    // a crystal folder of a run kept before, which is no .qry
    tree_file("runs/query3-a/c", "x", 0, EMBED_NULL);
    char crystal[QUERY_PATH_MAX_LEN];
    tree_file("crystal",
              "#!/bin/sh\nmkdir -p \"$3\"\ncase \"$2\" in\n*query1-*) printf x > \"$3/c\"; echo \"stored small\";;\n"
              "*query2-*) mkdir -p \"$3/sub\"; head -c 4096 /dev/zero > \"$3/sub/c\"; echo big;;\n*) exit 1;;\nesac\n",
              1, crystal);
    char folder[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "runs", .joined = folder);
    static const QueryWriter s_writer;
    s_line_count = 0u;
    EMBED_CALL(query_retention_context_own_internal.crystals, QueryRetentionContextOwnCtx, .context = &s_own,
               .own = &s_writer, .folder = folder, .crystal = crystal, .max = 0u);
    TEST_ASSERT_EQUAL_UINT(3u, s_line_count);
    CLI_TEST_ASSERT_CONTAINS("stored small", s_lines[2]);
    CLI_TEST_ASSERT_CONTAINS("no smaller", s_lines[1]);
    CLI_TEST_ASSERT_CONTAINS("did not check", s_lines[0]);
}

void test_the_crystals_program_builds_once_and_again_only_where_its_sources_changed(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("the programs here are shell scripts");
#endif
    tree_made();
    char binary[QUERY_PATH_MAX_LEN];
    // with no nvcc, nothing builds
    TEST_ASSERT_FALSE(EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                 .context = &s_own, .binary = binary));
    char was_path[4096];
    const int had_path = platform_environment("PATH", was_path, EMBED_SIZEOF(was_path)) != 0ULL;
    tree_file("nvcc",
              "#!/bin/sh\nwhile [ $# -gt 0 ]; do\nif [ \"$1\" = -o ]; then shift; out=$1; fi\nshift\ndone\n"
              "touch \"$out\"\n",
              1, s_nvcc);
    tree_file("src/cu/transpiler/lstar/protocol/qry_crystal.c", "int x;\n", 0, EMBED_NULL);
    tree_file("src/cu/engine/engine.h", "int y;\n", 0, EMBED_NULL);
    // a build folder that is a file: the call makes no folder for the engine
    tree_file("build", "a file", 0, EMBED_NULL);
    const int no_engine = EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                     .context = &s_own, .binary = binary);
    char build[QUERY_PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "build", .joined = build);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = build);
    // The engine's build fails, then builds, and the program builds. A second build finds it current
    tree_file("src/build_engine.sh", "exit 1\n", 0, EMBED_NULL);
    s_line_count = 0u;
    const int engine_failed = EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                         .context = &s_own, .binary = binary);
    tree_file("src/build_engine.sh", "exit 0\n", 0, EMBED_NULL);
    const int built = EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                 .context = &s_own, .binary = binary);
    const int current = EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                   .context = &s_own, .binary = binary);
    // an nvcc that fails builds nothing
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = binary);
    tree_file("nvcc", "#!/bin/sh\nexit 1\n", 1, s_nvcc);
    const int link_failed = EMBED_CALL(query_retention_context_internal.crystal_build, QueryRetentionContextCtx,
                                       .context = &s_own, .binary = binary);
    (void)platform_environment_set("PATH", had_path ? was_path : "");
    TEST_ASSERT_FALSE(no_engine);
    TEST_ASSERT_FALSE(engine_failed);
    CLI_TEST_ASSERT_CONTAINS("engine did not build", s_lines[0]);
    TEST_ASSERT_TRUE(built);
    TEST_ASSERT_TRUE(current);
    TEST_ASSERT_FALSE(link_failed);
}
