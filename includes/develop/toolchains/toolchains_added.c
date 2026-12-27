// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// toolchains_added.c: the toolchains and groups that the reader added, stored in user_toolchains.json in orior's own
// folder. Also the reads and writes of the files of orior's own folder that hold them
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/command_line_base_calls.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "toolchains_internal.h"

// The reader's file read with orior's own tools beside it: 1, or 0 with why given where the program has no folder of
// its own
typedef struct
{
    char path[PATH_MAX_LEN];
    Json bundled;
    Json json;
    unsigned int tools;
    unsigned int added;
    unsigned int groups;
    unsigned int added_tools;
} Added;

// the file `name` in orior's own folder into `path`: 1, or 0 where the program has no folder of its own
int toolchains_file(const ToolchainsToolchainsCtx *args)
{
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = args->path))
    {
        args->path[0] = '\0';
        return 0;
    }
    VerbaLinea line = {args->path + cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}),
                       PATH_MAX_LEN - cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), 0ULL};
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->name);
    return mmgr_line_finish(&line) != 0ULL;
}

unsigned int toolchains_file_read(const ToolchainsJsonCtx *args)
{
    // the empty object made where the file is none takes a node of the capacity over
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int read =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = args->json, .path = args->path_read,
                   .nodes_more = args->nodes_more + 1u, .text_more = args->text_more, .err_msg = &err_msg,
                   .owner = g_toolchains_owner);
    if (args->json->node == EMBED_NULL)
    {
        (void)EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = args->json,
                         .nodes_max = args->nodes_more + 1u, .text_max = args->text_more, .owner = g_toolchains_owner);
    }
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = read,
                      .type = CFG_JSON_OBJECT)
               ? read
               : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json, .type = CFG_JSON_OBJECT);
}

int toolchains_file_save(const ToolchainsToolchainsPathCtx *args)
{
    char folder[PATH_MAX_LEN];
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    }
    // the text passed to the file as the call writes it, a piece at a time
    FileWriting file;
    char piece[4096];
    const int begun = EMBED_CALL(path_file_internal.file_begin, PathFileCtx, .file = &file, .path = args->path_read);
    VerbaLinea out = {piece, EMBED_SIZEOF(piece), 0ULL, file_write_chunk, &file, 0ULL};
    if (begun)
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = args->json_read, .node = args->node,
                   .out = &out, .indent = 2u, .sorted = args->sorted);
        mmgr_line_ch(&out, '\n');
    }
    const int written = begun && mmgr_line_flush(&out);
    const int ended = begun && EMBED_CALL(file_internal.file_end, FileCtx, .file = &file, .whole = written);
    if (!written || !ended)
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-added.cannot-write",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path_read"},
                                               .values = (const char *const[]){args->path_read},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

typedef struct
{
    Json *json;
    unsigned int added;
    unsigned int *groups;
    unsigned int *tools;
    const Json *json_read;
    unsigned int list;
    const char *key;
    const char *text;
    const Json *bundled;
    unsigned int tools_value;
    unsigned int added_tools;
    unsigned int added_groups;
    void (*each)(const EachGroupCfg *args);
    void *context;
    const char *name;
    char *id;
    unsigned int value;
    Added *read;
    VerbaLinea *err_msg;
    unsigned int tool;
    unsigned long long capacity;
    const char *group;
    const char *uses;
    unsigned int made;
    unsigned int programs;
} ToolchainsAddedCtx;
// The reader's added groups and tools: the `groups` and `tools` arrays of their file, each made where it is not there
EMBED_INLINE void added_lists(const ToolchainsAddedCtx *args)
{
    Json *json = args->json;
    unsigned int *groups = args->groups;
    unsigned int *tools = args->tools;
    *groups = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = args->added,
                         .name = "groups");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = *groups,
                    .type = CFG_JSON_ARRAY))
    {
        *groups = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_ARRAY);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = args->added,
                   .name = "groups", .value = *groups);
    }
    *tools = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = args->added,
                        .name = "tools");
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = *tools,
                    .type = CFG_JSON_ARRAY))
    {
        *tools = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = CFG_JSON_ARRAY);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = args->added,
                   .name = "tools", .value = *tools);
    }
}

// whether a list contains a node whose `key`, or itself where `key` is EMBED_NULL, is the text `text`
EMBED_INLINE int list_contains(const ToolchainsAddedCtx *args)
{
    const Json *json = args->json_read;
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = args->list, .type = CFG_JSON_ARRAY)
                                 ? json->node[args->list].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        const char *const item_text = EMBED_CALL(
            json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
            .node = (args->key != EMBED_NULL) ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = item, .name = args->key)
                                              : item,
            .length_pointer = EMBED_NULL);
        if ((item_text != EMBED_NULL) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = item_text, .other = args->text, .cap = POOL_BYTES})))
        {
            return 1;
        }
    }
    return 0;
}

// orior's own tools, read whole into a tree sized to them, which buf_release releases: the array of them
EMBED_INLINE unsigned int on_bundle(const ToolchainsAddedCtx *args)
{
    Json *json = args->json;
    char why[PATH_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the program's own bytes are toolchains.json's text
    const unsigned int read =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = json,
                   .text = (const char *)bundled_toolchains_json(), .size = bundled_toolchains_json_size(),
                   .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_toolchains_owner);
    return EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = read,
                      .name = "tools");
}

// each group passed on once, in order: those of orior's tools, of the reader's tools, then the reader's own
EMBED_INLINE void groups_get(const ToolchainsAddedCtx *args)
{
    const Json *json = args->json_read;
    static char s_seen[512][NAME_MAX_LEN];
    unsigned int seen = 0u;
    for (unsigned int list = 0u; list < 3u; list += 1u)
    {
        const Json *const in = (list == 0u) ? args->bundled : json;
        unsigned int array;
        if (list == 0u)
        {
            array = args->tools_value;
        }
        else if (list == 1u)
        {
            array = args->added_tools;
        }
        else
        {
            array = args->added_groups;
        }
        for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = in,
                                            .node = array, .type = CFG_JSON_ARRAY)
                                     ? in->node[array].first
                                     : JSON_NONE;
             item != JSON_NONE; item = in->node[item].next)
        {
            const char *const group =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = in,
                           .node = (list == 2u) ? item
                                                : EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = in, .object = item, .name = "group"),
                           .length_pointer = EMBED_NULL);
            // the seen groups hold a name's room each, and a group past it goes unlisted, as a cut one would name
            // another
            int known = (group == EMBED_NULL) ||
                        (cellul.len(&(CatenaFinitaCfg){.src = group, .cap = NAME_MAX_LEN}) == NAME_MAX_LEN);
            unsigned int at = 0u;
            while (!known && (at < seen))
            {
                known = cellul.eq(&(CatenaFinitaCfg){.src = s_seen[at], .other = group, .cap = POOL_BYTES});
                at += 1u;
            }
            if (!known && (seen < 512u))
            {
                memor.cpy(&(MemoriaCfg){.dst = s_seen[seen],
                                        .src = group,
                                        .bytes = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = POOL_BYTES}) + 1u});
                seen += 1u;
                EMBED_CALL(args->each, EachGroupCfg, .context = args->context, .group = group);
            }
        }
    }
}

void toolchains_groups(const ToolchainsEachCfg *args)
{
    void (*each)(const EachGroupCfg *) = args->each;
    void *context = args->context;
    Json bundled;
    Json json;
    char path[PATH_MAX_LEN];
    const unsigned int tools = EMBED_CALL(on_bundle, ToolchainsAddedCtx, .json = &bundled);
    // the two lists made where the file has none take two nodes and their keys
    const unsigned int added = EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = &json,
                                          .path_read = EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx,
                                                                  .name = "user_toolchains.json", .path = path)
                                                           ? path
                                                           : "",
                                          .nodes_more = 2u, .text_more = 16ULL);
    unsigned int groups = JSON_NONE;
    unsigned int added_tools = JSON_NONE;
    EMBED_CALL(added_lists, ToolchainsAddedCtx, .json = &json, .added = added, .groups = &groups,
               .tools = &added_tools);
    EMBED_CALL(groups_get, ToolchainsAddedCtx, .bundled = &bundled, .tools_value = tools, .json_read = &json,
               .added_tools = added_tools, .added_groups = groups, .each = each, .context = context);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(bundled.node, mmgr_owner_of_buf(platform_pool_series(), bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}

// whether a group is among the listed ones, kept while the call passes each one
typedef struct
{
    const char *group;
    int found;
} GroupFound;

static void group_find(const EachGroupCfg *args)
{
    GroupFound *const found = (GroupFound *)args->context;
    found->found =
        found->found || (cellul.eq(&(CatenaFinitaCfg){.src = found->group, .other = args->group, .cap = POOL_BYTES}));
}

// a text trimmed of ASCII's spaces at each end into `out`, sized for `capacity`
void toolchains_trim(const ToolchainsTextCtx *args)
{
    const char *from = (args->text != EMBED_NULL) ? args->text : "";
    const char *to = from + cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES});
    from += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = from, .at = 0ULL,
                       .size = (unsigned long long)(to - from), .set = TEXT_WHITE);
    to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = TEXT_WHITE);
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
    mmgr_line_finish(&line);
}

// An id made from a name: its characters and digits in lower case, each run of anything else a dash
EMBED_INLINE void toolchains_id_get(const ToolchainsAddedCtx *args)
{
    unsigned long long length = 0ULL;
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    for (unsigned long long at = 0ULL; (at < whole) && ((length + 1ULL) < NAME_MAX_LEN);)
    {
        const unsigned long long stop =
            EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->name, .at = at,
                       .size = whole, .classes = TEXT_CHARACTERS | TEXT_DIGITS, .set = "");
        const unsigned long long fits = NAME_MAX_LEN - 1ULL - length;
        const unsigned long long take = ((stop - at) < fits) ? (stop - at) : fits;
        memor.cpy(&(MemoriaCfg){.dst = args->id + length, .src = args->name + at, .bytes = (embed_word)take});
        EMBED_CALL(text_size_from.lower, TextSizeFromCfg, .text_out = args->id + length, .size = take);
        length += take;
        if ((stop < whole) && (length != 0ULL) && (args->id[length - 1u] != '-') && ((length + 1ULL) < NAME_MAX_LEN))
        {
            args->id[length] = '-';
            length += 1ULL;
        }
        at = stop + 1ULL;
    }
    length =
        EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->id, .at = length, .set = "-");
    args->id[length] = '\0';
}

// The keys of a tool in the order that its struct writes them. The call writes each where the tool gives it and it is
// not empty
static const char *const s_tool_keys[20] = {"id",      "name",    "group",   "for",    "programs", "version", "env",
                                            "notIn",   "formats", "runs",    "server", "debugger", "builds",  "format",
                                            "checker", "only",    "install", "setup",  "contains", "needed"};

// whether the call writes a member's value: one that is no empty list, empty object, null or false
EMBED_INLINE int json_tree_write(const ToolchainsAddedCtx *args)
{
    if (args->value == JSON_NONE)
    {
        return 0;
    }
    const CfgJsonType type = args->json_read->node[args->value].type;
    if ((type == CFG_JSON_ARRAY) || (type == CFG_JSON_OBJECT))
    {
        return args->json_read->node[args->value].count != 0u;
    }
    return (type != CFG_JSON_NULL) && (type != CFG_JSON_FALSE);
}

// the text member `key` of the tool `tool` in `json_read`, trimmed, into `id`, sized for `capacity`: empty where the
// tool has none
EMBED_INLINE void member_trimmed(const ToolchainsAddedCtx *args)
{
    EMBED_CALL(toolchains_text_internal.trim, ToolchainsTextCtx,
               .text =
                   EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json_read,
                              .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                 .json_read = args->json_read, .object = args->tool, .name = args->key),
                              .length_pointer = EMBED_NULL),
               .out = args->id, .capacity = args->capacity);
}

// each program the tool `tool` in `json_read` names, trimmed and not empty, put on the list `programs` in `json`
EMBED_INLINE void programs_read(const ToolchainsAddedCtx *args)
{
    const Json *const supplied = args->json_read;
    const unsigned int list_entries = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = supplied,
                                                 .object = args->tool, .name = "programs");
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = supplied,
                                        .node = list_entries, .type = CFG_JSON_ARRAY)
                                 ? supplied->node[list_entries].first
                                 : JSON_NONE;
         item != JSON_NONE; item = supplied->node[item].next)
    {
        char program[NAME_MAX_LEN];
        EMBED_CALL(toolchains_text_internal.trim, ToolchainsTextCtx,
                   .text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = supplied,
                                      .node = item, .length_pointer = EMBED_NULL),
                   .out = program, .capacity = EMBED_SIZEOF(program));
        if (program[0] != '\0')
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->json, .array = args->programs,
                       .value =
                           EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                      .json = args->json, .text = program,
                                      .length = cellul.len(&(CatenaFinitaCfg){.src = program, .cap = POOL_BYTES})));
        }
    }
}

// the value of the tool's member `key`, put in `json`. That is the `id`, `name`, `group` or `for`, made here as a text,
// or the list of `programs`. Else it is the member of the tool `tool` in `json_read`, where the file holds it. Its
// node, or JSON_NONE
EMBED_INLINE unsigned int tool_value(const ToolchainsAddedCtx *args)
{
    const char *const named = args->key;
    const char *text = EMBED_NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "id", .cap = POOL_BYTES}))
    {
        text = args->id;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "name", .cap = POOL_BYTES}))
    {
        text = args->name;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "group", .cap = POOL_BYTES}))
    {
        text = args->group;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "for", .cap = POOL_BYTES}))
    {
        text = args->uses;
    }
    if (text != EMBED_NULL)
    {
        return EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = args->json,
                          .text = text, .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = "programs", .cap = POOL_BYTES}))
    {
        return args->programs;
    }
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                           .json_read = args->json_read, .object = args->tool, .name = named);
    return EMBED_CALL(json_tree_write, ToolchainsAddedCtx, .json_read = args->json_read, .value = member)
               ? EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = args->json, .from = args->json_read,
                            .node = member)
               : JSON_NONE;
}

// the tool `made` in `json`, written as its struct is: each key of s_tool_keys in turn, with its value where it has
// one. The first five go as an empty text where they have none
EMBED_INLINE void tool_written(const ToolchainsAddedCtx *args)
{
    // Explicit cast narrows the count of the keys, which is 20
    for (unsigned int key = 0u; key < (unsigned int)(EMBED_SIZEOF(s_tool_keys) / EMBED_SIZEOF(s_tool_keys[0]));
         key += 1u)
    {
        const unsigned int value =
            EMBED_CALL(tool_value, ToolchainsAddedCtx, .key = s_tool_keys[key], .json = args->json, .id = args->id,
                       .name = args->name, .group = args->group, .uses = args->uses, .programs = args->programs,
                       .json_read = args->json_read, .tool = args->tool);
        if ((value != JSON_NONE) || (key < 5u))
        {
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->json, .object = args->made,
                       .name = s_tool_keys[key],
                       .value = (value != JSON_NONE)
                                    ? value
                                    : EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                                 .json = args->json, .text = "", .length = 0u));
        }
    }
}

int toolchains_add(const ToolchainsErrMsgCfg *args)
{
    char path[PATH_MAX_LEN];
    if (!EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "user_toolchains.json", .path = path))
    {
        mmgr_line_put(args->err_msg, command_line_message("toolchains-added.cannot-find-settings"));
        return 0;
    }
    char name[NAME_MAX_LEN];
    char group[NAME_MAX_LEN];
    char uses[PATH_MAX_LEN];
    EMBED_CALL(member_trimmed, ToolchainsAddedCtx, .json_read = args->supplied, .tool = args->tool, .key = "name",
               .id = name, .capacity = EMBED_SIZEOF(name));
    EMBED_CALL(member_trimmed, ToolchainsAddedCtx, .json_read = args->supplied, .tool = args->tool, .key = "group",
               .id = group, .capacity = EMBED_SIZEOF(group));
    EMBED_CALL(member_trimmed, ToolchainsAddedCtx, .json_read = args->supplied, .tool = args->tool, .key = "for",
               .id = uses, .capacity = EMBED_SIZEOF(uses));
    EMBED_CALL(member_trimmed, ToolchainsAddedCtx, .json_read = args->supplied, .tool = args->tool, .key = "id",
               .id = args->id_out, .capacity = NAME_MAX_LEN);
    if (args->id_out[0] == '\0')
    {
        EMBED_CALL(toolchains_id_get, ToolchainsAddedCtx, .name = name, .id = args->id_out);
    }
    if ((name[0] == '\0') || (args->id_out[0] == '\0'))
    {
        mmgr_line_put(args->err_msg, command_line_message("toolchains-added.toolchain-needs-name"));
        return 0;
    }
    if (group[0] == '\0')
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-added.needs-group",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    Json bundled;
    Json json;
    const unsigned int tools = EMBED_CALL(on_bundle, ToolchainsAddedCtx, .json = &bundled);
    // the made tool takes what the given one contains: a node and its key for each of its members, and its programs.
    // Also the two lists and the group, made where the file has none
    unsigned int nodes_more = 0u;
    unsigned long long text_more = 0ULL;
    EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = args->supplied, .node = args->tool,
               .nodes_pointer = &nodes_more, .text_u64s = &text_more);
    const unsigned int added =
        EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = &json, .path_read = path,
                   .nodes_more = nodes_more + 32u, .text_more = text_more + (4ULL * PATH_MAX_LEN) + 512ULL);
    unsigned int groups = JSON_NONE;
    unsigned int added_tools = JSON_NONE;
    EMBED_CALL(added_lists, ToolchainsAddedCtx, .json = &json, .added = added, .groups = &groups,
               .tools = &added_tools);
    const unsigned int made =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_OBJECT);
    const unsigned int programs =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_ARRAY);
    EMBED_CALL(programs_read, ToolchainsAddedCtx, .json = &json, .json_read = args->supplied, .tool = args->tool,
               .programs = programs);
    const char *refused = EMBED_NULL;
    if (json.node[programs].count == 0u)
    {
        refused = "toolchains-added.needs-program";
    }
    else if (EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &bundled, .list = tools, .key = "id",
                        .text = args->id_out) ||
             EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &json, .list = added_tools, .key = "id",
                        .text = args->id_out))
    {
        refused = "";
    }
    if (refused != EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        g_platform_guard->buf_release(bundled.node, mmgr_owner_of_buf(platform_pool_series(), bundled.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&bundled),
                   .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
        if (refused[0] == '\0')
        {
            command_line_message_put(&(MessageCfg){.id = "toolchains.toolchain-exists",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"id"},
                                                   .values = (const char *const[]){args->id_out},
                                                   .count = 1u});
            return 0;
        }
        command_line_message_put(&(MessageCfg){.id = refused,
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    // the tool written as its struct is, the given members past the five made here copied across
    EMBED_CALL(tool_written, ToolchainsAddedCtx, .json = &json, .made = made, .id = args->id_out, .name = name,
               .group = group, .uses = uses, .programs = programs, .json_read = args->supplied, .tool = args->tool);
    GroupFound found = {group, 0};
    EMBED_CALL(groups_get, ToolchainsAddedCtx, .bundled = &bundled, .tools_value = tools, .json_read = &json,
               .added_tools = added_tools, .added_groups = groups, .each = group_find, .context = &found);
    if (!found.found)
    {
        EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = &json, .array = groups,
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = &json, .text = group,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = POOL_BYTES})));
    }
    EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = &json, .array = added_tools, .value = made);
    const int saved = EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &json,
                                 .node = added, .path_read = path, .sorted = 0, .err_msg = args->err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(bundled.node, mmgr_owner_of_buf(platform_pool_series(), bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return saved;
}

EMBED_INLINE int added_read(const ToolchainsAddedCtx *args)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->read->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &args->read->bundled,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if (!EMBED_CALL(toolchains_internal.file, ToolchainsToolchainsCtx, .name = "user_toolchains.json",
                    .path = args->read->path))
    {
        mmgr_line_put(args->err_msg, command_line_message("toolchains-added.cannot-find-settings"));
        return 0;
    }
    // the two lists made where the file has none, and a group put, take three nodes and their texts
    args->read->tools = EMBED_CALL(on_bundle, ToolchainsAddedCtx, .json = &args->read->bundled);
    args->read->added = EMBED_CALL(toolchains_json_internal.file_read, ToolchainsJsonCtx, .json = &args->read->json,
                                   .path_read = args->read->path, .nodes_more = 3u, .text_more = NAME_MAX_LEN + 16ULL);
    EMBED_CALL(added_lists, ToolchainsAddedCtx, .json = &args->read->json, .added = args->read->added,
               .groups = &args->read->groups, .tools = &args->read->added_tools);
    return 1;
}

// each item of a list that is `text`, or whose `key` is `text`, taken out. How many the call took
EMBED_INLINE unsigned int alloc_out(const ToolchainsAddedCtx *args)
{
    Json *json = args->json;
    unsigned int reserved = 0u;
    unsigned int before = JSON_NONE;
    for (unsigned int item = json->node[args->list].first; item != JSON_NONE;)
    {
        const unsigned int next = json->node[item].next;
        const char *const item_text = EMBED_CALL(
            json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
            .node = (args->key != EMBED_NULL) ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = item, .name = args->key)
                                              : item,
            .length_pointer = EMBED_NULL);
        if ((item_text != EMBED_NULL) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = item_text, .other = args->text, .cap = POOL_BYTES})))
        {
            if (before == JSON_NONE)
            {
                json->node[args->list].first = next;
            }
            else
            {
                json->node[before].next = next;
            }
            json->node[args->list].last = (json->node[args->list].last == item) ? before : json->node[args->list].last;
            json->node[args->list].count -= 1u;
            reserved += 1u;
        }
        else
        {
            before = item;
        }
        item = next;
    }
    return reserved;
}

// What one call of toolchains_add_group works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Added read;
} ToolchainsAddGroupCell;

// toolchains_add_group, working in `cell`
static int toolchains_add_group_with(const ToolchainsErrMsgNameCfg *args, ToolchainsAddGroupCell *cell)
{
    char group[NAME_MAX_LEN];
    EMBED_CALL(toolchains_text_internal.trim, ToolchainsTextCtx, .text = args->name, .out = group,
               .capacity = EMBED_SIZEOF(group));
    if (group[0] == '\0')
    {
        mmgr_line_put(args->err_msg, command_line_message("toolchains-added.group-needs-name"));
        return 0;
    }
    int done = EMBED_CALL(added_read, ToolchainsAddedCtx, .read = &cell->read, .err_msg = args->err_msg);
    GroupFound found = {group, 0};
    if (done)
    {
        EMBED_CALL(groups_get, ToolchainsAddedCtx, .bundled = &cell->read.bundled, .tools_value = cell->read.tools,
                   .json_read = &cell->read.json, .added_tools = cell->read.added_tools,
                   .added_groups = cell->read.groups, .each = group_find, .context = &found);
    }
    if (done && found.found)
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-added.group-already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"group"},
                                               .values = (const char *const[]){group},
                                               .count = 1u});
        done = 0;
    }
    if (done)
    {
        EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = &cell->read.json, .array = cell->read.groups,
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = &cell->read.json, .text = group,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = group, .cap = POOL_BYTES})));
        done =
            EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &cell->read.json,
                       .node = cell->read.added, .path_read = cell->read.path, .sorted = 0, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(cell->read.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(cell->read.bundled.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return done;
}

int toolchains_add_group(const ToolchainsErrMsgNameCfg *args)
{
    ToolchainsAddGroupCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_toolchains_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = toolchains_add_group_with(args, cell);
    g_platform_guard->buf_release(cell, g_toolchains_owner);
    return done;
}

// What one call of toolchains_remove works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Added read;
} ToolchainsRemoveCell;

// toolchains_remove, working in `cell`
static int toolchains_remove_with(const ToolchainsIdErrMsgCfg *args, ToolchainsRemoveCell *cell)
{
    int done = EMBED_CALL(added_read, ToolchainsAddedCtx, .read = &cell->read, .err_msg = args->err_msg);
    if (done && (EMBED_CALL(alloc_out, ToolchainsAddedCtx, .json = &cell->read.json, .list = cell->read.added_tools,
                            .key = "id", .text = args->id) == 0u))
    {
        const int own = EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &cell->read.bundled,
                                   .list = cell->read.tools, .key = "id", .text = args->id);
        command_line_message_put(
            &(MessageCfg){.id = own ? "toolchains.toolchain-built-in" : "toolchains.toolchain-not-found",
                          .out = args->err_msg,
                          .names = (const char *const[]){"id"},
                          .values = (const char *const[]){args->id},
                          .count = 1u});
        done = 0;
    }
    if (done)
    {
        done =
            EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &cell->read.json,
                       .node = cell->read.added, .path_read = cell->read.path, .sorted = 0, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(cell->read.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(cell->read.bundled.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return done && toolchains_id_err_msg.forget(args);
}

int toolchains_remove(const ToolchainsIdErrMsgCfg *args)
{
    ToolchainsRemoveCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_toolchains_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = toolchains_remove_with(args, cell);
    g_platform_guard->buf_release(cell, g_toolchains_owner);
    return done;
}

// What one call of toolchains_remove_group works in, a cell of the temporary tier that the call takes and gives
// back
typedef struct
{
    Added read;
} ToolchainsRemoveGroupCell;

// toolchains_remove_group, working in `cell`
static int toolchains_remove_group_with(const ToolchainsErrMsgNameCfg *args, ToolchainsRemoveGroupCell *cell)
{
    int done = EMBED_CALL(added_read, ToolchainsAddedCtx, .read = &cell->read, .err_msg = args->err_msg);
    if (done && (EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &cell->read.bundled,
                            .list = cell->read.tools, .key = "group", .text = args->name) ||
                 EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &cell->read.json,
                            .list = cell->read.added_tools, .key = "group", .text = args->name)))
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-added.contains-toolchains-remove-them",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        done = 0;
    }
    if (done && (EMBED_CALL(alloc_out, ToolchainsAddedCtx, .json = &cell->read.json, .list = cell->read.groups,
                            .key = EMBED_NULL, .text = args->name) == 0u))
    {
        command_line_message_put(&(MessageCfg){.id = "toolchains-added.no-group",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        done = 0;
    }
    if (done)
    {
        done =
            EMBED_CALL(toolchains_path_internal.file_save, ToolchainsToolchainsPathCtx, .json_read = &cell->read.json,
                       .node = cell->read.added, .path_read = cell->read.path, .sorted = 0, .err_msg = args->err_msg);
    }
    g_platform_guard->buf_release(cell->read.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(cell->read.bundled.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return done;
}

int toolchains_remove_group(const ToolchainsErrMsgNameCfg *args)
{
    ToolchainsRemoveGroupCell *const cell =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_toolchains_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = toolchains_remove_group_with(args, cell);
    g_platform_guard->buf_release(cell, g_toolchains_owner);
    return done;
}

// What one call of toolchains_on_add works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    Added read;
} ToolchainsOnAddCell;

// toolchains_on_add, working in `cell`
static int toolchains_on_add_with(const ToolchainsIdFolderCfg *args, ToolchainsOnAddCell *cell)
{
    char err_buf[PATH_MAX_LEN];
    VerbaLinea err_msg = {err_buf, EMBED_SIZEOF(err_buf), 0ULL};
    const int added = EMBED_CALL(added_read, ToolchainsAddedCtx, .read = &cell->read, .err_msg = &err_msg) &&
                      EMBED_CALL(list_contains, ToolchainsAddedCtx, .json_read = &cell->read.json,
                                 .list = cell->read.added_tools, .key = "id", .text = args->id);
    g_platform_guard->buf_release(cell->read.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(cell->read.bundled.node,
                                  mmgr_owner_of_buf(platform_pool_series(), cell->read.bundled.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&cell->read.bundled),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return added;
}

int toolchains_on_add(const ToolchainsIdFolderCfg *args)
{
    ToolchainsOnAddCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_toolchains_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = toolchains_on_add_with(args, cell);
    g_platform_guard->buf_release(cell, g_toolchains_owner);
    return done;
}
