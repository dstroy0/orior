// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// archive_write.c: a file within an archive saved. The call writes each archive that the path runs through anew, with
// the changed file that its path names. The outermost goes beside the old one, and then into its place
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "archive_internal.h"

typedef struct
{
    unsigned int depth;
    const unsigned char *bytes;
    unsigned long long bytes_size;
    unsigned int type;
    const char *name;
    const CliParts *parts;
    unsigned int from;
    const unsigned char *data;
    unsigned long long data_size;
    unsigned long long *size;
    VerbaLinea *err_msg;
    CliLevels *levels;
    unsigned int page;
} ArchiveWriteCtx;

// The bytes of an archive of `type` named `name`, at `depth` among those that the path runs through. The member that
// the parts from `from` lead to gets `data`. A path that runs on into an archive inside it changes that one. The call
// writes them into the level's `written`. 1 with their count into `size`, or 0 with why
static int cli_replace(const ArchiveWriteCtx *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned int type = args->type;
    const char *name = args->name;
    const CliParts *parts = args->parts;
    unsigned int from = args->from;
    const unsigned char *data = args->data;
    unsigned long long data_size = args->data_size;
    unsigned long long *size = args->size;
    VerbaLinea *err_msg = args->err_msg;
    CliLevels *const levels = args->levels;
    if (type == CLI_ARCHIVE_QRY)
    {
        command_line_message_put(&(MessageCfg){.id = "archive-write.run-s-record-what",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    if (args->depth >= CLI_ARCHIVE_DEPTH)
    {
        command_line_message_put(&(MessageCfg){.id = "archive-write.too-deep-archives-impero",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    char inner[NAME_MAX_LEN];
    unsigned long long unpacked = 0ULL;
    EMBED_CALL(cli_archive_name_out_internal.gz_inner, CliArchiveNameOutCtx, .name = name, .out_capacity = inner);
    if (!EMBED_CALL(cli_archive_bytes_size_err_msg_internal.members_get, CliArchiveBytesSizeErrMsgCtx, .bytes = bytes,
                    .size = args->bytes_size, .type = type, .inner = inner, .members = &levels->members[args->depth],
                    .unpacked = &levels->unpacked[args->depth], .unpacked_size = &unpacked, .page = args->page,
                    .err_msg = err_msg))
    {
        return 0;
    }
    for (unsigned int cut = parts->count; cut > from; cut -= 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(cli_archive_out_internal.join, CliArchiveOutCtx, .parts_read = parts, .from = from, .to = cut,
                   .out_capacity = path);
        const CliMember *const member = EMBED_CALL(cli_archive_internal.file_by_name, CliArchiveCtx,
                                                   .members_read = &levels->members[args->depth], .name = path);
        if (member == EMBED_NULL)
        {
            continue;
        }
        const unsigned char *changed = data;
        unsigned long long changed_size = data_size;
        if (cut != parts->count)
        {
            const unsigned int nested = EMBED_CALL(cli_archive.type_get, CliArchiveCfg, .name = path);
            if (nested == CLI_ARCHIVE_NONE)
            {
                command_line_message_put(&(MessageCfg){.id = "archive-write.file-contains-nothing",
                                                       .out = err_msg,
                                                       .names = (const char *const[]){"path"},
                                                       .values = (const char *const[]){path},
                                                       .count = 1u});
                return 0;
            }
            if (args->depth >= (CLI_ARCHIVE_DEPTH - 1u))
            {
                command_line_message_put(&(MessageCfg){.id = "archive-write.too-deep-archives-impero-2",
                                                       .out = err_msg,
                                                       .names = (const char *const[]){"path"},
                                                       .values = (const char *const[]){path},
                                                       .count = 1u});
                return 0;
            }
            unsigned long long nested_size = 0ULL;
            if (!EMBED_CALL(
                    cli_archive_bytes_internal.data_get, CliArchiveBytesCtx, .bytes = bytes, .size = args->bytes_size,
                    .type = type, .unpacked_bytes = levels->unpacked[args->depth].bytes,
                    .unpacked_size_value = unpacked, .members_read = &levels->members[args->depth], .member = member,
                    .out_buffer_pointer = &levels->inner[args->depth], .out_size = &nested_size, .err_msg = err_msg) ||
                !EMBED_CALL(cli_replace, ArchiveWriteCtx, .depth = args->depth + 1u,
                            .bytes = levels->inner[args->depth].bytes, .bytes_size = nested_size, .type = nested,
                            .name = path, .parts = parts, .from = cut, .data = data, .data_size = data_size,
                            .size = &changed_size, .err_msg = err_msg, .levels = levels, .page = args->page))
            {
                return 0;
            }
            changed = levels->written[args->depth + 1u].bytes;
        }
        // the level written anew contains the archive as it was and the member changed, with an eighth and a page over
        CliByteBuffer *const written = &levels->written[args->depth];
        const unsigned long long whole = (type == CLI_ARCHIVE_TARGZ) ? unpacked : args->bytes_size;
        if (!EMBED_CALL(cli_archive_err_msg_buffer_internal.capacity, CliArchiveErrMsgBufferCtx,
                        .buffer_pointer = written,
                        .need = EMBED_CALL(cli_archive_bytes_size_at_internal.grow, CliArchiveBytesSizeAtCtx,
                                           .size = whole + changed_size),
                        .what = command_line_message("archive-write.archive"), .err_msg = err_msg))
        {
            return 0;
        }
        if (type == CLI_ARCHIVE_ZIP)
        {
            return EMBED_CALL(cli_archive_bytes_size_internal.zip_with, CliArchiveBytesSizeCtx, .bytes = bytes,
                              .size = args->bytes_size, .target = member, .data = changed, .data_size = changed_size,
                              .out = written->bytes, .capacity = written->capacity, .out_size = size,
                              .err_msg = err_msg);
        }
        if (type == CLI_ARCHIVE_TAR)
        {
            return EMBED_CALL(cli_archive_bytes_size_internal.tar_with, CliArchiveBytesSizeCtx, .bytes = bytes,
                              .size = args->bytes_size, .target = member, .data = changed, .data_size = changed_size,
                              .out = written->bytes, .capacity = written->capacity, .out_size = size,
                              .err_msg = err_msg);
        }
        unsigned long long tar_size = 0ULL;
        if ((type == CLI_ARCHIVE_TARGZ) &&
            (!EMBED_CALL(cli_archive_err_msg_buffer_internal.capacity, CliArchiveErrMsgBufferCtx,
                         .buffer_pointer = &levels->tar,
                         .need = EMBED_CALL(cli_archive_bytes_size_at_internal.grow, CliArchiveBytesSizeAtCtx,
                                            .size = unpacked + changed_size),
                         .what = command_line_message("archive-write.tar"), .err_msg = err_msg) ||
             !EMBED_CALL(cli_archive_bytes_size_internal.tar_with, CliArchiveBytesSizeCtx,
                         .bytes = levels->unpacked[args->depth].bytes, .size = unpacked, .target = member,
                         .data = changed, .data_size = changed_size, .out = levels->tar.bytes,
                         .capacity = levels->tar.capacity, .out_size = &tar_size, .err_msg = err_msg)))
        {
            return 0;
        }
        *size = (type == CLI_ARCHIVE_TARGZ)
                    ? EMBED_CALL(cli_archive_size.gzip, CliArchiveSizeCfg, .data = levels->tar.bytes, .size = tar_size,
                                 .out = written->bytes, .capacity = written->capacity)
                    : EMBED_CALL(cli_archive_size.gzip, CliArchiveSizeCfg, .data = changed, .size = changed_size,
                                 .out = written->bytes, .capacity = written->capacity);
        if (*size == 0ULL)
        {
            command_line_message_put(&(MessageCfg){.id = "archive.larger-than-impero-supports",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){name},
                                                   .count = 1u});
            return 0;
        }
        return 1;
    }
    char required[PATH_MAX_LEN];
    EMBED_CALL(cli_archive_out_internal.join, CliArchiveOutCtx, .parts_read = parts, .from = from, .to = parts->count,
               .out_capacity = required);
    command_line_message_put(&(MessageCfg){.id = "archive-path.contains-no",
                                           .out = err_msg,
                                           .names = (const char *const[]){"name", "required"},
                                           .values = (const char *const[]){name, required},
                                           .count = 2u});
    return 0;
}

int cli_archive_write(const CliArchiveSizeDataCfg *args)
{
    CliDescent descent;
    char file[PATH_MAX_LEN];
    CliLevels *const levels = cli_archive_levels_taken(args->err_msg);
    if (levels == EMBED_NULL)
    {
        return 0;
    }
    CliParts *const parts = &levels->parts;
    if (!EMBED_CALL(cli_archive_err_msg_internal.open, CliArchiveErrMsgCtx, .root = args->root, .path = args->path,
                    .missing = "archive-path.not-in-archive", .descent = &descent, .parts = parts, .file = file,
                    .err_msg = args->err_msg))
    {
        cli_archive_release(levels);
        return 0;
    }
    unsigned long long written = 0ULL;
    int done = EMBED_CALL(cli_replace, ArchiveWriteCtx, .depth = 0u, .bytes = descent.bytes, .bytes_size = descent.size,
                          .type = descent.type, .name = descent.name, .parts = parts, .from = 0u, .data = args->data,
                          .data_size = args->size, .size = &written, .err_msg = args->err_msg, .levels = levels,
                          .page = descent.page);
    g_platform_guard->buf_release((void *)(embed_word)descent.bytes, g_editor_owner);
    // the archive written beside the old one as `.<name>.saving`, then put in its place
    char adjacent[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    VerbaLinea line = {adjacent, EMBED_SIZEOF(adjacent), 0ULL};
    if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = file, .out = folder))
    {
        mmgr_line_put(&line, folder);
        mmgr_line_ch(&line, '/');
    }
    mmgr_line_ch(&line, '.');
    mmgr_line_put(&line, descent.name);
    mmgr_line_put(&line, ".saving");
    if (done && ((mmgr_line_finish(&line) == 0ULL) ||
                 !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = adjacent,
                             .bytes = levels->written[0].bytes, .size = written)))
    {
        command_line_message_put(&(MessageCfg){.id = "archive-write.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"adjacent"},
                                               .values = (const char *const[]){adjacent},
                                               .count = 1u});
        done = 0;
    }
    if (done && !EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = adjacent, .to = file))
    {
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = adjacent);
        command_line_message_put(&(MessageCfg){.id = "archive-write.cannot-replace",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){file},
                                               .count = 1u});
        done = 0;
    }
    cli_archive_release(levels);
    return done;
}
