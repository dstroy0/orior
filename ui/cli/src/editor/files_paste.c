// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_paste.c: files and folders copied or moved into a folder of the tree, with a name that the folder already
// contains numbered. Also a file brought from another machine, written a part at a time beside the file that it becomes
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "files_internal.h"

// the bytes of the paths that a paste's walk queues to go to, and the max of them. Also the max numbers that the call
// looks for a free name under
#define CLI_PENDING_TEXT (1u << 23u)
#define CLI_PENDING_MAX 65536u
#define CLI_FREE_MAX 1000000u

typedef struct
{
    char character;
    const char *path;
    const char *source;
    const char *target;
    VerbaLinea *err_msg;
    const char *folder;
    const char *name;
    int moving;
    char *target_out;
    VerbaLinea *out;
    int comma;
    struct CliPending *pending;
} FilesPasteCtx;
// whether a byte parts a path
EMBED_INLINE int executables_parts(const FilesPasteCtx *args)
{
    return (args->character == '/') || (args->character == '\\');
}

int cli_paste_name(const CliFilesPathNameCtx *args)
{
    // the separators at the end, then the name back to the separator before it: the bytes that executables_parts holds
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    const unsigned long long end =
        whole - cellul.span_last(&(CatenaFinitaCfg){.src = args->path, .cap = whole, .other = "/\\"});
    const unsigned long long start =
        end - cellul.span_not_last(&(CatenaFinitaCfg){.src = args->path, .cap = end, .other = "/\\"});
    const unsigned long long length = end - start;
    const int up = (length == 2ULL) && (args->path[start] == '.') && (args->path[start + 1ULL] == '.');
    const int drive = (start == 0ULL) && (length == 2ULL) &&
                      (EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path) >= 2ULL);
    if ((length == 0ULL) || (length >= PATH_MAX_LEN) || up || drive)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->name, .src = args->path + start, .bytes = length});
    args->name[length] = '\0';
    return 1;
}

int cli_paste_under(const CliFilesPathFolderCtx *args)
{
    // the folder less the separators at its end, the bytes that executables_parts holds
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES});
    const unsigned long long length =
        whole - cellul.span_last(&(CatenaFinitaCfg){.src = args->folder, .cap = whole, .other = "/\\"});
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        if ((args->folder[at] != args->path[at]) &&
            !(EMBED_CALL(executables_parts, FilesPasteCtx, .character = args->folder[at]) &&
              EMBED_CALL(executables_parts, FilesPasteCtx, .character = args->path[at])))
        {
            return 0;
        }
    }
    return (args->path[length] == '\0') ||
           EMBED_CALL(executables_parts, FilesPasteCtx, .character = args->path[length]);
}

// whether a file or a folder is at `path`
EMBED_INLINE int cli_there(const FilesPasteCtx *args)
{
    const char *path = args->path;
    return EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) ||
           EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path);
}

void cli_paste_free(const CliFilesFolderCtx *args)
{
    VerbaLinea first = {args->path_out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&first, args->folder);
    mmgr_line_ch(&first, '/');
    mmgr_line_put(&first, args->name_read);
    mmgr_line_finish(&first);
    if (!EMBED_CALL(cli_there, FilesPasteCtx, .path = args->path_out))
    {
        return;
    }
    // the stem and the extension, split at the last dot, a dot that starts the name splitting nothing
    const char *const dot = EMBED_CALL(
        text_byte.last, TextByteCfg, .text = args->name_read,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->name_read, .cap = POOL_BYTES}), .byte = '.');
    const int split = (dot != EMBED_NULL) && (dot != args->name_read) &&
                      (!cellul.eq(&(CatenaFinitaCfg){.src = args->name_read, .other = "..", .cap = POOL_BYTES}));
    // the dot lies in the name, at or past its start
    const unsigned long long stem = split ? (unsigned long long)(dot - args->name_read)
                                          : cellul.len(&(CatenaFinitaCfg){.src = args->name_read, .cap = POOL_BYTES});
    char numbered[PATH_MAX_LEN];
    for (unsigned int number = 2u; number < CLI_FREE_MAX; number += 1u)
    {
        VerbaLinea line = {numbered, EMBED_SIZEOF(numbered), 0ULL};
        mmgr_line_put(&line, args->folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put_n(&line, args->name_read, stem);
        mmgr_line_put(&line, " (");
        mmgr_line_decimal(&line, number, 0u);
        mmgr_line_ch(&line, ')');
        mmgr_line_put(&line, split ? dot : "");
        if ((mmgr_line_finish(&line) != 0ULL) && !EMBED_CALL(cli_there, FilesPasteCtx, .path = numbered))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->path_out,
                                    .src = numbered,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = numbered, .cap = POOL_BYTES}) + 1u});
            return;
        }
    }
}

// A walk's paths still to go to, each a pair, where it is and where it goes, the last put the first taken. Also the
// names that a folder contains as the call reads it
typedef struct CliPending
{
    char text[CLI_PENDING_TEXT];
    unsigned long long used;
    unsigned long long start[CLI_PENDING_MAX];
    unsigned int count;
    char names[CLI_PENDING_TEXT];
    unsigned long long names_used;
    unsigned long long name_start[CLI_PENDING_MAX];
    unsigned int name_count;
    int full;
} CliPending;

// a pair put to go to: 1, or 0 where the walk has capacity for no more
EMBED_INLINE int cli_pending_append(const FilesPasteCtx *args)
{
    const unsigned long long source_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->source, .cap = POOL_BYTES}) + 1ULL;
    const unsigned long long target_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->target, .cap = POOL_BYTES}) + 1ULL;
    if ((args->pending->count >= CLI_PENDING_MAX) ||
        ((args->pending->used + source_length + target_length) > CLI_PENDING_TEXT))
    {
        args->pending->full = 1;
        return 0;
    }
    args->pending->start[args->pending->count] = args->pending->used;
    memor.cpy(
        &(MemoriaCfg){.dst = args->pending->text + args->pending->used, .src = args->source, .bytes = source_length});
    memor.cpy(&(MemoriaCfg){
        .dst = args->pending->text + args->pending->used + source_length, .src = args->target, .bytes = target_length});
    args->pending->used += source_length + target_length;
    args->pending->count += 1u;
    return 1;
}

static void cli_pending_name(const EachNameIsFolderCfg *args)
{
    // Explicit cast reads the context as the pairs of the walk
    CliPending *const pending = (CliPending *)args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) + 1ULL;
    if ((pending->name_count >= CLI_PENDING_MAX) || ((pending->names_used + length) > CLI_PENDING_TEXT))
    {
        pending->full = 1;
        return;
    }
    pending->name_start[pending->name_count] = pending->names_used;
    memor.cpy(&(MemoriaCfg){.dst = pending->names + pending->names_used, .src = args->name, .bytes = length});
    pending->names_used += length;
    pending->name_count += 1u;
}

// a folder's entries put to go to, the first last, for the walk to take it first. 1, or 0 with why given
EMBED_INLINE int cli_pending_entries(const FilesPasteCtx *args)
{
    args->pending->name_count = 0u;
    args->pending->names_used = 0ULL;
    if (!EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->source,
                    .each = cli_pending_name, .context_bytess = args->pending))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"source"},
                                               .values = (const char *const[]){args->source},
                                               .count = 1u});
        return 0;
    }
    for (unsigned int index = args->pending->name_count; !args->pending->full && (index > 0u); index -= 1u)
    {
        const char *const name = args->pending->names + args->pending->name_start[index - 1u];
        char from[PATH_MAX_LEN];
        char to[PATH_MAX_LEN];
        VerbaLinea from_line = {from, EMBED_SIZEOF(from), 0ULL};
        VerbaLinea to_line = {to, EMBED_SIZEOF(to), 0ULL};
        mmgr_line_put(&from_line, args->source);
        mmgr_line_ch(&from_line, '/');
        mmgr_line_put(&from_line, name);
        mmgr_line_put(&to_line, args->target);
        mmgr_line_ch(&to_line, '/');
        mmgr_line_put(&to_line, name);
        args->pending->full =
            args->pending->full || (mmgr_line_finish(&from_line) == 0ULL) || (mmgr_line_finish(&to_line) == 0ULL) ||
            !EMBED_CALL(cli_pending_append, FilesPasteCtx, .pending = args->pending, .source = from, .target = to);
    }
    if (args->pending->full)
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.too-large-paste",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"source"},
                                               .values = (const char *const[]){args->source},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

int cli_paste_walk(const CliFilesContextErrMsgCtx *args)
{
    // the walk's pending list lives for the one walk: a cell of the temporary tier
    CliPending *const pending = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*pending), g_editor_owner);
    if (pending == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("files-paste.not-enough-memory-paste"));
        return 0;
    }
    pending->count = 0u;
    pending->used = 0ULL;
    pending->full = 0;
    int walked = EMBED_CALL(cli_pending_append, FilesPasteCtx, .pending = pending, .source = args->source,
                            .target = args->target);
    while (walked && (pending->count > 0u))
    {
        pending->count -= 1u;
        const char *const pair = pending->text + pending->start[pending->count];
        char from[PATH_MAX_LEN];
        char to[PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){
            .dst = from, .src = pair, .bytes = cellul.len(&(CatenaFinitaCfg){.src = pair, .cap = POOL_BYTES}) + 1u});
        memor.cpy(
            &(MemoriaCfg){.dst = to,
                          .src = pair + cellul.len(&(CatenaFinitaCfg){.src = pair, .cap = POOL_BYTES}) + 1,
                          .bytes = cellul.len(&(CatenaFinitaCfg){
                                       .src = pair + cellul.len(&(CatenaFinitaCfg){.src = pair, .cap = POOL_BYTES}) + 1,
                                       .cap = POOL_BYTES}) +
                                   1u});
        pending->used = pending->start[pending->count];
        const int folder = EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = from);
        walked = EMBED_CALL(args->each, PasteEachCfg, .context = args->context, .source = from, .target = to,
                            .folder = folder, .err_msg = args->err_msg) &&
                 (!folder || EMBED_CALL(cli_pending_entries, FilesPasteCtx, .pending = pending, .source = from,
                                        .target = to, .err_msg = args->err_msg));
    }
    g_platform_guard->buf_release(pending, g_editor_owner);
    return walked;
}

// What a paste's walk copies: the path that the caller asked for, which a failure names
typedef struct
{
    const char *source;
} CliCopying;

// that the call could not move a path, reported
EMBED_INLINE int cli_unmoved(const FilesPasteCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-move",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->path},
                                           .count = 1u});
    return 0;
}

int cli_paste_begin(const CliFilesRootOutCtx *args)
{
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->into,
                    .joined = args->folder_out, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->folder_out))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.not-folder",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"into"},
                                               .values = (const char *const[]){args->into},
                                               .count = 1u});
        return 0;
    }
    mmgr_line_ch(args->out, '[');
    return 1;
}

int cli_paste_by_name(const CliFilesErrMsgCtx *args)
{
    if (!EMBED_CALL(cli_files_path_name_internal.paste_name, CliFilesPathNameCtx, .path = args->source,
                    .name = args->name))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.no-name",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"source"},
                                               .values = (const char *const[]){args->source},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// one file or folder of a copy's walk made where it goes: a folder made, and a file copied whole
static int cli_paste_copied(const PasteEachCfg *args)
{
    const int made =
        args->folder
            ? EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->target)
            : EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = args->source, .to = args->target);
    if (!made)
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-copy",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"source"},
                                               .values = (const char *const[]){args->source},
                                               .count = 1u});
    }
    return made;
}

// the pair of the tree's paths `from` and `to` written as `{"from", "to"}`, a comma before it past the first
EMBED_INLINE void cli_paste_pair(const FilesPasteCtx *args)
{
    mmgr_line_put(args->out, args->comma ? ",{\"from\":" : "{\"from\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->source,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->source, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, ",\"to\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = args->out, .text = args->target,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->target, .cap = POOL_BYTES}));
    mmgr_line_ch(args->out, '}');
}

int files_paste(const FilesPasteCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_files_root_out_internal.paste_begin, CliFilesRootOutCtx, .root = args->root, .out = args->out,
                    .err_msg = args->err_msg, .into = args->into, .folder_out = folder))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char source[PATH_MAX_LEN];
        char name[PATH_MAX_LEN];
        char target[PATH_MAX_LEN];
        if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->from[at],
                        .joined = source, .err_msg = args->err_msg) ||
            !EMBED_CALL(cli_files_err_msg_internal.paste_by_name, CliFilesErrMsgCtx, .source = source, .name = name,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        if (!EMBED_CALL(cli_there, FilesPasteCtx, .path = source))
        {
            command_line_message_put(&(MessageCfg){.id = "files-paste.not",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"from"},
                                                   .values = (const char *const[]){args->from[at]},
                                                   .count = 1u});
            return 0;
        }
        // a folder goes into no folder inside itself
        if (EMBED_CALL(cli_paste_under, CliFilesPathFolderCtx, .path = folder, .folder = source))
        {
            command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-go-inside-itself",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"from"},
                                                   .values = (const char *const[]){args->from[at]},
                                                   .count = 1u});
            return 0;
        }
        EMBED_CALL(cli_files_folder_internal.paste_free, CliFilesFolderCtx, .folder = folder, .name_read = name,
                   .path_out = target);
        const int done =
            args->moving
                ? EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = source, .to = target)
                : EMBED_CALL(cli_files_context_err_msg_internal.paste_walk, CliFilesContextErrMsgCtx, .source = source,
                             .target = target, .each = cli_paste_copied, .err_msg = args->err_msg);
        if (!done)
        {
            return args->moving ? EMBED_CALL(cli_unmoved, FilesPasteCtx, .path = source, .err_msg = args->err_msg) : 0;
        }
        char pasted[PATH_MAX_LEN];
        EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->root, .path = target,
                   .relative_out = pasted);
        EMBED_CALL(cli_paste_pair, FilesPasteCtx, .out = args->out, .comma = at != 0u, .source = args->from[at],
                   .target = pasted);
    }
    mmgr_line_ch(args->out, ']');
    return 1;
}

int files_free_in(const FilesRootErrMsgCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = args->root, .relative = args->into, .joined = folder,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = folder))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.not-folder",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"into"},
                                               .values = (const char *const[]){args->into},
                                               .count = 1u});
        return 0;
    }
    char free_path[PATH_MAX_LEN];
    EMBED_CALL(cli_files_folder_internal.paste_free, CliFilesFolderCtx, .folder = folder, .name_read = args->name,
               .path_out = free_path);
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = args->root, .path = free_path,
               .relative_out = args->path_out);
    return 1;
}

int files_write_part(const FilesRootPathCfg *args)
{
    const char *root = args->root;
    char target[PATH_MAX_LEN];
    if (!EMBED_CALL(root_internal.inside, JupyterRootCtx, .root = root, .relative = args->path, .joined = target,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    char name[PATH_MAX_LEN];
    char parent[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_files_path_name_internal.paste_name, CliFilesPathNameCtx, .path = target, .name = name) ||
        !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = target, .out = parent))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.no-name-2",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    // the parts go to a file beside the target, begun afresh by the part at 0
    char part[PATH_MAX_LEN];
    VerbaLinea line = {part, EMBED_SIZEOF(part), 0ULL};
    mmgr_line_put(&line, parent);
    mmgr_line_put(&line, "/.");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".orior-part");
    unsigned long long has = 0ULL;
    if ((mmgr_line_finish(&line) == 0ULL) ||
        ((args->at != 0ULL) &&
         !EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = part, .size_pointer = &has)))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-read-2",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"part"},
                                               .values = (const char *const[]){part},
                                               .count = 1u});
        return 0;
    }
    if (has != args->at)
    {
        command_line_message_put(&(MessageCfg){
            .id = "files-paste.part-came-after-bytes",
            .out = args->err_msg,
            .names = (const char *const[]){"path"},
            .values = (const char *const[]){args->path},
            .count = 1u,
            .number_names = (const char *const[]){"at", "has"},
            .numbers = (const unsigned long long[]){(unsigned long long)(args->at), (unsigned long long)(has)},
            .number_count = 2u});
        return 0;
    }
    if (!EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = part, .bytes = args->data,
                    .size = args->size, .fresh = args->at == 0ULL))
    {
        command_line_message_put(&(MessageCfg){.id = "files-paste.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"part"},
                                               .values = (const char *const[]){part},
                                               .count = 1u});
        return 0;
    }
    if (args->last)
    {
        if (!EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = part, .to = target))
        {
            return EMBED_CALL(cli_unmoved, FilesPasteCtx, .path = target, .err_msg = args->err_msg);
        }
        const char *const moved[1] = {args->path};
        EMBED_CALL(symbols_root.tree_mirror, SymbolsRootCfg, .root = root, .paths = moved, .count = 1u);
    }
    return 1;
}
