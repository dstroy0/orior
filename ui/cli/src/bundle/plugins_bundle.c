// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_bundle.c: the program that builds into the command line what comes with orior. That is first the plugins:
// each folder under ui/plugins that holds a plugin.json by the folder's name. The program writes them as
// plugins_bundled.c, with the table bundled_plugins of each one's id and bytes. It reads a coded plugin's code as the
// window reads a reader's, in the order of their names. Next come the toolchains that impero knows, the bytes of
// toolchains.json as bundled_toolchains_json. Then the menus and the command line's words, the bytes of commands.json
// as bundled_commands_json
//
// Then comes the host that runs a script plugin's code, the bytes of scripts/host.js as bundled_scripts_host. Then come
// the notes of the release, the bytes of release_notes.md as bundled_release_notes. Then come the rulesets of reddo,
// the bytes of each `.rrs` file of their folder, with the table bundled_rulesets of their names.
//
// Last come the message catalogs, one for each locale's file in the first messages' folder, with the table
// bundled_messages of their tags. A later messages' folder, as the folder of a program of its own, joins its members to
// the catalog of each locale.
//
// Run it as `plugins_bundle <plugins> <toolchains.json> <commands.json> <host.js> <release_notes.md> <rulesets>
// <messages>... <out.c>`. The program writes the file a piece at a time. A plugin's array goes through a line of fixed
// bytes, which puts its text on the end of the file each time it fills. Each other piece's text goes in a cell of the
// temporary tier, sized to the bytes it encodes
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/reddo/reddo2d/rules.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../text/sort.h"

// the bundled tables of the bundler itself, which runs before plugins_bundled.c exists: empty
static const Bundled s_bundled[1] = {{NULL, NULL, 0ULL, NULL, 0ULL}};
static const MessagesBundled s_messages[1] = {{"", NULL, 0ULL}};

const Bundled *bundled_plugins(void)
{
    return s_bundled;
}

unsigned int bundled_plugins_count(void)
{
    return 0u;
}

const MessagesBundled *bundled_messages(void)
{
    return s_messages;
}

unsigned int bundled_messages_count(void)
{
    return 0u;
}

// A plugin found under the plugins' folder: its id, and whether its plugin.json read and went into the bundle. For a
// script plugin, also whether its code went into the bundle, and that code's bytes
typedef struct
{
    char id[NAME_MAX_LEN];
    unsigned long long code_size;
    int bundled;
    int coded;
} CliBundlePlugin;

// the plugins found, in a movable cell of the run grown as the folder's names fill it, in the order of their names
#define CLI_BUNDLE_FIRST (16ULL * sizeof(CliBundlePlugin))

typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long bytes;
    unsigned int count;
} CliBundleFound;

// the bytes of each byte's text in an array, and of each line's lead over a plain byte's
#define CLI_BUNDLE_BYTE_TEXT 6ULL

#define CLI_BUNDLE_LINE_LEAD 4ULL

#define CLI_BUNDLE_LINE_BYTES 24ULL

// the bytes an array's text takes past its bytes' own and its name's: its head, its tail and its size line
#define CLI_BUNDLE_ARRAY_MORE 128ULL

// the bytes of the line that a plugin's array goes through on its way to the file
#define CLI_BUNDLE_STAGE 65536u

typedef struct
{
    VerbaLinea *out;
    const char *prefix;
    unsigned int at;
    const unsigned char *bytes;
    unsigned long long size;
    const unsigned char *text;
    const char *plugins;
    const char *folder;
    const char *id;
    char *path;
    const char *path_read;
    const char *name;
    const char *written;
    int fresh;
    // 1 where the bytes of a text get the calls that give them and their size
    int given;
    unsigned long long needed;
    CliBundlePlugin *plugin;
    CliBundleFound *found;
    char *const *folders;
    unsigned int folders_count;
    unsigned long long *size_out;
} PluginsBundleCtx;

// The folder that the code reads a coded plugin's code from, and the bytes of its files, summed as the code finds each
// one
typedef struct
{
    const char *folder;
    unsigned long long bytes;
} CliBundleFolder;

// the plugins' cell grown to `needed` bytes where it is less, doubled from its size: 1, or 0 where the cells cannot
// meet it. The code copies its records over and gives back the cell from before
EMBED_INLINE int toolchains_cell_grown(const PluginsBundleCtx *args)
{
    if (args->needed <= args->found->bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (args->found->bytes != 0ULL) ? (args->found->bytes * 2ULL) : CLI_BUNDLE_FIRST;
    const unsigned long long bytes = (doubled < args->needed) ? args->needed : doubled;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_bundle_owner);
    if (cell == NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->found->bytes; at += sizeof(CliBundlePlugin))
    {
        CliBundlePlugin record;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->found->cell, .offset = (embed_word)at, .dst = &record, .bytes = sizeof(record)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = (embed_word)at, .src = &record, .bytes = sizeof(record)});
    }
    if (args->found->cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->found->cell, g_bundle_owner);
    }
    args->found->cell = cell;
    args->found->bytes = bytes;
    return 1;
}

// the bytes of the C text that writes `size` bytes as the array `name`
EMBED_INLINE unsigned long long cli_array_text_bytes(const PluginsBundleCtx *args)
{
    const unsigned long long lines = (args->size / CLI_BUNDLE_LINE_BYTES) + 1ULL;
    return (args->size * CLI_BUNDLE_BYTE_TEXT) + (lines * CLI_BUNDLE_LINE_LEAD) +
           (6ULL * cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN})) +
           (2ULL * CLI_BUNDLE_ARRAY_MORE);
}

// the text of `out` put on the end of the file at `written`, or as its start where `fresh`. The call gives 1, or 0
// where the text overran its cell or the file refused it
EMBED_INLINE int cli_appended(const PluginsBundleCtx *args)
{
    return mmgr_line_ok(args->out) && EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->written,
                                                 .bytes = args->out->out, .size = args->out->at, .fresh = args->fresh);
}

// `size` bytes written as the array `prefix` and `at`, ended by a 0 its size leaves out
EMBED_INLINE void cli_bytes_write(const PluginsBundleCtx *args)
{
    mmgr_line_put(args->out, "static const unsigned char ");
    mmgr_line_put(args->out, args->prefix);
    mmgr_line_decimal(args->out, args->at, 1u);
    mmgr_line_put(args->out, "[] = {");
    for (unsigned long long byte = 0ULL; byte < args->size; byte += 1ULL)
    {
        mmgr_line_put(args->out, ((byte % CLI_BUNDLE_LINE_BYTES) == 0ULL) ? "\n    0x" : " 0x");
        mmgr_line_hex(args->out, args->bytes[byte], 2u);
        mmgr_line_ch(args->out, ',');
    }
    mmgr_line_put(args->out, "\n    0x00};\n\n");
}

// the flush of an array's line: the `size` bytes of `bytes` put on the end of the file at `context`. 1, or 0 where the
// file refuses them
static int cli_array_flushed(void *context, const char *bytes, size_t size)
{
    return EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = (const char *)context, .bytes = bytes,
                      .size = size, .fresh = 0);
}

// the `size` bytes written as the array `prefix` and `at`, through a line of CLI_BUNDLE_STAGE bytes. The line puts its
// text on the end of the file at `written` each time it fills. The last flush puts the rest: 1, or 0 where the file
// refuses
EMBED_INLINE int cli_array_appended(const PluginsBundleCtx *args)
{
    char stage[CLI_BUNDLE_STAGE];
    // the line keeps the path as its context and only reads it, as the flush does
    VerbaLinea out = {.out = stage,
                      .capacity = sizeof(stage),
                      .at = 0u,
                      .flush = cli_array_flushed,
                      .context = (void *)(embed_word)args->written};
    EMBED_CALL(cli_bytes_write, PluginsBundleCtx, .out = &out, .prefix = args->prefix, .at = args->at,
               .bytes = args->bytes, .size = args->size);
    return mmgr_line_flush(&out) ? 1 : 0;
}

// whether the plugin.json `text`, `size` bytes, is a script plugin's or a font plugin's, the two that carry code
EMBED_INLINE int cli_coded(const PluginsBundleCtx *args)
{
    const unsigned char *text = args->text;
    unsigned long long size = args->size;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = (const char *)text, .size = size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_bundle_owner);
    const char *const type =
        (root != JSON_NONE) ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = root, .name = "type"),
                                         .length_pointer = NULL)
                            : NULL;
    const int script =
        (type != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "script", .cap = NAME_MAX_LEN}) ||
                           cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "font", .cap = NAME_MAX_LEN}));
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return script;
}

// Each file of a coded plugin's folder: its bytes summed, which bound the code the folder's files make
static void cli_code_file_each(const EachNameIsFolderCfg *args)
{
    CliBundleFolder *const folder = args->context;
    if (args->is_folder)
    {
        return;
    }
    char file[PATH_MAX_LEN];
    VerbaLinea line = {file, sizeof(file), 0ULL};
    mmgr_line_put(&line, folder->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&line) != 0ULL) &&
        EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = file, .size_pointer = &size))
    {
        folder->bytes += size + 1ULL;
    }
}

// the code of the script plugin at `at`, `plugin`, under `plugins`, whose plugin.json is `size` bytes of `text`. The
// code reads it into a cell of its folder's files' size. Then it writes it as the array s_code_ and `at` on the end of
// the file at `written`. It records in `plugin` that it wrote the code: 1, or 0 where it does not read
EMBED_INLINE int cli_code_bundle(const PluginsBundleCtx *args)
{
    CliBundleFolder folder = {NULL, 0ULL};
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, args->plugins);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->plugin->id);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return 0;
    }
    folder.folder = path;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path, .each = cli_code_file_each,
               .context_bytess = &folder);
    char *const code_text = g_platform_guard->temporary_buf_alloc(folder.bytes + 1ULL, g_bundle_owner);
    if (code_text == NULL)
    {
        return 0;
    }
    VerbaLinea code = {code_text, folder.bytes + 1ULL, 0ULL};
    char why[PATH_MAX_LEN * 2u];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int read =
        EMBED_CALL(plugins_id.code_in, PluginsIdCfg, .id = args->plugin->id, .folder_read = path,
                   .text = (const char *)args->text, .size = args->size, .out = &code, .err_msg = &err_msg) &&
        mmgr_line_ok(&code) &&
        EMBED_CALL(cli_array_appended, PluginsBundleCtx, .prefix = "s_code_", .at = args->at,
                   .bytes = (const unsigned char *)code_text, .size = code.at, .written = args->written);
    g_platform_guard->buf_release(code_text, g_bundle_owner);
    args->plugin->coded = read;
    args->plugin->code_size = read ? code.at : 0ULL;
    return read;
}

// Each folder under the plugins' folder taken and recorded after the others, the cell grown to hold it
static void cli_folder_each(const EachNameIsFolderCfg *args)
{
    CliBundleFound *const retained = args->context;
    if (!args->is_folder || (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) >= NAME_MAX_LEN) ||
        !EMBED_CALL(toolchains_cell_grown, PluginsBundleCtx, .found = retained,
                    .needed = ((unsigned long long)retained->count + 1ULL) * sizeof(CliBundlePlugin)))
    {
        return;
    }
    CliBundlePlugin found = {{0}, 0ULL, 0, 0};
    VerbaLinea id = {found.id, sizeof(found.id), 0ULL};
    mmgr_line_put(&id, args->name);
    (void)mmgr_line_finish(&id);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = retained->cell,
                            .offset = (embed_word)retained->count * sizeof(CliBundlePlugin),
                            .src = &found,
                            .bytes = sizeof(CliBundlePlugin)});
    retained->count += 1u;
}

// two plugins in the order of their ids
static int cli_plugin_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = ((const CliBundlePlugin *)one)->id,
                      .other_pointer = ((const CliBundlePlugin *)other)->id);
}

// the plugins found put in the order of their ids once, in a cell of the call that the code sorts and copies back. 1,
// or 0 where the cells cannot meet it
EMBED_INLINE int cli_found_sorted(const PluginsBundleCtx *args)
{
    const unsigned long long bytes = (unsigned long long)args->found->count * sizeof(CliBundlePlugin);
    if (bytes == 0ULL)
    {
        return 1;
    }
    CliBundlePlugin *const records = g_platform_guard->temporary_buf_alloc(bytes, g_bundle_owner);
    if (records == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->found->cell, .offset = 0ULL, .dst = records, .bytes = bytes});
    EMBED_CALL(cli_sort, CliSortCfg, .base = records, .count = args->found->count, .size = sizeof(records[0]),
               .order = cli_plugin_order);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->found->cell, .offset = 0ULL, .src = records, .bytes = bytes});
    g_platform_guard->buf_release(records, g_bundle_owner);
    return 1;
}

// the file at `folder`/`id`/plugin.json into `path`, sized for PATH_MAX_LEN
EMBED_INLINE int cli_plugin_path(const PluginsBundleCtx *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->id);
    mmgr_line_put(&line, "/plugin.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// The `size` bytes at `bytes` written as the static array s_`name`, ended by a 0 that its size leaves out. Where
// `given`, the call `name` gives the array, and `name`_size gives its size. All go on the end of the file at
// `written`: 1, or 0 where the text has no cell or the file refused it
EMBED_INLINE int cli_bytes_bundle(const PluginsBundleCtx *args)
{
    const unsigned long long text_bytes =
        EMBED_CALL(cli_array_text_bytes, PluginsBundleCtx, .size = args->size, .name = args->name);
    char *const text = g_platform_guard->temporary_buf_alloc(text_bytes, g_bundle_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea out = {text, text_bytes, 0ULL};
    mmgr_line_put(&out, "static const unsigned char s_");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "[] = {");
    for (unsigned long long byte = 0ULL; byte < args->size; byte += 1ULL)
    {
        mmgr_line_put(&out, ((byte % CLI_BUNDLE_LINE_BYTES) == 0ULL) ? "\n    0x" : " 0x");
        mmgr_line_hex(&out, args->bytes[byte], 2u);
        mmgr_line_ch(&out, ',');
    }
    mmgr_line_put(&out, "\n    0x00};\n");
    if (args->given)
    {
        mmgr_line_put(&out, "\nconst unsigned char *");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, "(void)\n{\n    return s_");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, ";\n}\n\nunsigned long long ");
        mmgr_line_put(&out, args->name);
        mmgr_line_put(&out, "_size(void)\n{\n    return ");
        mmgr_line_decimal(&out, args->size, 1u);
        mmgr_line_put(&out, "ull;\n}\n");
    }
    const int appended = EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_bundle_owner);
    return appended;
}

// The bytes of the file at `path_read` written as the array `name`, as cli_bytes_bundle writes them. 1, or 0 where the
// code cannot read the file or the text refused
EMBED_INLINE int cli_file_bundle(const PluginsBundleCtx *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path_read,
                                                  .size_pointer = &size, .owner = g_bundle_owner);
    if (bytes == NULL)
    {
        return 0;
    }
    const int appended = EMBED_CALL(cli_bytes_bundle, PluginsBundleCtx, .bytes = bytes, .size = size,
                                    .name = args->name, .written = args->written, .given = 1);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
    return appended;
}

// the plugin at `at` bundled, on the end of the file at `written`. That is its plugin.json's bytes as the array
// s_plugin_ and `at`, then its code where it is a coded plugin's. The call gives 1, or 0 where a coded plugin's code
// does not read, which stops the build. The code records a plugin.json that does not read as not in the bundle
EMBED_INLINE int cli_plugin_bundle(const PluginsBundleCtx *args)
{
    CliBundlePlugin plugin;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->found->cell,
                            .offset = (embed_word)args->at * sizeof(CliBundlePlugin),
                            .dst = &plugin,
                            .bytes = sizeof(CliBundlePlugin)});
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(cli_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path)
            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path, .size_pointer = &size,
                         .owner = g_bundle_owner)
            : NULL;
    if (bytes == NULL)
    {
        plugin.bundled = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->found->cell,
                                .offset = (embed_word)args->at * sizeof(CliBundlePlugin),
                                .src = &plugin,
                                .bytes = sizeof(CliBundlePlugin)});
        return 1;
    }
    int done = EMBED_CALL(cli_array_appended, PluginsBundleCtx, .prefix = "s_plugin_", .at = args->at, .bytes = bytes,
                          .size = size, .written = args->written);
    // the code does not build a coded plugin whose code does not read
    if (done && EMBED_CALL(cli_coded, PluginsBundleCtx, .text = bytes, .size = size))
    {
        done = EMBED_CALL(cli_code_bundle, PluginsBundleCtx, .plugins = args->plugins, .at = args->at,
                          .plugin = &plugin, .text = bytes, .size = size, .written = args->written);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
    plugin.bundled = done;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->found->cell,
                            .offset = (embed_word)args->at * sizeof(CliBundlePlugin),
                            .src = &plugin,
                            .bytes = sizeof(CliBundlePlugin)});
    return done;
}

// The table of the bundled plugins, a line for each one, in a cell sized to the plugins' count. Then the calls that
// give the table and its count. The code puts them on the end of the file at `written`: 1, or 0 where the cells or the
// file refuse
EMBED_INLINE int cli_table_appended(const PluginsBundleCtx *args)
{
    const unsigned long long bytes =
        (((unsigned long long)args->found->count + 1ULL) * (NAME_MAX_LEN + CLI_BUNDLE_ARRAY_MORE)) +
        CLI_BUNDLE_ARRAY_MORE;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_bundle_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea out = {text, bytes, 0ULL};
    mmgr_line_put(&out, "static const Bundled s_bundled[] = {\n");
    unsigned int bundled = 0u;
    for (unsigned int at = 0u; at < args->found->count; at += 1u)
    {
        CliBundlePlugin plugin;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->found->cell,
                                                                     .offset = (embed_word)at * sizeof(CliBundlePlugin),
                                                                     .dst = &plugin,
                                                                     .bytes = sizeof(CliBundlePlugin)});
        if (!plugin.bundled)
        {
            continue;
        }
        char path[PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        EMBED_CALL(cli_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path);
        EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size);
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, plugin.id);
        mmgr_line_put(&out, "\", s_plugin_");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        if (plugin.coded)
        {
            mmgr_line_put(&out, "ull, s_code_");
            mmgr_line_decimal(&out, at, 1u);
            mmgr_line_put(&out, ", ");
            mmgr_line_decimal(&out, plugin.code_size, 1u);
            mmgr_line_put(&out, "ull},\n");
        }
        else
        {
            mmgr_line_put(&out, "ull, NULL, 0ULL},\n");
        }
        bundled += 1u;
    }
    mmgr_line_put(&out, (bundled == 0u) ? "    {\"\", NULL, 0ULL, NULL, 0ULL}};\n\n" : "};\n\n");
    mmgr_line_put(&out, "const Bundled *bundled_plugins(void)\n{\n    return s_bundled;\n}\n\n"
                        "unsigned int bundled_plugins_count(void)\n{\n    return ");
    mmgr_line_decimal(&out, bundled, 1u);
    mmgr_line_put(&out, "u;\n}\n\n");
    const int appended = EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_bundle_owner);
    return appended;
}

// The message catalogs found: the tag of each, the name of its file without .json, and how many. The bound is the
// locales that the program reads at max
#define CLI_BUNDLE_LOCALES 32u
typedef struct
{
    char tag[CLI_BUNDLE_LOCALES][MESSAGES_TAG];
    unsigned int count;
    int refused;
} CliBundleLocales;

// Each file of the messages' folder that ends in .json taken as a locale's catalog. A tag past its bound, or a locale
// past the table's, stops the build
static void cli_locale_each(const EachNameIsFolderCfg *args)
{
    CliBundleLocales *const locales = args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if (args->is_folder || (length <= 5ULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 5ULL, .other = ".json", .cap = 6ULL}))
    {
        return;
    }
    if (((length - 5ULL) >= MESSAGES_TAG) || (locales->count >= CLI_BUNDLE_LOCALES))
    {
        locales->refused = 1;
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = locales->tag[locales->count], .src = args->name, .bytes = length - 5ULL});
    locales->tag[locales->count][length - 5ULL] = '\0';
    locales->count += 1u;
}

static int cli_locale_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = (const char *)one,
                      .other_pointer = (const char *)other);
}

// The rulesets of reddo found: the name of the file of each without .rrs, and how many. The bound is the rulesets that
// one bundle holds at max
#define CLI_BUNDLE_RULESETS 64u
typedef struct
{
    char name[CLI_BUNDLE_RULESETS][REDDO2D_RULE_BYTES];
    unsigned int count;
    int refused;
} CliBundleRulesets;

// Each file of the folder of the rulesets that ends in .rrs taken as a ruleset. A name past its bound, or a ruleset
// past the table's, stops the build
static void cli_ruleset_each(const EachNameIsFolderCfg *args)
{
    CliBundleRulesets *const rulesets = args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if (args->is_folder || (length <= 4ULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 4ULL, .other = ".rrs", .cap = 5ULL}))
    {
        return;
    }
    if (((length - 4ULL) >= REDDO2D_RULE_BYTES) || (rulesets->count >= CLI_BUNDLE_RULESETS))
    {
        rulesets->refused = 1;
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = rulesets->name[rulesets->count], .src = args->name, .bytes = length - 4ULL});
    rulesets->name[rulesets->count][length - 4ULL] = '\0';
    rulesets->count += 1u;
}

// Each ruleset of the folder `folder` bundled on the end of the file at `written`, as the array bundled_ruleset_ and
// its place. Then the table bundled_rulesets of their names, in the order of the names, and its count. 1, or 0 where a
// ruleset does not read or does not fit, or the folder holds none
EMBED_INLINE int cli_rulesets_appended(const PluginsBundleCtx *args)
{
    static CliBundleRulesets s_rulesets;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = cli_ruleset_each, .context_bytess = &s_rulesets);
    EMBED_CALL(cli_sort, CliSortCfg, .base = s_rulesets.name, .count = s_rulesets.count, .size = REDDO2D_RULE_BYTES,
               .order = cli_locale_order);
    if (s_rulesets.refused || (s_rulesets.count == 0u))
    {
        return 0;
    }
    char table[(CLI_BUNDLE_RULESETS + 4u) * (REDDO2D_RULE_BYTES + CLI_BUNDLE_ARRAY_MORE)];
    VerbaLinea out = mmgr_line_over(table, sizeof(table));
    mmgr_line_put(&out, "\nstatic const Reddo2dRulesetBundled s_rulesets[] = {\n");
    for (unsigned int at = 0u; at < s_rulesets.count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        VerbaLinea path_line = mmgr_line_over(path, sizeof(path));
        mmgr_line_put(&path_line, args->folder);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, s_rulesets.name[at]);
        mmgr_line_put(&path_line, ".rrs");
        char name[NAME_MAX_LEN];
        VerbaLinea name_line = mmgr_line_over(name, sizeof(name));
        mmgr_line_put(&name_line, "bundled_ruleset_");
        mmgr_line_decimal(&name_line, at, 1u);
        unsigned long long size = 0ULL;
        const unsigned char *const bytes =
            ((mmgr_line_finish(&path_line) != 0ULL) && (mmgr_line_finish(&name_line) != 0ULL))
                ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path, .size_pointer = &size,
                             .owner = g_bundle_owner)
                : NULL;
        const int bundled = (bytes != NULL) && EMBED_CALL(cli_bytes_bundle, PluginsBundleCtx, .bytes = bytes,
                                                          .size = size, .name = name, .written = args->written);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
        if (!bundled)
        {
            return 0;
        }
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, s_rulesets.name[at]);
        mmgr_line_put(&out, "\", s_");
        mmgr_line_put(&out, name);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\nconst Reddo2dRulesetBundled *bundled_rulesets(void)\n{\n    return s_rulesets;\n}\n\n"
                        "unsigned int bundled_rulesets_count(void)\n{\n    return ");
    mmgr_line_decimal(&out, s_rulesets.count, 1u);
    mmgr_line_put(&out, "u;\n}\n\n");
    return EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
}

// the message folders that one bundle joins at max: the folder of the library, and the folder of a program of its own
#define CLI_BUNDLE_FOLDERS 4u

// The members of the object "messages" of the catalog `bytes`, `size` bytes, between the braces of the object. Their
// first byte goes into `from_out` and their count into `length_out`. Each catalog of orior ends with that object. 1, or
// 0 where the catalog holds no such object
static int cli_members_found(const unsigned char *bytes, unsigned long long size, unsigned long long *from_out,
                             unsigned long long *length_out)
{
    // Explicit cast reads the bytes of the catalog as its text
    const char *const text = (const char *)bytes;
    const char *const named = cellul.find(&(CatenaFinitaCfg){
        .src = text, .cap = size, .other = "\"messages\"", .other_len = sizeof("\"messages\"") - 1u});
    // the name is inside the text, at or after its start
    const char *const open = (named != NULL)
                                 ? cellul.chr(&(CatenaFinitaCfg){
                                       .src = named, .cap = size - (unsigned long long)(named - text), .byte = '{'})
                                 : NULL;
    const char *const outer = cellul.chr_last(&(CatenaFinitaCfg){.src = text, .cap = size, .byte = '}'});
    // the brace of the object is before the brace that ends the catalog, as tested
    const char *const close =
        ((open != NULL) && (outer != NULL) && (outer > open))
            ? cellul.chr_last(&(CatenaFinitaCfg){.src = open, .cap = (unsigned long long)(outer - open), .byte = '}'})
            : NULL;
    if ((close == NULL) || (close <= open))
    {
        return 0;
    }
    // both braces are inside the text, the close after the open, as tested
    *from_out = (unsigned long long)(open - text) + 1ULL;
    *length_out = (unsigned long long)(close - open) - 1ULL;
    return 1;
}

// The catalog of the locale `id` in each of the `folders_count` folders `folders`, bundled as the array `name` on the
// end of the file at `written`. Its size goes into `size_out`. The first folder holds the catalog, and a later folder
// that holds none adds nothing. One catalog goes as its file is. More go as one catalog that holds the members of each,
// in the order of the folders. 1, or 0 where a catalog does not read or has no object "messages"
EMBED_INLINE int cli_catalog_joined(const PluginsBundleCtx *args)
{
    const unsigned char *bytes[CLI_BUNDLE_FOLDERS] = {NULL};
    unsigned long long sizes[CLI_BUNDLE_FOLDERS] = {0ULL};
    unsigned long long froms[CLI_BUNDLE_FOLDERS] = {0ULL};
    unsigned long long lengths[CLI_BUNDLE_FOLDERS] = {0ULL};
    unsigned long long total = 64ULL;
    int read = 1;
    for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
    {
        char path[PATH_MAX_LEN];
        VerbaLinea path_line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&path_line, args->folders[folder]);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, args->id);
        mmgr_line_put(&path_line, ".json");
        bytes[folder] = (mmgr_line_finish(&path_line) != 0ULL)
                            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                         .size_pointer = &sizes[folder], .owner = g_bundle_owner)
                            : NULL;
        read = read && ((folder != 0u) || (bytes[0] != NULL)) &&
               ((bytes[folder] == NULL) ||
                cli_members_found(bytes[folder], sizes[folder], &froms[folder], &lengths[folder]));
        total += lengths[folder] + 1ULL;
    }
    int bundled = 0;
    if (read && (args->folders_count == 1u))
    {
        *args->size_out = sizes[0];
        bundled = EMBED_CALL(cli_bytes_bundle, PluginsBundleCtx, .bytes = bytes[0], .size = sizes[0],
                             .name = args->name, .written = args->written);
    }
    else if (read)
    {
        char *const joined = g_platform_guard->temporary_buf_alloc(total, g_bundle_owner);
        VerbaLinea out = {joined, (joined != NULL) ? total : 0ULL, 0ULL};
        mmgr_line_put(&out, "{\"messages\": {");
        int members = 0;
        for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
        {
            // Explicit cast reads the bytes of the catalog as its text
            const char *const inside = (const char *)bytes[folder] + froms[folder];
            // a catalog with no member holds no quote between its braces, and adds nothing
            if ((bytes[folder] != NULL) &&
                (cellul.chr(&(CatenaFinitaCfg){.src = inside, .cap = lengths[folder], .byte = '"'}) != NULL))
            {
                mmgr_line_put(&out, members ? "," : "");
                (void)mmgr_line_put_n(&out, inside, (size_t)lengths[folder]);
                members = 1;
            }
        }
        mmgr_line_put(&out, "}}");
        *args->size_out = out.at;
        // Explicit cast reads the joined text as the bytes of the array
        bundled = mmgr_line_ok(&out) && (joined != NULL) &&
                  EMBED_CALL(cli_bytes_bundle, PluginsBundleCtx, .bytes = (const unsigned char *)joined, .size = out.at,
                             .name = args->name, .written = args->written);
        g_platform_guard->buf_release(joined, g_bundle_owner);
    }
    for (unsigned int folder = 0u; folder < args->folders_count; folder += 1u)
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes[folder], g_bundle_owner);
    }
    return bundled;
}

// The catalog of each locale of the first folder of `folders` bundled on the end of the file at `written`, as the
// array cli_messages_text_ and its place. The catalog of a locale joins its catalogs in each folder. Then the table
// bundled_messages of each one's tag, in the order of the tags, and its count. 1, or 0 where a catalog does not read, a
// tag does not fit, or the first folder holds no en.json
EMBED_INLINE int cli_messages_appended(const PluginsBundleCtx *args)
{
    static CliBundleLocales s_locales;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folders[0],
               .each = cli_locale_each, .context_bytess = &s_locales);
    EMBED_CALL(cli_sort, CliSortCfg, .base = s_locales.tag, .count = s_locales.count, .size = MESSAGES_TAG,
               .order = cli_locale_order);
    int english = 0;
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        english = english || cellul.eq(&(CatenaFinitaCfg){.src = s_locales.tag[at], .other = "en", .cap = 3ULL});
    }
    if (s_locales.refused || !english)
    {
        return 0;
    }
    char name[NAME_MAX_LEN];
    unsigned long long sizes[CLI_BUNDLE_LOCALES] = {0ULL};
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        VerbaLinea name_line = {name, sizeof(name), 0ULL};
        mmgr_line_put(&name_line, "cli_messages_text_");
        mmgr_line_decimal(&name_line, at, 1u);
        if ((mmgr_line_finish(&name_line) == 0ULL) ||
            !EMBED_CALL(cli_catalog_joined, PluginsBundleCtx, .folders = args->folders,
                        .folders_count = args->folders_count, .id = s_locales.tag[at], .name = name,
                        .written = args->written, .size_out = &sizes[at]) ||
            !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = args->written, .bytes = "\n",
                        .size = 1ULL, .fresh = 0))
        {
            return 0;
        }
    }
    char table[(CLI_BUNDLE_LOCALES + 4u) * (MESSAGES_TAG + CLI_BUNDLE_ARRAY_MORE)];
    VerbaLinea out = {table, sizeof(table), 0ULL};
    mmgr_line_put(&out, "static const MessagesBundled s_messages[] = {\n");
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        // the size as a number, since an initializer of the table takes no other object
        const unsigned long long size = sizes[at];
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, s_locales.tag[at]);
        mmgr_line_put(&out, "\", s_cli_messages_text_");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\nconst MessagesBundled *bundled_messages(void)\n{\n    return s_messages;\n}\n\n"
                        "unsigned int bundled_messages_count(void)\n{\n    return ");
    mmgr_line_decimal(&out, s_locales.count, 1u);
    mmgr_line_put(&out, "u;\n}\n");
    return EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
}

int program_main(int count, char **words)
{
    // the plugins found, which the program keeps for its run
    CliBundleFound found = {NULL, 0ULL, 0u};
    static const char s_head[] =
        "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR "
        "LicenseRef-Educational\n"
        "// plugins_bundled.c: the plugins that come with orior, each one's id and the bytes of its "
        "plugin.json, and the bytes\n// of toolchains.json, commands.json and scripts/host.js, written by "
        "bundle/plugins_bundle.c as the program is built\n"
        "#include \"../../../includes/program/command_line/commands.h\"\n#include "
        "\"../../../includes/text/messages/messages.h\"\n#include "
        "\"../../../includes/program/plugins/plugins.h\"\n#include \"../../../includes/reddo/reddo2d/rules.h\"\n"
        "#include \"scripts/scripts.h\"\n#include \"../../../includes/develop/toolchains/toolchains.h\"\n\n";
    (void)pool_made(POOL_BYTES);
    // the words of the folders of the messages, one or more, are between the folder of the rulesets and the output
    if ((count < 9) || (count > (int)(8u + CLI_BUNDLE_FOLDERS)))
    {
        return 2;
    }
    // the count of the words is at least 9, as tested
    const unsigned int folders_count = (unsigned int)count - 8u;
    const char *const written = words[count - 1];
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = words[1], .each = cli_folder_each,
               .context_bytess = &found);
    if (!EMBED_CALL(cli_found_sorted, PluginsBundleCtx, .found = &found) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = s_head,
                    .size = sizeof(s_head) - 1ULL, .fresh = 1))
    {
        return 1;
    }
    for (unsigned int at = 0u; at < found.count; at += 1u)
    {
        if (!EMBED_CALL(cli_plugin_bundle, PluginsBundleCtx, .found = &found, .plugins = words[1], .at = at,
                        .written = written))
        {
            return 1;
        }
    }
    if (!EMBED_CALL(cli_table_appended, PluginsBundleCtx, .found = &found, .plugins = words[1], .written = written) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[2], .name = "bundled_toolchains_json",
                    .written = written) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[3], .name = "bundled_commands_json",
                    .written = written) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[4], .name = "bundled_scripts_host",
                    .written = written) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[5], .name = "bundled_release_notes",
                    .written = written) ||
        !EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_rulesets_appended, PluginsBundleCtx, .folder = words[6], .written = written) ||
        !EMBED_CALL(cli_messages_appended, PluginsBundleCtx, .folders = words + 7, .folders_count = folders_count,
                    .written = written))
    {
        return 1;
    }
    if (found.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(found.cell, g_bundle_owner);
    }
    return 0;
}
