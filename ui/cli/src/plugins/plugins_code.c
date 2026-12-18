// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_code.c: the code of a script plugin or a font plugin. That is the file that its plugin.json names as `main`,
// or each of the files that it names there in order, joined by a line's end. Where it names none, plugin.js for a
// script and font.pen for a font. Every one is in the plugin's own folder. The build reads the code of a plugin that
// comes with orior the same way, and builds it into the program.
//
// A call with no `out` writes nothing, and puts the bytes that the code takes into `bytes_out`. A caller counts the
// code first, takes one cell at that count, then reads the code into it
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/plugins/plugins.h"

// the max files a plugin's `main` names
#define CLI_PLUGINS_MAINS 32u
// The files a plugin's `main` names
typedef struct
{
    char main[CLI_PLUGINS_MAINS][CLI_PATH_MAX_LEN];
    unsigned int mains;
} CliCodeMains;

typedef struct
{
    CliCodeMains *mains;
    const char *name;
    const char *text;
    unsigned long long size;
    const char *folder;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    unsigned long long *bytes_out;
} PluginsCodeCtx;
// `name` recorded as one of the files that the call reads the plugin's code from, where capacity remains
EMBED_INLINE void code_main_append(const PluginsCodeCtx *args)
{
    CliCodeMains *mains = args->mains;
    if (mains->mains < CLI_PLUGINS_MAINS)
    {
        VerbaLinea main_line = {mains->main[mains->mains], CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&main_line, args->name);
        mains->mains += (mmgr_line_finish(&main_line) != 0ULL) ? 1u : 0u;
    }
}

// the files the plugin.json `text`, `size` bytes, names as `main` into `mains`: 1, or 0 where it does not read
EMBED_INLINE int code_mains_read(const PluginsCodeCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    CliCodeMains *mains = args->mains;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = text, .size = size, .nodes_more = 0u, .text_more = 0ULL,
                                         .err_msg = &err_msg, .owner = g_cli_plugins_owner);
    mains->mains = 0u;
    const unsigned int main = (root != CLI_JSON_NONE)
                                  ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = &json, .object = root, .name = "main")
                                  : CLI_JSON_NONE;
    for (unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                        .node = main, .type = CFG_JSON_ARRAY)
                                 ? json.node[main].first
                                 : CLI_JSON_NONE;
         item != CLI_JSON_NONE; item = json.node[item].next)
    {
        const char *const name = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = &json, .node = item, .length_pointer = NULL);
        // the call records a name that is no string as empty, and refuses it as no file of the folder's
        EMBED_CALL(code_main_append, PluginsCodeCtx, .mains = mains, .name = (name != NULL) ? name : "");
    }
    const char *const one = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                       .json_read = &json, .node = main, .length_pointer = NULL);
    const char *const type =
        (root != CLI_JSON_NONE)
            ? EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "type"),
                         .length_pointer = NULL)
            : NULL;
    const int font =
        (type != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "font", .cap = CLI_NAME_MAX_LEN});
    if (mains->mains == 0u)
    {
        EMBED_CALL(code_main_append, PluginsCodeCtx, .mains = mains,
                   .name = (one != NULL) ? one : (font ? "font.pen" : "plugin.js"));
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return root != CLI_JSON_NONE;
}

// whether `name` is a file of the plugin's own folder: each part of it none empty, `.` or `..`, and the name not whole
EMBED_INLINE int code_own(const PluginsCodeCtx *args)
{
    int own = (args->name[0] != '/') && (args->name[0] != '\\') &&
              (cellul.chr(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES, .byte = ':'}) == NULL);
    const char *part = args->name;
    while (own && (part[0] != '\0'))
    {
        const char *end = part;
        end += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = end, .at = 0ULL,
                          .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = CLI_POOL_BYTES}), .set = "/\\");
        const unsigned long long length = (unsigned long long)(end - part);
        own = (length != 0ULL) && !((length == 1u) && (part[0] == '.')) &&
              !((length == 2u) && (part[0] == '.') && (part[1] == '.'));
        part = (end[0] != '\0') ? (end + 1) : end;
    }
    return own && (args->name[0] != '\0');
}

// The file `name` of the plugin's folder `folder` read onto the end of `out`: 1, or 0 with why given. With no `out`,
// its size goes onto `bytes_out`
EMBED_INLINE int code_file_read(const PluginsCodeCtx *args)
{
    char file[CLI_PATH_MAX_LEN];
    VerbaLinea line = {file, sizeof(file), 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    unsigned long long file_size = 0ULL;
    const int sized = (mmgr_line_finish(&line) != 0ULL) && EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx,
                                                                      .path = file, .size_pointer = &file_size);
    if ((args->out == NULL) && sized)
    {
        *args->bytes_out += file_size;
        return 1;
    }
    const unsigned long long capacity =
        ((args->out != NULL) && mmgr_line_ok(args->out)) ? (args->out->capacity - args->out->at) : 0ULL;
    const int found = sized && (capacity > file_size);
    const unsigned long long size =
        found ? qry_member_file_read(file, (unsigned char *)(args->out->out + args->out->at), capacity)
              : QRY_MEMBER_UNREAD;
    if (size == QRY_MEMBER_UNREAD)
    {
        cli_message_put(&(CliMessageCfg){.id = "devcontainer-plan.cannot-read",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"file"},
                                         .values = (const char *const[]){file},
                                         .count = 1u});
        return 0;
    }
    args->out->at += size;
    return 1;
}

// What one call of cli_plugins_code_in works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliCodeMains mains;
} CliPluginsCodeInCell;

// cli_plugins_code_in, working in `cell`
static int cli_plugins_code_in_with(const CliPluginsIdCfg *args, CliPluginsCodeInCell *cell)
{
    int done =
        EMBED_CALL(code_mains_read, PluginsCodeCtx, .text = args->text, .size = args->size, .mains = &cell->mains);
    if (!done)
    {
        cli_message_put(&(CliMessageCfg){.id = "plugins-code.plugin-json-does-not",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"id"},
                                         .values = (const char *const[]){args->id},
                                         .count = 1u});
    }
    for (unsigned int at = 0u; done && (at < cell->mains.mains); at += 1u)
    {
        done = EMBED_CALL(code_own, PluginsCodeCtx, .name = cell->mains.main[at]);
        if (!done)
        {
            cli_message_put(&(CliMessageCfg){.id = "plugins-code.names-which-not-file",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"id", "main"},
                                             .values = (const char *const[]){args->id, cell->mains.main[at]},
                                             .count = 2u});
        }
    }
    for (unsigned int at = 0u; done && (at < cell->mains.mains); at += 1u)
    {
        if (args->out != NULL)
        {
            mmgr_line_put(args->out, (at > 0u) ? "\n" : "");
        }
        else
        {
            *args->bytes_out += (at > 0u) ? 1ULL : 0ULL;
        }
        done = EMBED_CALL(code_file_read, PluginsCodeCtx, .folder = args->folder_read, .name = cell->mains.main[at],
                          .out = args->out, .err_msg = args->err_msg, .bytes_out = args->bytes_out);
    }
    return done;
}

int cli_plugins_code_in(const CliPluginsIdCfg *args)
{
    if (args->out == NULL)
    {
        *args->bytes_out = 0ULL;
    }
    CliPluginsCodeInCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_plugins_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_plugins_code_in_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_plugins_owner);
    return done;
}
