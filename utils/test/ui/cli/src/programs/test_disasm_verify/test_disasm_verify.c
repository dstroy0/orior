// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_disasm_verify.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/disasm_verify.c
#include "includes/base/pool/pool.h"
#include "includes/develop/executables/executables.h"
#include "includes/develop/runner/runner.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/programs/disasm_verify.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// The tree's top that the search finds, EMBED_NULL for none, and the text of bin_names.tsv there, EMBED_NULL for none
static const char *s_top;
static const char *s_bin_names;
// the tool whose program the test does not find, and the name not beside the compiler, each "" for none
static const char *s_tool_missing;
static const char *s_beside_missing;
// whether the test makes the loop's folder, whether the build and the lift succeed, and whether the program runs
static int s_folder_made;
static int s_built;
static int s_lifted;
static int s_executes;
// the functions that the lift counts and gives, their count, and whether the count fills the pool after it
static const char *s_names[4];
static unsigned int s_counted;
static int s_fill_on_count;
// the names that the call gave the lister, each after a space, and whether it finds their symbols
static char s_listed[256];
static int s_symbols_found;
// whether the disassembler and Ghidra read, and whether Ghidra's read fills the pool after it
static int s_disassembles;
static int s_ghidra_reads;
static int s_fill_on_ghidra;
// what the call gave the steps: the compiler, the target, the object and the IR, each after a space
static char s_given[1024];
// the lines that the command wrote to its output and to its errors, each after a newline
static char s_out[2048];
static char s_errors[1024];

// `text` put after what `out` holds, which has room for `size`, ended
static void appended(char *out, unsigned long long size, const char *text)
{
    const unsigned long long at = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = size});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = out + at, .src = text, .cap = size - at});
}

// `text` in a cell of `owner`, its size into `size`
static char *cell_of(const char *text, unsigned long long *size, const CellOwner *owner)
{
    *size = CLI_UNITY_LENGTH(text);
    char *const cell = g_platform_guard->persistent_buf_alloc(*size + 1ULL, owner);
    TEST_ASSERT_NOT_NULL(cell);
    memor.cpy(&(MemoriaCfg){.dst = cell, .src = text, .bytes = *size + 1ULL});
    return cell;
}

static int tree_given(const TreeCtx *args)
{
    if (s_top == EMBED_NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tree, .src = s_top, .cap = PATH_MAX_LEN});
    return 1;
}

static unsigned char *file_given(const CommandLinePathCtx *args)
{
    if (s_bin_names == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // Explicit cast gives the cell as the bytes that a read gives
    return (unsigned char *)cell_of(s_bin_names, args->size_pointer, args->owner);
}

static int program_given(const ExecutablesToolCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->tool, .other = s_tool_missing, .cap = NAME_MAX_LEN}))
    {
        mmgr_line_put(args->err_msg, "no ");
        mmgr_line_put(args->err_msg, args->name);
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "/opt/");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    return 1;
}

static int adjacent_given(const CliDisasmVerifyPathCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->names_characters[0], .other = s_beside_missing, .cap = 256u}))
    {
        mmgr_line_put(args->err_msg, args->names_characters[0]);
        mmgr_line_put(args->err_msg, " is not beside");
        return 0;
    }
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, "/usr/bin/");
    mmgr_line_put(&line, args->names_characters[0]);
    (void)mmgr_line_finish(&line);
    return 1;
}

static int folder_given(const WordsErrMsgCtx *args)
{
    (void)args;
    return s_folder_made;
}

static int build_given(const CliDisasmVerifyCompilerCfg *args)
{
    appended(s_given, EMBED_SIZEOF(s_given), " ");
    appended(s_given, EMBED_SIZEOF(s_given), args->compiler);
    appended(s_given, EMBED_SIZEOF(s_given), " ");
    appended(s_given, EMBED_SIZEOF(s_given), args->target);
    if (!s_built)
    {
        mmgr_line_put(args->err_msg, "the build failed");
    }
    return s_built;
}

static int lifted_given(const CliDisasmVerifyIrCfg *args)
{
    appended(s_given, EMBED_SIZEOF(s_given), args->gnu ? " gnu " : " llvm ");
    appended(s_given, EMBED_SIZEOF(s_given), args->object);
    appended(s_given, EMBED_SIZEOF(s_given), " ");
    appended(s_given, EMBED_SIZEOF(s_given), args->ir);
    if (!s_lifted)
    {
        mmgr_line_put(args->err_msg, "the lift failed");
    }
    return s_lifted;
}

static unsigned int functions_given(const CliDisasmVerifyIrCfg *args)
{
    if (args->names == EMBED_NULL)
    {
        if (s_fill_on_count)
        {
            cli_unity_pool_filled(g_programs_owner);
        }
        return s_counted;
    }
    for (unsigned int at = 0u; (at < s_counted) && (at < args->capacity); at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->names[at], .src = s_names[at], .cap = NAME_MAX_LEN});
    }
    return s_counted;
}

static unsigned int symbols_given(const CliDisasmVerifyCountErrMsgListerCfg *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        appended(s_listed, EMBED_SIZEOF(s_listed), " ");
        appended(s_listed, EMBED_SIZEOF(s_listed), args->names_callback[at]);
        VerbaLinea symbol = {args->symbols_callback[at], NAME_MAX_LEN, 0ULL};
        if (s_symbols_found && (args->names_callback[at][0] != 'x'))
        {
            mmgr_line_ch(&symbol, '_');
            mmgr_line_put(&symbol, args->names_callback[at]);
        }
        (void)mmgr_line_finish(&symbol);
    }
    return s_symbols_found ? args->count : 0u;
}

// whether a program that does not run gives a reason past the room of any reason, as a long path and its errors do
static int s_reason_long;

static int execute_given(const CliDisasmVerifyCountErrMsgCfg *args)
{
    if (!s_executes)
    {
        mmgr_line_put(args->err_msg, "the program crashed");
    }
    for (unsigned int at = 0u; s_reason_long && (at <= ERR_MSG_MAX_LEN); at += 1u)
    {
        mmgr_line_ch(args->err_msg, 'x');
    }
    return s_executes;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses one temporary cell of `s_refused_size` bytes. It refuses the cell after
// `s_refused_after` others of its size, as another thread fills the pool between two takes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;
static unsigned int s_refused_after;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    if ((s_refused_size != 0u) && (size == s_refused_size))
    {
        if (s_refused_after == 0u)
        {
            return EMBED_NULL;
        }
        s_refused_after -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

static RunResult *disassemble_given(const CliDisasmVerifyCountErrMsgCfg *args)
{
    if (!s_disassembles)
    {
        mmgr_line_put(args->err_msg, "objdump failed");
        return EMBED_NULL;
    }
    RunResult *const run_result = run_result_alloc();
    run_result->out = cell_of("objdump", &run_result->out_size, g_runs_owner);
    run_result->err = cell_of("", &run_result->err_size, g_runs_owner);
    return run_result;
}

static const unsigned char *ghidra_given(const CliDisasmVerifyCountCfg *args)
{
    if (!s_ghidra_reads)
    {
        mmgr_line_put(args->err_msg, "ghidra failed");
        return EMBED_NULL;
    }
    char *const text = cell_of("ghidra", args->size_pointer, g_programs_owner);
    if (s_fill_on_ghidra)
    {
        cli_unity_pool_filled(g_programs_owner);
    }
    // Explicit cast gives the cell as the bytes that a read gives
    return (const unsigned char *)text;
}

// A reading of a function by its symbol. The symbol _same reads two instructions alike, and _differ two that differ at
// the second. The symbol _none reads none from Ghidra, and _short one instruction to the other's two
static void reading(CliDisasmReadState *read_state, const char *symbol, int ghidra)
{
    const int none = ghidra && cellul.eq(&(CatenaFinitaCfg){.src = symbol, .other = "_none", .cap = 16u});
    const int short_one = !ghidra && cellul.eq(&(CatenaFinitaCfg){.src = symbol, .other = "_short", .cap = 16u});
    const int differs = ghidra && cellul.eq(&(CatenaFinitaCfg){.src = symbol, .other = "_differ", .cap = 16u});
    read_state->count = none ? 0u : (short_one ? 1u : 2u);
    for (unsigned int at = 0u; at < read_state->count; at += 1u)
    {
        read_state->instruction[at].address = 0x1000ULL + (at * 4ULL) + (ghidra ? 0x10ULL : 0ULL);
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = read_state->instruction[at].mnemonic,
                                             .src = (differs && (at == 1u)) ? "ret" : "nop",
                                             .cap = CLI_DISASM_MNEMONIC});
    }
}

static int objdump_read_given(const CliDisasmVerifySizeCfg *args)
{
    reading(args->read_state, args->symbol, 0);
    return 1;
}

static int ghidra_read_given(const CliDisasmVerifySizeCfg *args)
{
    reading(args->read_state, args->symbol, 1);
    return 1;
}

static int same_given(const CliDisasmVerifyOneCfg *args)
{
    const int same = (args->one->count == args->other->count) && (args->one->count > 0u) &&
                     cellul.eq(&(CatenaFinitaCfg){
                         .src = args->other->instruction[1].mnemonic, .other = "nop", .cap = CLI_DISASM_MNEMONIC});
    // where the readings differ: past both readings for a short one, else at the second
    *args->at = (args->one->count == 1u) ? 5u : 1u;
    *args->other_at = (args->one->count == 1u) ? 5u : 1u;
    return same;
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    appended(s_errors, EMBED_SIZEOF(s_errors), "\n");
    appended(s_errors, EMBED_SIZEOF(s_errors), args->text);
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    appended(s_out, EMBED_SIZEOF(s_out), "\n");
    VerbaLinea line = {s_out, EMBED_SIZEOF(s_out), CLI_UNITY_LENGTH(s_out)};
    mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
}

static void steps_begin_given(void)
{
}

static const TreeNs s_test_tree = {.tree_find = tree_given};
static const PathNs s_test_file = {.file_alloc = file_given};
static const ExecutablesToolNs s_test_tool = {.program = program_given};
static const CliDisasmVerifyPathNs s_test_adjacent = {.disasm_adjacent = adjacent_given};
static const WordsErrMsgNs s_test_folder = {.private_folder_init = folder_given};
static const CliDisasmVerifyCompilerNs s_test_build = {.disasm_build = build_given};
static const CliDisasmVerifyIrNs s_test_ir = {.disasm_lifted = lifted_given, .disasm_functions = functions_given};
static const CliDisasmVerifyCountErrMsgListerNs s_test_symbols = {.disasm_symbols = symbols_given};
static const CliDisasmVerifyCountErrMsgNs s_test_runs = {.disasm_disassemble = disassemble_given,
                                                         .disasm_execute = execute_given};
static const CliDisasmVerifyCountNs s_test_ghidra = {.disasm_ghidra = ghidra_given};
static const CliDisasmVerifySizeNs s_test_read = {.disasm_objdump_read = objdump_read_given,
                                                  .disasm_ghidra_read = ghidra_read_given};
static const CliDisasmVerifyOneNs s_test_same = {.disasm_same = same_given};
static const CommandLineNsTable s_test_err = {.err = err_given};
static const CommandLineTextSizeNs s_test_out = {.out_line = out_line_given};

// whether the source's parts are the tree's own, for the loop over a real module, else the test's
static int s_tree_own;

// The source compiled here, with the test's tree, files, programs, folder, steps, readings, output and guard. Each
// name reads the tree's own part where s_tree_own holds 1: a macro's own name in its body stays the tree's
#define g_platform_guard s_test_guard
#define tree_internal (*(s_tree_own ? &tree_internal : &s_test_tree))
#define path_internal (*(s_tree_own ? &path_internal : &s_test_file))
#define executables_tool (*(s_tree_own ? &executables_tool : &s_test_tool))
#define cli_disasm_verify_path (*(s_tree_own ? &cli_disasm_verify_path : &s_test_adjacent))
#define words_err_msg_internal (*(s_tree_own ? &words_err_msg_internal : &s_test_folder))
#define cli_disasm_verify_compiler (*(s_tree_own ? &cli_disasm_verify_compiler : &s_test_build))
#define cli_disasm_verify_ir (*(s_tree_own ? &cli_disasm_verify_ir : &s_test_ir))
#define cli_disasm_verify_count_err_msg_lister                                                                         \
    (*(s_tree_own ? &cli_disasm_verify_count_err_msg_lister : &s_test_symbols))
#define cli_disasm_verify_count_err_msg (*(s_tree_own ? &cli_disasm_verify_count_err_msg : &s_test_runs))
#define cli_disasm_verify_count (*(s_tree_own ? &cli_disasm_verify_count : &s_test_ghidra))
#define cli_disasm_verify_size (*(s_tree_own ? &cli_disasm_verify_size : &s_test_read))
#define cli_disasm_verify_one (*(s_tree_own ? &cli_disasm_verify_one : &s_test_same))
#define command_line_internal (*(s_tree_own ? &command_line_internal : &s_test_err))
#define command_line_text_size_internal (*(s_tree_own ? &command_line_text_size_internal : &s_test_out))
#define cli_disasm_steps_begin (s_tree_own ? cli_disasm_steps_begin : steps_begin_given)
#include "ui/cli/src/programs/disasm_verify.c"
#undef g_platform_guard
#undef tree_internal
#undef path_internal
#undef executables_tool
#undef cli_disasm_verify_path
#undef words_err_msg_internal
#undef cli_disasm_verify_compiler
#undef cli_disasm_verify_ir
#undef cli_disasm_verify_count_err_msg_lister
#undef cli_disasm_verify_count_err_msg
#undef cli_disasm_verify_count
#undef cli_disasm_verify_size
#undef cli_disasm_verify_one
#undef command_line_internal
#undef command_line_text_size_internal
#undef cli_disasm_steps_begin

// the command run with its words: its code
static int verified(const char *const *words, unsigned int count)
{
    return EMBED_CALL(cli_disasm_verify_words, CliDisasmVerifyWordsCfg, .words = words, .count = count);
}

// the command run on module a.c with no flag: its code
static int verified_alone(void)
{
    return verified((const char *const[]){"ui/a.c"}, 1u);
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_refused_after = 0u;
    s_tree_own = 0;
    s_reason_long = 0;
    s_top = "/top";
    s_bin_names = "gui\twin\ncli\timp\r\n";
    s_tool_missing = "";
    s_beside_missing = "";
    s_folder_made = 1;
    s_built = 1;
    s_lifted = 1;
    s_executes = 1;
    s_names[0] = "same";
    s_names[1] = "differ";
    s_names[2] = "none";
    s_names[3] = "short";
    s_counted = 4u;
    s_fill_on_count = 0;
    s_listed[0] = '\0';
    s_symbols_found = 1;
    s_disassembles = 1;
    s_ghidra_reads = 1;
    s_fill_on_ghidra = 0;
    s_given[0] = '\0';
    s_out[0] = '\0';
    s_errors[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_command_of_flags_alone_gives_its_usage(void)
{
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified((const char *const[]){"--toolchain", "gcc"}, 2u));
    TEST_ASSERT_EQUAL_STRING("\nUsage: disasm-verify <module> [--function <name>] [--toolchain <name>] [--target "
                             "<triple>]",
                             s_errors);
}

void test_a_toolchain_no_one_knows_names_those_there_are(void)
{
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified((const char *const[]){"a.c", "--toolchain", "msvc"}, 3u));
    TEST_ASSERT_EQUAL_STRING("\ndisasm-verify reads through llvm, gcc or apple, not msvc", s_errors);
}

void test_no_tree_or_no_command_line_in_its_names_is_no_project(void)
{
    const char *const message = command_line_message("disasm-verify.no-project");
    s_top = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    s_top = "/top";
    s_bin_names = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    // a row whose name is past a name's room, and a line too short to be a row
    static char long_row[300];
    VerbaLinea line = {long_row, EMBED_SIZEOF(long_row), 0ULL};
    mmgr_line_put(&line, "cli\n\ncli\t");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    (void)mmgr_line_finish(&line);
    s_bin_names = long_row;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    char expected[512];
    VerbaLinea three = {expected, EMBED_SIZEOF(expected), 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_ch(&three, '\n');
        mmgr_line_put(&three, message);
    }
    (void)mmgr_line_finish(&three);
    TEST_ASSERT_EQUAL_STRING(expected, s_errors);
}

void test_a_top_too_long_for_its_names_path_is_no_project(void)
{
    static char top[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = top, .val = 't', .bytes = PATH_MAX_LEN});
    top[0] = '/';
    top[PATH_MAX_LEN] = '\0';
    s_top = top;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = s_errors, .cap = EMBED_SIZEOF(s_errors), .other = "No orior project", .other_cap = POOL_BYTES}) !=
        EMBED_NULL);
}

void test_each_program_not_found_says_why(void)
{
    const char *const tools[2] = {"llvm", "ghidra"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        s_tool_missing = tools[at];
        s_errors[0] = '\0';
        TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
        TEST_ASSERT_TRUE(
            cellul.starts(&(CatenaFinitaCfg){.src = s_errors, .cap = EMBED_SIZEOF(s_errors), .other = "\nno "}));
    }
    s_tool_missing = "";
    const char *const beside[3] = {"llvm-dis", "llvm-nm", "llvm-objdump"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_beside_missing = beside[at];
        s_errors[0] = '\0';
        TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
        TEST_ASSERT_TRUE(
            cellul.find(&(CatenaFinitaCfg){
                .src = s_errors, .cap = EMBED_SIZEOF(s_errors), .other = beside[at], .other_cap = POOL_BYTES}) !=
            EMBED_NULL);
    }
}

void test_the_loops_paths_too_long_or_its_folder_not_made_say_so(void)
{
    const char *const message = command_line_message("disasm-verify.paths-loop-too-long");
    // the module's path past the room of the object's path
    static char module[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = module, .val = 'm', .bytes = PATH_MAX_LEN});
    module[PATH_MAX_LEN] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified((const char *const[]){module}, 1u));
    // With a target of one byte, the folder's path is the longest. The folder past its room, the IR's name past it,
    // and Ghidra's text past it, each with the paths before it in their room
    const unsigned long long folder_head = CLI_UNITY_LENGTH("/top/build/harness/disasm_verify/");
    const unsigned long long folders[3] = {PATH_MAX_LEN, PATH_MAX_LEN - 10u, PATH_MAX_LEN - 11u};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        memor.set(&(MemoriaCfg){.dst = module, .val = 'm', .bytes = PATH_MAX_LEN});
        module[folders[at] - folder_head] = '\0';
        TEST_ASSERT_EQUAL_INT(NO_CODE, verified((const char *const[]){module, "--target", "t"}, 3u));
    }
    // a command line's name past the program's path, with a short module
    static char names[PATH_MAX_LEN];
    VerbaLinea line = {names, EMBED_SIZEOF(names), 0ULL};
    mmgr_line_put(&line, "cli\t");
    for (unsigned int at = 0u; at < NAME_MAX_LEN - 1u; at += 1u)
    {
        mmgr_line_ch(&line, 'c');
    }
    (void)mmgr_line_finish(&line);
    static char top[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = top, .val = 't', .bytes = PATH_MAX_LEN - 200u});
    top[0] = '/';
    top[PATH_MAX_LEN - 200u] = '\0';
    s_top = top;
    s_bin_names = names;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified((const char *const[]){"a.c"}, 1u));
    s_top = "/top";
    s_bin_names = "cli\timp";
    s_folder_made = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    char expected[1024];
    VerbaLinea five = {expected, EMBED_SIZEOF(expected), 0ULL};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        mmgr_line_ch(&five, '\n');
        mmgr_line_put(&five, message);
    }
    (void)mmgr_line_finish(&five);
    TEST_ASSERT_EQUAL_STRING(expected, s_errors);
}

void test_a_build_or_lift_that_fails_or_counts_no_function_says_why(void)
{
    s_built = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    s_built = 1;
    s_lifted = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    s_lifted = 1;
    s_counted = 0u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nthe build failed\nthe lift failed\n", s_errors);
}

void test_a_count_with_no_room_for_the_names_says_so(void)
{
    s_fill_on_count = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING("\nnot enough memory for the function names", s_errors);
}

void test_a_program_with_none_of_the_functions_or_that_does_not_run_says_why(void)
{
    s_symbols_found = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nThe program contains none of the functions of the module", s_errors);
    s_symbols_found = 1;
    s_executes = 0;
    s_errors[0] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nthe program crashed", s_errors);
}

void test_a_program_whose_reason_passes_its_room_says_that_none_of_the_functions_ran(void)
{
    s_executes = 0;
    s_reason_long = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING(command_line_message("disasm-verify.no-functions"), s_errors + 1);
}

void test_a_second_reading_that_finds_no_cell_after_the_first_did_says_why(void)
{
    s_refused_size = CLI_DISASM_INSTRUCTIONS * EMBED_SIZEOF(CliDisasmInstruction);
    s_refused_after = 1u;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nNot enough memory for the readings", s_errors);
}

void test_the_loop_reads_each_function_and_writes_its_row_and_the_code_says_whether_any_differ(void)
{
    TEST_ASSERT_EQUAL_INT(1, verified((const char *const[]){"/top/ui/a.c", "--target", "aarch64-linux"}, 3u));
    TEST_ASSERT_EQUAL_STRING(" /opt/clang aarch64-linux llvm /top/build/cli/aarch64-linux/objects/ui__a.c.o "
                             "/top/build/harness/disasm_verify/ui__a.c/module.ll",
                             s_given);
    TEST_ASSERT_EQUAL_STRING(" same differ none short", s_listed);
    TEST_ASSERT_EQUAL_STRING("\n_same\t2\t2\tsame"
                             "\n_differ\t2\t2\tdiffer at 1: 0x1004 nop against 1: 0x1014 ret"
                             "\n_none\t2\t0\tGhidra found no function"
                             "\n_short\t1\t2\tdiffer at 5",
                             s_out);
    TEST_ASSERT_EQUAL_STRING("", s_errors);
}

void test_the_functions_named_alone_are_read_and_a_symbol_not_found_is_passed_over(void)
{
    s_names[1] = "xgone";
    TEST_ASSERT_EQUAL_INT(0, verified((const char *const[]){"/elsewhere/a.c", "--function", "same", "--function",
                                                            "xgone", "--toolchain", "gcc"},
                                      7u));
    TEST_ASSERT_EQUAL_STRING(" same xgone", s_listed);
    TEST_ASSERT_EQUAL_STRING("\n_same\t2\t2\tsame", s_out);
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){.src = s_given,
                                                    .cap = EMBED_SIZEOF(s_given),
                                                    .other = " gnu /top/build/cli/x86_64-unknown-linux-gnu/objects/"
                                                             "__elsewhere__a.c.o",
                                                    .other_cap = POOL_BYTES}) != EMBED_NULL);
}

void test_a_module_beside_the_top_and_a_flag_with_no_value_are_modules(void)
{
    TEST_ASSERT_EQUAL_INT(1, verified((const char *const[]){"/topx/a.c", "--toolchain", "apple"}, 3u));
    TEST_ASSERT_TRUE(cellul.find(&(CatenaFinitaCfg){.src = s_given,
                                                    .cap = EMBED_SIZEOF(s_given),
                                                    .other = "/objects/__topx__a.c.o",
                                                    .other_cap = POOL_BYTES}) != EMBED_NULL);
    s_given[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, verified((const char *const[]){"ui/a.c", "--function"}, 2u));
    TEST_ASSERT_TRUE(
        cellul.find(&(CatenaFinitaCfg){
            .src = s_given, .cap = EMBED_SIZEOF(s_given), .other = "/objects/--function.o", .other_cap = POOL_BYTES}) !=
        EMBED_NULL);
}

void test_more_functions_named_than_the_loop_holds_keep_its_max(void)
{
    static const char *words[1u + (2u * (CLI_DISASM_FUNCTIONS + 2u))];
    words[0] = "ui/a.c";
    for (unsigned int at = 0u; at < CLI_DISASM_FUNCTIONS + 2u; at += 1u)
    {
        words[1u + (2u * at)] = "--function";
        words[2u + (2u * at)] = "same";
    }
    TEST_ASSERT_EQUAL_INT(0, verified(words, 1u + (2u * (CLI_DISASM_FUNCTIONS + 2u))));
}

void test_a_reading_that_fails_or_finds_no_room_says_why(void)
{
    s_disassembles = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nobjdump failed", s_errors);
    s_disassembles = 1;
    s_ghidra_reads = 0;
    s_errors[0] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    TEST_ASSERT_EQUAL_STRING("\nghidra failed", s_errors);
    s_ghidra_reads = 1;
    s_fill_on_ghidra = 1;
    s_errors[0] = '\0';
    TEST_ASSERT_EQUAL_INT(NO_CODE, verified_alone());
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING("\nNot enough memory for the readings", s_errors);
}

// ---- the cases of the first suite of disasm_verify.c ----

void test_the_loop_over_a_module_finds_every_function_the_same(void)
{
    static char module[PLATFORM_ENVIRONMENT_PATH_BYTES];
    if (platform_environment("ORIOR_DISASM_LOOP", module, EMBED_SIZEOF(module)) == 0ULL)
    {
        TEST_IGNORE_MESSAGE("ORIOR_DISASM_LOOP names no module");
    }
    // the tree's own parts run the loop over the module
    s_tree_own = 1;
    const char *const words[1] = {module};
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(cli_disasm_verify_words_table.words, CliDisasmVerifyWordsCfg, .words = words, .count = 1u));
}

void test_a_path_is_made_of_its_parts_put_after_each_other(void)
{
    char path[PATH_MAX_LEN];
    const char *const parts[4] = {"build", "/", "module.o", EMBED_NULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = path, .parts = parts));
    TEST_ASSERT_EQUAL_STRING("build/module.o", path);
}
