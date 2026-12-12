// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_bundle.c: the program that builds into the command line what comes with orior. That is first the plugins:
// each folder under ui/plugins that holds a plugin.json by the folder's name. The program writes them as
// plugins_bundled.c, with the table g_cli_bundled of each one's id and bytes. It reads a coded plugin's code as the
// window reads a reader's, in the order of their names. Next come the toolchains that impero knows, the bytes of
// toolchains.json as g_cli_toolchains_json. Then the menus and the command line's words, the bytes of commands.json as
// g_cli_commands_json
//
// Then comes the host that runs a script plugin's code, the bytes of scripts/host.js as g_cli_scripts_host. Then come
// the notes of the release, the bytes of release_notes.md as g_cli_release_notes. Last come the message catalogs, one
// for each locale's file in the messages' folder, with the table g_cli_messages of their tags.
//
// Run it as `plugins_bundle <plugins> <toolchains.json> <commands.json> <host.js> <release_notes.md> <messages>
// <out.c>`. The program writes the file a piece at a time. Each piece's text goes in a cell of the temporary tier,
// sized to the bytes it encodes
#include "../command_line/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "../messages/messages.h"
#include "../plugins/plugins.h"
#include "../text/json_tree.h"
#include "../text/sort.h"
#include "../text/text.h"

// the bundled tables of the bundler itself, which runs before plugins_bundled.c exists: empty
const CliBundled g_cli_bundled[1] = {{NULL, NULL, 0ULL, NULL, 0ULL, NULL, 0u}};
const unsigned int g_cli_bundled_count = 0u;
const CliMessagesBundled g_cli_messages[1] = {{"", NULL, 0ULL}};
const unsigned int g_cli_messages_count = 0u;

// A plugin found under the plugins' folder: its id, and whether its plugin.json read and went into the bundle. For a
// script plugin, also whether its code went into the bundle, and that code's bytes. Last, the count of its files that
// went into the bundle
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    unsigned long long code_size;
    int bundled;
    int coded;
    unsigned int files;
} CliBundlePlugin;

// The names of the files of a coded plugin that go into the bundle, `count` of them, and the count past the bound. The
// names sort once, and the plugin's table of files goes in their order
typedef struct
{
    char name[CLI_BUNDLED_FILES][CLI_NAME_MAX_LEN];
    unsigned int count;
    unsigned int past;
} CliBundleFiles;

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
    unsigned long long needed;
    CliBundlePlugin *plugin;
    CliBundleFound *found;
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
EMBED_INLINE int cli_cell_grown(const PluginsBundleCtx *args)
{
    if (args->needed <= args->found->bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (args->found->bytes != 0ULL) ? (args->found->bytes * 2ULL) : CLI_BUNDLE_FIRST;
    const unsigned long long bytes = (doubled < args->needed) ? args->needed : doubled;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_bundle_owner);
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
        (void)g_platform_guard->movable_buf_release(args->found->cell, g_cli_bundle_owner);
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
           (2ULL * cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN})) + CLI_BUNDLE_ARRAY_MORE;
}

// the text of `out` put on the end of the file at `written`, or as its start where `fresh`. The call gives 1, or 0
// where the text overran its cell or the file refused it
EMBED_INLINE int cli_appended(const PluginsBundleCtx *args)
{
    return mmgr_line_ok(args->out) &&
           EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = args->written,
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

// the `size` bytes written as the array `prefix` and `at`, in a cell of their text's size. The code puts them on the
// end of the file at `written`: 1, or 0 where the cells or the file refuse
EMBED_INLINE int cli_array_appended(const PluginsBundleCtx *args)
{
    const unsigned long long bytes =
        EMBED_CALL(cli_array_text_bytes, PluginsBundleCtx, .size = args->size, .name = args->prefix);
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_bundle_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea out = {text, bytes, 0ULL};
    EMBED_CALL(cli_bytes_write, PluginsBundleCtx, .out = &out, .prefix = args->prefix, .at = args->at,
               .bytes = args->bytes, .size = args->size);
    const int appended = EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_cli_bundle_owner);
    return appended;
}

// whether the plugin.json `text`, `size` bytes, is a script plugin's or a font plugin's, the two that carry code
EMBED_INLINE int cli_coded(const PluginsBundleCtx *args)
{
    const unsigned char *text = args->text;
    unsigned long long size = args->size;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = (const char *)text, .size = size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_bundle_owner);
    const char *const type =
        (root != CLI_JSON_NONE)
            ? EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "type"),
                         .length_pointer = NULL)
            : NULL;
    const int script =
        (type != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "script", .cap = CLI_NAME_MAX_LEN}) ||
                           cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "font", .cap = CLI_NAME_MAX_LEN}));
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return script;
}

// Each file of a coded plugin's folder: its bytes summed, which bound the code the folder's files make
static void cli_code_file_each(const CliEachNameIsFolderCfg *args)
{
    CliBundleFolder *const folder = args->context;
    if (args->is_folder)
    {
        return;
    }
    char file[CLI_PATH_MAX_LEN];
    VerbaLinea line = {file, sizeof(file), 0ULL};
    mmgr_line_put(&line, folder->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    unsigned long long size = 0ULL;
    if ((mmgr_line_finish(&line) != 0ULL) &&
        EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = file, .size_pointer = &size))
    {
        folder->bytes += size + 1ULL;
    }
}

// the bytes that a bundled file's name may hold, which a C string takes as they are
#define CLI_BUNDLE_NAME_BYTES "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-"

// Each file of a coded plugin's folder whose name ends in CLI_BUNDLED_FILE_END: its name taken. A name past the bound
// of the names, or with a byte outside CLI_BUNDLE_NAME_BYTES, counts as past
static void cli_bundle_file_each(const CliEachNameIsFolderCfg *args)
{
    CliBundleFiles *const files = args->context;
    const char *const dot =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = args->name, .cap = CLI_NAME_MAX_LEN, .byte = '.');
    if (args->is_folder || (dot == NULL) ||
        !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = dot, .other = CLI_BUNDLED_FILE_END, .cap = CLI_NAME_MAX_LEN))
    {
        return;
    }
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->name, .cap = CLI_NAME_MAX_LEN);
    const size_t named = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = args->name, .cap = CLI_NAME_MAX_LEN,
                                    .other = CLI_BUNDLE_NAME_BYTES);
    if ((files->count == CLI_BUNDLED_FILES) || (length >= CLI_NAME_MAX_LEN) || (named != length))
    {
        files->past += 1u;
        return;
    }
    VerbaLinea name = {files->name[files->count], CLI_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&name, args->name);
    (void)mmgr_line_finish(&name);
    files->count += 1u;
}

// two names of bundled files in the order of their bytes
static int cli_bundle_name_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = (const char *)one,
                      .other_pointer = (const char *)other);
}

// The files of the coded plugin at `at`, `plugin`, under `plugins`, put on the end of the file at `written`. Each goes
// as the array s_file_ and `at` and its place, then their table as s_files_ and `at`. The call records their count in
// `plugin`. It gives 1, or 0 where a name or a count passes its bound, or a file does not read. That stops the build
EMBED_INLINE int cli_files_bundle(const PluginsBundleCtx *args)
{
    CliBundleFiles files = {{{0}}, 0u, 0u};
    char folder[CLI_PATH_MAX_LEN];
    VerbaLinea line = {folder, sizeof(folder), 0ULL};
    mmgr_line_put(&line, args->plugins);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->plugin->id);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return 0;
    }
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = folder,
               .each = cli_bundle_file_each, .context_bytess = &files);
    if (files.past != 0u)
    {
        return 0;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = files.name, .count = files.count, .size = sizeof(files.name[0]),
               .order = cli_bundle_name_order);
    char prefix[CLI_NAME_MAX_LEN];
    VerbaLinea named = {prefix, sizeof(prefix), 0ULL};
    mmgr_line_put(&named, "s_file_");
    mmgr_line_decimal(&named, args->at, 1u);
    mmgr_line_ch(&named, '_');
    (void)mmgr_line_finish(&named);
    unsigned long long size[CLI_BUNDLED_FILES] = {0ULL};
    for (unsigned int place = 0u; place < files.count; place += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea file = {path, sizeof(path), 0ULL};
        mmgr_line_put(&file, folder);
        mmgr_line_ch(&file, '/');
        mmgr_line_put(&file, files.name[place]);
        const unsigned char *const bytes = (mmgr_line_finish(&file) != 0ULL)
                                               ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                            .size_pointer = &size[place], .owner = g_cli_bundle_owner)
                                               : NULL;
        if (bytes == NULL)
        {
            return 0;
        }
        const int done = EMBED_CALL(cli_array_appended, PluginsBundleCtx, .prefix = prefix, .at = place, .bytes = bytes,
                                    .size = size[place], .written = args->written);
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_bundle_owner);
        if (!done)
        {
            return 0;
        }
    }
    if (files.count == 0u)
    {
        args->plugin->files = 0u;
        return 1;
    }
    char table[(CLI_BUNDLED_FILES + 1u) * (2u * CLI_NAME_MAX_LEN + CLI_BUNDLE_ARRAY_MORE)];
    VerbaLinea out = {table, sizeof(table), 0ULL};
    mmgr_line_put(&out, "static const CliBundledFile s_files_");
    mmgr_line_decimal(&out, args->at, 1u);
    mmgr_line_put(&out, "[] = {\n");
    for (unsigned int place = 0u; place < files.count; place += 1u)
    {
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, files.name[place]);
        mmgr_line_put(&out, "\", ");
        mmgr_line_put(&out, prefix);
        mmgr_line_decimal(&out, place, 1u);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size[place], 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\n");
    args->plugin->files = files.count;
    return EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
}

// the code of the script plugin at `at`, `plugin`, under `plugins`, whose plugin.json is `size` bytes of `text`. The
// code reads it into a cell of its folder's files' size. Then it writes it as the array s_code_ and `at` on the end of
// the file at `written`. It records in `plugin` that it wrote the code: 1, or 0 where it does not read
EMBED_INLINE int cli_code_bundle(const PluginsBundleCtx *args)
{
    CliBundleFolder folder = {NULL, 0ULL};
    char path[CLI_PATH_MAX_LEN];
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
    char *const code_text = g_platform_guard->temporary_buf_alloc(folder.bytes + 1ULL, g_cli_bundle_owner);
    if (code_text == NULL)
    {
        return 0;
    }
    VerbaLinea code = {code_text, folder.bytes + 1ULL, 0ULL};
    char why[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int read =
        EMBED_CALL(cli_plugins_id.code_in, CliPluginsIdCfg, .id = args->plugin->id, .folder_read = path,
                   .text = (const char *)args->text, .size = args->size, .out = &code, .err_msg = &err_msg) &&
        mmgr_line_ok(&code) &&
        EMBED_CALL(cli_array_appended, PluginsBundleCtx, .prefix = "s_code_", .at = args->at,
                   .bytes = (const unsigned char *)code_text, .size = code.at, .written = args->written);
    g_platform_guard->buf_release(code_text, g_cli_bundle_owner);
    args->plugin->coded = read;
    args->plugin->code_size = read ? code.at : 0ULL;
    return read;
}

// Each folder under the plugins' folder taken and recorded after the others, the cell grown to hold it
static void cli_folder_each(const CliEachNameIsFolderCfg *args)
{
    CliBundleFound *const retained = args->context;
    if (!args->is_folder ||
        (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}) >= CLI_NAME_MAX_LEN) ||
        !EMBED_CALL(cli_cell_grown, PluginsBundleCtx, .found = retained,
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
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = ((const CliBundlePlugin *)one)->id,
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
    CliBundlePlugin *const records = g_platform_guard->temporary_buf_alloc(bytes, g_cli_bundle_owner);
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
    g_platform_guard->buf_release(records, g_cli_bundle_owner);
    return 1;
}

// the file at `folder`/`id`/plugin.json into `path`, sized for CLI_PATH_MAX_LEN
EMBED_INLINE int cli_plugin_path(const PluginsBundleCtx *args)
{
    VerbaLinea line = {args->path, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->id);
    mmgr_line_put(&line, "/plugin.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// the bytes of the file at `path_read` written as the array `name`, ended by a 0 that its size leaves out. Its size
// goes as `name`_size, on the end of the file at `written`: 1, or 0 where the code cannot read the file or the text
// refused
EMBED_INLINE int cli_file_bundle(const PluginsBundleCtx *args)
{
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path_read,
                                                  .size_pointer = &size, .owner = g_cli_bundle_owner);
    if (bytes == NULL)
    {
        return 0;
    }
    const unsigned long long text_bytes =
        EMBED_CALL(cli_array_text_bytes, PluginsBundleCtx, .size = size, .name = args->name);
    char *const text = g_platform_guard->temporary_buf_alloc(text_bytes, g_cli_bundle_owner);
    if (text == NULL)
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_bundle_owner);
        return 0;
    }
    VerbaLinea out = {text, text_bytes, 0ULL};
    mmgr_line_put(&out, "const unsigned char ");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "[] = {");
    for (unsigned long long byte = 0ULL; byte < size; byte += 1ULL)
    {
        mmgr_line_put(&out, ((byte % CLI_BUNDLE_LINE_BYTES) == 0ULL) ? "\n    0x" : " 0x");
        mmgr_line_hex(&out, bytes[byte], 2u);
        mmgr_line_ch(&out, ',');
    }
    mmgr_line_put(&out, "\n    0x00};\n\nconst unsigned long long ");
    mmgr_line_put(&out, args->name);
    mmgr_line_put(&out, "_size = ");
    mmgr_line_decimal(&out, size, 1u);
    mmgr_line_put(&out, "ull;\n");
    const int appended = EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_cli_bundle_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_bundle_owner);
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
    char path[CLI_PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(cli_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path)
            ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path, .size_pointer = &size,
                         .owner = g_cli_bundle_owner)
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
                          .plugin = &plugin, .text = bytes, .size = size, .written = args->written) &&
               EMBED_CALL(cli_files_bundle, PluginsBundleCtx, .plugins = args->plugins, .at = args->at,
                          .plugin = &plugin, .written = args->written);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_bundle_owner);
    plugin.bundled = done;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->found->cell,
                            .offset = (embed_word)args->at * sizeof(CliBundlePlugin),
                            .src = &plugin,
                            .bytes = sizeof(CliBundlePlugin)});
    return done;
}

// the table g_cli_bundled, a line for each bundled plugin, and its count, in a cell sized to the plugins' count. The
// code puts it on the end of the file at `written`: 1, or 0 where the cells or the file refuse
EMBED_INLINE int cli_table_appended(const PluginsBundleCtx *args)
{
    const unsigned long long bytes =
        (((unsigned long long)args->found->count + 1ULL) * (CLI_NAME_MAX_LEN + CLI_BUNDLE_ARRAY_MORE)) +
        CLI_BUNDLE_ARRAY_MORE;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_bundle_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea out = {text, bytes, 0ULL};
    mmgr_line_put(&out, "const CliBundled g_cli_bundled[] = {\n");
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
        char path[CLI_PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        EMBED_CALL(cli_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path);
        EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = path, .size_pointer = &size);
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
            mmgr_line_put(&out, "ull");
        }
        else
        {
            mmgr_line_put(&out, "ull, NULL, 0ULL");
        }
        if (plugin.files != 0u)
        {
            mmgr_line_put(&out, ", s_files_");
            mmgr_line_decimal(&out, at, 1u);
            mmgr_line_put(&out, ", ");
            mmgr_line_decimal(&out, plugin.files, 1u);
            mmgr_line_put(&out, "u},\n");
        }
        else
        {
            mmgr_line_put(&out, ", NULL, 0u},\n");
        }
        bundled += 1u;
    }
    mmgr_line_put(&out, (bundled == 0u) ? "    {\"\", NULL, 0ULL, NULL, 0ULL, NULL, 0u}};\n\n" : "};\n\n");
    mmgr_line_put(&out, "const unsigned int g_cli_bundled_count = ");
    mmgr_line_decimal(&out, bundled, 1u);
    mmgr_line_put(&out, "u;\n\n");
    const int appended = EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_cli_bundle_owner);
    return appended;
}

// The message catalogs found: the tag of each, the name of its file without .json, and how many. The bound is the
// locales that the program reads at max
#define CLI_BUNDLE_LOCALES 32u
typedef struct
{
    char tag[CLI_BUNDLE_LOCALES][CLI_MESSAGES_TAG];
    unsigned int count;
    int refused;
} CliBundleLocales;

// Each file of the messages' folder that ends in .json taken as a locale's catalog. A tag past its bound, or a locale
// past the table's, stops the build
static void cli_locale_each(const CliEachNameIsFolderCfg *args)
{
    CliBundleLocales *const locales = args->context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES});
    if (args->is_folder || (length <= 5ULL) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 5ULL, .other = ".json", .cap = 6ULL}))
    {
        return;
    }
    if (((length - 5ULL) >= CLI_MESSAGES_TAG) || (locales->count >= CLI_BUNDLE_LOCALES))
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
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = (const char *)one,
                      .other_pointer = (const char *)other);
}

// The catalog of each locale in the folder `folder` bundled on the end of the file at `written`, as the array
// cli_messages_text_ and its place. Then the table g_cli_messages of each one's tag, in the order of the tags, and its
// count. 1, or 0 where a catalog does not read, a tag does not fit, or the folder holds no en.json
EMBED_INLINE int cli_messages_appended(const PluginsBundleCtx *args)
{
    static CliBundleLocales s_locales;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = cli_locale_each, .context_bytess = &s_locales);
    EMBED_CALL(cli_sort, CliSortCfg, .base = s_locales.tag, .count = s_locales.count, .size = CLI_MESSAGES_TAG,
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
    char path[CLI_PATH_MAX_LEN];
    char name[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        VerbaLinea path_line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&path_line, args->folder);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, s_locales.tag[at]);
        mmgr_line_put(&path_line, ".json");
        VerbaLinea name_line = {name, sizeof(name), 0ULL};
        mmgr_line_put(&name_line, "cli_messages_text_");
        mmgr_line_decimal(&name_line, at, 1u);
        if ((mmgr_line_finish(&path_line) == 0ULL) || (mmgr_line_finish(&name_line) == 0ULL) ||
            !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = path, .name = name, .written = args->written) ||
            !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = args->written, .bytes = "\n",
                        .size = 1ULL, .fresh = 0))
        {
            return 0;
        }
    }
    char table[(CLI_BUNDLE_LOCALES + 2u) * (CLI_MESSAGES_TAG + CLI_BUNDLE_ARRAY_MORE)];
    VerbaLinea out = {table, sizeof(table), 0ULL};
    mmgr_line_put(&out, "const CliMessagesBundled g_cli_messages[] = {\n");
    for (unsigned int at = 0u; at < s_locales.count; at += 1u)
    {
        // the size as a number, since an initializer of the table takes no other object
        VerbaLinea path_line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&path_line, args->folder);
        mmgr_line_ch(&path_line, '/');
        mmgr_line_put(&path_line, s_locales.tag[at]);
        mmgr_line_put(&path_line, ".json");
        (void)mmgr_line_finish(&path_line);
        unsigned long long size = 0ULL;
        EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = path, .size_pointer = &size);
        mmgr_line_put(&out, "    {\"");
        mmgr_line_put(&out, s_locales.tag[at]);
        mmgr_line_put(&out, "\", cli_messages_text_");
        mmgr_line_decimal(&out, at, 1u);
        mmgr_line_put(&out, ", ");
        mmgr_line_decimal(&out, size, 1u);
        mmgr_line_put(&out, "ull},\n");
    }
    mmgr_line_put(&out, "};\n\nconst unsigned int g_cli_messages_count = ");
    mmgr_line_decimal(&out, s_locales.count, 1u);
    mmgr_line_put(&out, "u;\n");
    return EMBED_CALL(cli_appended, PluginsBundleCtx, .out = &out, .written = args->written, .fresh = 0);
}

int program_main(int count, char **words)
{
    // the plugins found, which the program keeps for its run
    CliBundleFound found = {NULL, 0ULL, 0u};
    static const char s_head[] =
        "// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational\n"
        "// plugins_bundled.c: the plugins that come with orior, each one's id and the bytes of its "
        "plugin.json, and the bytes\n// of toolchains.json, commands.json and scripts/host.js, written by "
        "bundle/plugins_bundle.c as the program is built\n"
        "#include \"command_line/commands.h\"\n#include \"messages/messages.h\"\n#include \"plugins/plugins.h\"\n"
        "#include \"scripts/scripts.h\"\n#include \"toolchains/toolchains.h\"\n\n";
    (void)cli_pool_made(CLI_POOL_BYTES);
    if (count != 8)
    {
        return 2;
    }
    const char *const written = words[7];
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = words[1], .each = cli_folder_each,
               .context_bytess = &found);
    if (!EMBED_CALL(cli_found_sorted, PluginsBundleCtx, .found = &found) ||
        !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = written, .bytes = s_head,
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
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[2], .name = "g_cli_toolchains_json",
                    .written = written) ||
        !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[3], .name = "g_cli_commands_json",
                    .written = written) ||
        !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[4], .name = "g_cli_scripts_host",
                    .written = written) ||
        !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_file_bundle, PluginsBundleCtx, .path_read = words[5], .name = "g_cli_release_notes",
                    .written = written) ||
        !EMBED_CALL(cli_path_bytes_internal.file_append, CliPathBytesCtx, .path = written, .bytes = "\n", .size = 1ULL,
                    .fresh = 0) ||
        !EMBED_CALL(cli_messages_appended, PluginsBundleCtx, .folder = words[6], .written = written))
    {
        return 1;
    }
    if (found.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(found.cell, g_cli_bundle_owner);
    }
    return 0;
}
