// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// macos_sign.c: codesign signs the programs a build makes on macOS, and notarytool notarizes them. settings.json
// specifies both under signing.macos and signing.notarize. The file also states what a signed program's signature
// needs there
#include "../../../base/pool/pool.h"
#include "../../../develop/executables/executables_calls.h"
#include "../../../develop/runner/runner_calls.h"
#include "../../../text/messages/messages.h"
#include "../../../text/text.h"
#include "cellularum_laboro/cellularum_laboro.h"

#if defined(__APPLE__)
typedef struct
{
    const char *path;
    const char *extension;
    char *out;
} PosixSignCtx;

// `path` with its file's extension put as `extension` into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void sign_with_extension(const PosixSignCtx *args)
{
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    const char *const dot =
        (name[0] != '\0')
            ? EMBED_CALL(text_byte.last, TextByteCfg, .text = name + 1,
                         .length_value = cellul.len(&(CatenaFinitaCfg){.src = name + 1, .cap = POOL_BYTES}),
                         .byte = '.')
            : EMBED_NULL;
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path,
                    (dot != EMBED_NULL) ? (unsigned long long)(dot - args->path)
                                        : cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, args->extension);
    mmgr_line_finish(&line);
}

int executables_signs(void)
{
    char setting[PATH_MAX_LEN];
    return EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "macos", .out = setting);
}

int executables_sign_steps(const ExecutablesErrMsgCfg *args)
{
    char (*displayed)[PATH_MAX_LEN * 4u] = args->displayed;
    VerbaLinea *err_msg = args->err_msg;
    char identity[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "macos", .out = identity))
    {
        mmgr_line_put(err_msg, command_line_message("sign.no-macos-identity"));
        return -1;
    }
    if (args->capacity < 3u)
    {
        mmgr_line_put(err_msg, command_line_message("sign.no-room-for-steps"));
        return -1;
    }
    static const char *const s_codesign[6] = {"--force", "--options", "runtime", "--timestamp", "--sign", EMBED_NULL};
    EMBED_CALL(platform_runner.command_begin, RunnerCfg, .command = &args->commands[0], .program = "codesign");
    for (unsigned int at = 0u; s_codesign[at] != EMBED_NULL; at += 1u)
    {
        EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[0],
                   .word_text = s_codesign[at]);
    }
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[0],
               .word_text = identity);
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[0],
               .word_text = args->file);
    VerbaLinea line = {displayed[0], PATH_MAX_LEN * 4u, 0ULL};
    mmgr_line_put(&line, "codesign --force --options runtime --timestamp --sign \"");
    mmgr_line_put(&line, identity);
    mmgr_line_put(&line, "\" ");
    mmgr_line_put(&line, args->file);
    mmgr_line_finish(&line);
    char profile[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "notarize", .out = profile))
    {
        return 1;
    }
    char zip[PATH_MAX_LEN];
    EMBED_CALL(sign_with_extension, PosixSignCtx, .path = args->file, .extension = "zip", .out = zip);
    EMBED_CALL(platform_runner.command_begin, RunnerCfg, .command = &args->commands[1], .program = "ditto");
    static const char *const s_ditto[3] = {"-c", "-k", "--retainParent"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[1],
                   .word_text = s_ditto[at]);
    }
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[1],
               .word_text = args->file);
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[1],
               .word_text = zip);
    VerbaLinea pack = {displayed[1], PATH_MAX_LEN * 4u, 0ULL};
    mmgr_line_put(&pack, "ditto -c -k --retainParent ");
    mmgr_line_put(&pack, args->file);
    mmgr_line_ch(&pack, ' ');
    mmgr_line_put(&pack, zip);
    mmgr_line_finish(&pack);
    EMBED_CALL(platform_runner.command_begin, RunnerCfg, .command = &args->commands[2], .program = "xcrun");
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = "notarytool");
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = "submit");
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = zip);
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = "--keychain-profile");
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = profile);
    EMBED_CALL(platform_runner_command_word.command_word, RunnerCommandWordCfg, .command = &args->commands[2],
               .word_text = "--wait");
    VerbaLinea send = {displayed[2], PATH_MAX_LEN * 4u, 0ULL};
    mmgr_line_put(&send, "xcrun notarytool submit ");
    mmgr_line_put(&send, zip);
    mmgr_line_put(&send, " --keychain-profile ");
    mmgr_line_put(&send, profile);
    mmgr_line_put(&send, " --wait");
    mmgr_line_finish(&send);
    return 3;
}

void executables_signature_print(const ExecutablesCfg *args)
{
    char profile[PATH_MAX_LEN];
    if (EMBED_CALL(executables_sign_internal.signing, ExecutablesSignCtx, .key = "notarize", .out = profile))
    {
        EMBED_CALL(executables_sign_internal.print, ExecutablesSignCtx, .sink = args->sink,
                   .text = command_line_message("sign.no-stapled-ticket"));
    }
}
#endif
