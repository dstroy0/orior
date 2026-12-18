// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_sign.c: SignTool signs the programs a build makes on Windows, as settings.json specifies under
// signing.windows and signing.timestamp. The file also reads what Windows reports about a signed program's signature
#include "../../messages/messages.h"
#include "../../text/text.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../pool/pool.h"
#include "../../system_calls/system_calls.h"
#include "../../system_calls/query_calls.h"
#include "../../executables/executables_calls.h"
#include "../../runner/runner_calls.h"

#if defined(_WIN32)

typedef struct
{
    Command *command;
    VerbaLinea *displayed;
    const char *word;
    const char *displayed_word;
} WindowsSignCtx;

// a word put after a command, and `displayed_word` after the line displayed for it
EMBED_INLINE void sign_both(const WindowsSignCtx *args)
{
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = args->command,
               .word_text = args->word);
    mmgr_line_ch(args->displayed, ' ');
    mmgr_line_put(args->displayed, args->displayed_word);
}

int executables_signs(void)
{
    char setting[PATH_MAX_LEN];
    return EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "windows", .out = setting);
}

int executables_sign_steps(const ExecutablesErrMsgCfg *args)
{
    char (*displayed)[PATH_MAX_LEN * 4u] = args->displayed;
    VerbaLinea *err_msg = args->err_msg;
    char certificate[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "windows", .out = certificate))
    {
        mmgr_line_put(err_msg, command_line_message("sign.no-windows-certificate"));
        return -1;
    }
    char signtool[PATH_MAX_LEN];
    if ((args->capacity < 1u) || !EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "signtool",
                                             .name = "signtool", .path = signtool, .err_msg = err_msg))
    {
        return -1;
    }
    Command *const command = &args->commands[0];
    VerbaLinea line = {displayed[0], PATH_MAX_LEN * 4u, 0ULL};
    EMBED_CALL(platform_runner.command_begin, RunnerCfg, .command = command, .program = signtool);
    mmgr_line_put(&line, "signtool");
    EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "sign",
               .displayed_word = "sign");
    EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/fd",
               .displayed_word = "/fd");
    EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "sha256",
               .displayed_word = "sha256");
    // A certificate that ends in .pfx or .p12, in either case, names a file
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = certificate, .cap = POOL_BYTES});
    const char *const tail = certificate + ((length >= 4ULL) ? (length - 4ULL) : 0ULL);
    const int pfx = (length >= 4ULL) && (EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .size = 4ULL,
                                                    .one = tail, .other_pointer = ".pfx") ||
                                         EMBED_CALL(text_size_one.same_folded, TextSizeOneCfg, .size = 4ULL,
                                                    .one = tail, .other_pointer = ".p12"));
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = certificate) || pfx)
    {
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/f",
                   .displayed_word = "/f");
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = certificate,
                   .displayed_word = certificate);
        char password[PATH_MAX_LEN];
        if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_SIGN_PASSWORD",
                       .value_out = password, .capacity = sizeof(password)))
        {
            EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/p",
                       .displayed_word = "/p");
            EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = password,
                       .displayed_word = "<ORIOR_SIGN_PASSWORD>");
        }
    }
    else
    {
        char thumbprint[PATH_MAX_LEN];
        VerbaLinea printed = {thumbprint, sizeof(thumbprint), 0ULL};
        const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = certificate, .cap = POOL_BYTES});
        for (unsigned long long at = 0ULL; at < whole;)
        {
            const unsigned long long stop =
                EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = certificate, .at = at,
                           .size = whole, .classes = TEXT_DIGITS, .set = "abcdefABCDEF");
            mmgr_line_put_n(&printed, certificate + at, (embed_word)(stop - at));
            at = stop + 1ULL;
        }
        mmgr_line_finish(&printed);
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/sha1",
                   .displayed_word = "/sha1");
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = thumbprint,
                   .displayed_word = thumbprint);
    }
    char server[PATH_MAX_LEN];
    if (EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "timestamp", .out = server))
    {
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/tr",
                   .displayed_word = "/tr");
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = server,
                   .displayed_word = server);
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "/td",
                   .displayed_word = "/td");
        EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = "sha256",
                   .displayed_word = "sha256");
    }
    EMBED_CALL(sign_both, WindowsSignCtx, .command = command, .displayed = &line, .word = args->file,
               .displayed_word = args->file);
    mmgr_line_finish(&line);
    return 1;
}

void executables_signature_print(const ExecutablesCfg *args)
{
    char signtool[PATH_MAX_LEN];
    char why[NAME_MAX_LEN];
    VerbaLinea unfound = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "signtool", .name = "signtool",
                    .path = signtool, .err_msg = &unfound))
    {
        return;
    }
    const char *const words[5] = {signtool, "verify", "/pa", args->file, NULL};
    RunResult *const run_result = run_result_alloc();
    char err_buf[PATH_MAX_LEN];
    VerbaLinea unstarted = {err_buf, sizeof(err_buf), 0ULL};
    if (!EMBED_CALL(words_internal.run, WordsCtx, .words = words, .folder = NULL, .settings = NULL, .count = 0u,
                    .run_result = run_result, .err_msg = &unstarted))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return;
    }
    if (run_result->code == 0LL)
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        EMBED_CALL(executables_sign_internal.print, ExecutablesSignCtx, .sink = args->sink,
                   .text = command_line_message("sign.windows-trusted"));
        return;
    }
    // the first line, errors before output, that is SignTool's error
    const char *reason = "";
    unsigned long long reason_length = 0ULL;
    for (unsigned int stream = 0u; (reason_length == 0ULL) && (stream < 2u); stream += 1u)
    {
        for (const char *line = (stream == 0u) ? run_result->err : run_result->out; line[0] != '\0';)
        {
            const char *stop = line;
            stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                               .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "\n");
            const char *from = line;
            unsigned long long length = (unsigned long long)(stop - line);
            EMBED_CALL(executables_text_length_internal.scan_trim, ExecutablesTextLengthCtx,
                       .text_pointer = &from, .length_pointer = &length);
            if ((length >= 14ULL) &&
                (memor.cmp(&(MemoriaCfg){.src = from, .other = "SignTool Error", .bytes = 14u}) == 0))
            {
                reason = from;
                reason_length = length;
                break;
            }
            line = (stop[0] != '\0') ? (stop + 1) : stop;
        }
    }
    char print_buf[PATH_MAX_LEN * 2u];
    VerbaLinea print_line = {print_buf, sizeof(print_buf), 0ULL};
    const char *const said = reason;
    const unsigned long long sizes[1] = {reason_length};
    command_line_message_put(&(MessageCfg){.id = "sign.windows-untrusted",
                                     .out = &print_line,
                                     .names = (const char *const[]){"reason"},
                                     .values = &said,
                                     .sizes = sizes,
                                     .count = 1u});
    mmgr_line_finish(&print_line);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    EMBED_CALL(executables_sign_internal.print, ExecutablesSignCtx, .sink = args->sink, .text = print_buf);
}
#endif
