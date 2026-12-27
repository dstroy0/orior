// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// state.c: where the call stores each of the window's entries, and every entry read back from orior's own folder
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../develop/deploy/devcontainer.h"
#include "../../text/text.h"
#include "../command_line/commands.h"
#include "settings.h"
#include "state_internal.h"

// the entry that contains every theme of the reader's, and the start of each change not saved
static const char s_themes[] = "themes";

static const char s_backup[] = "backup.";

unsigned int state_position(const MachineStateCtx *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = s_themes, .cap = POOL_BYTES}))
    {
        return STATE_THEMES;
    }
    if (EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->key, .other_pointer = s_backup,
                   .size = EMBED_SIZEOF(s_backup) - 1u))
    {
        return STATE_BACKUP;
    }
    CommandLineItem node;
    return (setting_node(&(CommandsMenuCfg){.word_text = args->key, .item = &node}) && node.setting) ? STATE_SETTINGS
                                                                                                     : STATE_FILE;
}

int state_is_synced(const StateCfg *args)
{
    const unsigned int place = EMBED_CALL(state_internal.place, MachineStateCtx, .key = args->key);
    return (place == STATE_SETTINGS) || (place == STATE_THEMES);
}

void state_read_back(const StateJsonCfg *args)
{
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->value, .length_pointer = &length);
    if (text != EMBED_NULL)
    {
        mmgr_line_put_n(args->out, text, length);
    }
    else
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = args->json, .node = args->value,
                   .out = args->out, .indent = 0u, .sorted = 0);
    }
}

unsigned int state_map_read(const StateJsonCtx *args)
{
    // the file mapped and made plain in a cell no larger than it. A file larger than STATE_BYTES, or one with no
    // cell left to read it in, reads as one that is not there
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_state_owner);
    char *const plain_text = ((bytes != EMBED_NULL) && (size <= STATE_BYTES))
                                 ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_state_owner)
                                 : EMBED_NULL;
    unsigned int root = JSON_NONE;
    if (plain_text != EMBED_NULL)
    {
        VerbaLinea plain = {plain_text, size + 1ULL, 0ULL};
        // the file's bytes are its text
        EMBED_CALL(devcontainer_text.plain_json, DevcontainerTextCfg, .text = (const char *)bytes, .size = size,
                   .plain = &plain);
        char why[NAME_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        root = mmgr_line_ok(&plain)
                   ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->json,
                                .text = plain_text, .size = plain.at, .nodes_more = args->nodes_more + 1u,
                                .text_more = args->text_more, .err_msg = &err_msg, .owner = g_state_owner)
                   : JSON_NONE;
    }
    g_platform_guard->buf_release(plain_text, g_state_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_state_owner);
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = root,
                   .type = CFG_JSON_OBJECT))
    {
        return root;
    }
    // an empty object in a tree of its own, with the capacity over requested
    g_platform_guard->buf_release(args->json->node, mmgr_owner_of_buf(platform_pool_series(), args->json->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = args->json,
                      .nodes_max = args->nodes_more + 1u, .text_max = args->text_more, .owner = g_state_owner)
               ? EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json, .type = CFG_JSON_OBJECT)
               : JSON_NONE;
}

// A folder's walk for its JSON files: the files, and the count of those that it includes, read before the call puts
// them
typedef struct
{
    JsonFiles *files;
    unsigned int capacity;
} JsonFilesWalk;

typedef struct
{
    const char *name;
    int is_folder;
    const char *folder;
    char *out;
    Json *entries;
    unsigned int object;
    const char *key;
    const char *text;
    unsigned long long length;
    const char *path;
    const JsonFiles *files;
    const StateEntries *entries_read;
    unsigned long long text_at;
    unsigned long long capacity;
} StateCtx;
// whether a folder's entry is a JSON file
EMBED_INLINE int json_file_include(const StateCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    return !args->is_folder && (length >= 5ULL) && (length < NAME_MAX_LEN) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = args->name + length - 5ULL, .other = ".json", .cap = POOL_BYTES}));
}

static void json_file_count(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    int is_folder = args->is_folder;
    JsonFilesWalk *const walk = (JsonFilesWalk *)args->context;
    walk->capacity += (EMBED_CALL(json_file_include, StateCtx, .name = name, .is_folder = is_folder) &&
                       (walk->capacity < STATE_FILES))
                          ? 1u
                          : 0u;
}

// a JSON file's name put among a folder's, in order
static void json_file_each(const EachNameIsFolderCfg *args)
{
    const char *name = args->name;
    int is_folder = args->is_folder;
    JsonFilesWalk *const walk = (JsonFilesWalk *)args->context;
    JsonFiles *const files = walk->files;
    if (!EMBED_CALL(json_file_include, StateCtx, .name = name, .is_folder = is_folder) ||
        (files->count >= walk->capacity))
    {
        return;
    }
    unsigned int place = files->count;
    while ((place > 0u) &&
           (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = files->name[place - 1u], .other_pointer = name) > 0))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = files->name[place],
            .src = files->name[place - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = files->name[place - 1u], .cap = POOL_BYTES}) + 1u});
        place -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = files->name[place],
                            .src = name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
    files->count += 1u;
}

void state_json_files(const StateFolderCtx *args)
{
    args->files->count = 0u;
    JsonFilesWalk walk = {args->files, 0u};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = json_file_count, .context_bytess = &walk);
    args->files->name =
        (walk.capacity != 0u)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)walk.capacity * NAME_MAX_LEN, g_state_owner)
            : EMBED_NULL;
    walk.capacity = (args->files->name != EMBED_NULL) ? walk.capacity : 0u;
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
               .each = json_file_each, .context_bytess = &walk);
}

// `name` under `folder` into `out`, sized for PATH_MAX_LEN
EMBED_INLINE void executables_in(const StateCtx *args)
{
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    mmgr_line_finish(&line);
}

// an entry put in the entries' object as its text, in the place of one it had
EMBED_INLINE void entry_append(const StateCtx *args)
{
    unsigned int object = args->object;
    const char *text = args->text;
    unsigned long long length = args->length;
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->entries, .object = object,
               .name = args->key,
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                   .json = args->entries, .text = text, .length = length));
}

// the bytes of the file at `path`, 0 where it is not there
EMBED_INLINE unsigned long long machine_state_size(const StateCtx *args)
{
    const char *path = args->path;
    unsigned long long size = 0ULL;
    return EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size) ? size : 0ULL;
}

// the bytes of the JSON files of `folder` together
EMBED_INLINE unsigned long long state_files_size(const StateCtx *args)
{
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < args->files->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = args->files->name[at], .out = path);
        size += EMBED_CALL(machine_state_size, StateCtx, .path = path);
    }
    return size;
}

int machine_state_read(const StateOutCfg *args)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = "state.json", .out = path);
    if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
    {
        return 0;
    }
    static const char *const s_files[2] = {"settings.json", "state.json"};
    char themes_folder[PATH_MAX_LEN];
    char backups[PATH_MAX_LEN];
    EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = "themes", .out = themes_folder);
    EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = "backups", .out = backups);
    JsonFiles themes_files = {EMBED_NULL, 0u};
    JsonFiles backup_files = {EMBED_NULL, 0u};
    EMBED_CALL(state_folder_internal.json_files, StateFolderCtx, .folder = themes_folder, .files = &themes_files);
    EMBED_CALL(state_folder_internal.json_files, StateFolderCtx, .folder = backups, .files = &backup_files);
    // every read entry is a key and a text of the read files. The entries' tree contains at max as many nodes as their
    // bytes, and at max twice them in text. A value goes back in place of its text
    unsigned long long bytes = EMBED_CALL(state_files_size, StateCtx, .folder = themes_folder, .files = &themes_files) +
                               EMBED_CALL(state_files_size, StateCtx, .folder = backups, .files = &backup_files);
    for (unsigned int file = 0u; file < 2u; file += 1u)
    {
        EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = s_files[file], .out = path);
        bytes += EMBED_CALL(machine_state_size, StateCtx, .path = path);
    }
    bytes = (bytes < (STATE_BYTES * 4ULL)) ? bytes : (STATE_BYTES * 4ULL);
    Json entries;
    if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &entries,
                    .nodes_max = (unsigned int)bytes + 16u, .text_max = (2ULL * bytes) + 64ULL, .owner = g_state_owner))
    {
        g_platform_guard->buf_release(backup_files.name, g_state_owner);
        backup_files.name = EMBED_NULL;
        backup_files.count = 0u;
        g_platform_guard->buf_release(themes_files.name, g_state_owner);
        themes_files.name = EMBED_NULL;
        themes_files.count = 0u;
        return 0;
    }
    const unsigned int object =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &entries, .type = CFG_JSON_OBJECT);
    for (unsigned int file = 0u; file < 2u; file += 1u)
    {
        Json map;
        EMBED_CALL(executables_in, StateCtx, .folder = args->folder, .name = s_files[file], .out = path);
        const unsigned int read = EMBED_CALL(state_json_internal.map_read, StateJsonCtx, .json = &map, .path = path,
                                             .nodes_more = 0u, .text_more = 0ULL);
        // the one cell that the call writes each member of the file back in, of the max that the file's tree writes to
        const unsigned long long capacity =
            EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = &map);
        char *const value_text = g_platform_guard->temporary_buf_alloc(capacity, g_state_owner);
        for (unsigned int member = (read != JSON_NONE) ? map.node[read].first : JSON_NONE; member != JSON_NONE;
             member = map.node[member].next)
        {
            const char *const key = map.text + map.node[member].key;
            if ((file == 0u) && EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = key))
            {
                continue;
            }
            VerbaLinea value = mmgr_line_over(value_text, capacity);
            EMBED_CALL(state_json.read_back, StateJsonCfg, .json = &map, .value = member, .out = &value);
            const int whole = mmgr_line_ok(&value);
            EMBED_CALL(entry_append, StateCtx, .entries = &entries, .object = object, .key = key,
                       .text = whole ? value.out : "", .length = whole ? value.at : 0ULL);
        }
        g_platform_guard->buf_release(value_text, g_state_owner);
        g_platform_guard->buf_release(map.node, mmgr_owner_of_buf(platform_pool_series(), map.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&map),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    // the themes, each file's object, as one JSON array in a cell of the max that they write to. A tree written on one
    // line is at max the bytes of the file that it reads. Each goes with the array's mark before it
    const unsigned long long themes_capacity =
        (EMBED_CALL(state_files_size, StateCtx, .folder = themes_folder, .files = &themes_files) * 2ULL) +
        (themes_files.count * 2ULL) + 16ULL;
    char *const themes_text = g_platform_guard->temporary_buf_alloc(themes_capacity, g_state_owner);
    VerbaLinea themes = mmgr_line_over(themes_text, themes_capacity);
    unsigned int themed = 0u;
    for (unsigned int at = 0u; at < themes_files.count; at += 1u)
    {
        Json map;
        EMBED_CALL(executables_in, StateCtx, .folder = themes_folder, .name = themes_files.name[at], .out = path);
        char why[NAME_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &map,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        const unsigned int theme =
            (EMBED_CALL(machine_state_size, StateCtx, .path = path) <= STATE_BYTES)
                ? EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &map, .path = path,
                             .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_state_owner)
                : JSON_NONE;
        if (theme != JSON_NONE)
        {
            mmgr_line_ch(&themes, (themed == 0u) ? '[' : ',');
            EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &map, .node = theme,
                       .out = &themes, .indent = 0u, .sorted = 0);
            themed += 1u;
        }
        g_platform_guard->buf_release(map.node, mmgr_owner_of_buf(platform_pool_series(), map.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&map),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    mmgr_line_ch(&themes, ']');
    if (themed != 0u)
    {
        const int whole = mmgr_line_ok(&themes);
        EMBED_CALL(entry_append, StateCtx, .entries = &entries, .object = object, .key = s_themes,
                   .text = whole ? themes.out : "", .length = whole ? themes.at : 0ULL);
    }
    g_platform_guard->buf_release(themes_text, g_state_owner);
    // each change not saved: its key and its text
    for (unsigned int at = 0u; at < backup_files.count; at += 1u)
    {
        Json map;
        EMBED_CALL(executables_in, StateCtx, .folder = backups, .name = backup_files.name[at], .out = path);
        const unsigned int backup = EMBED_CALL(state_json_internal.map_read, StateJsonCtx, .json = &map, .path = path,
                                               .nodes_more = 0u, .text_more = 0ULL);
        const char *const key = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &map,
                                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = &map, .object = backup, .name = "key"),
                                           .length_pointer = EMBED_NULL);
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &map,
                                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = &map, .object = backup, .name = "text"),
                                            .length_pointer = &length);
        if ((key != EMBED_NULL) && (text != EMBED_NULL))
        {
            EMBED_CALL(entry_append, StateCtx, .entries = &entries, .object = object, .key = key, .text = text,
                       .length = length);
        }
        g_platform_guard->buf_release(map.node, mmgr_owner_of_buf(platform_pool_series(), map.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&map),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    }
    g_platform_guard->buf_release(backup_files.name, g_state_owner);
    backup_files.name = EMBED_NULL;
    backup_files.count = 0u;
    g_platform_guard->buf_release(themes_files.name, g_state_owner);
    themes_files.name = EMBED_NULL;
    themes_files.count = 0u;
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &entries, .object = object);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &entries, .node = object,
               .out = args->out, .indent = 0u, .sorted = 1);
    g_platform_guard->buf_release(entries.node, mmgr_owner_of_buf(platform_pool_series(), entries.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&entries),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return 1;
}

// the max bytes that the entries of orior's folder grow to as the call reads them
#define STATE_ENTRIES_TEXT (6ULL << 20u)

StateEntries state_entries_alloc(const StateEntriesCfg *args)
{
    StateEntries entries = {EMBED_NULL, args->owner, 0u};
    PlatformText read;
    platform_text_begun(&read, STATE_ENTRIES_TEXT, platform_place_g_state_owner, PLATFORM_TIER_TEMPORARY);
    if ((read.cell == EMBED_NULL) ||
        !EMBED_CALL(machine_state_out.read, StateOutCfg, .folder = args->folder, .out = &read.line) ||
        !mmgr_line_ok(&read.line))
    {
        platform_text_ended(&read);
        return entries;
    }
    char why[256];
    VerbaLinea ignored = {why, EMBED_SIZEOF(why), 0ULL};
    Json json;
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = read.cell,
                   .size = platform_text_size(&read), .nodes_more = 0u, .text_more = 0ULL, .err_msg = &ignored,
                   .owner = g_state_owner);
    platform_text_ended(&read);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = root,
                    .type = CFG_JSON_OBJECT))
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        return entries;
    }
    // the entries and their texts counted, then written into one movable cell, the entries first and the texts after
    unsigned int count = 0u;
    unsigned long long bytes = 0ULL;
    for (unsigned int member = json.node[root].first; member != JSON_NONE; member = json.node[member].next)
    {
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json, .node = member,
                         .length_pointer = &length);
        bytes += length + 1ULL +
                 cellul.len(&(CatenaFinitaCfg){.src = json.text + json.node[member].key, .cap = POOL_BYTES}) + 1ULL;
        count += 1u;
    }
    entries.cell = g_platform_guard->movable_buf_alloc(STATE_ENTRY_AT(count) + bytes + 1ULL, args->owner);
    if (entries.cell != EMBED_NULL)
    {
        const char zero = '\0';
        unsigned long long place = STATE_ENTRY_AT(count);
        for (unsigned int member = json.node[root].first; member != JSON_NONE; member = json.node[member].next)
        {
            const char *const key = json.text + json.node[member].key;
            const unsigned long long key_size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) + 1ULL;
            unsigned long long length = 0ULL;
            const char *const value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                 .json_read = &json, .node = member, .length_pointer = &length);
            StateEntry entry = {place, place + key_size};
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = entries.cell, .offset = place, .src = key, .bytes = key_size});
            place += key_size;
            if ((value != EMBED_NULL) && (length > 0ULL))
            {
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = entries.cell, .offset = place, .src = value, .bytes = length});
            }
            place += (value != EMBED_NULL) ? length : 0ULL;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = entries.cell, .offset = place, .src = &zero, .bytes = 1ULL});
            place += 1ULL;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = entries.cell,
                                                                          .offset = STATE_ENTRY_AT(entries.count),
                                                                          .src = &entry,
                                                                          .bytes = EMBED_SIZEOF(entry)});
            entries.count += 1u;
        }
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return entries;
}

void state_entries_release(const StateEntriesCfg *args)
{
    if (args->entries->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->entries->cell, args->entries->owner);
    }
    args->entries->cell = EMBED_NULL;
    args->entries->count = 0u;
}

// the text at `text_at` of the entries' cell read into `out`, `capacity` bytes, a 0 after it: `out`, or EMBED_NULL
// where it does not fit
static const char *state_text(const StateCtx *args)
{
    const unsigned long long length = g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){
        .cell = args->entries_read->cell, .offset = args->text_at, .bytes = (embed_word)args->capacity});
    if (length >= args->capacity)
    {
        return EMBED_NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entries_read->cell, .offset = args->text_at, .dst = args->out, .bytes = (embed_word)length});
    args->out[length] = '\0';
    return args->out;
}

// the place among the entries of the one with `key`, the count where none has it
static unsigned int state_entry_find(const StateCtx *args)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    for (unsigned int at = 0u; (args->entries_read != EMBED_NULL) && (args->entries_read->cell != EMBED_NULL) &&
                               (at < args->entries_read->count);
         at += 1u)
    {
        StateEntry entry = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entries_read->cell,
                                                                     .offset = STATE_ENTRY_AT(at),
                                                                     .dst = &entry,
                                                                     .bytes = EMBED_SIZEOF(entry)});
        if (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entries_read->cell,
                                                                      .offset = entry.key_at,
                                                                      .src = args->key,
                                                                      .bytes = (embed_word)(length + 1ULL)}) == 0)
        {
            return at;
        }
    }
    return (args->entries_read != EMBED_NULL) ? args->entries_read->count : 0u;
}

const char *state_entry_value(const StateEntryCfg *args)
{
    const unsigned int at = EMBED_CALL(state_entry_find, StateCtx, .entries_read = args->entries, .key = args->key);
    if ((args->entries == EMBED_NULL) || (at >= args->entries->count))
    {
        return EMBED_NULL;
    }
    StateEntry entry = {0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entries->cell, .offset = STATE_ENTRY_AT(at), .dst = &entry, .bytes = EMBED_SIZEOF(entry)});
    return EMBED_CALL(state_text, StateCtx, .entries_read = args->entries, .text_at = entry.value_at, .out = args->out,
                      .capacity = args->capacity);
}

unsigned long long state_entry_size(const StateEntryCfg *args)
{
    const unsigned int at = EMBED_CALL(state_entry_find, StateCtx, .entries_read = args->entries, .key = args->key);
    if ((args->entries == EMBED_NULL) || (at >= args->entries->count))
    {
        return STATE_NONE;
    }
    StateEntry entry = {0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entries->cell, .offset = STATE_ENTRY_AT(at), .dst = &entry, .bytes = EMBED_SIZEOF(entry)});
    return g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = args->entries->cell, .offset = entry.value_at, .bytes = STATE_ENTRIES_TEXT});
}

const char *state_entry_key(const StateEntryCfg *args)
{
    if ((args->entries == EMBED_NULL) || (args->entries->cell == EMBED_NULL) || (args->at >= args->entries->count))
    {
        return EMBED_NULL;
    }
    StateEntry entry = {0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entries->cell, .offset = STATE_ENTRY_AT(args->at), .dst = &entry, .bytes = EMBED_SIZEOF(entry)});
    return EMBED_CALL(state_text, StateCtx, .entries_read = args->entries, .text_at = entry.key_at, .out = args->out,
                      .capacity = args->capacity);
}

const char *state_entry_text(const StateEntryCfg *args)
{
    if ((args->entries == EMBED_NULL) || (args->entries->cell == EMBED_NULL) || (args->at >= args->entries->count))
    {
        return EMBED_NULL;
    }
    StateEntry entry = {0ULL, 0ULL};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entries->cell, .offset = STATE_ENTRY_AT(args->at), .dst = &entry, .bytes = EMBED_SIZEOF(entry)});
    return EMBED_CALL(state_text, StateCtx, .entries_read = args->entries, .text_at = entry.value_at, .out = args->out,
                      .capacity = args->capacity);
}

int state_value_save(const StateValueCfg *args)
{
    const unsigned long long key_size = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    const unsigned long long value_size =
        (args->value != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = POOL_BYTES}) : 4ULL;
    // each byte escaped to six at max, and the marks about them
    const unsigned long long capacity = ((key_size + value_size) * 6ULL) + 16ULL;
    char *const changes_cell = g_platform_guard->temporary_buf_alloc(capacity, g_state_owner);
    VerbaLinea changes = mmgr_line_over(changes_cell, capacity);
    mmgr_line_ch(&changes, '{');
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = args->key,
               .length = key_size);
    mmgr_line_ch(&changes, ':');
    // no value takes the entry out
    if (args->value == EMBED_NULL)
    {
        mmgr_line_put(&changes, "null");
    }
    else
    {
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changes, .text = args->value,
                   .length = value_size);
    }
    mmgr_line_ch(&changes, '}');
    const int saved =
        mmgr_line_ok(&changes) && EMBED_CALL(state_folder.save, StateFolderCfg, .folder = args->folder,
                                             .changes = changes.out, .length = changes.at, .err_msg = args->err_msg);
    g_platform_guard->buf_release(changes_cell, g_state_owner);
    return saved;
}
