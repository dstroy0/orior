// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_bundle.c: the program that builds the plugins of tabvla into impero. That is each folder under ui/plugins
// that holds a plugin.json, by the folder's name. The program writes them as plugins_bundled.c, with the table
// bundled_plugins of each one's id and bytes. It reads a coded plugin's code as the window reads a reader's, in the
// order of their names. Last comes the host that runs the code of a script plugin. That is the bytes of
// scripts/host.js as bundled_scripts_host. library_bundle.c of includes writes what the code of includes reads.
//
// Run it as `plugins_bundle <plugins> <host.js> <out.c>`. The program writes the file a piece at a time (bundle.h)
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/bundle/bundle.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"

// the plugins of the bundler itself, which runs before plugins_bundled.c exists: none
static const Bundled s_bundled[1] = {{NULL, NULL, 0ULL, NULL, 0ULL}};

const Bundled *bundled_plugins(void)
{
    return s_bundled;
}

unsigned int bundled_plugins_count(void)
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
} BundlePlugin;

// the plugins found, in a movable cell of the run grown as the folder's names fill it, in the order of their names
#define BUNDLE_FIRST (16ULL * sizeof(BundlePlugin))

typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned long long bytes;
    unsigned int count;
} BundleFound;

typedef struct
{
    unsigned int at;
    unsigned long long size;
    const unsigned char *text;
    const char *plugins;
    const char *folder;
    const char *id;
    char *path;
    const char *written;
    unsigned long long needed;
    BundlePlugin *plugin;
    BundleFound *found;
} PluginsBundleCtx;

// The folder that the code reads a coded plugin's code from, and the bytes of its files, summed as the code finds each
// one
typedef struct
{
    const char *folder;
    unsigned long long bytes;
} BundleFolder;

// the plugins' cell grown to `needed` bytes where it is less, doubled from its size: 1, or 0 where the cells cannot
// meet it. The code copies its records over and gives back the cell from before
EMBED_INLINE int bundle_cell_grown(const PluginsBundleCtx *args)
{
    if (args->needed <= args->found->bytes)
    {
        return 1;
    }
    const unsigned long long doubled = (args->found->bytes != 0ULL) ? (args->found->bytes * 2ULL) : BUNDLE_FIRST;
    const unsigned long long bytes = (doubled < args->needed) ? args->needed : doubled;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_bundle_owner);
    if (cell == NULL)
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < args->found->bytes; at += sizeof(BundlePlugin))
    {
        BundlePlugin record;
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

// whether the plugin.json `text`, `size` bytes, is a script plugin's or a font plugin's, the two that carry code
EMBED_INLINE int bundle_coded(const PluginsBundleCtx *args)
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
static void bundle_code_file_each(const EachNameIsFolderCfg *args)
{
    BundleFolder *const folder = args->context;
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
EMBED_INLINE int bundle_code_bundle(const PluginsBundleCtx *args)
{
    BundleFolder folder = {NULL, 0ULL};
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
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path,
               .each = bundle_code_file_each, .context_bytess = &folder);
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
        EMBED_CALL(bundle_array_appended, BundleCfg, .prefix = "s_code_", .at = args->at,
                   .bytes = (const unsigned char *)code_text, .size = code.at, .written = args->written);
    g_platform_guard->buf_release(code_text, g_bundle_owner);
    args->plugin->coded = read;
    args->plugin->code_size = read ? code.at : 0ULL;
    return read;
}

// Each folder under the plugins' folder taken and recorded after the others, the cell grown to hold it
static void bundle_folder_each(const EachNameIsFolderCfg *args)
{
    BundleFound *const retained = args->context;
    if (!args->is_folder || (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}) >= NAME_MAX_LEN) ||
        !EMBED_CALL(bundle_cell_grown, PluginsBundleCtx, .found = retained,
                    .needed = ((unsigned long long)retained->count + 1ULL) * sizeof(BundlePlugin)))
    {
        return;
    }
    BundlePlugin found = {{0}, 0ULL, 0, 0};
    VerbaLinea id = {found.id, sizeof(found.id), 0ULL};
    mmgr_line_put(&id, args->name);
    (void)mmgr_line_finish(&id);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = retained->cell,
                            .offset = (embed_word)retained->count * sizeof(BundlePlugin),
                            .src = &found,
                            .bytes = sizeof(BundlePlugin)});
    retained->count += 1u;
}

// two plugins in the order of their ids
static int bundle_plugin_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = ((const BundlePlugin *)one)->id,
                      .other_pointer = ((const BundlePlugin *)other)->id);
}

// the plugins found put in the order of their ids once, in a cell of the call that the code sorts and copies back. 1,
// or 0 where the cells cannot meet it
EMBED_INLINE int bundle_found_sorted(const PluginsBundleCtx *args)
{
    const unsigned long long bytes = (unsigned long long)args->found->count * sizeof(BundlePlugin);
    if (bytes == 0ULL)
    {
        return 1;
    }
    BundlePlugin *const records = g_platform_guard->temporary_buf_alloc(bytes, g_bundle_owner);
    if (records == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->found->cell, .offset = 0ULL, .dst = records, .bytes = bytes});
    EMBED_CALL(sort_records, SortRecordsCfg, .base = records, .count = args->found->count, .size = sizeof(records[0]),
               .order = bundle_plugin_order);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->found->cell, .offset = 0ULL, .src = records, .bytes = bytes});
    g_platform_guard->buf_release(records, g_bundle_owner);
    return 1;
}

// the file at `folder`/`id`/plugin.json into `path`, sized for PATH_MAX_LEN
EMBED_INLINE int bundle_plugin_path(const PluginsBundleCtx *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->id);
    mmgr_line_put(&line, "/plugin.json");
    return mmgr_line_finish(&line) != 0ULL;
}

// the plugin at `at` bundled, on the end of the file at `written`. That is its plugin.json's bytes as the array
// s_plugin_ and `at`, then its code where it is a coded plugin's. The call gives 1, or 0 where a coded plugin's code
// does not read, which stops the build. The code records a plugin.json that does not read as not in the bundle
EMBED_INLINE int bundle_plugin_bundle(const PluginsBundleCtx *args)
{
    BundlePlugin plugin;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->found->cell,
                                                                 .offset = (embed_word)args->at * sizeof(BundlePlugin),
                                                                 .dst = &plugin,
                                                                 .bytes = sizeof(BundlePlugin)});
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    const unsigned char *const bytes =
        EMBED_CALL(bundle_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path)
            ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path, .size_pointer = &size,
                         .owner = g_bundle_owner)
            : NULL;
    if (bytes == NULL)
    {
        plugin.bundled = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->found->cell,
                                .offset = (embed_word)args->at * sizeof(BundlePlugin),
                                .src = &plugin,
                                .bytes = sizeof(BundlePlugin)});
        return 1;
    }
    int done = EMBED_CALL(bundle_array_appended, BundleCfg, .prefix = "s_plugin_", .at = args->at, .bytes = bytes,
                          .size = size, .written = args->written);
    // the code does not build a coded plugin whose code does not read
    if (done && EMBED_CALL(bundle_coded, PluginsBundleCtx, .text = bytes, .size = size))
    {
        done = EMBED_CALL(bundle_code_bundle, PluginsBundleCtx, .plugins = args->plugins, .at = args->at,
                          .plugin = &plugin, .text = bytes, .size = size, .written = args->written);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_bundle_owner);
    plugin.bundled = done;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->found->cell,
                                                                  .offset = (embed_word)args->at * sizeof(BundlePlugin),
                                                                  .src = &plugin,
                                                                  .bytes = sizeof(BundlePlugin)});
    return done;
}

// The table of the bundled plugins, a line for each one, in a cell sized to the plugins' count. Then the calls that
// give the table and its count. The code puts them on the end of the file at `written`: 1, or 0 where the cells or the
// file refuse
EMBED_INLINE int bundle_table_appended(const PluginsBundleCtx *args)
{
    const unsigned long long bytes =
        (((unsigned long long)args->found->count + 1ULL) * (NAME_MAX_LEN + BUNDLE_ARRAY_MORE)) + BUNDLE_ARRAY_MORE;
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
        BundlePlugin plugin;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->found->cell,
                                                                     .offset = (embed_word)at * sizeof(BundlePlugin),
                                                                     .dst = &plugin,
                                                                     .bytes = sizeof(BundlePlugin)});
        if (!plugin.bundled)
        {
            continue;
        }
        char path[PATH_MAX_LEN];
        unsigned long long size = 0ULL;
        EMBED_CALL(bundle_plugin_path, PluginsBundleCtx, .folder = args->plugins, .id = plugin.id, .path = path);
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
    const int appended = EMBED_CALL(bundle_appended, BundleCfg, .out = &out, .written = args->written, .fresh = 0);
    g_platform_guard->buf_release(text, g_bundle_owner);
    return appended;
}

int program_main(int count, char **words)
{
    // the plugins found, which the program keeps for its run
    BundleFound found = {NULL, 0ULL, 0u};
    static const char s_head[] =
        "// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR "
        "LicenseRef-Educational\n"
        "// plugins_bundled.c: the plugins that come with orior, each one's id and the bytes of its plugin.json, and "
        "the\n// bytes of scripts/host.js. bundle/plugins_bundle.c writes it as the program is built\n"
        "#include \"../../../includes/program/plugins/plugins.h\"\n#include \"scripts/scripts.h\"\n\n";
    (void)pool_made(POOL_BYTES);
    if (count != 4)
    {
        return 2;
    }
    const char *const written = words[3];
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = words[1],
               .each = bundle_folder_each, .context_bytess = &found);
    int done = EMBED_CALL(bundle_found_sorted, PluginsBundleCtx, .found = &found) &&
               EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = written, .bytes = s_head,
                          .size = sizeof(s_head) - 1ULL, .fresh = 1);
    for (unsigned int at = 0u; done && (at < found.count); at += 1u)
    {
        done = EMBED_CALL(bundle_plugin_bundle, PluginsBundleCtx, .found = &found, .plugins = words[1], .at = at,
                          .written = written);
    }
    done =
        done &&
        EMBED_CALL(bundle_table_appended, PluginsBundleCtx, .found = &found, .plugins = words[1], .written = written) &&
        EMBED_CALL(bundle_file, BundleCfg, .path_read = words[2], .name = "bundled_scripts_host", .written = written);
    if (found.cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(found.cell, g_bundle_owner);
    }
    return done ? 0 : 1;
}
