// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// disasm_verify_steps.c: the verification's steps, each a program run with the toolchains' PATH within its patience.
// First the tree's command line, built with link-time optimization, and the module's object lifted to IR with its
// functions listed. Then their symbols listed from the program. Then the symbols' instructions read by the
// disassembler, and by Ghidra's analyzer as it runs the plugin's script. Last, the program executed. The call reports a
// program that ends with a code other than 0, with its errors' first bytes
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/runner/runner.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "disasm_verify.h"
#include "../../../../includes/command_line/cli_internal.h"

// how long the build, each reading and Ghidra's analysis may take, in milliseconds
#define CLI_DISASM_BUILD_PATIENCE (30ULL * 60ULL * 1000ULL)

#define CLI_DISASM_READ_PATIENCE (5ULL * 60ULL * 1000ULL)

#define CLI_DISASM_GHIDRA_PATIENCE (30ULL * 60ULL * 1000ULL)

// the longest run PATH, and the bytes of the disassembler's flag before its symbols' list
#define CLI_DISASM_PATH_TEXT (1u << 15u)

#define CLI_DISASM_LIST_FLAG 32ULL

// the words of the step's program and the PATH it runs with
static CliWords s_words;
static char s_run_path[CLI_DISASM_PATH_TEXT];

void cli_disasm_steps_begin(void)
{
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = s_run_path,
               .size = sizeof(s_run_path));
}

// the words begun anew
static void verify_words_begin(void)
{
    s_words.count = 0u;
    s_words.used = 0u;
    s_words.full = 0;
    s_words.word_text[0] = NULL;
}

typedef struct
{
    const char *folder;
    const PlatformSetting *settings;
    unsigned int count;
    unsigned long long patience;
    VerbaLinea *err_msg;
    const char *text;
    unsigned long long size;
    char (*names)[CLI_NAME_MAX_LEN];
    unsigned int capacity;
} DisasmVerifyStepsCtx;
// a program run in `folder` with the toolchains' PATH and `settings` besides, within `patience` ms. What it gave, or
// NULL with why. The call reports a program that ends with a code other than 0, with its errors' first bytes
EMBED_INLINE CliRunResult *verify_run(const DisasmVerifyStepsCtx *args)
{
    const char *folder = args->folder;
    const PlatformSetting *settings = args->settings;
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    CliRunResult *const run_result = cli_run_result_alloc();
    if (!EMBED_CALL(cli_words_internal.run_result_within, CliWordsCtx, .words = s_words.word_text, .folder = folder,
                    .settings = settings, .count = count, .input = NULL, .length = 0ULL,
                    .milliseconds_u64 = args->patience, .run_result = run_result, .err_msg = err_msg))
    {
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return NULL;
    }
    if (run_result->code != 0)
    {
        cli_message_put(&(CliMessageCfg){
            .id = run_result->stopped ? "disasm-verify.program-timed-out" : "disasm-verify.program-exit-code",
            .out = err_msg,
            .names = (const char *const[]){"program"},
            .values = (const char *const[]){s_words.word_text[0]},
            .count = 1u,
            .number_names = (const char *const[]){"code"},
            // an exit code is small and positive where it is not a signal's -1
            .numbers =
                (const unsigned long long[]){(run_result->code < 0) ? 0ULL : (unsigned long long)run_result->code},
            .number_count = 1u});
        mmgr_line_put_n(err_msg, run_result->err, (run_result->err_size < 600ULL) ? run_result->err_size : 600ULL);
        EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
        return NULL;
    }
    return run_result;
}

int cli_disasm_adjacent(const CliDisasmVerifyPathCfg *args)
{
    const char *const *names = args->names_characters;
    char *path = args->path;
    char folder[CLI_PATH_MAX_LEN];
    unsigned int count = 0u;
    while (names[count] != NULL)
    {
        count += 1u;
    }
    if (EMBED_CALL(cli_path_out_type_internal.path_parent, CliPathOutTypeCtx, .path = args->compiler, .out = folder) &&
        EMBED_CALL(cli_toolchains_dir.program_in, CliToolchainsDirCfg, .dir = folder, .names = names, .count = count,
                   .path = path))
    {
        return 1;
    }
    cli_message_put(&(CliMessageCfg){.id = "disasm-verify-steps.not-beside",
                                     .out = args->err_msg,
                                     .names = (const char *const[]){"names", "compiler"},
                                     .values = (const char *const[]){names[0], args->compiler},
                                     .count = 2u});
    return 0;
}

int cli_disasm_build(const CliDisasmVerifyCompilerCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    char bash[CLI_PATH_MAX_LEN];
    char script[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_runner_name.bash, CliRunnerNameCfg, .path = bash, .err_msg = err_msg) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = script,
                    .parts = (const char *const[]){args->top, "/ui/cli/build.sh", NULL}))
    {
        return 0;
    }
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = bash);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = script);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->target);
    const PlatformSetting settings[2] = {{"PATH", s_run_path}, {"CC", args->compiler}};
    CliRunResult *const run_result =
        EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = args->top, .settings = settings, .count = 2u,
                   .patience = CLI_DISASM_BUILD_PATIENCE, .err_msg = err_msg);
    if (run_result == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    return 1;
}

int cli_disasm_lifted(const CliDisasmVerifyIrCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->lifter);
    if (args->gnu)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = "-list");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = args->object);
    }
    else
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = args->object);
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = "-o");
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = args->ir);
    }
    const PlatformSetting settings[1] = {{"PATH", s_run_path}};
    CliRunResult *const run_result = EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = NULL, .settings = settings,
                                                .count = 1u, .patience = CLI_DISASM_READ_PATIENCE, .err_msg = err_msg);
    if (run_result == NULL)
    {
        return 0;
    }
    // GNU's lifter prints the list; it is the IR file
    const int written =
        !args->gnu || EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = args->ir,
                                 .bytes = run_result->out, .size = run_result->out_size);
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    if (!written)
    {
        cli_message_put(&(CliMessageCfg){.id = "disasm-verify-steps.cannot-write",
                                         .out = err_msg,
                                         .names = (const char *const[]){"ir"},
                                         .values = (const char *const[]){args->ir},
                                         .count = 1u});
    }
    return written;
}

// the functions GNU's list `text`, `size` bytes, names, each line of a `T` symbol, into `names` up to `capacity`, or
// counted alone with `names` NULL: how many
EMBED_INLINE unsigned int verify_listed_functions(const DisasmVerifyStepsCtx *args)
{
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = args->text, .at = at, .size = args->size, .set = "\n");
        const unsigned long long word_text = at + EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                             .text = args->text + at, .at = end - at, .set = " \t");
        const int function =
            ((end - word_text) > 0ULL) && ((end - word_text) < CLI_NAME_MAX_LEN) && (args->text[at] == 'T');
        if (function && (args->names != NULL) && (count < args->capacity))
        {
            memor.cpy(
                &(MemoriaCfg){.dst = args->names[count], .src = args->text + word_text, .bytes = end - word_text});
            args->names[count][end - word_text] = '\0';
        }
        count += (function && ((args->names == NULL) || (count < args->capacity))) ? 1u : 0u;
        at = end + 1ULL;
    }
    return count;
}

unsigned int cli_disasm_functions(const CliDisasmVerifyIrCfg *args)
{
    VerbaLinea *err_msg = args->err_msg;
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->ir,
                                                 .size_pointer = &size, .owner = g_cli_programs_owner);
    if (text == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "disasm-verify-steps.not-written-lifter",
                                         .out = err_msg,
                                         .names = (const char *const[]){"ir"},
                                         .values = (const char *const[]){args->ir},
                                         .count = 1u});
        return 0u;
    }
    const unsigned int count =
        args->gnu
            ? EMBED_CALL(verify_listed_functions, DisasmVerifyStepsCtx, .text = (const char *)text, .size = size,
                         .names = args->names, .capacity = args->capacity)
            : EMBED_CALL(cli_disasm_verify_ir_size.disasm_functions_define, CliDisasmVerifyIrSizeCfg,
                         .ir = (const char *)text, .size = size, .names = args->names, .capacity = args->capacity);
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_programs_owner);
    if (count == 0u)
    {
        mmgr_line_put(err_msg, cli_message("disasm-verify-steps.module-defines-no-function"));
    }
    return count;
}

unsigned int cli_disasm_symbols(const CliDisasmVerifyCountErrMsgListerCfg *args)
{
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->lister);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "--defined-only");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->program);
    const PlatformSetting settings[1] = {{"PATH", s_run_path}};
    CliRunResult *const run_result = EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = NULL, .settings = settings,
                                                .count = 1u, .patience = CLI_DISASM_READ_PATIENCE, .err_msg = err_msg);
    if (run_result == NULL)
    {
        return 0u;
    }
    unsigned int found_count = 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if (EMBED_CALL(cli_disasm_verify_size_text.disasm_symbol_get, CliDisasmVerifySizeTextCfg,
                       .text = run_result->out, .size = run_result->out_size, .name = args->names_callback[each],
                       .symbol_out = args->symbols_callback[each]))
        {
            found_count += 1u;
        }
        else
        {
            args->symbols_callback[each][0] = '\0';
        }
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    return found_count;
}

CliRunResult *cli_disasm_disassemble(const CliDisasmVerifyCountErrMsgCfg *args)
{
    unsigned int count = args->count;
    VerbaLinea *err_msg = args->err_msg;
    // the symbols' list in a cell of the call sized to them, each with its comma, after the flag
    const unsigned long long list_bytes =
        (((unsigned long long)count + 1ULL) * (CLI_NAME_MAX_LEN + 1ULL)) + CLI_DISASM_LIST_FLAG;
    char *const symbol_list = g_platform_guard->temporary_buf_alloc(list_bytes, g_cli_programs_owner);
    if (symbol_list == NULL)
    {
        mmgr_line_put(err_msg, cli_message("disasm-verify-steps.not-enough-memory-symbol"));
        return NULL;
    }
    VerbaLinea list_entries = {symbol_list, list_bytes, 0ULL};
    mmgr_line_put(&list_entries, "--disassemble-symbols=");
    int any = 0;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if (args->symbols[each][0] != '\0')
        {
            mmgr_line_put(&list_entries, any ? "," : "");
            mmgr_line_put(&list_entries, args->symbols[each]);
            any = 1;
        }
    }
    // A name holds at most CLI_NAME_MAX_LEN - 1 bytes before its NUL, and a comma comes before it. The cell holds one
    // name more than the count, and the list always fits. The coverage report drops the arm of a list that does not
    if (!mmgr_line_finish(&list_entries)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    {                                     // GCOVR_EXCL_START
        mmgr_line_put(err_msg, cli_message("disasm-verify-steps.symbols-do-not-fit"));
        g_platform_guard->buf_release(symbol_list, g_cli_programs_owner);
        return NULL;
    } // GCOVR_EXCL_STOP
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->disassembler);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-d");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-M");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "intel");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = symbol_list);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->program);
    // the words copy the list: its cell goes back before the run
    g_platform_guard->buf_release(symbol_list, g_cli_programs_owner);
    const PlatformSetting settings[1] = {{"PATH", s_run_path}};
    CliRunResult *const run_result = EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = NULL, .settings = settings,
                                                .count = 1u, .patience = CLI_DISASM_READ_PATIENCE, .err_msg = err_msg);
    if (run_result != NULL)
    {
        (void)EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = args->into,
                         .bytes = run_result->out, .size = run_result->out_size);
    }
    return run_result;
}

const unsigned char *cli_disasm_ghidra(const CliDisasmVerifyCountCfg *args)
{
    const char *folder = args->folder;
    unsigned int count = args->count;
    unsigned long long *size = args->size_pointer;
    VerbaLinea *err_msg = args->err_msg;
    char source[CLI_PATH_MAX_LEN];
    char scripts[CLI_PATH_MAX_LEN];
    char script[CLI_PATH_MAX_LEN];
    char names[CLI_PATH_MAX_LEN];
    char project[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = source,
                    .parts = (const char *const[]){args->top, "/ui/plugins/ghidra/FunctionsDisassembled.java", NULL}) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = scripts,
                    .parts = (const char *const[]){folder, "/ghidra_scripts", NULL}) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = script,
                    .parts = (const char *const[]){folder, "/ghidra_scripts/FunctionsDisassembled.java", NULL}) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = names,
                    .parts = (const char *const[]){folder, "/functions.txt", NULL}) ||
        !EMBED_CALL(cli_disasm_verify.disasm_path, CliDisasmVerifyCfg, .path = project,
                    .parts = (const char *const[]){folder, "/ghidra_project", NULL}))
    {
        mmgr_line_put(err_msg, cli_message("disasm-verify-steps.loop-s-paths-do"));
        return NULL;
    }
    unsigned long long script_size = 0ULL;
    const unsigned char *const script_text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = source,
                                                        .size_pointer = &script_size, .owner = g_cli_programs_owner);
    if (script_text == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "files-paste.cannot-read",
                                         .out = err_msg,
                                         .names = (const char *const[]){"source"},
                                         .values = (const char *const[]){source},
                                         .count = 1u});
        return NULL;
    }
    const int made = EMBED_CALL(cli_words_err_msg_internal.private_folder_init, CliWordsErrMsgCtx, .folder = scripts) &&
                     EMBED_CALL(cli_words_err_msg_internal.private_folder_init, CliWordsErrMsgCtx, .folder = project) &&
                     EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = script,
                                .bytes = script_text, .size = script_size);
    g_platform_guard->buf_release((void *)(embed_word)script_text, g_cli_programs_owner);
    // the symbols' names a line each, in a cell of the call sized to them
    const unsigned long long names_bytes = ((unsigned long long)count + 1ULL) * (CLI_NAME_MAX_LEN + 1ULL);
    char *const names_text = g_platform_guard->temporary_buf_alloc(names_bytes, g_cli_programs_owner);
    if (names_text == NULL)
    {
        mmgr_line_put(err_msg, cli_message("disasm-verify-steps.not-enough-memory-name"));
        return NULL;
    }
    VerbaLinea list_entries = {names_text, names_bytes, 0ULL};
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        if (args->symbols[each][0] != '\0')
        {
            mmgr_line_put(&list_entries, args->symbols[each]);
            mmgr_line_ch(&list_entries, '\n');
        }
    }
    // A name holds at most CLI_NAME_MAX_LEN - 1 bytes and its newline, in a cell of one name more than the count. The
    // list always fits, and the coverage report drops the test of its room
    const int listed = made && mmgr_line_ok(&list_entries) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                       EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = names,
                                  .bytes = names_text, .size = list_entries.at);
    g_platform_guard->buf_release(names_text, g_cli_programs_owner);
    if (!listed)
    {
        cli_message_put(&(CliMessageCfg){.id = "disasm-verify-steps.cannot-write-script-names",
                                         .out = err_msg,
                                         .names = (const char *const[]){"folder"},
                                         .values = (const char *const[]){folder},
                                         .count = 1u});
        return NULL;
    }
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->analyzer);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = project);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "verify");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-import");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->program);
    for (unsigned int each = 0u; args->loader[each] != NULL; each += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = args->loader[each]);
    }
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-overwrite");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-deleteProject");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-noanalysis");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-scriptPath");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = scripts);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "-postScript");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "FunctionsDisassembled.java");
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = names);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->into);
    // the output emptied first, so that a script the analyzer could not run leaves nothing to read, not an older run's
    (void)EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = args->into, .bytes = "",
                     .size = 0ULL);
    const PlatformSetting settings[1] = {{"PATH", s_run_path}};
    CliRunResult *const run_result =
        EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = folder, .settings = settings, .count = 1u,
                   .patience = CLI_DISASM_GHIDRA_PATIENCE, .err_msg = err_msg);
    if (run_result == NULL)
    {
        return NULL;
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->into,
                                                 .size_pointer = size, .owner = g_cli_programs_owner);
    if ((text == NULL) || (*size == 0ULL))
    {
        g_platform_guard->buf_release((void *)(embed_word)text, g_cli_programs_owner);
        cli_message_put(&(CliMessageCfg){.id = "disasm-verify-steps.ghidra-s-script-wrote",
                                         .out = err_msg,
                                         .names = (const char *const[]){"into"},
                                         .values = (const char *const[]){args->into},
                                         .count = 1u});
        return NULL;
    }
    return text;
}

int cli_disasm_execute(const CliDisasmVerifyCountErrMsgCfg *args)
{
    verify_words_begin();
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = args->program);
    EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
               .word_text = "help");
    const PlatformSetting settings[1] = {{"PATH", s_run_path}};
    CliRunResult *const run_result =
        EMBED_CALL(verify_run, DisasmVerifyStepsCtx, .folder = NULL, .settings = settings, .count = 1u,
                   .patience = CLI_DISASM_READ_PATIENCE, .err_msg = args->err_msg);
    if (run_result == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_words_internal.run_result_free, CliWordsCtx, .run_result = run_result);
    return 1;
}
