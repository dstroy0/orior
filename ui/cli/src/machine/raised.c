// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// raised.c: a write of a file that the system refuses to write for the reader. It comes after the system prompts the
// reader for the rights that the write needs. The call puts the text in a file of orior's own first, and copies it over
// the file with the rights:
//
// - on Windows, by orior's own program run again as `imp write-raised`, raised by the system's prompt. It writes that
//   one file and ends.
// - on Linux, by cp run through pkexec.
// - on macOS, by cp run with the system's authorization.
//
// A reader who declines the prompt leaves the file as it was.
#include "raised.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// whether `err_text`, what a failed write reported, tells that the system refuses it the rights
int cli_raised_is_reject(const CliRaisedCfg *args)
{
    static const char *const s_parts[6] = {"access is denied", "permission denied", "operation not permitted",
                                           "os error 5)",      "os error 13)",      "os error 1)"};
    char lower[ERR_MSG_MAX_LEN];
    embed_word length = 0u;
    length = (embed_word)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .out_capacity = lower,
                                    .capacity = EMBED_SIZEOF(lower), .text = args->err_text);
    lower[length] = '\0';
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.find(&(CatenaFinitaCfg){
                .src = lower, .cap = POOL_BYTES, .other = s_parts[at], .other_cap = POOL_BYTES}) != EMBED_NULL)
        {
            return 1;
        }
    }
    return cellul.find(&(CatenaFinitaCfg){
               .src = lower, .cap = POOL_BYTES, .other = "read-only file system", .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

int cli_raised_copy_over(const CliRaisedFromCfg *args)
{
    if (!EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = args->from, .to = args->to))
    {
        command_line_message_put(&(MessageCfg){.id = "deploy-send.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"to"},
                                               .values = (const char *const[]){args->to},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int cli_raised_write(const CliRaisedErrMsgCfg *args)
{
    char folder[PATH_MAX_LEN];
    char staged[PATH_MAX_LEN];
    char base[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = base);
    VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put(&folder_line, base);
    mmgr_line_put(&folder_line, "/orior-raised");
    // the folder ends before the call writes the path of the staged file from it
    const unsigned long long ended = mmgr_line_finish(&folder_line);
    VerbaLinea staged_line = {staged, EMBED_SIZEOF(staged), 0ULL};
    mmgr_line_put(&staged_line, (ended != 0ULL) ? folder : "");
    mmgr_line_ch(&staged_line, '/');
    mmgr_line_decimal(&staged_line, process_own(), 0u);
    mmgr_line_ch(&staged_line, '-');
    mmgr_line_decimal(&staged_line, clock_milliseconds(), 0u);
    if ((ended == 0ULL) || (mmgr_line_finish(&staged_line) == 0ULL) ||
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder) ||
        !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = staged,
                    .bytes = args->text, .size = args->size))
    {
        command_line_message_put(&(MessageCfg){.id = "raised.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"staged"},
                                               .values = (const char *const[]){staged},
                                               .count = 1u});
        return 0;
    }
    const int done = EMBED_CALL(err_msg_from_internal.raised_platform, ErrMsgFromCtx, .from_text = staged,
                                .to = args->path, .err_msg = args->err_msg);
    EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = staged);
    return done;
}
