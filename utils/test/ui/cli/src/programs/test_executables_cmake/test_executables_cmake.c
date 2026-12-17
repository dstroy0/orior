// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_cmake.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_cmake.c
//
// test_executables_cmake.c: the walk of a reply's folder keeps the last index file by name, and passes over a name
// past the room of a name. The call finds a CMake build's file from the reply of its file API, which each case writes
// into a build folder of its own. The read of a reply file passes through, and can fail at the one that a case names.
// The call finds a Meson build's file from `meson introspect`, whose run is a stand-in that gives the output a case
// names
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/programs/executables_internal.h"
#include "ui/cli/src/text/reply.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the read of a reply file at count `s_read_refused` fails, none where it is 0
static unsigned int s_read_refused;
static unsigned int s_reads;

static int reply_read_given(const CliReplyPathCfg *args)
{
    s_reads += 1u;
    if (s_reads == s_read_refused)
    {
        args->reply_out->text = NULL;
        args->reply_out->size = 0ULL;
        return 0;
    }
    return cli_reply_path.read(args);
}

static void reply_let_go_given(const CliReplyPathCfg *args)
{
    cli_reply_path.let_go(args);
}

// whether meson runs, and what it writes
static int s_meson_runs;
static const char *s_meson_out;

static int output_given(const CliExecutablesNameCtx *args)
{
    TEST_ASSERT_EQUAL_STRING("meson", args->tool);
    TEST_ASSERT_EQUAL_STRING("introspect", args->request[0]);
    if (!s_meson_runs)
    {
        mmgr_line_put(args->err_msg, "no meson");
        return 0;
    }
    const unsigned long long size = CLI_UNITY_LENGTH(s_meson_out);
    char *const cell = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = s_meson_out, .bytes = size + 1ULL});
    args->run_result->out = cell;
    args->run_result->out_size = size;
    return 1;
}

static const CliReplyPathNs s_test_reply = {.read = reply_read_given, .let_go = reply_let_go_given};
static const CliExecutablesNameNs s_test_name = {.output = output_given};

#define cli_reply_path s_test_reply
#define cli_executables_name_internal s_test_name
#include "ui/cli/src/programs/executables_cmake.c"
#undef cli_reply_path
#undef cli_executables_name_internal

static CliIndex s_index;
static char s_build[CLI_PATH_MAX_LEN];
static char s_out[CLI_PATH_MAX_LEN];
static char s_why[CLI_PATH_MAX_LEN * 2u];
static VerbaLinea s_err_msg;

// the name `name` of a file passed to the walk
static void file_walked(const char *name)
{
    cli_index_each(&(CliEachNameIsFolderCfg){.context = &s_index, .name = name, .is_folder = 0});
}

// `text` written as the reply file `name` of the build, its folders made
static void reply_file(const char *name, const char *text)
{
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_build, .relative = ".cmake/api/v1/reply",
               .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    cli_unity_file(folder, name, text);
}

static int artifact_found(const char *name, const char *config)
{
    return EMBED_CALL(cli_cmake_artifact, CliExecutablesNameOutCtx, .name = name, .config = config, .build = s_build,
                      .out = s_out, .err_msg = &s_err_msg);
}

static const char *said(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_why;
}

// the index and the code model that each case of a full reply writes
static void model_written(void)
{
    reply_file("index-1.json", "{\"objects\": [{\"type\": \"cache\", \"jsonFile\": \"cache.json\"}]}");
    reply_file("index-2.json", "{\"objects\": [{\"type\": \"cache\", \"jsonFile\": \"cache.json\"}, "
                               "{\"type\": \"codemodel\", \"jsonFile\": \"codemodel-v2.json\"}]}");
    reply_file("codemodel-v2.json",
               "{\"configurations\": [{\"name\": \"Debug\", \"targets\": [{\"name\": \"app\", \"jsonFile\": "
               "\"target-app-Debug.json\"}]}, {\"name\": \"Release\", \"targets\": [{\"name\": \"app\", "
               "\"jsonFile\": \"target-app.json\"}, {\"name\": \"lib\", \"jsonFile\": \"target-lib.json\"}, "
               "{\"name\": \"none\", \"jsonFile\": \"target-none.json\"}, {\"name\": \"gone\", \"jsonFile\": "
               "\"target-gone.json\"}, {\"name\": \"short\", \"jsonFile\": \"target-short.json\"}]}]}");
    reply_file("target-app.json",
               "{\"artifacts\": [{\"path\": \"bin/app.PDB\"}, {\"nopath\": 1}, {\"path\": \"bin/app.exe\"}]}");
    reply_file("target-lib.json",
               "{\"artifacts\": [{\"path\": \"lib.lib\"}, {\"path\": \"x.ilk\"}, {\"path\": \"a.exp\"}]}");
    reply_file("target-none.json", "{}");
    reply_file("target-short.json", "{\"artifacts\": [{\"path\": \"ab\"}]}");
    // the debug build's file by its full path, the build's own folder, as JSON writes it
    char quoted[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea json = {quoted, sizeof(quoted), 0ULL};
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &json, .text = s_build,
               .length = CLI_UNITY_LENGTH(s_build));
    TEST_ASSERT_TRUE(mmgr_line_finish(&json));
    char target[CLI_PATH_MAX_LEN * 3u];
    VerbaLinea line = {target, sizeof(target), 0ULL};
    mmgr_line_put(&line, "{\"artifacts\": [{\"path\": ");
    mmgr_line_put(&line, quoted);
    mmgr_line_put(&line, "}]}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    reply_file("target-app-Debug.json", target);
}

// `name` under the build folder, as the call joins it
static const char *built(const char *name)
{
    static char s_joined[CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_joined, sizeof(s_joined), 0ULL};
    mmgr_line_put(&line, s_build);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    return s_joined;
}

void setUp(void)
{
    cli_unity_begun();
    s_index = (CliIndex){{0}, 0};
    cli_unity_folder("executables_cmake", s_build);
    s_out[0] = '\0';
    s_why[0] = '\0';
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    s_read_refused = 0u;
    s_reads = 0u;
    s_meson_runs = 1;
    s_meson_out = "[]";
}

void tearDown(void)
{
}

// ---- cli_index_each ----

void test_the_last_index_file_by_name_is_kept(void)
{
    file_walked("index-2024.json");
    file_walked("other.json");
    file_walked("index-2026.json");
    file_walked("index-2025.json");
    cli_index_each(&(CliEachNameIsFolderCfg){.context = &s_index, .name = "index-2027.json", .is_folder = 1});
    TEST_ASSERT_TRUE(s_index.has);
    TEST_ASSERT_EQUAL_STRING("index-2026.json", s_index.last);
}

void test_an_index_file_whose_name_passes_the_room_of_a_name_is_passed_over(void)
{
    static char s_long[CLI_NAME_MAX_LEN + 1u];
    s_long[0] = 'i';
    s_long[1] = 'n';
    s_long[2] = 'd';
    s_long[3] = 'e';
    s_long[4] = 'x';
    s_long[5] = '-';
    for (unsigned int at = 6u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        s_long[at] = 'z';
    }
    s_long[CLI_NAME_MAX_LEN] = '\0';
    file_walked("index-a.json");
    file_walked(s_long);
    TEST_ASSERT_EQUAL_STRING("index-a.json", s_index.last);
}

// ---- cli_cmake_artifact ----

void test_a_targets_file_is_the_first_artifact_that_is_no_debug_database_or_import_library(void)
{
    model_written();
    TEST_ASSERT_TRUE(artifact_found("app", "release"));
    TEST_ASSERT_EQUAL_STRING(built("bin/app.exe"), s_out);
}

void test_a_configuration_not_in_the_model_takes_the_first_and_a_full_path_stays(void)
{
    model_written();
    TEST_ASSERT_TRUE(artifact_found("app", "MinSizeRel"));
    TEST_ASSERT_EQUAL_STRING(s_build, s_out);
}

void test_a_short_artifact_is_the_targets_file(void)
{
    model_written();
    TEST_ASSERT_TRUE(artifact_found("short", "Release"));
    TEST_ASSERT_EQUAL_STRING(built("ab"), s_out);
}

void test_a_target_the_model_does_not_name_is_refused(void)
{
    model_written();
    TEST_ASSERT_FALSE(artifact_found("nothere", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake's code model contains no target nothere", said());
}

void test_a_target_with_no_file_but_libraries_or_none_is_refused(void)
{
    model_written();
    TEST_ASSERT_FALSE(artifact_found("lib", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake has no file for lib", said());
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_FALSE(artifact_found("none", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake has no file for none", said());
}

void test_a_target_file_that_is_not_there_cannot_be_read(void)
{
    model_written();
    TEST_ASSERT_FALSE(artifact_found("gone", "Release"));
    CLI_TEST_ASSERT_CONTAINS("target-gone.json: cannot read it", said());
}

void test_a_build_with_no_reply_folder_cannot_be_read(void)
{
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    CLI_TEST_ASSERT_CONTAINS("reply: cannot read it", said());
}

void test_a_reply_folder_with_no_index_is_no_reply(void)
{
    reply_file("codemodel-v2.json", "{}");
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    CLI_TEST_ASSERT_CONTAINS("CMake wrote no reply in ", said());
}

void test_an_index_that_cannot_be_read_says_so(void)
{
    model_written();
    s_read_refused = 1u;
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    CLI_TEST_ASSERT_CONTAINS("index-2.json: cannot read it", said());
}

void test_an_index_with_no_code_model_says_so(void)
{
    reply_file("index-1.json", "{\"objects\": [{\"type\": \"cache\", \"jsonFile\": \"cache.json\"}]}");
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake's reply contains no code model", said());
}

void test_a_code_model_that_cannot_be_read_says_so(void)
{
    reply_file("index-1.json", "{\"objects\": [{\"type\": \"codemodel\", \"jsonFile\": \"codemodel-gone.json\"}]}");
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    CLI_TEST_ASSERT_CONTAINS("codemodel-gone.json: cannot read it", said());
}

void test_a_code_model_with_no_configuration_says_so(void)
{
    reply_file("index-1.json", "{\"objects\": [{\"type\": \"codemodel\", \"jsonFile\": \"codemodel-v2.json\"}]}");
    reply_file("codemodel-v2.json", "{\"configurations\": [{\"targets\": []}, {\"name\": 5}]}");
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake's code model contains no target app", said());
    reply_file("codemodel-v2.json", "{\"configurations\": []}");
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_FALSE(artifact_found("app", "Release"));
    TEST_ASSERT_EQUAL_STRING("CMake's code model contains no configuration", said());
}

// ---- cli_meson_artifact ----

static int meson_found(const char *name)
{
    return EMBED_CALL(cli_meson_artifact, CliExecutablesNameOutCtx, .name = name, .build = s_build, .out = s_out,
                      .err_msg = &s_err_msg);
}

void test_a_meson_executable_is_its_targets_first_file(void)
{
    s_meson_out = "[{\"name\": \"app\", \"type\": \"shared library\", \"filename\": [\"/b/libapp.so\"]}, "
                  "{\"name\": \"other\", \"type\": \"executable\", \"filename\": [\"/b/other\"]}, "
                  "{\"name\": \"app\", \"type\": \"executable\", \"filename\": [\"/b/app\", \"/b/app.2\"]}]";
    TEST_ASSERT_TRUE(meson_found("app"));
    TEST_ASSERT_EQUAL_STRING("/b/app", s_out);
}

void test_a_meson_executable_with_no_file_or_none_named_is_refused(void)
{
    s_meson_out = "[{\"name\": \"app\", \"type\": \"executable\", \"filename\": []}, "
                  "{\"name\": \"app\", \"type\": \"executable\", \"filename\": [\"/b/app\"]}]";
    TEST_ASSERT_FALSE(meson_found("app"));
    TEST_ASSERT_EQUAL_STRING("Meson has no executable app", said());
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    TEST_ASSERT_FALSE(meson_found("missing"));
    TEST_ASSERT_EQUAL_STRING("Meson has no executable missing", said());
}

void test_meson_that_does_not_run_says_why(void)
{
    s_meson_runs = 0;
    TEST_ASSERT_FALSE(meson_found("app"));
    TEST_ASSERT_EQUAL_STRING("no meson", said());
}
