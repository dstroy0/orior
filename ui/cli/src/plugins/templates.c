// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// templates.c: the reader's templates listed, a project begun from one with its name written in, and a tree saved as
// one
#include "templates.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../editor/files.h"

int cli_templates_folder(const CliTemplatesCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = home, .relative = "templates", .joined = args->folder);
    return 1;
}

// The names a folder read lists. Where `name` is EMBED_NULL, the read counts them with their bytes. Else it puts them
// in the cell a count took, at max `max` names and `text_max` bytes of them
typedef struct
{
    const char **name;
    char *text;
    unsigned int count;
    unsigned int max;
    unsigned long long used;
    unsigned long long text_max;
} CliTemplateNames;

typedef struct
{
    const char *name;
    const char *text;
    char *out;
    unsigned long long capacity;
    const char *from;
    const char *to;
    VerbaLinea *err_msg;
    const char *path;
} TemplatesCtx;
// Whether a name is one a folder may take. It is not blank, has no separator and no `..`, and has none of the
// characters a path reads as more than a name
EMBED_INLINE int cli_plain(const TemplatesCtx *args)
{
    int blank = 1;
    unsigned long long at = 0ULL;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    while (at < length)
    {
        unsigned int character = 0u;
        at += EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg,
                         .text_bytes = (const unsigned char *)args->name, .length = length, .at = at,
                         .character = &character);
        blank = blank &&
                ((character == ' ') || ((character >= '\t') && (character <= '\r')) || (character == 0x85u) ||
                 (character == 0xa0u) || (character == 0x1680u) || ((character >= 0x2000u) && (character <= 0x200au)) ||
                 (character == 0x2028u) || (character == 0x2029u) || (character == 0x202fu) || (character == 0x205fu) ||
                 (character == 0x3000u));
    }
    return !blank &&
           (args->name[EMBED_CALL(text_set_table.upto, TextSetCfg, .text = args->name, .set = "/\\:*?\"<>|")] ==
            '\0') &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = ".", .cap = POOL_BYTES})) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "..", .cap = POOL_BYTES}));
}

// `text` with every `{{name}}` in it written as `name`, into `out`, sized for `capacity`: 1, or 0 where it does not fit
EMBED_INLINE int cli_by_name(const TemplatesCtx *args)
{
    const char *text = args->text;
    const char *name = args->name;
    char *out = args->out;
    VerbaLinea line = {out, args->capacity, 0ULL};
    EMBED_CALL(text_out_name.append_fill, TextOutNameCfg, .out = &line, .text = text, .name = "{{name}}",
               .value = name);
    mmgr_line_finish(&line);
    return mmgr_line_ok(&line);
}

// A copy of a template: the project's name and why a copy failed
typedef struct
{
    const char *from;
    const char *to;
    const char *name;
    VerbaLinea *err_msg;
    int failed;
} CliCopy;

EMBED_INLINE int cli_copy(const TemplatesCtx *args);

// the report that the copy of a path failed
EMBED_INLINE int cli_uncopied(const TemplatesCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = "templates.cannot-copy",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"path"},
                                           .values = (const char *const[]){args->path},
                                           .count = 1u});
    return 0;
}

// a file copied with `{{name}}` written as the name in its text where it is UTF-8
EMBED_INLINE int cli_file_copy(const TemplatesCtx *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->from,
                                                  .size_pointer = &size, .owner = g_templates_owner);
    if (bytes == EMBED_NULL)
    {
        return EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->from, .err_msg = args->err_msg);
    }
    int text = 1;
    for (unsigned long long at = 0ULL; text && (at < size);)
    {
        unsigned int character = 0u;
        const unsigned long long step =
            EMBED_CALL(json_tree_length.lossy_character, JsonTreeLengthCfg, .text_bytes = bytes, .length = size,
                       .at = at, .character = &character);
        text = !((step == 1ULL) && (bytes[at] >= 0x80u));
        at += step;
    }
    // the times the text names the project, each a piece before it and the name, and the piece after the last
    unsigned long long named = 0ULL;
    for (unsigned long long at = 0ULL; text && ((at + 8ULL) <= size);)
    {
        const int names = memor.cmp(&(MemoriaCfg){.src = bytes + at, .other = "{{name}}", .bytes = 8u}) == 0;
        named += names ? 1ULL : 0ULL;
        at += names ? 8ULL : 1ULL;
    }
    FilePiece *const piece =
        g_platform_guard->temporary_buf_alloc(((2ULL * named) + 1ULL) * EMBED_SIZEOF(*piece), g_templates_owner);
    if (piece == EMBED_NULL)
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_templates_owner);
        return EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->from, .err_msg = args->err_msg);
    }
    unsigned int pieces = 0u;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; text && ((at + 8ULL) <= size);)
    {
        if (memor.cmp(&(MemoriaCfg){.src = bytes + at, .other = "{{name}}", .bytes = 8u}) != 0)
        {
            at += 1ULL;
            continue;
        }
        piece[pieces] = (FilePiece){bytes + start, at - start};
        piece[pieces + 1u] =
            (FilePiece){args->name, cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES})};
        pieces += 2u;
        at += 8ULL;
        start = at;
    }
    piece[pieces] = (FilePiece){bytes + start, size - start};
    pieces += 1u;
    // a piece of no bytes contains no zeros either
    const int written = EMBED_CALL(path_count_internal.file_pieces_write, PathCountCtx, .path = args->to,
                                   .pieces = piece, .count = pieces);
    g_platform_guard->buf_release(piece, g_templates_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_templates_owner);
    return written || EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->to, .err_msg = args->err_msg);
}

static void cli_copy_each(const EachNameIsFolderCfg *args)
{
    CliCopy *const copy = (CliCopy *)args->context;
    if (copy->failed)
    {
        return;
    }
    char named[PATH_MAX_LEN];
    char from[PATH_MAX_LEN];
    char to[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_by_name, TemplatesCtx, .text = args->name, .name = copy->name, .out = named,
                    .capacity = EMBED_SIZEOF(named)))
    {
        copy->failed = !EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->name, .err_msg = copy->err_msg);
        return;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = copy->from, .relative = args->name, .joined = from);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = copy->to, .relative = named, .joined = to);
    copy->failed = args->is_folder ? !EMBED_CALL(cli_copy, TemplatesCtx, .from = from, .to = to, .name = copy->name,
                                                 .err_msg = copy->err_msg)
                                   : !EMBED_CALL(cli_file_copy, TemplatesCtx, .from = from, .to = to,
                                                 .name = copy->name, .err_msg = copy->err_msg);
}

// `from` copied into `to`, made, `{{name}}` written as `name` in each file's name and in each file's text where it is
// text: 1, or 0 with why given
EMBED_INLINE int cli_copy(const TemplatesCtx *args)
{
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->to))
    {
        return EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->to, .err_msg = args->err_msg);
    }
    CliCopy copy = {args->from, args->to, args->name, args->err_msg, 0};
    if (!EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->from,
                    .each = cli_copy_each, .context_bytess = &copy))
    {
        return EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->from, .err_msg = args->err_msg);
    }
    return !copy.failed;
}

int cli_templates_create(const CliTemplatesTemplateNameCfg *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_templates_table.folder, CliTemplatesCfg, .folder = folder))
    {
        mmgr_line_put(args->err_msg, command_line_message("templates.impero-cannot-find-settings"));
        return 0;
    }
    if (!EMBED_CALL(cli_plain, TemplatesCtx, .name = args->name))
    {
        command_line_message_put(&(MessageCfg){.id = "templates.not-valid-folder-name",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    char source[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = args->template_name, .joined = source);
    if (!EMBED_CALL(cli_plain, TemplatesCtx, .name = args->template_name) ||
        !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = source))
    {
        command_line_message_put(&(MessageCfg){.id = "templates.not-one-your-templates",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"template_name", "folder"},
                                               .values = (const char *const[]){args->template_name, folder},
                                               .count = 2u});
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->parent, .relative = args->name, .joined = args->made);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->made) ||
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->made))
    {
        command_line_message_put(&(MessageCfg){.id = "templates.already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"made"},
                                               .values = (const char *const[]){args->made},
                                               .count = 1u});
        return 0;
    }
    const int copied = EMBED_CALL(cli_copy, TemplatesCtx, .from = source, .to = args->made, .name = args->name,
                                  .err_msg = args->err_msg);
    if (!copied)
    {
        // the folder is of this call alone, and a part of a project must not take the name of the next one
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->made);
    }
    return copied;
}

// What a template's save carries through the tree's files: the save's args, and its result, 1 until a copy fails
typedef struct
{
    const CliTemplatesNameCfg *args;
    int copied;
} TemplatesCopied;

// Each file of the tree but git's copied into the template's folder, its folders made first. The walk stops at the
// first file or folder that does not copy, and the result is 0 with why given. A program can take a file away after
// the list has it. The tree then has no such file, and the walk goes on
static void templates_files_copied(const FilesEachCfg *view)
{
    TemplatesCopied *const copy = view->context;
    const CliTemplatesNameCfg *const args = copy->args;
    const Picked *const files = view->files;
    for (unsigned int index = 0u; index < files->count; index += 1u)
    {
        char file_read[PATH_MAX_LEN];
        const char *const file =
            EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = index, .path_out = file_read);
        if ((cellul.eq(&(CatenaFinitaCfg){.src = file, .other = ".git", .cap = POOL_BYTES})) ||
            (cellul.starts(&(CatenaFinitaCfg){.src = file, .other = ".git/", .cap = POOL_BYTES})))
        {
            continue;
        }
        char from[PATH_MAX_LEN];
        char to[PATH_MAX_LEN];
        char parent[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = file, .joined = from);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->made, .relative = file, .joined = to);
        if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = to, .out = parent) &&
            !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = parent))
        {
            copy->copied = EMBED_CALL(cli_uncopied, TemplatesCtx, .path = parent, .err_msg = args->err_msg);
            return;
        }
        if (!EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = from, .to = to) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = from))
        {
            copy->copied = EMBED_CALL(cli_uncopied, TemplatesCtx, .path = file, .err_msg = args->err_msg);
            return;
        }
    }
}

int cli_templates_save(const CliTemplatesNameCfg *args)
{
    if (!EMBED_CALL(cli_plain, TemplatesCtx, .name = args->name))
    {
        command_line_message_put(&(MessageCfg){.id = "templates.not-valid-template-name",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_templates_table.folder, CliTemplatesCfg, .folder = folder))
    {
        mmgr_line_put(args->err_msg, command_line_message("templates.impero-cannot-find-settings"));
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = args->name, .joined = args->made);
    if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->made) ||
        EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->made))
    {
        command_line_message_put(&(MessageCfg){.id = "templates.template-already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    TemplatesCopied copy = {args, 1};
    // a tree with no file is a template too, and thus its folder comes first
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = args->made) ||
        !EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = args->root, .each = templates_files_copied,
                    .context = &copy))
    {
        copy.copied = EMBED_CALL(cli_uncopied, TemplatesCtx, .path = args->root, .err_msg = args->err_msg);
    }
    if (!copy.copied)
    {
        // the folder is of this call alone, and a part of a tree must not take the name of the next template
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->made);
    }
    return copy.copied;
}
