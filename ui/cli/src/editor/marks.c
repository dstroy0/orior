// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// marks.c: the tree's marked files in a list at a fixed bound, each marked, let go and moved up by its path. The list
// saves its paths as a JSON array in orior's folder, and reads them back at the start
#include "marks.h"

#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"

// the key of the tree's marks in orior's folder, the tree's path after it
#define MARKS_KEY "marks:"

// The list: the marked paths in order, how many there are, and the tree they are for. The process owns it
static char s_marks[CLI_MARKS_MAX][CLI_PATH_MAX_LEN];
static unsigned int s_count;
static char s_root[CLI_PATH_MAX_LEN];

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
    char folder[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN + sizeof(MARKS_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, MARKS_KEY);
    mmgr_line_put(&keyed, s_root);
    const unsigned long long bytes = ((unsigned long long)s_count * ((2ULL * CLI_PATH_MAX_LEN) + 4ULL)) + 8ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_editor_owner);
    if ((s_root[0] == '\0') || (mmgr_line_finish(&keyed) == 0ULL) || (text == NULL) ||
        !EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        g_platform_guard->buf_release(text, g_cli_editor_owner);
        return;
    }
    VerbaLinea json = {text, bytes, 0ULL};
    mmgr_line_ch(&json, '[');
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        mmgr_line_put(&json, (at != 0u) ? "," : "");
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &json, .text = s_marks[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_marks[at], .cap = CLI_PATH_MAX_LEN}));
    }
    mmgr_line_ch(&json, ']');
    (void)mmgr_line_finish(&json);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!cli_state_value_save(&(CliStateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &err_msg}) &&
        (args->err_msg != NULL) && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        mmgr_line_put(args->err_msg, why);
    }
    g_platform_guard->buf_release(text, g_cli_editor_owner);
}

// the saved JSON array of `size` bytes of `text` read into the list, each path that fits, CLI_MARKS_MAX at most
EMBED_INLINE void marks_read(const MarksCtx *args)
{
    const char *const text = args->text;
    const unsigned long long size = args->size;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = text, .size = size, .nodes_more = 0u, .text_more = 0ULL,
                                         .err_msg = &err_msg, .owner = g_cli_editor_owner);
    for (unsigned int at = 0u; (root != CLI_JSON_NONE) && (s_count < CLI_MARKS_MAX) &&
                               (EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = &json, .array = root, .index = at) != CLI_JSON_NONE);
         at += 1u)
    {
        const char *const path =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = &json, .array = root, .index = at),
                       .length_pointer = NULL);
        VerbaLinea retained = {s_marks[s_count], CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&retained, (path != NULL) ? path : "");
        s_count += ((path != NULL) && (mmgr_line_finish(&retained) != 0ULL)) ? 1u : 0u;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
}

void cli_marks_begin(const CliMarksCfg *args)
{
    s_count = 0u;
    VerbaLinea root = {s_root, sizeof(s_root), 0ULL};
    mmgr_line_put(&root, (args->root != NULL) ? args->root : "");
    char key[CLI_PATH_MAX_LEN + sizeof(MARKS_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, MARKS_KEY);
    mmgr_line_put(&keyed, s_root);
    if ((mmgr_line_finish(&root) == 0ULL) || (args->entries == NULL) || (mmgr_line_finish(&keyed) == 0ULL))
    {
        return;
    }
    // the saved text copied out of the entries for this call alone: a cell of the temporary tier
    const unsigned long long size = cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = key});
    char *const text = (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_editor_owner) : NULL;
    const char *const saved = (text != NULL)
                                  ? cli_state_entry_value(&(CliStateEntryCfg){
                                        .entries = args->entries, .key = key, .out = text, .capacity = size + 1ULL})
                                  : NULL;
    if (saved != NULL)
    {
        EMBED_CALL(marks_read, MarksCtx, .text = saved,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = size + 1ULL}));
    }
    g_platform_guard->buf_release(text, g_cli_editor_owner);
}

unsigned int cli_marks_place(const CliMarksCfg *args)
{
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_marks[at], .other = args->path, .cap = CLI_PATH_MAX_LEN}))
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
        mmgr_line_put(args->err_msg, cli_message("marks.project-maximum-number-marked"));
        return -1;
    }
    VerbaLinea retained = {s_marks[s_count], CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&retained, args->path);
    if (mmgr_line_finish(&retained) == 0ULL)
    {
        mmgr_line_put(args->err_msg, cli_message("marks.path-longer-than-mark"));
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
        memor.cpy(&(MemoriaCfg){.dst = s_marks[next - 1u], .src = s_marks[next], .bytes = CLI_PATH_MAX_LEN});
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
    char held[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = held, .src = s_marks[at - 1u], .bytes = CLI_PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = s_marks[at - 1u], .src = s_marks[at], .bytes = CLI_PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = s_marks[at], .src = held, .bytes = CLI_PATH_MAX_LEN});
    EMBED_CALL(marks_saved, MarksCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_marks_at(const CliMarksCfg *args)
{
    if (args->at >= s_count)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->path_out, .src = s_marks[args->at], .bytes = CLI_PATH_MAX_LEN});
    return 1;
}

unsigned int cli_marks_count(void)
{
    return s_count;
}
