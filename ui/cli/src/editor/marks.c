// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// marks.c: the tree's marked files in a list at a fixed bound, each marked, let go and moved up by its path. The list
// saves its paths as a JSON array in orior's folder, and reads them back at the start
#include "marks.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"

// the key of the tree's marks in orior's folder, the tree's path after it
#define MARKS_KEY "marks:"

// The list: the marked paths in order, how many there are, and the tree they are for. The process owns it
static char s_marks[CLI_MARKS_MAX][PATH_MAX_LEN];
static unsigned int s_count;
static char s_root[PATH_MAX_LEN];

typedef struct
{
    VerbaLinea *err_msg;
    const char *text;
    unsigned long long size;
} MarksCtx;

// The list saved in orior's folder under the tree's key. The JSON is in a cell of the temporary tier for this call
// alone. A quote can double a path, and each path has its own marks
EMBED_INLINE void marks_saved(const MarksCtx *args)
{
    char folder[PATH_MAX_LEN];
    char key[PATH_MAX_LEN + EMBED_SIZEOF(MARKS_KEY)];
    VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&keyed, MARKS_KEY);
    mmgr_line_put(&keyed, s_root);
    const unsigned long long bytes = ((unsigned long long)s_count * ((2ULL * PATH_MAX_LEN) + 4ULL)) + 8ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_editor_owner);
    if ((s_root[0] == '\0') || (mmgr_line_finish(&keyed) == 0ULL) || (text == EMBED_NULL) ||
        !EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        g_platform_guard->buf_release(text, g_editor_owner);
        return;
    }
    VerbaLinea json = {text, bytes, 0ULL};
    mmgr_line_ch(&json, '[');
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        mmgr_line_put(&json, (at != 0u) ? "," : "");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &json, .text = s_marks[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_marks[at], .cap = PATH_MAX_LEN}));
    }
    mmgr_line_ch(&json, ']');
    (void)mmgr_line_finish(&json);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!state_value_save(&(StateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &err_msg}) &&
        (args->err_msg != EMBED_NULL) && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        mmgr_line_put(args->err_msg, why);
    }
    g_platform_guard->buf_release(text, g_editor_owner);
}

// the saved JSON array of `size` bytes of `text` read into the list, each path that fits, CLI_MARKS_MAX at most
EMBED_INLINE void marks_read(const MarksCtx *args)
{
    const char *const text = args->text;
    const unsigned long long size = args->size;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = text,
                   .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_editor_owner);
    for (unsigned int at = 0u; (root != JSON_NONE) && (s_count < CLI_MARKS_MAX) &&
                               (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                           .array = root, .index = at) != JSON_NONE);
         at += 1u)
    {
        const char *const path =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                          .array = root, .index = at),
                       .length_pointer = EMBED_NULL);
        VerbaLinea retained = {s_marks[s_count], PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&retained, (path != EMBED_NULL) ? path : "");
        s_count += ((path != EMBED_NULL) && (mmgr_line_finish(&retained) != 0ULL)) ? 1u : 0u;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
}

void cli_marks_begin(const CliMarksCfg *args)
{
    s_count = 0u;
    VerbaLinea root = {s_root, EMBED_SIZEOF(s_root), 0ULL};
    mmgr_line_put(&root, (args->root != EMBED_NULL) ? args->root : "");
    char key[PATH_MAX_LEN + EMBED_SIZEOF(MARKS_KEY)];
    VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
    mmgr_line_put(&keyed, MARKS_KEY);
    mmgr_line_put(&keyed, s_root);
    if ((mmgr_line_finish(&root) == 0ULL) || (args->entries == EMBED_NULL) || (mmgr_line_finish(&keyed) == 0ULL))
    {
        return;
    }
    // the saved text copied out of the entries for this call alone: a cell of the temporary tier
    const unsigned long long size = state_entry_size(&(StateEntryCfg){.entries = args->entries, .key = key});
    char *const text = (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_editor_owner) : EMBED_NULL;
    const char *const saved = (text != EMBED_NULL)
                                  ? state_entry_value(&(StateEntryCfg){
                                        .entries = args->entries, .key = key, .out = text, .capacity = size + 1ULL})
                                  : EMBED_NULL;
    if (saved != EMBED_NULL)
    {
        EMBED_CALL(marks_read, MarksCtx, .text = saved,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = size + 1ULL}));
    }
    g_platform_guard->buf_release(text, g_editor_owner);
}

unsigned int cli_marks_place(const CliMarksCfg *args)
{
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_marks[at], .other = args->path, .cap = PATH_MAX_LEN}))
        {
            return at;
        }
    }
    return CLI_MARKS_MAX;
}

int cli_marks_toggle(const CliMarksCfg *args)
{
    if (cli_marks_place(args) != CLI_MARKS_MAX)
    {
        (void)cli_marks_let_go(args);
        return 0;
    }
    if (s_count == CLI_MARKS_MAX)
    {
        mmgr_line_put(args->err_msg, command_line_message("marks.project-maximum-number-marked"));
        return -1;
    }
    VerbaLinea retained = {s_marks[s_count], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&retained, args->path);
    if (mmgr_line_finish(&retained) == 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("marks.path-longer-than-mark"));
        return -1;
    }
    s_count += 1u;
    EMBED_CALL(marks_saved, MarksCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_marks_let_go(const CliMarksCfg *args)
{
    const unsigned int at = cli_marks_place(args);
    if (at == CLI_MARKS_MAX)
    {
        return 0;
    }
    // the marks after it move up a place, the order kept
    for (unsigned int next = at + 1u; next < s_count; next += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_marks[next - 1u], .src = s_marks[next], .bytes = PATH_MAX_LEN});
    }
    s_count -= 1u;
    EMBED_CALL(marks_saved, MarksCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_marks_up(const CliMarksCfg *args)
{
    const unsigned int at = cli_marks_place(args);
    if ((at == CLI_MARKS_MAX) || (at == 0u))
    {
        return 0;
    }
    char held[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = held, .src = s_marks[at - 1u], .bytes = PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = s_marks[at - 1u], .src = s_marks[at], .bytes = PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = s_marks[at], .src = held, .bytes = PATH_MAX_LEN});
    EMBED_CALL(marks_saved, MarksCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_marks_at(const CliMarksCfg *args)
{
    if (args->at >= s_count)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->path_out, .src = s_marks[args->at], .bytes = PATH_MAX_LEN});
    return 1;
}

unsigned int cli_marks_count(void)
{
    return s_count;
}
