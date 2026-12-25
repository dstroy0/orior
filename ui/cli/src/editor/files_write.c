// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_write.c: files and folders made in the tree, and a file's text written beside it and moved over it. Thus a
// failed write leaves the file as it was
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "archive.h"
#include "files.h"

typedef struct
{
    const char *path;
    VerbaLinea *err_msg;
} FilesWriteCtx;

// that the path is there already, reported
EMBED_INLINE void cli_there_already(const FilesWriteCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "files-write.already",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->path},
                                           .count = 1u});
}

// a report that the call could not write the path
EMBED_INLINE void cli_unwritten(const FilesWriteCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "deploy-tar.cannot-write",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->path},
                                           .count = 1u});
}

int cli_files_create_file(const FilesRootErrMsgTextCfg *args)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->file, .joined = path,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) ||
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
    {
        EMBED_CALL(cli_there_already, FilesWriteCtx, .path = args->file, .err_msg = args->err_msg);
        return 0;
    }
    char parent[PATH_MAX_LEN];
    if ((EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = parent) &&
         !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = parent)) ||
        !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = "",
                    .size = 0ULL))
    {
        EMBED_CALL(cli_unwritten, FilesWriteCtx, .path = args->file, .err_msg = args->err_msg);
        return 0;
    }
    return 1;
}

int cli_files_create_folder(const FilesRootOutDirCfg *args)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->dir, .joined = path,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) ||
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
    {
        EMBED_CALL(cli_there_already, FilesWriteCtx, .path = args->dir, .err_msg = args->err_msg);
        return 0;
    }
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path))
    {
        EMBED_CALL(cli_unwritten, FilesWriteCtx, .path = args->dir, .err_msg = args->err_msg);
        return 0;
    }
    return 1;
}

int cli_files_write(const FilesRootErrMsgTextCfg *args)
{
    const char *root = args->root;
    const char *file = args->file;
    VerbaLinea *err_msg = args->err_msg;
    // the call saves a file within an archive back into it
    char archive[PATH_MAX_LEN];
    char inner[PATH_MAX_LEN];
    if (EMBED_CALL(cli_archive_root.split, CliArchiveRootCfg, .root = root, .path = file, .file = archive,
                   .inner = inner) &&
        (inner[0] != '\0'))
    {
        return EMBED_CALL(cli_archive_size_data.write, CliArchiveSizeDataCfg, .root = root, .path = file,
                          .data = (const unsigned char *)args->text, .size = args->length, .err_msg = err_msg);
    }
    char path[PATH_MAX_LEN];
    char adjacent[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = file, .joined = path,
                    .err_msg = err_msg) ||
        !EMBED_CALL(cli_files_path_err_msg.saving_adjacent, FilesPathErrMsgCfg, .path = path, .file = file,
                    .adjacent = adjacent, .err_msg = err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = adjacent,
                    .bytes = args->text, .size = args->length))
    {
        const unsigned int error = system_error();
        EMBED_CALL(cli_unwritten, FilesWriteCtx, .path = file, .err_msg = err_msg);
        EMBED_CALL(error_internal.system_reason, ErrorCtx, .error = error, .err_msg = err_msg);
        return 0;
    }
    return EMBED_CALL(cli_files_path.save, FilesPathCfg, .adjacent_read = adjacent, .path = path, .file = file,
                      .err_msg = err_msg);
}

int cli_files_saving_adjacent(const FilesPathErrMsgCfg *args)
{
    char parent[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = parent))
    {
        command_line_message_put(&(MessageCfg){.id = "files-write.no-folder",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return 0;
    }
    const char *name = args->path + cellul.len(&(CatenaFinitaCfg){.src = parent, .cap = POOL_BYTES});
    name += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = name, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .set = "/\\");
    if (name[0] == '\0')
    {
        command_line_message_put(&(MessageCfg){.id = "files-write.no-name",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"file"},
                                               .values = (const char *const[]){args->file},
                                               .count = 1u});
        return 0;
    }
    VerbaLinea line = {args->adjacent, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, parent);
    mmgr_line_put(&line, "/.");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".saving");
    if (mmgr_line_finish(&line) == 0ULL)
    {
        EMBED_CALL(cli_unwritten, FilesWriteCtx, .path = args->file, .err_msg = args->err_msg);
        return 0;
    }
    return 1;
}

int cli_files_save(const FilesPathCfg *args)
{
    if (!EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = args->adjacent_read, .to = args->path))
    {
        const unsigned int error = system_error();
        EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->adjacent_read);
        EMBED_CALL(cli_unwritten, FilesWriteCtx, .path = args->file, .err_msg = args->err_msg);
        EMBED_CALL(error_internal.system_reason, ErrorCtx, .error = error, .err_msg = args->err_msg);
        return 0;
    }
    return 1;
}
