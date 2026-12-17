// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_disasm_verify_steps.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/disasm_verify_steps.c
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/programs/disasm_verify.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// Whether the next run starts, and what it gives: its output, its errors, its exit and whether it ran past its time.
// Also the words and settings of the last run, each after a space, and how many runs started
static int s_run_starts;
static const char *s_run_out;
static const char *s_run_err;
static long long s_run_code;
static int s_run_stopped;
static char s_ran[512];
static unsigned int s_runs;
// whether the test finds bash, and the joined path from which no path fits, 0 for none
static int s_bash_found;
static unsigned int s_paths_fit;
static unsigned int s_paths;
// whether the names are beside the compiler
static int s_beside;
// The files the test reads, by path, NULL where it reads none: the script's source, the lifter's IR and the output.
// Also whether a write succeeds, and the path that the call wrote last and its bytes
static const char *s_source;
static const char *s_ir;
static const char *s_into;
static int s_writes;
static char s_written_path[256];
static char s_written[256];
// how many folders the test makes before it refuses the next, and how many each analysis of the case may make
static unsigned int s_folders;
static unsigned int s_folders_allowed;
// whether the read of the script's source fills the pool after it
static int s_fill_after_source;
// the functions that a non-GNU IR defines, and the names whose symbols the lister finds, each between spaces
static unsigned int s_defined;
static const char *s_known;

// `text` put after what `out` holds, which has room for `size`, ended
static void appended(char *out, unsigned long long size, const char *text)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = size});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out + at, .src = text, .cap = size - at});
}

// `text` in a cell of the runs' owner, as a run gives what it wrote, its size into `size`
static char *ran_text(const char *text, unsigned long long *size)
{
    *size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->persistent_buf_alloc(*size + 1ULL, g_cli_runs_owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = *size + 1ULL});
    return cell;
}

static int run_given(const CliWordsCtx *args)
{
    s_runs += 1u;
    s_ran[0] = '\0';
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        appended(s_ran, sizeof(s_ran), " ");
        appended(s_ran, sizeof(s_ran), args->words[at]);
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        appended(s_ran, sizeof(s_ran), " ");
        appended(s_ran, sizeof(s_ran), args->settings[at].name);
        appended(s_ran, sizeof(s_ran), "=");
        appended(s_ran, sizeof(s_ran), args->settings[at].value);
    }
    if (!s_run_starts)
    {
        mmgr_line_put(args->err_msg, "cannot start it");
        return 0;
    }
    args->run_result->out = ran_text(s_run_out, &args->run_result->out_size);
    args->run_result->err = ran_text(s_run_err, &args->run_result->err_size);
    args->run_result->code = s_run_code;
    args->run_result->stopped = s_run_stopped;
    return 1;
}

static void path_given(const CliToolchainsCountPathCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "/tools", .cap = args->size});
}

static int program_in_given(const CliToolchainsDirCfg *args)
{
    if (!s_beside)
    {
        return 0;
    }
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->dir);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->names[args->count - 1u]);
    (void)mmgr_line_finish(&line);
    return 1;
}

static int bash_given(const CliRunnerNameCfg *args)
{
    if (!s_bash_found)
    {
        mmgr_line_put(args->err_msg, "no bash");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "/bin/bash", .cap = CLI_PATH_MAX_LEN});
    return 1;
}

static int disasm_path_given(const CliDisasmVerifyCfg *args)
{
    s_paths += 1u;
    if ((s_paths_fit != 0u) && (s_paths >= s_paths_fit))
    {
        return 0;
    }
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; args->parts[at] != NULL; at += 1u)
    {
        mmgr_line_put(&line, args->parts[at]);
    }
    return mmgr_line_finish(&line) != 0ULL;
}

static int file_write_given(const CliPathBytesCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_written_path, .src = args->path, .cap = sizeof(s_written_path)});
    VerbaLinea line = {s_written, sizeof(s_written), 0ULL};
    mmgr_line_put_n(&line, args->bytes, args->size);
    (void)mmgr_line_finish(&line);
    return s_writes;
}

// the text that the test reads at `path`: the script's source, the IR or the output, by the end of the path
static const char *read_of(const char *path)
{
    const unsigned long long length = CLI_UNITY_LENGTH(path);
    if ((length > 5ULL) && cellul.eq(&(CatenaFinitaCfg){.src = path + length - 5ULL, .other = ".java", .cap = 6u}))
    {
        return s_source;
    }
    if ((length > 3ULL) && cellul.eq(&(CatenaFinitaCfg){.src = path + length - 3ULL, .other = ".ll", .cap = 4u}))
    {
        return s_ir;
    }
    return s_into;
}

static unsigned char *file_alloc_given(const CliPathCtx *args)
{
    const char *const text = read_of(args->path);
    if (text == NULL)
    {
        return NULL;
    }
    unsigned long long size = 0ULL;
    char *const cell = g_platform_guard->persistent_buf_alloc(CLI_UNITY_LENGTH(text) + 1ULL, args->owner);
    TEST_ASSERT_NOT_NULL(cell);
    size = CLI_UNITY_LENGTH(text);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = size + 1ULL});
    *args->size_pointer = size;
    if (s_fill_after_source && (text == s_source))
    {
        cli_unity_pool_filled(g_cli_programs_owner);
    }
    // Explicit cast gives the cell as the bytes that a read gives
    return (unsigned char *)cell;
}

static unsigned int defined_given(const CliDisasmVerifyIrSizeCfg *args)
{
    (void)args;
    return s_defined;
}

static int symbol_given(const CliDisasmVerifySizeTextCfg *args)
{
    char between[64];
    VerbaLinea line = {between, sizeof(between), 0ULL};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, args->name);
    mmgr_line_ch(&line, ' ');
    (void)mmgr_line_finish(&line);
    if (cellul.find(&(CatenaFinitaCfg){.src = s_known, .cap = CLI_POOL_BYTES, .other = between,
                                       .other_cap = CLI_POOL_BYTES}) == NULL)
    {
        return 0;
    }
    VerbaLinea symbol = {args->symbol_out, CLI_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&symbol, "_");
    mmgr_line_put(&symbol, args->name);
    (void)mmgr_line_finish(&symbol);
    return 1;
}

static int folder_given(const CliWordsErrMsgCtx *args)
{
    (void)args;
    if (s_folders == 0u)
    {
        return 0;
    }
    s_folders -= 1u;
    return 1;
}

static const CliWordsNs s_test_words = {.run_result_free = cli_run_result_free, .run_result_within = run_given};
static const CliToolchainsCountPathNs s_test_path = {.run_path = path_given};
static const CliToolchainsDirNs s_test_dir = {.program_in = program_in_given};
static const CliRunnerNameNs s_test_runner = {.bash = bash_given};
static const CliDisasmVerifyNs s_test_join = {.disasm_path = disasm_path_given};
static const CliPathBytesNs s_test_write = {.private_file_write = file_write_given};
static const CliPathNs s_test_read = {.file_alloc = file_alloc_given};
static const CliDisasmVerifyIrSizeNs s_test_defined = {.disasm_functions_define = defined_given};
static const CliDisasmVerifySizeTextNs s_test_symbol = {.disasm_symbol_get = symbol_given};
static const CliWordsErrMsgNs s_test_folder = {.private_folder_init = folder_given};

// the source compiled here, with the test's runs, PATH, programs, bash, paths, files, IR, symbols and folders
#define cli_words_internal s_test_words
#define cli_toolchains_count_path s_test_path
#define cli_toolchains_dir s_test_dir
#define cli_runner_name s_test_runner
#define cli_disasm_verify s_test_join
#define cli_path_bytes_internal s_test_write
#define cli_path_internal s_test_read
#define cli_disasm_verify_ir_size s_test_defined
#define cli_disasm_verify_size_text s_test_symbol
#define cli_words_err_msg_internal s_test_folder
#include "ui/cli/src/programs/disasm_verify_steps.c"
#undef cli_words_internal
#undef cli_toolchains_count_path
#undef cli_toolchains_dir
#undef cli_runner_name
#undef cli_disasm_verify
#undef cli_path_bytes_internal
#undef cli_path_internal
#undef cli_disasm_verify_ir_size
#undef cli_disasm_verify_size_text
#undef cli_words_err_msg_internal

// what a step says of why it failed
static char s_why[2048];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};

// the text of why the step failed, ended
static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

void setUp(void)
{
    cli_unity_begun();
    s_run_starts = 1;
    s_run_out = "";
    s_run_err = "";
    s_run_code = 0LL;
    s_run_stopped = 0;
    s_ran[0] = '\0';
    s_runs = 0u;
    s_bash_found = 1;
    s_paths_fit = 0u;
    s_paths = 0u;
    s_beside = 1;
    s_source = "class F {}";
    s_ir = NULL;
    s_into = NULL;
    s_writes = 1;
    s_written_path[0] = '\0';
    s_written[0] = '\0';
    s_folders_allowed = 2u;
    s_fill_after_source = 0;
    s_defined = 0u;
    s_known = "";
    s_err.at = 0ULL;
    s_why[0] = '\0';
    cli_disasm_steps_begin();
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_the_steps_run_with_the_toolchains_path(void)
{
    TEST_ASSERT_EQUAL_STRING("/tools", s_run_path);
}

void test_a_tool_beside_the_compiler_is_found_in_its_folder(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_adjacent, CliDisasmVerifyPathCfg, .path = path,
                                .compiler = "/usr/bin/clang",
                                .names_characters = (const char *const[]){"llvm-nm", "nm", NULL}, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("/usr/bin/nm", path);
}

void test_a_tool_not_beside_the_compiler_says_so(void)
{
    s_beside = 0;
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_adjacent, CliDisasmVerifyPathCfg, .path = path,
                                 .compiler = "/usr/bin/clang", .names_characters = (const char *const[]){"llvm-nm", NULL},
                                 .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("llvm-nm is not beside /usr/bin/clang", why_read());
}

void test_the_tree_builds_with_bash_its_script_and_the_compiler(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_build, CliDisasmVerifyCompilerCfg, .compiler = "/usr/bin/clang",
                                .err_msg = &s_err, .top = "/top", .target = "x86_64-linux"));
    TEST_ASSERT_EQUAL_STRING(" /bin/bash /top/ui/cli/build.sh x86_64-linux PATH=/tools CC=/usr/bin/clang", s_ran);
}

void test_a_build_with_no_bash_or_no_script_path_runs_nothing(void)
{
    s_bash_found = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_build, CliDisasmVerifyCompilerCfg, .compiler = "cc", .err_msg = &s_err,
                                 .top = "/top", .target = "t"));
    TEST_ASSERT_EQUAL_STRING("no bash", why_read());
    s_bash_found = 1;
    s_paths_fit = 1u;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_build, CliDisasmVerifyCompilerCfg, .compiler = "cc", .err_msg = &s_err,
                                 .top = "/top", .target = "t"));
    TEST_ASSERT_EQUAL_UINT(0u, s_runs);
}

void test_a_build_that_does_not_start_or_fails_says_why_with_its_errors(void)
{
    s_run_starts = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_build, CliDisasmVerifyCompilerCfg, .compiler = "cc", .err_msg = &s_err,
                                 .top = "/top", .target = "t"));
    TEST_ASSERT_EQUAL_STRING("cannot start it", why_read());
    s_err.at = 0ULL;
    s_run_starts = 1;
    s_run_code = 2LL;
    s_run_err = "error: no such file";
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_build, CliDisasmVerifyCompilerCfg, .compiler = "cc", .err_msg = &s_err,
                                 .top = "/top", .target = "t"));
    TEST_ASSERT_EQUAL_STRING("/bin/bash exited with code 2: error: no such file", why_read());
}

void test_a_step_that_times_out_or_a_signal_ends_says_so_with_its_errors_first_bytes(void)
{
    s_run_code = -1LL;
    s_run_stopped = 1;
    static char long_errors[1000];
    memor.set(&(MemoriaCfg){.dst = long_errors, .val = 'e', .bytes = 999u});
    long_errors[999] = '\0';
    s_run_err = long_errors;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_execute, CliDisasmVerifyCountErrMsgCfg, .program = "/p", .err_msg = &s_err));
    const char *const why = why_read();
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = why, .cap = CLI_POOL_BYTES, .other = "/p timed out: eee"}));
    TEST_ASSERT_EQUAL_UINT64(14ULL + 600ULL, s_err.at);
    s_err.at = 0ULL;
    s_run_stopped = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_execute, CliDisasmVerifyCountErrMsgCfg, .program = "/p", .err_msg = &s_err));
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = why_read(), .cap = CLI_POOL_BYTES, .other = "/p exited with code 0: "}));
}

void test_a_gnu_lifter_lists_the_object_and_its_list_is_the_ir(void)
{
    s_run_out = "T main\n";
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_lifted, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err, .gnu = 1,
                                .lifter = "nm", .object = "/w/m.o"));
    TEST_ASSERT_EQUAL_STRING(" nm -list /w/m.o PATH=/tools", s_ran);
    TEST_ASSERT_EQUAL_STRING("/w/m.ll", s_written_path);
    TEST_ASSERT_EQUAL_STRING("T main\n", s_written);
}

void test_a_gnu_list_that_cannot_be_written_says_so(void)
{
    s_writes = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_lifted, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err, .gnu = 1,
                                 .lifter = "nm", .object = "/w/m.o"));
    TEST_ASSERT_EQUAL_STRING("/w/m.ll: cannot write it", why_read());
}

void test_an_llvm_lifter_writes_the_ir_itself(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_lifted, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err, .gnu = 0,
                                .lifter = "llvm-dis", .object = "/w/m.o"));
    TEST_ASSERT_EQUAL_STRING(" llvm-dis /w/m.o -o /w/m.ll PATH=/tools", s_ran);
    TEST_ASSERT_EQUAL_STRING("", s_written_path);
    s_run_starts = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_lifted, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err, .gnu = 0,
                                 .lifter = "llvm-dis", .object = "/w/m.o"));
}

void test_the_functions_of_a_gnu_list_are_its_t_symbols_up_to_the_room(void)
{
    static char list[512];
    VerbaLinea line = {list, sizeof(list), 0ULL};
    mmgr_line_put(&line, "T main\nt local\nT \nT ");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'x');
    }
    mmgr_line_put(&line, "\nT helper\nT third");
    (void)mmgr_line_finish(&line);
    s_ir = list;
    char names[2][CLI_NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_disasm_functions, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .names = names,
                                          .capacity = 2u, .err_msg = &s_err, .gnu = 1));
    TEST_ASSERT_EQUAL_STRING("main", names[0]);
    TEST_ASSERT_EQUAL_STRING("helper", names[1]);
    // counted alone, every one counts
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(cli_disasm_functions, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .names = NULL,
                                          .capacity = 0u, .err_msg = &s_err, .gnu = 1));
}

void test_the_functions_of_llvm_ir_are_those_it_defines(void)
{
    s_ir = "define void @f() {}";
    s_defined = 4u;
    char names[4][CLI_NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_CALL(cli_disasm_functions, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .names = names,
                                          .capacity = 4u, .err_msg = &s_err, .gnu = 0));
}

void test_ir_that_is_not_there_or_defines_no_function_says_so(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_disasm_functions, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err,
                                          .gnu = 0));
    TEST_ASSERT_EQUAL_STRING("/w/m.ll was not written by the lifter", why_read());
    s_err.at = 0ULL;
    s_ir = "";
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_disasm_functions, CliDisasmVerifyIrCfg, .ir = "/w/m.ll", .err_msg = &s_err,
                                          .gnu = 0));
    TEST_ASSERT_EQUAL_STRING(cli_message("disasm-verify-steps.module-defines-no-function"), why_read());
}

void test_the_symbols_of_the_functions_are_found_in_the_listers_output(void)
{
    s_known = " main helper ";
    const char names[3][CLI_NAME_MAX_LEN] = {"main", "gone", "helper"};
    char symbols[3][CLI_NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_disasm_symbols, CliDisasmVerifyCountErrMsgListerCfg, .count = 3u,
                                          .err_msg = &s_err, .lister = "nm", .program = "/p", .names_callback = names,
                                          .symbols_callback = symbols));
    TEST_ASSERT_EQUAL_STRING(" nm --defined-only /p PATH=/tools", s_ran);
    TEST_ASSERT_EQUAL_STRING("_main", symbols[0]);
    TEST_ASSERT_EQUAL_STRING("", symbols[1]);
    TEST_ASSERT_EQUAL_STRING("_helper", symbols[2]);
    s_run_starts = 0;
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_disasm_symbols, CliDisasmVerifyCountErrMsgListerCfg, .count = 3u,
                                          .err_msg = &s_err, .lister = "nm", .program = "/p", .names_callback = names,
                                          .symbols_callback = symbols));
}

void test_the_disassembler_reads_the_symbols_found_into_its_file(void)
{
    const char symbols[3][CLI_NAME_MAX_LEN] = {"_main", "", "_helper"};
    s_run_out = "main:\n ret\n";
    CliRunResult *const run_result =
        EMBED_CALL(cli_disasm_disassemble, CliDisasmVerifyCountErrMsgCfg, .count = 3u, .err_msg = &s_err,
                   .program = "/p", .disassembler = "objdump", .symbols = symbols, .into = "/w/d.txt");
    TEST_ASSERT_NOT_NULL(run_result);
    TEST_ASSERT_EQUAL_STRING(" objdump -d -M intel --disassemble-symbols=_main,_helper /p PATH=/tools", s_ran);
    TEST_ASSERT_EQUAL_STRING("/w/d.txt", s_written_path);
    TEST_ASSERT_EQUAL_STRING("main:\n ret\n", s_written);
    EMBED_CALL(cli_run_result_free, CliWordsCtx, .run_result = run_result);
    s_run_starts = 0;
    TEST_ASSERT_NULL(EMBED_CALL(cli_disasm_disassemble, CliDisasmVerifyCountErrMsgCfg, .count = 3u, .err_msg = &s_err,
                                .program = "/p", .disassembler = "objdump", .symbols = symbols, .into = "/w/d.txt"));
}

void test_a_disassembly_with_no_room_for_its_list_says_so(void)
{
    const char symbols[1][CLI_NAME_MAX_LEN] = {"_main"};
    cli_unity_pool_filled(g_cli_programs_owner);
    TEST_ASSERT_NULL(EMBED_CALL(cli_disasm_disassemble, CliDisasmVerifyCountErrMsgCfg, .count = 1u, .err_msg = &s_err,
                                .program = "/p", .disassembler = "objdump", .symbols = symbols, .into = "/w/d.txt"));
    TEST_ASSERT_EQUAL_STRING(cli_message("disasm-verify-steps.not-enough-memory-symbol"), why_read());
}

// Ghidra's analysis of the symbols in `folder`: what it read, its size into `size`
static const unsigned char *ghidra(const char (*symbols)[CLI_NAME_MAX_LEN], unsigned int count, unsigned long long *size)
{
    s_folders = s_folders_allowed;
    return EMBED_CALL(cli_disasm_ghidra, CliDisasmVerifyCountCfg, .count = count, .err_msg = &s_err, .top = "/top",
                      .program = "/p", .symbols = symbols, .into = "/w/g.txt", .analyzer = "analyzeHeadless",
                      .loader = (const char *const[]){"-loader", "ElfLoader", NULL}, .folder = "/w",
                      .size_pointer = size);
}

void test_ghidra_analyzes_the_program_with_the_plugins_script_and_the_names(void)
{
    s_into = "main: ret";
    const char symbols[2][CLI_NAME_MAX_LEN] = {"_main", ""};
    unsigned long long size = 0ULL;
    const unsigned char *const text = ghidra(symbols, 2u, &size);
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_EQUAL_UINT64(9ULL, size);
    TEST_ASSERT_EQUAL_STRING(" analyzeHeadless /w/ghidra_project verify -import /p -loader ElfLoader -overwrite "
                             "-deleteProject -noanalysis -scriptPath /w/ghidra_scripts -postScript "
                             "FunctionsDisassembled.java /w/functions.txt /w/g.txt PATH=/tools",
                             s_ran);
    // the output emptied before the run
    TEST_ASSERT_EQUAL_STRING("/w/g.txt", s_written_path);
    TEST_ASSERT_EQUAL_STRING("", s_written);
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_programs_owner);
}

void test_ghidras_paths_that_do_not_fit_say_so(void)
{
    const char symbols[1][CLI_NAME_MAX_LEN] = {"_main"};
    unsigned long long size = 0ULL;
    for (unsigned int fit = 1u; fit <= 5u; fit += 1u)
    {
        s_paths = 0u;
        s_paths_fit = fit;
        s_err.at = 0ULL;
        TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
        TEST_ASSERT_EQUAL_STRING(cli_message("disasm-verify-steps.loop-s-paths-do"), why_read());
    }
}

void test_ghidra_with_no_plugin_script_says_so(void)
{
    s_source = NULL;
    const char symbols[1][CLI_NAME_MAX_LEN] = {"_main"};
    unsigned long long size = 0ULL;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    TEST_ASSERT_EQUAL_STRING("/top/ui/plugins/ghidra/FunctionsDisassembled.java: cannot read it", why_read());
}

void test_ghidra_whose_folders_or_names_cannot_be_written_says_so(void)
{
    const char symbols[1][CLI_NAME_MAX_LEN] = {"_main"};
    unsigned long long size = 0ULL;
    s_folders_allowed = 0u;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    TEST_ASSERT_EQUAL_STRING("cannot write the script and the names under /w", why_read());
    s_err.at = 0ULL;
    // the scripts' folder made, and the project's refused
    s_folders_allowed = 1u;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    s_err.at = 0ULL;
    s_folders_allowed = 2u;
    s_writes = 0;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    TEST_ASSERT_EQUAL_STRING("cannot write the script and the names under /w", why_read());
    TEST_ASSERT_EQUAL_UINT(0u, s_runs);
}

void test_ghidra_with_no_room_for_its_names_says_so(void)
{
    const char symbols[8][CLI_NAME_MAX_LEN] = {"_a", "_b", "_c", "_d", "_e", "_f", "_g", "_h"};
    unsigned long long size = 0ULL;
    s_fill_after_source = 1;
    TEST_ASSERT_NULL(ghidra(symbols, 8u, &size));
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING(cli_message("disasm-verify-steps.not-enough-memory-name"), why_read());
}

void test_ghidra_that_does_not_run_or_writes_nothing_says_so(void)
{
    const char symbols[1][CLI_NAME_MAX_LEN] = {"_main"};
    unsigned long long size = 0ULL;
    s_run_starts = 0;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    s_run_starts = 1;
    s_err.at = 0ULL;
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    TEST_ASSERT_EQUAL_STRING(
        "Ghidra's script wrote nothing to /w/g.txt: the analyzer's log in the run's errors explains why", why_read());
    s_err.at = 0ULL;
    s_into = "";
    TEST_ASSERT_NULL(ghidra(symbols, 1u, &size));
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = why_read(), .cap = CLI_POOL_BYTES, .other = "Ghidra's script wrote"}));
}

void test_the_program_executes_with_help(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_execute, CliDisasmVerifyCountErrMsgCfg, .program = "/p", .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" /p help PATH=/tools", s_ran);
    s_run_starts = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_execute, CliDisasmVerifyCountErrMsgCfg, .program = "/p", .err_msg = &s_err));
}

void test_a_compiler_named_with_no_folder_has_no_tool_beside_it(void)
{
    char path[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(EMBED_CALL(cli_disasm_adjacent, CliDisasmVerifyPathCfg, .path = path, .compiler = "clang",
                                 .names_characters = (const char *const[]){"nm", NULL}, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("nm is not beside clang", why_read());
}
