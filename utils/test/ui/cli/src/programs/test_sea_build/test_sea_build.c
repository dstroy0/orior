// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sea_build.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/sea_build.c
//
// Its cases come from the first suite test_sea.
//
// test_sea.c: Node single executables. The call names a script's modules from outside Node, and flips the fuse once.
// It takes a PE signature off the end, and puts an ELF note in a loaded segment past the others
//
// The run of node is a stand-in, which records its words and gives the output that a case names. The read of node's
// version and the steps of an older node are stand-ins too. So are the copy of node with the blob, and the extension
// of a program's file.
// The reads of files pass through, but give the blob and node from memory, and fail at the one that a case names. The
// write of the configuration can fail, and the pool's temporary cells refuse the one that a case names
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/cli/src/command_line/cli_internal_calls.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/programs/executables.h"
#include "ui/cli/src/programs/sea.h"
#include "ui/query/src/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what each stand-in got, each after a `|`
static char s_said[8192];

static void said(const char *word, const char *text)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

// `size` bytes of `text` in a cell of `owner`, ended by a 0
static unsigned char *cell_of(const char *text, unsigned long long size, const CellOwner *owner)
{
    char *const cell = g_platform_guard->temporary_buf_alloc(size + 1ULL, owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size});
    cell[size] = '\0';
    // Explicit cast gives the cell as the bytes that a read gives
    return (unsigned char *)cell;
}

// whether node starts, its output, its errors and its code
static int s_node_starts;
static const char *s_node_out;
static const char *s_node_err;
static long long s_node_code;

static int run_given(const CliWordsCtx *args)
{
    char words[2048];
    VerbaLinea line = {words, sizeof(words), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? " " : "");
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    said("run:", words);
    if (!s_node_starts)
    {
        mmgr_line_put(args->err_msg, "no such file");
        return 0;
    }
    args->run_result->out = (char *)cell_of(s_node_out, CLI_UNITY_LENGTH(s_node_out), g_cli_runs_owner);
    args->run_result->out_size = CLI_UNITY_LENGTH(s_node_out);
    args->run_result->err = (char *)cell_of(s_node_err, CLI_UNITY_LENGTH(s_node_err), g_cli_runs_owner);
    args->run_result->err_size = CLI_UNITY_LENGTH(s_node_err);
    args->run_result->code = s_node_code;
    return 1;
}

// whether node's version reads, and as what
static int s_version_reads;
static unsigned long long s_major;
static unsigned long long s_minor;

static int version_given(const CliExecutablesVersionCfg *args)
{
    said("version:", args->program);
    if (!s_version_reads)
    {
        mmgr_line_put(args->err_msg, "no version");
        return 0;
    }
    *args->major = s_major;
    *args->minor = s_minor;
    return 1;
}

// the extension of a program's file, NULL for none, and whether an older node's steps and the copy go
static const char *s_extension;
static int s_older_goes;
static int s_copy_goes;

static const char *extension_given(void)
{
    return s_extension;
}

static int older_given(const CliSeaSystemCfg *args)
{
    said("older", "");
    if (!s_older_goes)
    {
        mmgr_line_put(args->err_msg, "no postject");
    }
    return s_older_goes;
}

static int copy_given(const CliSeaSystemCfg *args)
{
    TEST_ASSERT_EQUAL_MEMORY("NODE", args->program, 4u);
    TEST_ASSERT_EQUAL_MEMORY("BLOB", args->data, 4u);
    said("copy:", args->output);
    if (!s_copy_goes)
    {
        mmgr_line_put(args->err_msg, "no copy");
    }
    return s_copy_goes;
}

// The read of a file at count `s_read_refused` fails, none where 0. A blob reads as BLOB and node as NODE. The script
// at `s_fake_main` reads as `s_fake_text`. Each other file reads from the disk
static unsigned int s_read_refused;
static unsigned int s_reads;
static const char *s_fake_main;
static const char *s_fake_text;

static unsigned char *file_alloc_given(const CliPathCtx *args)
{
    s_reads += 1u;
    if (s_reads == s_read_refused)
    {
        return NULL;
    }
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *text = NULL;
    if ((length > 5u) &&
        cellul.eq(&(CatenaFinitaCfg){.src = args->path + length - 5u, .other = ".blob", .cap = CLI_POOL_BYTES}))
    {
        text = "BLOB";
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = "/opt/node/bin/node", .cap = CLI_POOL_BYTES}))
    {
        text = "NODE";
    }
    else if ((s_fake_main != NULL) &&
             cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = s_fake_main, .cap = CLI_POOL_BYTES}))
    {
        text = s_fake_text;
    }
    if (text == NULL)
    {
        return cli_path_internal.file_alloc(args);
    }
    *args->size_pointer = CLI_UNITY_LENGTH(text);
    return cell_of(text, *args->size_pointer, args->owner);
}

// whether the configuration's write goes
static int s_write_goes;

static int file_write_given(const QueryPathBytesSizeCtx *args)
{
    return s_write_goes && query_path_bytes_size_internal.file_write(args);
}

// the temporary cell at count `s_refused` refused, none where it is 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free, .run = run_given};
static const CliExecutablesVersionNs s_test_version = {.read = version_given};
static const CliSeaSystemNs s_test_system = {
    .program_extension = extension_given, .older_node = older_given, .copy = copy_given};
static const CliPathNs s_test_path = {.file_alloc = file_alloc_given};
static const QueryPathBytesSizeNs s_test_write = {.file_write = file_write_given};

#define cli_words_internal s_test_words
#define cli_executables_version s_test_version
#define cli_sea_system s_test_system
#define cli_path_internal s_test_path
#define query_path_bytes_size_internal s_test_write
#define g_platform_guard s_test_guard
#include "ui/cli/src/programs/sea_build.c"
#undef cli_words_internal
#undef cli_executables_version
#undef cli_sea_system
#undef cli_path_internal
#undef query_path_bytes_size_internal
#undef g_platform_guard

// ---- the build ----

static char s_error[CLI_PATH_MAX_LEN * 4u];
static VerbaLinea s_err_msg;
static char s_dir[CLI_PATH_MAX_LEN];
static char s_main[CLI_PATH_MAX_LEN];
static char s_output[CLI_PATH_MAX_LEN];
static char s_made[CLI_PATH_MAX_LEN + 1u];
// the lines the build printed, each after a `|`
static char s_printed[8192];

static void printed(const CliEachLineSizeCfg *args)
{
    VerbaLinea line = {s_printed, sizeof(s_printed), CLI_UNITY_LENGTH(s_printed)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put_n(&line, args->line, args->size);
    (void)mmgr_line_finish(&line);
}

static int built(const char *main, const char *output, int module)
{
    const QuerySink sink = {printed, NULL};
    return EMBED_CALL(cli_sea_build, CliSeaNodeCfg, .node = "/opt/node/bin/node", .main = main, .output = output,
                      .module = module, .sink = sink, .made = s_made, .err_msg = &s_err_msg);
}

static const char *said_err(void)
{
    (void)mmgr_line_finish(&s_err_msg);
    return s_error;
}

// the configuration the build wrote beside `made`, read whole
static const char *config_read(void)
{
    static char s_config[CLI_PATH_MAX_LEN * 4u];
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, s_made);
    mmgr_line_put(&line, ".sea.json");
    (void)mmgr_line_finish(&line);
    unsigned long long size = 0ULL;
    unsigned char *const bytes =
        cli_path_internal.file_alloc(&(CliPathCtx){.path = path, .size_pointer = &size, .owner = g_cli_sea_owner});
    TEST_ASSERT_NOT_NULL(bytes);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_config, .src = (const char *)bytes, .cap = sizeof(s_config)});
    g_platform_guard->buf_release(bytes, g_cli_sea_owner);
    return s_config;
}

static void joined(const char *relative, char *out)
{
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_dir, .relative = relative, .joined = out);
}

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_error[0] = '\0';
    s_said[0] = '\0';
    s_printed[0] = '\0';
    s_made[0] = '\0';
    s_node_starts = 1;
    s_node_out = "";
    s_node_err = "";
    s_node_code = 0LL;
    s_version_reads = 1;
    s_major = 25ULL;
    s_minor = 5ULL;
    s_extension = NULL;
    s_older_goes = 1;
    s_copy_goes = 1;
    s_read_refused = 0u;
    s_reads = 0u;
    s_fake_main = NULL;
    s_fake_text = NULL;
    s_write_goes = 1;
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    cli_unity_folder("sea_build", s_dir);
    cli_unity_file(s_dir, "main.js", "console.log('one');\n");
    joined("main.js", s_main);
    joined("out/app", s_output);
}

void tearDown(void)
{
}

// ---- cli_sea_build ----

void test_an_output_past_the_room_of_a_path_is_refused_and_made_is_untouched(void)
{
    static char s_long[CLI_PATH_MAX_LEN + 1u];
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        s_long[at] = 'o';
    }
    s_long[CLI_PATH_MAX_LEN] = '\0';
    s_made[CLI_PATH_MAX_LEN] = 'z';
    TEST_ASSERT_FALSE(built(s_main, s_long, 0));
    TEST_ASSERT_EQUAL_CHAR('\0', s_made[0]);
    TEST_ASSERT_EQUAL_CHAR('z', s_made[CLI_PATH_MAX_LEN]);
    TEST_ASSERT_FALSE(built(s_long, s_main, 0));
    TEST_ASSERT_EQUAL_CHAR('\0', s_made[0]);
    CLI_TEST_ASSERT_CONTAINS("its path is longer than impero supports", said_err());
}

void test_a_script_that_requires_an_outside_module_is_refused_and_its_memory_released(void)
{
    cli_unity_file(s_dir, "main.js", "const pad = require('left-pad');\nimport x from 'lodash';\n");
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("requires left-pad, lodash", said_err());
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_sea_owner));
}

void test_a_script_that_cannot_be_read_or_is_too_large_is_refused(void)
{
    char gone[CLI_PATH_MAX_LEN];
    joined("gone.js", gone);
    TEST_ASSERT_FALSE(built(gone, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("Cannot read ", said_err());
    static char s_big[CLI_SEA_SCRIPT + 2u];
    memor.set(&(MemoriaCfg){.dst = s_big, .val = ' ', .bytes = CLI_SEA_SCRIPT});
    s_big[CLI_SEA_SCRIPT] = '\0';
    s_fake_main = "big.js";
    s_fake_text = s_big;
    TEST_ASSERT_FALSE(built("big.js", s_output, 0));
}

void test_a_node_that_builds_itself_builds_from_its_configuration(void)
{
    s_node_out = "one\r\n\ntwo";
    s_node_err = "warn\n";
    TEST_ASSERT_TRUE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING(s_output, s_made);
    CLI_TEST_ASSERT_CONTAINS("|version:/opt/node/bin/node|run:/opt/node/bin/node --build-sea ", s_said);
    CLI_TEST_ASSERT_CONTAINS("|one||two|warn", s_printed);
    CLI_TEST_ASSERT_CONTAINS("|$ node --build-sea ", s_printed);
    const char *const config = config_read();
    CLI_TEST_ASSERT_CONTAINS("\"mainFormat\": \"commonjs\"", config);
    CLI_TEST_ASSERT_CONTAINS("\"disableExperimentalSEAWarning\": true", config);
    CLI_TEST_ASSERT_CONTAINS("/out/app\"", config);
}

void test_a_node_of_a_later_major_builds_itself(void)
{
    s_major = 26ULL;
    s_minor = 0ULL;
    TEST_ASSERT_TRUE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("|run:/opt/node/bin/node --build-sea ", s_said);
}

void test_a_module_is_named_as_one(void)
{
    TEST_ASSERT_TRUE(built(s_main, s_output, 1));
    CLI_TEST_ASSERT_CONTAINS("\"mainFormat\": \"module\"", config_read());
}

void test_an_older_node_makes_a_blob_and_copies_itself_with_it(void)
{
    s_major = 22ULL;
    s_minor = 1ULL;
    TEST_ASSERT_TRUE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("|older|run:/opt/node/bin/node --experimental-sea-config ", s_said);
    CLI_TEST_ASSERT_CONTAINS("|copy:", s_said);
    CLI_TEST_ASSERT_CONTAINS("|Copying /opt/node/bin/node to ", s_printed);
    CLI_TEST_ASSERT_CONTAINS("|turned the fuse to 1", s_printed);
    const char *const config = config_read();
    CLI_TEST_ASSERT_CONTAINS("/out/app.blob\"", config);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = config, .cap = CLI_POOL_BYTES, .other = "mainFormat", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_TRUE(built(s_main, s_output, 1));
    CLI_TEST_ASSERT_CONTAINS("\"mainFormat\": \"module\"", config_read());
}

void test_a_node_before_twenty_makes_none(void)
{
    s_major = 19ULL;
    s_minor = 9ULL;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("Node 19.9 makes no single executable: Node 20 is the first that does", said_err());
}

void test_an_older_node_whose_steps_fail_makes_none(void)
{
    s_major = 24ULL;
    s_minor = 0ULL;
    s_older_goes = 0;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("no postject", said_err());
}

void test_a_node_whose_version_does_not_read_makes_none(void)
{
    s_version_reads = 0;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("no version", said_err());
}

void test_a_node_that_does_not_start_or_fails_says_why(void)
{
    s_node_starts = 0;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("node: no such file", said_err());
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_node_starts = 1;
    s_node_code = 3LL;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("node --build-sea ended with exit code: 3", said_err());
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_node_code = -9LL;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("node --build-sea ended with exit code: -9", said_err());
}

void test_a_blob_or_node_that_cannot_be_read_or_a_copy_that_fails_makes_none(void)
{
    s_major = 22ULL;
    s_minor = 1ULL;
    // the script is the first file read, the blob the second and node the third
    s_read_refused = 2u;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("app.blob", said_err());
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
    s_reads = 0u;
    s_read_refused = 3u;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("Cannot read /opt/node/bin/node", said_err());
    s_read_refused = 0u;
    s_copy_goes = 0;
    s_printed[0] = '\0';
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_printed, .cap = CLI_POOL_BYTES, .other = "fuse", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_sea_owner));
}

void test_an_output_with_no_extension_takes_the_systems(void)
{
    s_extension = "exe";
    TEST_ASSERT_TRUE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("app.exe", s_made);
    char named[CLI_PATH_MAX_LEN];
    joined("out/app.bin", named);
    TEST_ASSERT_TRUE(built(s_main, named, 0));
    TEST_ASSERT_EQUAL_STRING(named, s_made);
    joined("out/.hidden", named);
    TEST_ASSERT_TRUE(built(s_main, named, 0));
    CLI_TEST_ASSERT_CONTAINS(".hidden.exe", s_made);
    // an output with no folder lands in the working folder, and its configuration goes after the case
    TEST_ASSERT_TRUE(built(s_main, "plain", 0));
    (void)platform_file_removed("plain.sea.json");
    TEST_ASSERT_EQUAL_STRING("plain.exe", s_made);
    // an output that ends with its folder's slash names no file to take the extension
    VerbaLinea folder = {named, sizeof(named), 0ULL};
    mmgr_line_put(&folder, s_dir);
    mmgr_line_put(&folder, "/out/");
    (void)mmgr_line_finish(&folder);
    TEST_ASSERT_TRUE(built(s_main, named, 0));
    TEST_ASSERT_EQUAL_STRING(named, s_made);
}

void test_an_output_whose_folder_cannot_be_made_is_refused(void)
{
    cli_unity_file(s_dir, "file", "x");
    char under[CLI_PATH_MAX_LEN];
    joined("file/app", under);
    TEST_ASSERT_FALSE(built(s_main, under, 0));
    CLI_TEST_ASSERT_CONTAINS("Cannot create the folder ", said_err());
}

void test_a_configuration_that_cannot_be_written_is_refused(void)
{
    s_write_goes = 0;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    CLI_TEST_ASSERT_CONTAINS("Cannot write ", said_err());
    CLI_TEST_ASSERT_CONTAINS("app.sea.json", s_error);
}

void test_paths_too_long_for_the_configuration_are_refused(void)
{
    // a script and an output of quotes, each escaped to twice its length
    static char s_quoted[CLI_PATH_MAX_LEN];
    for (unsigned int at = 0u; at < (CLI_PATH_MAX_LEN - 16u); at += 1u)
    {
        s_quoted[at] = '"';
    }
    s_quoted[CLI_PATH_MAX_LEN - 16u] = '\0';
    s_fake_main = s_quoted;
    s_fake_text = "console.log(1);\n";
    TEST_ASSERT_FALSE(built(s_quoted, s_quoted, 0));
    CLI_TEST_ASSERT_CONTAINS("Cannot write ", said_err());
}

void test_no_cell_for_the_build_makes_none(void)
{
    s_refused = 1u;
    TEST_ASSERT_FALSE(built(s_main, s_output, 0));
    TEST_ASSERT_EQUAL_STRING("", s_said);
}
