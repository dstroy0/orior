// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings.c: a settings file's own keys, the settings that a tree's file does not set, and `${name}` read. Also a
// chain of files, each of which takes the next, read and written as the window reads it
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/pool/pool.h"
#include "../../base/system_calls/command_line_base_calls.h"
#include "../../develop/deploy/devcontainer.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "../command_line/commands.h"
#include "settings_internal.h"

// A file of a chain, as the walk takes it. It keeps the path that the window shows it by, and its text without its
// comments, in a cell no larger than the file. It keeps that text's bytes, and the count of nodes the read makes of it,
// its tokens and one more
typedef struct
{
    char named[PATH_MAX_LEN];
    char *plain;
    unsigned long long size;
    unsigned int nodes;
} ChainFile;
// A chain's walk, a cell taken as the walk begins and given back as it ends. That is each file walked in turn, and the
// full path of each, by which the code knows a file taken twice
typedef struct
{
    ChainFile file[SETTINGS_DEEPEST];
    unsigned int count;
    char seen[SETTINGS_DEEPEST][PATH_MAX_LEN];
} ChainWalk;
// the keys of a settings file's own
static const char s_allocs[] = "takes";

static const char s_machine[] = "machine";

static const char *const s_systems[3] = {"windows", "linux", "macos"};

// the max bytes of a settings file read
#define SETTINGS_FILE (1u << 20u)

const char *settings_system(void)
{
    return system_facts()->system_name;
}

int settings_type_get(const SettingsKeyCtx *args)
{
    const char **type = args->type;
    unsigned long long *length = args->length_pointer;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    if ((size < 3ULL) || (args->key[0] != '[') || (args->key[size - 1ULL] != ']'))
    {
        return 0;
    }
    *type = args->key + 1;
    *length = size - 2ULL;
    return 1;
}

int settings_is_file_key(const SettingsKeyCfg *args)
{
    const char *type = EMBED_NULL;
    unsigned long long length = 0ULL;
    int found = (cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = s_allocs, .cap = POOL_BYTES})) ||
                (cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = s_machine, .cap = POOL_BYTES})) ||
                EMBED_CALL(settings_key_internal.type_get, SettingsKeyCtx, .key = args->key, .type = &type,
                           .length_pointer = &length);
    unsigned int at = 0u;
    while (!found && (at < 3u))
    {
        found = cellul.eq(&(CatenaFinitaCfg){.src = args->key, .other = s_systems[at], .cap = POOL_BYTES});
        at += 1u;
    }
    return found;
}

// whether `key` is a setting that a tree's file does not set, its node in commands.json marked `reader`. Such a setting
// runs a program, names the reader's own, lets the program or a plugin reach out, or takes the reader's machine. A tree
// cloned from anywhere would otherwise set it
int settings_tree_scope(const SettingsKeyCtx *args)
{
    CommandLineItem node;
    return setting_node(&(CommandsMenuCfg){.word_text = args->key, .item = &node}) && node.reader;
}

void settings_home(const MachineSettingsCtx *args)
{
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                    .name = system_facts()->home_variable, .value_out = args->out, .capacity = PATH_MAX_LEN))
    {
        args->out[0] = '\0';
    }
}

void settings_expand(const SettingsTextCtx *args)
{
    const char *text = args->text;
    unsigned long long at = 0ULL;
    while (at < args->length)
    {
        const unsigned long long open = EMBED_CALL(text_at_size_first.to_pair, TextAtSizeFirstCfg, .text = text,
                                                   .at = at, .size = args->length, .first = '$', .second = '{');
        if ((open + 1ULL) >= args->length)
        {
            break;
        }
        mmgr_line_put_n(args->out_verba_linea_pointer, text + at, open - at);
        unsigned long long close = open + 2ULL;
        close = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = close,
                           .size = args->length, .set = "}");
        if (close >= args->length)
        {
            mmgr_line_put_n(args->out_verba_linea_pointer, text + open, args->length - open);
            return;
        }
        const unsigned long long mark = args->out_verba_linea_pointer->at;
        if (!EMBED_CALL(args->look, EachNameLengthOutCfg, .context = args->context, .name = text + open + 2ULL,
                        .length = close - open - 2ULL, .out = args->out_verba_linea_pointer))
        {
            args->out_verba_linea_pointer->at = mark;
            mmgr_line_put_n(args->out_verba_linea_pointer, text + open, close + 1ULL - open);
        }
        at = close + 1ULL;
    }
    mmgr_line_put_n(args->out_verba_linea_pointer, text + at, args->length - at);
}

typedef struct
{
    const char *path;
    char *out;
    MachineChain *chain;
    const char *named;
    const char *detail;
    const char *root;
    const ChainWalk *walk;
    ChainWalk *walking;
    char *next;
    int *first;
    const char *text;
    unsigned long long length;
} SettingsCtx;
// the path `path` with each `.` taken out, and each `..` taken out with the folder before it, into `out`, sized for
// PATH_MAX_LEN
static void machine_tidy(const SettingsCtx *args)
{
    char parts[64][NAME_MAX_LEN];
    unsigned int count = 0u;
    // the root the path starts at: its top
    const unsigned long long root = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = args->path);
    for (const char *at = args->path + root; at[0] != '\0';)
    {
        const char *stop = at;
        stop += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = stop, .at = 0ULL,
                           .size = cellul.len(&(CatenaFinitaCfg){.src = stop, .cap = POOL_BYTES}), .set = "/\\");
        const unsigned long long length = (unsigned long long)(stop - at);
        const int here = (length == 1ULL) && (at[0] == '.');
        const int up = (length == 2ULL) && (at[0] == '.') && (at[1] == '.');
        if (up && (count > 0u) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = parts[count - 1u], .other = "..", .cap = POOL_BYTES})))
        {
            count -= 1u;
        }
        else if ((length != 0ULL) && !here && (count < 64u))
        {
            VerbaLinea part = {parts[count], NAME_MAX_LEN, 0ULL};
            mmgr_line_put_n(&part, at, length);
            mmgr_line_finish(&part);
            count += 1u;
        }
        at = (stop[0] != '\0') ? (stop + 1) : stop;
    }
    VerbaLinea line = {args->out, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&line, args->path, root);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at != 0u) ? "/" : "");
        mmgr_line_put(&line, parts[at]);
    }
    mmgr_line_finish(&line);
}

// what a file's `takes` names: the reader's home folder, or a variable of the system's environment
static int alloc_look(const EachNameLengthOutCfg *args)
{
    const char *name = args->name;
    VerbaLinea *out = args->out;
    char value[PATH_MAX_LEN];
    if ((args->length == 4ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "home", .bytes = 4u}) == 0))
    {
        EMBED_CALL(settings_internal.home, MachineSettingsCtx, .out = value);
        mmgr_line_put(out, value);
        return value[0] != '\0';
    }
    if ((args->length > 4ULL) && (memor.cmp(&(MemoriaCfg){.src = name, .other = "env:", .bytes = 4u}) == 0))
    {
        char variable[NAME_MAX_LEN];
        VerbaLinea line = {variable, EMBED_SIZEOF(variable), 0ULL};
        mmgr_line_put_n(&line, name + 4, args->length - 4ULL);
        mmgr_line_finish(&line);
        if (EMBED_CALL(query_name_out_internal.environment_write, QueryNameOutCtx, .name = variable, .out = out))
        {
            return 1;
        }
    }
    return 0;
}

// a problem put after the chain's
EMBED_INLINE void machine_problem(const SettingsCtx *args)
{
    if (args->chain->problems < SETTINGS_PROBLEMS)
    {
        // `detail` is the catalog ID of the problem, with the file as `{file}` and `text` as `{reason}`
        VerbaLinea line = {args->chain->problem[args->chain->problems], PATH_MAX_LEN * 2u, 0ULL};
        command_line_message_put(
            &(MessageCfg){.id = args->detail,
                          .out = &line,
                          .names = (const char *const[]){"file", "reason"},
                          .values = (const char *const[]){args->named, (args->text != EMBED_NULL) ? args->text : ""},
                          .count = 2u});
        mmgr_line_finish(&line);
        args->chain->problems += 1u;
    }
}

// a file's path as a chain shows it: from `root` where it is under it, with forward slashes, else as it is
EMBED_INLINE void machine_show(const SettingsCtx *args)
{
    char *out = args->out;
    const unsigned long long length =
        (args->root != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES}) : 0ULL;
    const int under = (args->root != EMBED_NULL) &&
                      EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->path, .other_pointer = args->root,
                                 .size = length) &&
                      ((args->path[length] == '/') || (args->path[length] == '\\') || (args->path[length] == '\0'));
    const char *from = under ? (args->path + length) : args->path;
    from += (under && ((from[0] == '/') || (from[0] == '\\'))) ? 1 : 0;
    VerbaLinea line = {out, PATH_MAX_LEN, 0ULL};
    if (under)
    {
        (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = from, .from = '\\',
                         .to = '/');
    }
    else
    {
        mmgr_line_put(&line, from);
    }
    mmgr_line_finish(&line);
}

// the files walked, read into the chain's tree in the order walked, the tree in a cell of their nodes and bytes. The
// tokens go in a cell of the max that one file contains. The code gives a problem where the cells refuse
EMBED_INLINE void machine_chain_read(const SettingsCtx *args)
{
    unsigned int nodes = 0u;
    unsigned int max = 0u;
    unsigned long long text = 0ULL;
    for (unsigned int at = 0u; at < args->walk->count; at += 1u)
    {
        nodes += args->walk->file[at].nodes;
        max = (args->walk->file[at].nodes > max) ? args->walk->file[at].nodes : max;
        text += args->walk->file[at].size;
    }
    if (args->walk->count == 0u)
    {
        return;
    }
    CfgJsonToken *const tokens =
        g_platform_guard->temporary_buf_alloc((unsigned long long)max * EMBED_SIZEOF(CfgJsonToken), g_settings_owner);
    if ((tokens == EMBED_NULL) ||
        !EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &args->chain->json,
                    .nodes_max = nodes, .text_max = text, .owner = g_settings_owner))
    {
        g_platform_guard->buf_release(tokens, g_settings_owner);
        EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = args->walk->file[0].named,
                   .detail = "settings.chain-no-memory");
        return;
    }
    for (unsigned int at = 0u; at < args->walk->count; at += 1u)
    {
        const ChainFile *const file = &args->walk->file[at];
        char why[PATH_MAX_LEN];
        VerbaLinea reason = {why, EMBED_SIZEOF(why), 0ULL};
        const unsigned int values = EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg,
                                               .json = &args->chain->json, .text = file->plain, .size = file->size,
                                               .tokens = tokens, .tokens_max = max, .err_msg = &reason);
        if (values == JSON_NONE)
        {
            break;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->chain->file[args->chain->files],
                                .src = file->named,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = file->named, .cap = POOL_BYTES}) + 1u});
        args->chain->values[args->chain->files] = values;
        args->chain->files += 1u;
    }
    g_platform_guard->buf_release(tokens, g_settings_owner);
}

// whether the file at the whole `path` is among the files of `walk`
EMBED_INLINE int walked_twice(const SettingsCtx *args)
{
    int twice = 0;
    for (unsigned int at = 0u; !twice && (at < args->walk->count); at += 1u)
    {
        twice = cellul.eq(&(CatenaFinitaCfg){.src = args->walk->seen[at], .other = args->path, .cap = POOL_BYTES});
    }
    return twice;
}

// the file that a chain's file at `path` takes: `length` bytes of `text`, with their names expanded. The code joins
// them to the file's folder where they name no whole path, and tidies them into `out`
EMBED_INLINE void takes_followed(const SettingsCtx *args)
{
    char expanded[PATH_MAX_LEN];
    VerbaLinea line = {expanded, EMBED_SIZEOF(expanded), 0ULL};
    EMBED_CALL(settings_text_internal.expand, SettingsTextCtx, .text = args->text, .length = args->length,
               .look = alloc_look, .context = EMBED_NULL, .out_verba_linea_pointer = &line);
    mmgr_line_finish(&line);
    const int absolute = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = expanded) != 0ULL;
    char folder[PATH_MAX_LEN];
    char joined[PATH_MAX_LEN];
    VerbaLinea join = {joined, EMBED_SIZEOF(joined), 0ULL};
    if (!absolute && EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = folder))
    {
        mmgr_line_put(&join, folder);
        mmgr_line_ch(&join, '/');
    }
    mmgr_line_put(&join, expanded);
    mmgr_line_finish(&join);
    EMBED_CALL(machine_tidy, SettingsCtx, .path = joined, .out = args->out);
}

// one file of a chain walked: 1 where the walk goes on, else 0. The code reads the file at `next`, displayed from
// `root`, with its comments taken out. It puts the file on `walking` where it is an object of settings, and puts `next`
// as the file it takes. It tells a problem to `chain` where it cannot, but the `first` file can be absent
EMBED_INLINE int chain_step(const SettingsCtx *args)
{
    ChainWalk *const walk = args->walking;
    char *const next = args->next;
    char named[PATH_MAX_LEN];
    EMBED_CALL(machine_show, SettingsCtx, .path = next, .root = args->root, .out = named);
    if (walk->count >= SETTINGS_DEEPEST)
    {
        EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = named,
                   .detail = "settings.chain-too-deep");
        return 0;
    }
    char full[PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = next, .full = full,
                    .capacity = EMBED_SIZEOF(full)))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = full, .src = next, .bytes = cellul.len(&(CatenaFinitaCfg){.src = next, .cap = POOL_BYTES}) + 1u});
    }
    if (EMBED_CALL(walked_twice, SettingsCtx, .walk = walk, .path = full))
    {
        EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = named,
                   .detail = "settings.chain-repeat");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = walk->seen[walk->count],
                            .src = full,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES}) + 1u});
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = next,
                                                  .size_pointer = &size, .owner = g_settings_owner);
    if ((bytes == EMBED_NULL) || (size > SETTINGS_FILE))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_settings_owner);
        const int is_file = EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = next);
        if (!*args->first || is_file)
        {
            EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = named,
                       .detail = is_file ? "settings.file-unreadable" : "settings.file-not-found");
        }
        return 0;
    }
    *args->first = 0;
    // a file's text with its comments taken out is no longer than the file; it is for the walk's one call, as the
    // walk does
    char *const plain_text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_settings_owner);
    VerbaLinea plain = mmgr_line_over(plain_text, size + 1ULL);
    // the file's bytes are its text
    EMBED_CALL(devcontainer_text.plain_json, DevcontainerTextCfg, .text = (const char *)bytes, .size = size,
               .plain = &plain);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_settings_owner);
    char why[PATH_MAX_LEN];
    VerbaLinea reason = {why, EMBED_SIZEOF(why), 0ULL};
    Json own;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &own, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int values = mmgr_line_ok(&plain)
                                    ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                                 .json = &own, .text = plain_text, .size = plain.at, .nodes_more = 0u,
                                                 .text_more = 0ULL, .err_msg = &reason, .owner = g_settings_owner)
                                    : JSON_NONE;
    if ((values == JSON_NONE) || !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &own,
                                             .node = values, .type = CFG_JSON_OBJECT))
    {
        mmgr_line_finish(&reason);
        EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = named,
                   .detail = (values == JSON_NONE) ? "settings.file-invalid-json" : "settings.file-not-object",
                   .text = why);
        g_platform_guard->buf_release(own.node, mmgr_owner_of_buf(platform_pool_series(), own.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&own),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(plain_text, g_settings_owner);
        return 0;
    }
    ChainFile *const walked = &walk->file[walk->count];
    memor.cpy(&(MemoriaCfg){.dst = walked->named,
                            .src = named,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}) + 1u});
    walked->plain = plain_text;
    walked->size = plain.at;
    walked->nodes =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = plain_text, .size = plain.at) + 1u;
    walk->count += 1u;
    // the file it takes, from its own folder
    const unsigned int allocs = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &own,
                                           .object = values, .name = s_allocs);
    unsigned long long length = 0ULL;
    const char *const reserved = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &own,
                                            .node = allocs, .length_pointer = &length);
    if ((allocs != JSON_NONE) && (reserved == EMBED_NULL))
    {
        EMBED_CALL(machine_problem, SettingsCtx, .chain = args->chain, .named = named,
                   .detail = "settings.takes-not-string");
    }
    if (reserved != EMBED_NULL)
    {
        EMBED_CALL(takes_followed, SettingsCtx, .text = reserved, .length = length, .path = next, .out = next);
    }
    g_platform_guard->buf_release(own.node, mmgr_owner_of_buf(platform_pool_series(), own.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&own),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return reserved != EMBED_NULL;
}

void settings_chain(const SettingsPathCfg *args)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->chain->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    args->chain->files = 0u;
    args->chain->problems = 0u;
    ChainWalk *const walk = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*walk), g_settings_owner);
    if (walk == EMBED_NULL)
    {
        return;
    }
    walk->count = 0u;
    char next[PATH_MAX_LEN];
    EMBED_CALL(machine_tidy, SettingsCtx, .path = args->path, .out = next);
    int first = 1;
    int going = 1;
    while (going)
    {
        going = EMBED_CALL(chain_step, SettingsCtx, .walking = walk, .next = next, .first = &first, .root = args->root,
                           .chain = args->chain);
    }
    EMBED_CALL(machine_chain_read, SettingsCtx, .chain = args->chain, .walk = walk);
    for (unsigned int at = 0u; at < walk->count; at += 1u)
    {
        g_platform_guard->buf_release(walk->file[at].plain, g_settings_owner);
    }
    g_platform_guard->buf_release(walk, g_settings_owner);
    // the files in the order that the chain takes them, the one taken first
    for (unsigned int at = 0u; at < (args->chain->files / 2u); at += 1u)
    {
        const unsigned int other = args->chain->files - 1u - at;
        char saved_path[PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){
            .dst = saved_path,
            .src = args->chain->file[at],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->chain->file[at], .cap = POOL_BYTES}) + 1u});
        memor.cpy(&(MemoriaCfg){
            .dst = args->chain->file[at],
            .src = args->chain->file[other],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->chain->file[other], .cap = POOL_BYTES}) + 1u});
        memor.cpy(&(MemoriaCfg){.dst = args->chain->file[other],
                                .src = saved_path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = saved_path, .cap = POOL_BYTES}) + 1u});
        const unsigned int values = args->chain->values[at];
        args->chain->values[at] = args->chain->values[other];
        args->chain->values[other] = values;
    }
}

void settings_tree(const SettingsPathCfg *args)
{
    char tidy[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    EMBED_CALL(machine_tidy, SettingsCtx, .path = args->root, .out = tidy);
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, tidy);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, SETTINGS_TREE);
    mmgr_line_finish(&line);
    EMBED_CALL(settings_path_table.chain, SettingsPathCfg, .path = path, .root = tidy, .chain = args->chain);
}

void settings_reader(const SettingsPathCfg *args)
{
    char home[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->chain->json,
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        args->chain->files = 0u;
        args->chain->problems = 0u;
        return;
    }
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/settings.json");
    mmgr_line_finish(&line);
    EMBED_CALL(settings_path_table.chain, SettingsPathCfg, .path = path, .root = EMBED_NULL, .chain = args->chain);
}
