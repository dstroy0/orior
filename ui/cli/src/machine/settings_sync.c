// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_sync.c: the files of orior's own folder that travel, packed and sent to a file or a folder, and read back
// from one
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/deploy/devcontainer.h"
#include "../../../../includes/text/plain_json.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/git.h"
#include "settings_sync_internal.h"

// the max a file of the reader's that travels syncs
#define CLI_SETTINGS_SYNC_LARGEST (16ULL << 20u)

// the files that travel, each a file or a folder of orior's own folder, by its place there. The settings that stay on
// this machine are those whose node in commands.json carries the mark `machine`
static const char *const s_transferred[7] = {"settings.json", "menus.json",       "user.css",  "themes/",
                                             "plugins/",      "plugin_settings/", "languages/"};

void cli_transferred_clear(const CliSettingsSyncTransferredPositionCtx *args)
{
    for (unsigned int at = 0u; at < args->transferred_out->count; at += 1u)
    {
        g_platform_guard->buf_release(args->transferred_out->value[at], g_machine_owner);
        g_platform_guard->buf_release(args->transferred_out->place[at], g_machine_owner);
        args->transferred_out->value[at] = EMBED_NULL;
        args->transferred_out->place[at] = EMBED_NULL;
    }
    args->transferred_out->count = 0u;
}

unsigned int cli_transferred_find(const CliSettingsSyncTransferredCtx *args)
{
    for (unsigned int at = 0u; at < args->synced->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->synced->place[at], .other = args->place, .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    return args->synced->count;
}

const char *cli_transferred_position(const CliSettingsSyncTransferredAtCtx *args)
{
    return args->synced->place[args->at];
}

const char *cli_transferred_value(const CliSettingsSyncTransferredAtCtx *args)
{
    return args->synced->value[args->at];
}

void cli_settings_sync_work_state_begin(const CliSettingsSyncWorkStateObjectCtx *args)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->work_state->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

typedef struct
{
    CliTransferred *paths;
    CliSettingsSyncWorkState *work_state;
    const char *text;
    unsigned long long size;
    int fresh;
    unsigned int nodes_more;
    unsigned long long text_more;
    const char *folder;
    unsigned int object;
} SettingsSyncCtx;
// the cells a sync's work took given back, its paths and its work state
EMBED_INLINE void settings_sync_release(const SettingsSyncCtx *args)
{
    CliSettingsSyncWorkState *work_state = args->work_state;
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = args->paths);
    g_platform_guard->buf_release(work_state->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), work_state->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&work_state->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// `size` bytes of `text` in a cell of their own, with a 0 after them. The cell, or EMBED_NULL where the call could take
// none
EMBED_INLINE char *cli_transferred_cell(const SettingsSyncCtx *args)
{
    char *const cell = (args->size < CLI_TRANSFERRED_TEXT)
                           ? g_platform_guard->temporary_buf_alloc(args->size + 1ULL, g_machine_owner)
                           : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        // a size below CLI_TRANSFERRED_TEXT fits an embed_word
        memor.cpy(&(MemoriaCfg){.dst = cell, .src = args->text, .bytes = (embed_word)args->size});
        cell[args->size] = '\0';
    }
    return cell;
}

unsigned long long cli_transferred_sent_capacity(const CliSettingsSyncTransferredCtx *args)
{
    unsigned long long capacity = 128ULL;
    for (unsigned int at = 0u; at < args->synced->count; at += 1u)
    {
        capacity += (args->synced->size[at] * 6ULL) + (NAME_MAX_LEN * 6ULL) + 16ULL;
    }
    return capacity;
}

int cli_transferred_append(const CliSettingsSyncTransferredPositionCtx *args)
{
    unsigned int at = 0u;
    while ((at < args->transferred_out->count) &&
           (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = args->transferred_out->place[at],
                       .other_pointer = args->place) < 0))
    {
        at += 1u;
    }
    const int there = (at < args->transferred_out->count) &&
                      (cellul.eq(&(CatenaFinitaCfg){
                          .src = args->transferred_out->place[at], .other = args->place, .cap = POOL_BYTES}));
    if (!there && (args->transferred_out->count >= CLI_TRANSFERRED_MAX))
    {
        return 0;
    }
    char *const pooled_value =
        EMBED_CALL(cli_transferred_cell, SettingsSyncCtx, .text = args->value, .size = args->size);
    char *const pooled_position =
        there ? args->transferred_out->place[at]
              : EMBED_CALL(cli_transferred_cell, SettingsSyncCtx, .text = args->place,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = args->place, .cap = POOL_BYTES}));
    if ((pooled_position == EMBED_NULL) || (pooled_value == EMBED_NULL))
    {
        g_platform_guard->buf_release(pooled_value, g_machine_owner);
        if (!there)
        {
            g_platform_guard->buf_release(pooled_position, g_machine_owner);
        }
        return 0;
    }
    if (there)
    {
        g_platform_guard->buf_release(args->transferred_out->value[at], g_machine_owner);
    }
    else
    {
        for (unsigned int move = args->transferred_out->count; move > at; move -= 1u)
        {
            args->transferred_out->place[move] = args->transferred_out->place[move - 1u];
            args->transferred_out->value[move] = args->transferred_out->value[move - 1u];
            args->transferred_out->size[move] = args->transferred_out->size[move - 1u];
        }
        args->transferred_out->count += 1u;
    }
    args->transferred_out->place[at] = pooled_position;
    args->transferred_out->value[at] = pooled_value;
    args->transferred_out->size[at] = args->size;
    return 1;
}

int cli_settings_sync_machine(const CliSettingsSyncCtx *args)
{
    CommandLineItem node;
    return setting_node(&(CommandsMenuCfg){.word_text = args->key, .item = &node}) && node.machine;
}

// `size` bytes of settings text made plain, which is never longer than the text, and read into the work state's tree.
// Where `fresh` is 1, that is a fresh tree in a cell sized to it with `nodes_more` nodes and `text_more` bytes over.
// Else the call reads it beside what the tree contains. The object read, an empty one where it is no object,
// JSON_NONE where the tree has no cell
static unsigned int settings_sync_plain_read(const SettingsSyncCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int nodes_more = args->nodes_more;
    unsigned long long text_more = args->text_more;
    char *const plain_text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_machine_owner);
    VerbaLinea plain = mmgr_line_over(plain_text, size + 1ULL);
    EMBED_CALL(text_plain_json, TextPlainJsonCfg, .text = text, .size = size, .plain = &plain);
    char why[NAME_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int root = JSON_NONE;
    if (args->fresh)
    {
        g_platform_guard->buf_release(args->work_state->json.node,
                                      mmgr_owner_of_buf(platform_pool_series(), args->work_state->json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&args->work_state->json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        root = (plain_text != EMBED_NULL)
                   ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                .json = &args->work_state->json, .text = plain_text, .size = plain.at,
                                .nodes_more = nodes_more, .text_more = text_more, .err_msg = &unread,
                                .owner = g_machine_owner)
                   : JSON_NONE;
        if (args->work_state->json.node == EMBED_NULL)
        {
            (void)EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &args->work_state->json,
                             .nodes_max = nodes_more, .text_max = text_more, .owner = g_machine_owner);
        }
    }
    else if (plain_text != EMBED_NULL)
    {
        const unsigned int tokens_max =
            EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = plain_text, .size = plain.at) + 1u;
        CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)tokens_max * EMBED_SIZEOF(*tokens), g_machine_owner);
        root = (tokens != EMBED_NULL)
                   ? EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg,
                                .json = &args->work_state->json, .text = plain_text, .size = plain.at, .tokens = tokens,
                                .tokens_max = tokens_max, .err_msg = &unread)
                   : JSON_NONE;
        g_platform_guard->buf_release(tokens, g_machine_owner);
    }
    g_platform_guard->buf_release(plain_text, g_machine_owner);
    if (args->work_state->json.node == EMBED_NULL)
    {
        return JSON_NONE;
    }
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &args->work_state->json,
                      .node = root, .type = CFG_JSON_OBJECT)
               ? root
               : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &args->work_state->json,
                            .type = CFG_JSON_OBJECT);
}

unsigned int cli_settings_sync_settings_get(const CliSettingsSyncWorkStateCtx *args)
{
    // a text read beside makes at max as many nodes as its bytes, and at max twice them in text, with a 0 after each. A
    // copy of what it read takes as much again. The four over are the empty objects that the call can make on either
    // side
    return EMBED_CALL(settings_sync_plain_read, SettingsSyncCtx, .work_state = args->work_state, .text = args->text,
                      .size = args->size, .fresh = 1, .nodes_more = (unsigned int)((2ULL * args->adjacent) + 4ULL),
                      .text_more = (4ULL * args->adjacent) + 64ULL);
}

unsigned int cli_settings_sync_settings_adjacent(const CliSettingsSyncWorkStateCtx *args)
{
    return EMBED_CALL(settings_sync_plain_read, SettingsSyncCtx, .work_state = args->work_state, .text = args->text,
                      .size = args->size, .fresh = 0, .nodes_more = 0u, .text_more = 0ULL);
}

void cli_settings_sync_settings_write(const CliSettingsSyncWorkStateObjectCtx *args)
{
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &args->work_state->json,
               .object = args->object);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &args->work_state->json,
               .node = args->object, .out = args->out, .indent = 2u, .sorted = 0);
    mmgr_line_ch(args->out, '\n');
}

int cli_settings_sync_allow(const CliSettingsSyncTransferredCtx *args)
{
    const char *part = args->place;
    for (const char *at = args->place;; at += 1)
    {
        if ((at[0] == '/') || (at[0] == '\0'))
        {
            // the part lies before `at`, its end at or past its start
            const unsigned long long size = (unsigned long long)(at - part);
            if ((size == 0ULL) || ((size == 1ULL) && (part[0] == '.')) ||
                ((size == 2ULL) && (part[0] == '.') && (part[1] == '.')))
            {
                return 0;
            }
            if (at[0] == '\0')
            {
                break;
            }
            part = at + 1;
        }
    }
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_transferred[at], .cap = POOL_BYTES});
        const int under = (s_transferred[at][length - 1ULL] == '/') &&
                          EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->place,
                                     .other_pointer = s_transferred[at], .size = length);
        if ((cellul.eq(&(CatenaFinitaCfg){.src = args->place, .other = s_transferred[at], .cap = POOL_BYTES})) || under)
        {
            return 1;
        }
    }
    return 0;
}

// A walk of a folder whose files travel: the folder, the place its files start with, and the files found
typedef struct
{
    const char *folder;
    const char *under;
    CliTransferred *found;
} CliUnder;

static void cli_under_each(const EachNameIsFolderCfg *args)
{
    const void *context = args->context;
    const CliUnder *const walk = (const CliUnder *)context;
    if (args->name[0] == '.')
    {
        return;
    }
    char path[PATH_MAX_LEN];
    char place[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = walk->folder, .relative = args->name, .joined = path);
    VerbaLinea line = {place, EMBED_SIZEOF(place), 0ULL};
    mmgr_line_put(&line, walk->under);
    mmgr_line_put(&line, args->name);
    if (args->is_folder)
    {
        mmgr_line_ch(&line, '/');
    }
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    if (args->is_folder)
    {
        const CliUnder below = {path, place, walk->found};
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path, .each = cli_under_each,
                   .context_bytess = (void *)&below);
        return;
    }
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
               CliSettingsSyncTransferredPositionCtx, .transferred_out = walk->found, .place = place, .value = path,
               .size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
}

void cli_settings_sync_files(const CliSettingsSyncFolderCtx *args)
{
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = args->found);
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        char path[PATH_MAX_LEN];
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_transferred[at], .cap = POOL_BYTES});
        if (s_transferred[at][length - 1ULL] == '/')
        {
            char dir[NAME_MAX_LEN];
            memor.cpy(&(MemoriaCfg){
                .dst = dir,
                .src = s_transferred[at],
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_transferred[at], .cap = POOL_BYTES}) + 1u});
            dir[length - 1ULL] = '\0';
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder, .relative = dir, .joined = path);
            const CliUnder walk = {path, s_transferred[at], args->found};
            EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path,
                       .each = cli_under_each, .context_bytess = (void *)&walk);
            continue;
        }
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->folder, .relative = s_transferred[at],
                   .joined = path);
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
        {
            EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
                       CliSettingsSyncTransferredPositionCtx, .transferred_out = args->found,
                       .place = s_transferred[at], .value = path,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
        }
    }
}

// each key of the settings `object` that belongs to one machine alone taken out of it
EMBED_INLINE void sync_machine_keys_remove(const SettingsSyncCtx *args)
{
    Json *const json = &args->work_state->json;
    for (unsigned int member = (args->object != JSON_NONE) ? json->node[args->object].first : JSON_NONE;
         member != JSON_NONE;)
    {
        const unsigned int next = json->node[member].next;
        const char *const key = json->text + json->node[member].key;
        if (EMBED_CALL(cli_settings_sync_internal.machine, CliSettingsSyncCtx, .key = key))
        {
            EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = json, .object = args->object,
                       .name = key);
        }
        member = next;
    }
}

// What one call of cli_settings_sync_pack works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliTransferred paths;
    CliSettingsSyncWorkState work_state;
} CliSettingsSyncPackCell;

// cli_settings_sync_pack, working in `cell`
static int cli_settings_sync_pack_with(const CliSettingsSyncCfg *args, CliSettingsSyncPackCell *cell)
{
    EMBED_CALL(cli_settings_sync_capacity_object_internal.capacity_begin, CliSettingsSyncWorkStateObjectCtx,
               .work_state = &cell->work_state);
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = args->packed);
    EMBED_CALL(cli_settings_sync_folder_internal.files, CliSettingsSyncFolderCtx, .folder = args->home,
               .found = &cell->paths);
    for (unsigned int at = 0u; at < cell->paths.count; at += 1u)
    {
        const char *const place = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                             CliSettingsSyncTransferredAtCtx, .synced = &cell->paths, .at = at);
        const char *const path = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                            CliSettingsSyncTransferredAtCtx, .synced = &cell->paths, .at = at);
        unsigned long long size = 0ULL;
        if (EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = path, .size_pointer = &size) &&
            (size > CLI_SETTINGS_SYNC_LARGEST))
        {
            command_line_message_put(&(MessageCfg){.id = "settings-sync.over-16-mb-max",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){path},
                                                   .count = 1u});
            EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
            return 0;
        }
        const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = path,
                                                      .size_pointer = &size, .owner = g_machine_owner);
        if (bytes == EMBED_NULL)
        {
            continue;
        }
        if (cellul.eq(&(CatenaFinitaCfg){.src = place, .other = "settings.json", .cap = POOL_BYTES}))
        {
            const unsigned int object = EMBED_CALL(cli_settings_sync_capacity_internal.settings_get,
                                                   CliSettingsSyncWorkStateCtx, .work_state = &cell->work_state,
                                                   .text = (const char *)bytes, .size = size, .adjacent = 0ULL);
            EMBED_CALL(sync_machine_keys_remove, SettingsSyncCtx, .work_state = &cell->work_state, .object = object);
            const unsigned long long written_capacity =
                EMBED_CALL(json_tree_node_out.json_pretty_capacity, JsonTreeNodeOutCfg,
                           .json_read = &cell->work_state.json, .indent = 2u);
            char *const written_cell = (object != JSON_NONE)
                                           ? g_platform_guard->temporary_buf_alloc(written_capacity, g_machine_owner)
                                           : EMBED_NULL;
            VerbaLinea written = mmgr_line_over(written_cell, written_capacity);
            EMBED_CALL(cli_settings_sync_capacity_object_internal.settings_write, CliSettingsSyncWorkStateObjectCtx,
                       .work_state = &cell->work_state, .object = object, .out = &written);
            if (mmgr_line_ok(&written))
            {
                EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
                           CliSettingsSyncTransferredPositionCtx, .transferred_out = args->packed, .place = place,
                           .value = written.out, .size = written.at);
            }
            g_platform_guard->buf_release(written.out, g_machine_owner);
        }
        else
        {
            EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
                       CliSettingsSyncTransferredPositionCtx, .transferred_out = args->packed, .place = place,
                       .value = (const char *)bytes, .size = size);
        }
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
    }
    EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
    return 1;
}

int cli_settings_sync_pack(const CliSettingsSyncCfg *args)
{
    CliSettingsSyncPackCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_machine_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_settings_sync_pack_with(args, cell);
    g_platform_guard->buf_release(cell, g_machine_owner);
    return done;
}

// whether the repository at `folder` has a remote
EMBED_INLINE int cli_has_remote(const SettingsSyncCtx *args)
{
    static const char *const s_remote[1] = {"remote"};
    char remotes[NAME_MAX_LEN * 4u];
    char why[NAME_MAX_LEN];
    VerbaLinea out = {remotes, EMBED_SIZEOF(remotes), 0ULL};
    VerbaLinea unrun = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder,
                      .request = s_remote, .count = 1u, .out = &out, .err_msg = &unrun) &&
           (out.at > 0ULL);
}

// What one call of cli_settings_sync_read works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliTransferred paths;
    CliSettingsSyncWorkState work_state;
} CliSettingsSyncReadCell;

// cli_settings_sync_read, working in `cell`
static int cli_settings_sync_read_with(const CliSettingsSyncFromCfg *args, CliSettingsSyncReadCell *cell)
{
    EMBED_CALL(cli_settings_sync_capacity_object_internal.capacity_begin, CliSettingsSyncWorkStateObjectCtx,
               .work_state = &cell->work_state);
    EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_clear, CliSettingsSyncTransferredPositionCtx,
               .transferred_out = args->there_out);
    if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = args->from))
    {
        char git[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->from, .relative = ".git", .joined = git);
        char words[NAME_MAX_LEN * 4u];
        VerbaLinea pulled = {words, EMBED_SIZEOF(words), 0ULL};
        if ((EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = git) ||
             EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git)) &&
            EMBED_CALL(cli_has_remote, SettingsSyncCtx, .folder = args->from) &&
            !EMBED_CALL(cli_git_root_out_count_err_msg.pull, CliGitRootOutCountErrMsgCfg, .root = args->from,
                        .out = &pulled, .err_msg = args->err_msg))
        {
            EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
            return 0;
        }
        EMBED_CALL(cli_settings_sync_folder_internal.files, CliSettingsSyncFolderCtx, .folder = args->from,
                   .found = &cell->paths);
        for (unsigned int at = 0u; at < cell->paths.count; at += 1u)
        {
            unsigned long long size = 0ULL;
            const unsigned char *const bytes =
                EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx,
                           .path = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_value,
                                              CliSettingsSyncTransferredAtCtx, .synced = &cell->paths, .at = at),
                           .size_pointer = &size, .owner = g_machine_owner);
            if (bytes != EMBED_NULL)
            {
                EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
                           CliSettingsSyncTransferredPositionCtx, .transferred_out = args->there_out,
                           .place = EMBED_CALL(cli_settings_sync_transferred_at_internal.transferred_position,
                                               CliSettingsSyncTransferredAtCtx, .synced = &cell->paths, .at = at),
                           .value = (const char *)bytes, .size = size);
                g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
            }
        }
        EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = args->from,
                                                  .size_pointer = &size, .owner = g_machine_owner);
    if (bytes == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "settings-sync.cannot-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){args->from},
                                               .count = 1u});
        EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
        return 0;
    }
    char why[NAME_MAX_LEN];
    VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &cell->work_state.json,
                   .text = (const char *)bytes, .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &unread,
                   .owner = g_machine_owner);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_machine_owner);
    const char *const mark =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &cell->work_state.json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                      .json_read = &cell->work_state.json, .object = root, .name = "orior"),
                   .length_pointer = EMBED_NULL);
    const unsigned int files = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                          .json_read = &cell->work_state.json, .object = root, .name = "files");
    int read = (root != JSON_NONE) && (mark != EMBED_NULL) &&
               (cellul.eq(&(CatenaFinitaCfg){.src = mark, .other = CLI_SETTINGS_SYNC_MARK, .cap = POOL_BYTES})) &&
               EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &cell->work_state.json,
                          .node = files, .type = CFG_JSON_OBJECT);
    for (unsigned int member = read ? cell->work_state.json.node[files].first : JSON_NONE; member != JSON_NONE;
         member = cell->work_state.json.node[member].next)
    {
        unsigned long long length = 0ULL;
        const char *const text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &cell->work_state.json,
                       .node = member, .length_pointer = &length);
        const char *const place = cell->work_state.json.text + cell->work_state.json.node[member].key;
        read = read && (text != EMBED_NULL);
        if ((text != EMBED_NULL) &&
            EMBED_CALL(cli_settings_sync_transferred_internal.allow, CliSettingsSyncTransferredCtx, .place = place))
        {
            EMBED_CALL(cli_settings_sync_transferred_position_internal.transferred_append,
                       CliSettingsSyncTransferredPositionCtx, .transferred_out = args->there_out, .place = place,
                       .value = text, .size = length);
        }
    }
    if (!read)
    {
        command_line_message_put(&(MessageCfg){.id = (root == JSON_NONE) ? "settings-sync.no-json"
                                                                         : "settings-sync.contains-no-settings-impero",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"from"},
                                               .values = (const char *const[]){args->from},
                                               .count = 1u});
    }
    EMBED_CALL(settings_sync_release, SettingsSyncCtx, .paths = &cell->paths, .work_state = &cell->work_state);
    return read;
}

int cli_settings_sync_read(const CliSettingsSyncFromCfg *args)
{
    CliSettingsSyncReadCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_machine_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_settings_sync_read_with(args, cell);
    g_platform_guard->buf_release(cell, g_machine_owner);
    return done;
}
