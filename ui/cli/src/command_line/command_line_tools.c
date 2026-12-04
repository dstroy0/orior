// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_tools.c: `imp file plugins` lists every plugin with its id, where it comes from, its name and the
// extensions it opens. It marks a plugin of the reader's that stands in for one that comes with impero.
// `imp file new-plugin` writes a language plugin to the reader's plugins folder. `imp file toolchains add` adds the
// toolchain that it describes, with its name, then each flag and its value
#include "../messages/messages.h"
#include "../plugins/plugins.h"
#include "../text/text.h"
#include "../toolchains/toolchains.h"
#include "command_line_internal.h"

// the max plugins in the list, and the rows that hold their capacity
#define CLI_PLUGINS_LISTING 1024u

// the nodes and the bytes of texts a tree made of a command's words contains past those its words make
#define CLI_TOOLS_NODES_MORE 64u
#define CLI_TOOLS_TEXT_MORE 1024ULL

// What one call works in, a cell of the temporary tier that each entry takes and gives back. That is the tree that a
// command's words make, whose nodes the call gives back after the read, and the line written
typedef struct
{
    CliJson json;
    char line[1u << 16u];
} CliToolsScratch;

// A plugin's row: its id, where it comes from, its name and the extensions it opens
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    char source[CLI_NAME_MAX_LEN];
    char name[CLI_NAME_MAX_LEN];
    char opens[1024];
} CliPluginRow;

// What one listing of the plugins works in, a cell of the temporary tier that the call takes and gives back. That
// is the rows listed and their count, and the line written
typedef struct
{
    CliPluginRow row[CLI_PLUGINS_LISTING];
    unsigned int count;
    char line[1u << 16u];
} CliPluginsListing;

typedef struct
{
    char *into;
    unsigned long long capacity;
    const char *text;
    unsigned long long size;
    VerbaLinea *line;
    unsigned long long width;
    const char *const *words;
    unsigned int count;
    unsigned int object;
    const char *name;
    const char *one;
    const char *other;
    VerbaLinea *err_msg;
    unsigned int at;
    CliToolsScratch *scratch;
} CommandLineToolsCtx;

// a flag of new-plugin that the call refuses, because its closing word is absent
#define CLI_TOOLS_REFUSED 0xffffffffu
// `text` copied into `into`, sized for `capacity`, cut where it does not fit
EMBED_INLINE void tools_copy(const CommandLineToolsCtx *args)
{
    const unsigned long long copied_len = (args->size < args->capacity) ? args->size : args->capacity - 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->into, .src = args->text, .bytes = copied_len});
    args->into[copied_len] = '\0';
}

// a plugin's row made from its plugin.json
static void tools_plugin_row(const CliEachPluginCfg *args)
{
    CliPluginsListing *const listing = args->context;
    if (listing->count >= CLI_PLUGINS_LISTING)
    {
        return;
    }
    CliPluginRow *const row = &listing->row[listing->count];
    listing->count += 1u;
    EMBED_CALL(tools_copy, CommandLineToolsCtx, .into = row->id, .capacity = sizeof(row->id), .text = args->plugin->id,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->plugin->id, .cap = CLI_POOL_BYTES}));
    EMBED_CALL(tools_copy, CommandLineToolsCtx, .into = row->source, .capacity = sizeof(row->source),
               .text = args->plugin->source,
               .size = cellul.len(&(CatenaFinitaCfg){.src = args->plugin->source, .cap = CLI_POOL_BYTES}));
    // the tree the plugins module keeps for the plugin. The record views the kept tree's cells, and this
    // reader gives none of them back
    const CliJson json = (args->plugin->json != NULL) ? *args->plugin->json : (CliJson){0};
    const unsigned int read = (args->plugin->json != NULL) ? args->plugin->root : CLI_JSON_NONE;
    if (read == CLI_JSON_NONE)
    {
        // the call reads a text that is no JSON once more, only to say why
        char why[512];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        CliJson unread;
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &unread,
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        (void)EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &unread,
                         .text = args->plugin->text, .size = args->plugin->size, .nodes_more = 0u, .text_more = 0ULL,
                         .err_msg = &err_msg, .owner = g_cli_command_line_owner);
        g_platform_guard->persistent_buf_release(unread.node, mmgr_owner_of_buf(platform_pool_series(), unread.node));
        VerbaLinea name = {row->name, sizeof(row->name), 0ULL};
        mmgr_line_put(&name, cli_message("command-line-tools.does-not-read"));
        mmgr_line_put_n(&name, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        (void)mmgr_line_finish(&name);
        row->opens[0] = '\0';
        return;
    }
    const char *const name =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = read, .name = "name"),
                   .length_pointer = NULL);
    EMBED_CALL(
        tools_copy, CommandLineToolsCtx, .into = row->name, .capacity = sizeof(row->name),
        .text = (name != NULL) ? name : args->plugin->id,
        .size = cellul.len(&(CatenaFinitaCfg){.src = (name != NULL) ? name : args->plugin->id, .cap = CLI_POOL_BYTES}));
    VerbaLinea opens = {row->opens, sizeof(row->opens), 0ULL};
    const unsigned int extensions = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = &json, .object = read, .name = "extensions");
    const unsigned int first = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                          .node = extensions, .type = CFG_JSON_ARRAY)
                                   ? json.node[extensions].first
                                   : CLI_JSON_NONE;
    for (unsigned int extension = first; extension != CLI_JSON_NONE; extension = json.node[extension].next)
    {
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = &json, .node = extension, .length_pointer = NULL);
        if (text != NULL)
        {
            mmgr_line_put(&opens, (opens.at > 0ULL) ? " ." : ".");
            mmgr_line_put(&opens, text);
        }
    }
    if (mmgr_line_finish(&opens) == 0ULL)
    {
        row->opens[0] = '\0';
    }
}

// `text` written and padded with spaces to `width` characters
EMBED_INLINE void tools_pad(const CommandLineToolsCtx *args)
{
    const char *text = args->text;
    mmgr_line_put(args->line, text);
    for (unsigned long long characters =
             EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = text,
                        .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}));
         characters < args->width; characters += 1ULL)
    {
        mmgr_line_ch(args->line, ' ');
    }
}

int cli_plugins_list(void)
{
    CliPluginsListing *const listing =
        g_platform_guard->temporary_buf_alloc(sizeof(*listing), g_cli_command_line_owner);
    // where the cells cannot meet the listing, it ends as a step that could not start
    if (listing == NULL)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-tools.not-enough-memory-list"));
        return CLI_NO_CODE;
    }
    listing->count = 0u;
    EMBED_CALL(cli_plugins_each_table.each, CliPluginsEachCfg, .each = tools_plugin_row, .context = listing);
    unsigned long long pixel_width[3] = {0ULL, 0ULL, 0ULL};
    for (unsigned int at = 0u; at < listing->count; at += 1u)
    {
        const char *const columns[3] = {listing->row[at].id, listing->row[at].source, listing->row[at].name};
        for (unsigned int column = 0u; column < 3u; column += 1u)
        {
            const unsigned long long size =
                cellul.len(&(CatenaFinitaCfg){.src = columns[column], .cap = CLI_POOL_BYTES});
            pixel_width[column] = (size > pixel_width[column]) ? size : pixel_width[column];
        }
    }
    for (unsigned int at = 0u; at < listing->count; at += 1u)
    {
        int replaced = 0;
        for (unsigned int user = 0u;
             (user < listing->count) &&
             (cellul.eq(&(CatenaFinitaCfg){.src = listing->row[at].source, .other = "bundled", .cap = CLI_POOL_BYTES}));
             user += 1u)
        {
            replaced |= (cellul.eq(&(CatenaFinitaCfg){
                            .src = listing->row[user].source, .other = "user", .cap = CLI_POOL_BYTES})) &&
                        (cellul.eq(&(CatenaFinitaCfg){
                            .src = listing->row[user].id, .other = listing->row[at].id, .cap = CLI_POOL_BYTES}));
        }
        VerbaLinea line = {listing->line, sizeof(listing->line), 0ULL};
        EMBED_CALL(tools_pad, CommandLineToolsCtx, .line = &line, .text = listing->row[at].id, .width = pixel_width[0]);
        mmgr_line_put(&line, "  ");
        EMBED_CALL(tools_pad, CommandLineToolsCtx, .line = &line,
                   .text = replaced ? "bundled, replaced" : listing->row[at].source, .width = pixel_width[1]);
        mmgr_line_put(&line, "  ");
        EMBED_CALL(tools_pad, CommandLineToolsCtx, .line = &line, .text = listing->row[at].name,
                   .width = pixel_width[2]);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, listing->row[at].opens);
        EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = listing->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
    char folder[CLI_PATH_MAX_LEN];
    if (EMBED_CALL(cli_folder_internal.home_plugins, CliFolderCtx, .folder_out = folder))
    {
        VerbaLinea line = {listing->line, sizeof(listing->line), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "command-line-tools.reader-s-plugins",
                                         .out = &line,
                                         .names = (const char *const[]){"folder"},
                                         .values = (const char *const[]){folder},
                                         .count = 1u});
        EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = listing->line,
                   .size = mmgr_line_ok(&line) ? line.at : 0ULL);
    }
    g_platform_guard->persistent_buf_release(listing, g_cli_command_line_owner);
    return 0;
}

// an empty tree in a cell of the size that `count` words make. Each comma of the words is a node, and the texts are
// twice their bytes at max. 1, or 0 where the pool refuses the cell
EMBED_INLINE int tools_tree_reserve(const CommandLineToolsCtx *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        bytes += cellul.len(&(CatenaFinitaCfg){.src = args->words[at], .cap = CLI_POOL_BYTES}) + 1ULL;
    }
    g_platform_guard->persistent_buf_release(args->scratch->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), args->scratch->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&args->scratch->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = &args->scratch->json,
                      .nodes_max = (unsigned int)bytes + (4u * args->count) + CLI_TOOLS_NODES_MORE,
                      .text_max = (2ULL * bytes) + CLI_TOOLS_TEXT_MORE, .what = "a tree made of a command's words",
                      .owner = g_cli_command_line_owner);
}

// `text` split at commas into its parts, each trimmed, the empty ones left out
EMBED_INLINE unsigned int tools_list(const CommandLineToolsCtx *args)
{
    const char *text = args->text;
    const unsigned int list = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &args->scratch->json,
                                         .type = CFG_JSON_ARRAY);
    const char *part = text;
    for (;;)
    {
        const char *const comma = cellul.chr(&(CatenaFinitaCfg){.src = part, .cap = CLI_POOL_BYTES, .byte = ','});
        const unsigned long long size = (comma != NULL)
                                            ? (unsigned long long)(comma - part)
                                            : cellul.len(&(CatenaFinitaCfg){.src = part, .cap = CLI_POOL_BYTES});
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = part, .size = size,
                   .from_u64s = &from, .to_u64s = &to);
        if (to > from)
        {
            EMBED_CALL(
                cli_json_tree_array.json_append, CliJsonTreeArrayCfg, .json = &args->scratch->json, .array = list,
                .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                    .json = &args->scratch->json, .text = part + from, .length = to - from));
        }
        if (comma == NULL)
        {
            return list;
        }
        part = comma + 1;
    }
}

// a string member set
EMBED_INLINE void tools_set_text(const CommandLineToolsCtx *args)
{
    unsigned int object = args->object;
    const char *name = args->name;
    const char *text = args->text;
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
               .object = object, .name = name,
               .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                   .json = &args->scratch->json, .text = text,
                                   .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})));
}

// a line of the errors made of two texts
EMBED_INLINE void tools_err_two(const CommandLineToolsCtx *args)
{
    VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
    mmgr_line_put(&line, args->one);
    mmgr_line_put(&line, args->other);
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the opening of the block comment, the word after the flag at `at`, and its closing, the next word. The call sets
// them on the plugin's `object`. 2, the words it takes, or CLI_TOOLS_REFUSED with why given where the `count` words end
// before its closing
EMBED_INLINE unsigned int tools_block_comment(const CommandLineToolsCtx *args)
{
    if (args->at + 2u >= args->count)
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-tools.block-comment-needs-two"));
        return CLI_TOOLS_REFUSED;
    }
    const unsigned int block = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg,
                                          .json = &args->scratch->json, .type = CFG_JSON_ARRAY);
    for (unsigned int part = 1u; part <= 2u; part += 1u)
    {
        const char *const text = args->words[args->at + part];
        EMBED_CALL(cli_json_tree_array.json_append, CliJsonTreeArrayCfg, .json = &args->scratch->json, .array = block,
                   .value = EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg,
                                       .json = &args->scratch->json, .text = text,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES})));
    }
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
               .object = args->object, .name = "blockComment", .value = block);
    return 2u;
}

// the flag at `at` of the `count` words, with the words after it set on the plugin's `object` as a list, a text or
// the block comment. The count of words that the flag takes, 0 where it is none of these, or CLI_TOOLS_REFUSED with
// why given
EMBED_INLINE unsigned int tools_valued_flag(const CommandLineToolsCtx *args)
{
    static const char *const s_lists[5][2] = {{"--ext", "extensions"},
                                              {"--keywords", "keywords"},
                                              {"--types", "types"},
                                              {"--constants", "constants"},
                                              {"--quotes", "quotes"}};
    static const char *const s_texts[3][2] = {{"--id", "id"}, {"--from", "from"}, {"--line-comment", "lineComment"}};
    const char *const word_text = args->words[args->at];
    const char *const value = args->words[args->at + 1u];
    for (unsigned int list = 0u; list < 5u; list += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = s_lists[list][0], .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
                       .object = args->object, .name = s_lists[list][1],
                       .value = EMBED_CALL(tools_list, CommandLineToolsCtx, .scratch = args->scratch, .text = value));
            return 1u;
        }
    }
    for (unsigned int text = 0u; text < 3u; text += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = s_texts[text][0], .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = args->object,
                       .name = s_texts[text][1], .text = value);
            return 1u;
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = "--block-comment", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(tools_block_comment, CommandLineToolsCtx, .scratch = args->scratch, .words = args->words,
                          .count = args->count, .at = args->at, .object = args->object);
    }
    return 0u;
}

// a flag `name` that new-plugin does not take, refused with why given. The flag needs a value where `text`, the next
// word, is NULL. Else new-plugin does not take the flag
EMBED_INLINE void tools_flag_refused(const CommandLineToolsCtx *args)
{
    if (args->text == NULL)
    {
        EMBED_CALL(tools_err_two, CommandLineToolsCtx, .scratch = args->scratch, .one = args->name,
                   .other = " needs a value");
        return;
    }
    VerbaLinea line = {args->scratch->line, sizeof(args->scratch->line), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "command-line-tools.new-plugin-takes-no",
                                     .out = &line,
                                     .names = (const char *const[]){"name"},
                                     .values = (const char *const[]){args->name},
                                     .count = 1u});
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = args->scratch->line,
               .size = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the language plugin `new-plugin` describes written, the tree allocated for its words: 0, or CLI_WRONG with why given
EMBED_INLINE int tools_new_plugin(const CommandLineToolsCtx *args)
{
    const unsigned int spec = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &args->scratch->json,
                                         .type = CFG_JSON_OBJECT);
    char name_text[1u << 12u];
    VerbaLinea name = {name_text, sizeof(name_text), 0ULL};
    int replace = 0;
    unsigned int at = 0u;
    while (at < args->count)
    {
        const char *const word_text = args->words[at];
        const char *const value = (at + 1u < args->count) ? args->words[at + 1u] : NULL;
        const int replacing =
            cellul.eq(&(CatenaFinitaCfg){.src = word_text, .other = "--replace", .cap = CLI_POOL_BYTES});
        replace = replace || replacing;
        const unsigned int reserved =
            (!replacing && (value != NULL))
                ? EMBED_CALL(tools_valued_flag, CommandLineToolsCtx, .scratch = args->scratch, .words = args->words,
                             .count = args->count, .at = at, .object = spec)
                : 0u;
        if (reserved == CLI_TOOLS_REFUSED)
        {
            return CLI_WRONG;
        }
        const int known = replacing || (reserved != 0u);
        if (!known && (cellul.starts(&(CatenaFinitaCfg){.src = word_text, .other = "--", .cap = CLI_POOL_BYTES})))
        {
            EMBED_CALL(tools_flag_refused, CommandLineToolsCtx, .scratch = args->scratch, .name = word_text,
                       .text = value);
            return CLI_WRONG;
        }
        if (!known)
        {
            mmgr_line_put(&name, (name.at > 0ULL) ? " " : "");
            mmgr_line_put(&name, word_text);
        }
        at += 1u + reserved;
    }
    (void)mmgr_line_finish(&name);
    EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = spec, .name = "name",
               .text = name_text);
    char folder[CLI_PATH_MAX_LEN];
    char why[4096];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_plugins_err_msg.create, CliPluginsErrMsgCfg, .json = &args->scratch->json, .spec = spec,
                    .replace = replace, .folder = folder, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = why,
                   .size = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return CLI_WRONG;
    }
    EMBED_CALL(cli_command_line_internal.out, CliCommandLineCtx, .text = folder);
    return 0;
}

// cli_new_plugin, with its scratch texts in the cell `scratch`
static int cli_new_plugin_with(const CliCommandLineWordsCountCtx *args, CliToolsScratch *scratch)
{
    if (!EMBED_CALL(tools_tree_reserve, CommandLineToolsCtx, .scratch = scratch, .words = args->words,
                    .count = args->count))
    {
        EMBED_CALL(cli_command_line_internal.err, CliCommandLineCtx,
                   .text = cli_message("command-line-tools.not-enough-memory-words-2"));
        return CLI_WRONG;
    }
    const int written = EMBED_CALL(tools_new_plugin, CommandLineToolsCtx, .scratch = scratch, .words = args->words,
                                   .count = args->count);
    g_platform_guard->persistent_buf_release(scratch->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), scratch->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&scratch->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return written;
}

int cli_new_plugin(const CliCommandLineWordsCountCtx *args)
{
    CliToolsScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_cli_command_line_owner);
    if (scratch == NULL)
    {
        return CLI_NO_CODE;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int done = cli_new_plugin_with(args, scratch);
    g_platform_guard->persistent_buf_release(scratch, g_cli_command_line_owner);
    return done;
}

// The toolchain `add` describes: its name, then each flag and its value, made in the tree: its node, or CLI_JSON_NONE
// with why given
EMBED_INLINE unsigned int tools_describe(const CommandLineToolsCtx *args)
{
    if ((args->count == 0u) ||
        (cellul.starts(&(CatenaFinitaCfg){.src = args->words[0], .other = "--", .cap = CLI_POOL_BYTES})))
    {
        mmgr_line_put(args->err_msg, cli_message("command-line-tools.add-needs-toolchain-name"));
        return CLI_JSON_NONE;
    }
    if (!tools_tree_reserve(args))
    {
        mmgr_line_put(args->err_msg, cli_message("command-line-tools.not-enough-memory-words"));
        return CLI_JSON_NONE;
    }
    const unsigned int tool = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &args->scratch->json,
                                         .type = CFG_JSON_OBJECT);
    EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = tool, .name = "id", .text = "");
    EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = tool, .name = "name",
               .text = args->words[0]);
    EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = tool, .name = "group",
               .text = "");
    EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = tool, .name = "for",
               .text = "");
    EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
               .object = tool, .name = "programs",
               .value = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &args->scratch->json,
                                   .type = CFG_JSON_ARRAY));
    for (unsigned int at = 1u; at < args->count; at += 2u)
    {
        if (at + 1u >= args->count)
        {
            cli_message_put(&(CliMessageCfg){.id = "command-line-tools.needs-value",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"words"},
                                             .values = (const char *const[]){args->words[at]},
                                             .count = 1u});
            return CLI_JSON_NONE;
        }
        const char *const flag = args->words[at];
        const char *const value = args->words[at + 1u];
        if ((cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--group", .cap = CLI_POOL_BYTES})) ||
            (cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--for", .cap = CLI_POOL_BYTES})) ||
            (cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--id", .cap = CLI_POOL_BYTES})))
        {
            EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = tool, .name = flag + 2,
                       .text = value);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--program", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
                       .object = tool, .name = "programs",
                       .value = EMBED_CALL(tools_list, CommandLineToolsCtx, .scratch = args->scratch, .text = value));
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--version", .cap = CLI_POOL_BYTES}))
        {
            EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
                       .object = tool, .name = "version",
                       .value = EMBED_CALL(tools_list, CommandLineToolsCtx, .scratch = args->scratch, .text = value));
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = flag, .other = "--install", .cap = CLI_POOL_BYTES}))
        {
            unsigned int install = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &args->scratch->json, .object = tool, .name = "install");
            if (install == CLI_JSON_NONE)
            {
                install = EMBED_CALL(cli_json_tree_type.json_init, CliJsonTreeTypeCfg, .json = &args->scratch->json,
                                     .type = CFG_JSON_OBJECT);
                EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &args->scratch->json,
                           .object = tool, .name = "install", .value = install);
            }
            EMBED_CALL(tools_set_text, CommandLineToolsCtx, .scratch = args->scratch, .object = install, .name = "any",
                       .text = value);
        }
        else
        {
            cli_message_put(&(CliMessageCfg){.id = "command-line-tools.add-does-not-know",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"flag"},
                                             .values = (const char *const[]){flag},
                                             .count = 1u});
            return CLI_JSON_NONE;
        }
    }
    return tool;
}

// the toolchain that `add` describes, added. 1 with a report of the addition into `out`, or 0 with why given
// cli_toolchain_add, with its scratch texts in the cell `scratch`
static int cli_toolchain_add_with(const CliCommandLineOutErrMsgCtx *args, CliToolsScratch *scratch)
{
    VerbaLinea *err_msg = args->err_msg;
    const unsigned int tool = EMBED_CALL(tools_describe, CommandLineToolsCtx, .scratch = scratch, .words = args->words,
                                         .count = args->count, .err_msg = err_msg);
    char id[CLI_NAME_MAX_LEN];
    const int added = (tool != CLI_JSON_NONE) &&
                      EMBED_CALL(cli_toolchains_err_msg.add, CliToolchainsErrMsgCfg, .supplied = &scratch->json,
                                 .tool = tool, .id_out = id, .err_msg = err_msg);
    g_platform_guard->persistent_buf_release(scratch->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), scratch->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&scratch->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (!added)
    {
        return 0;
    }
    cli_message_put(&(CliMessageCfg){.id = "command-line-tools.added-imp-file-toolchains",
                                     .out = args->out,
                                     .names = (const char *const[]){"id"},
                                     .values = (const char *const[]){id},
                                     .count = 1u});
    return 1;
}

int cli_toolchain_add(const CliCommandLineOutErrMsgCtx *args)
{
    CliToolsScratch *const scratch = g_platform_guard->temporary_buf_alloc(sizeof(*scratch), g_cli_command_line_owner);
    if (scratch == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("command-line-tools.cells-cannot-meet-addition"));
        return 0;
    }
    // the cell starts zero, as the statics did
    memor.set(&(MemoriaCfg){.dst = scratch, .val = 0, .bytes = sizeof(*scratch)});
    const int done = cli_toolchain_add_with(args, scratch);
    g_platform_guard->persistent_buf_release(scratch, g_cli_command_line_owner);
    return done;
}
