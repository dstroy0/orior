// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// breakpoints.c: the tree's breakpoints in a table at a fixed bound, each put in, set and taken out by its file and
// line. The table writes their JSON for a debug session, and reads it back from orior's folder at the start
#include "breakpoints.h"

#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "../text/json_tree.h"
#include "debug_internal.h"

// the key of the tree's breakpoints in orior's folder, the tree's path after it
#define BREAKPOINTS_KEY "breakpoints:"

// The table: the tree's breakpoints, how many it holds, and the tree they are for. The process owns it, and a take out
// moves the last into the place it leaves
static CliBreakpoint s_breakpoints[CLI_BREAKPOINTS_MAX];
static unsigned int s_count;
static char s_root[CLI_PATH_MAX_LEN];

typedef struct
{
    const char *path;
    unsigned int line;
    const char *text;
    unsigned long long capacity;
    char *out;
    VerbaLinea *line_out;
    VerbaLinea *err_msg;
    const CliJson *json;
    unsigned int node;
    CliBreakpoint *staged;
    unsigned int *count;
} BreakpointsCtx;

// the place of the breakpoint at `path`'s `line`, or s_count where none is there
EMBED_INLINE unsigned int breakpoints_at(const BreakpointsCtx *args)
{
    for (unsigned int at = 0u; at < s_count; at += 1u)
    {
        if ((s_breakpoints[at].line == args->line) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_breakpoints[at].path, .other = args->path, .cap = CLI_PATH_MAX_LEN}))
        {
            return at;
        }
    }
    return s_count;
}

// `text` copied into `out`, sized for `capacity`, ended. 1, or 0 with why where it passes the bound
EMBED_INLINE int breakpoints_copied(const BreakpointsCtx *args)
{
    const char *const text = (args->text != NULL) ? args->text : "";
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = args->capacity});
    if (length >= args->capacity)
    {
        cli_message_put(
            &(CliMessageCfg){.id = "breakpoints.breakpoint-s-text-longer",
                             .out = args->err_msg,
                             .number_names = (const char *const[]){"ull"},
                             .numbers = (const unsigned long long[]){(unsigned long long)(args->capacity - 1ULL)},
                             .number_count = 1u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = text, .bytes = length});
    args->out[length] = '\0';
    return 1;
}

// the breakpoints' JSON written into `out`, each file's breakpoints under its path
EMBED_INLINE void breakpoints_written(const BreakpointsCtx *args)
{
    VerbaLinea *const out = args->line_out;
    mmgr_line_ch(out, '{');
    int first_file = 1;
    for (unsigned int file = 0u; file < s_count; file += 1u)
    {
        // a file's breakpoints go once, at its first one's place
        int seen = 0;
        for (unsigned int before = 0u; !seen && (before < file); before += 1u)
        {
            seen = cellul.eq(&(CatenaFinitaCfg){
                .src = s_breakpoints[before].path, .other = s_breakpoints[file].path, .cap = CLI_PATH_MAX_LEN});
        }
        if (seen)
        {
            continue;
        }
        mmgr_line_put(out, first_file ? "" : ",");
        first_file = 0;
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = out,
                   .text = s_breakpoints[file].path,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_breakpoints[file].path, .cap = CLI_PATH_MAX_LEN}));
        mmgr_line_put(out, ":[");
        int first_line = 1;
        for (unsigned int at = file; at < s_count; at += 1u)
        {
            const CliBreakpoint *const one = &s_breakpoints[at];
            if (!cellul.eq(&(CatenaFinitaCfg){.src = one->path, .other = s_breakpoints[file].path,
                                               .cap = CLI_PATH_MAX_LEN}))
            {
                continue;
            }
            mmgr_line_put(out, first_line ? "{\"line\":" : ",{\"line\":");
            first_line = 0;
            mmgr_line_decimal(out, one->line, 1u);
            static const char *const s_names[3] = {",\"condition\":", ",\"hits\":", ",\"log\":"};
            const char *const texts[3] = {one->condition, one->hits, one->log};
            const unsigned long long caps[3] = {CLI_BREAKPOINT_CONDITION, CLI_BREAKPOINT_HITS, CLI_BREAKPOINT_LOG};
            for (unsigned int field = 0u; field < 3u; field += 1u)
            {
                mmgr_line_put(out, s_names[field]);
                EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = out,
                           .text = texts[field],
                           .length = cellul.len(&(CatenaFinitaCfg){.src = texts[field], .cap = caps[field]}));
            }
            mmgr_line_ch(out, '}');
        }
        mmgr_line_ch(out, ']');
    }
    mmgr_line_ch(out, '}');
}

// The bytes the breakpoints' JSON takes at most. A quote can double each text, and each breakpoint and file has its
// own marks
EMBED_INLINE unsigned long long breakpoints_bytes(const BreakpointsCtx *args)
{
    (void)args;
    const unsigned long long one =
        (2ULL * (CLI_PATH_MAX_LEN + CLI_BREAKPOINT_CONDITION + CLI_BREAKPOINT_HITS + CLI_BREAKPOINT_LOG)) + 96ULL;
    return ((unsigned long long)s_count * one) + 16ULL;
}

// The table saved in orior's folder under the tree's key. A save that fails gives why into `err_msg`. The JSON is in a
// cell of the temporary tier for this call alone
EMBED_INLINE void breakpoints_saved(const BreakpointsCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN + sizeof(BREAKPOINTS_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, BREAKPOINTS_KEY);
    mmgr_line_put(&keyed, s_root);
    const unsigned long long bytes = EMBED_CALL(breakpoints_bytes, BreakpointsCtx, .line = 0u);
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_debug_owner);
    if ((s_root[0] == '\0') || (mmgr_line_finish(&keyed) == 0ULL) || (text == NULL) ||
        !EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        g_platform_guard->persistent_buf_release(text, g_cli_debug_owner);
        return;
    }
    VerbaLinea json = {text, bytes, 0ULL};
    EMBED_CALL(breakpoints_written, BreakpointsCtx, .line_out = &json);
    (void)mmgr_line_finish(&json);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!cli_state_value_save(&(CliStateValueCfg){.folder = folder, .key = key, .value = text, .err_msg = &err_msg}) &&
        (args->err_msg != NULL) && (mmgr_line_finish(&err_msg) != 0ULL))
    {
        mmgr_line_put(args->err_msg, why);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_debug_owner);
}

// The breakpoints of the tree `json`'s object at `node`, read into `staged`, sized for CLI_BREAKPOINTS_MAX, with their
// count into `count`. 1, or 0 with why where one passes a bound or there are more than the table holds
EMBED_INLINE int breakpoints_staged(const BreakpointsCtx *args)
{
    const CliJson *const json = args->json;
    *args->count = 0u;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->node,
                    .type = CFG_JSON_OBJECT))
    {
        mmgr_line_put(args->err_msg, cli_message("breakpoints.breakpoints-not-json-object"));
        return 0;
    }
    static const char *const s_names[3] = {"condition", "hits", "log"};
    static const unsigned long long s_caps[3] = {CLI_BREAKPOINT_CONDITION, CLI_BREAKPOINT_HITS, CLI_BREAKPOINT_LOG};
    for (unsigned int file = json->node[args->node].first; file != CLI_JSON_NONE; file = json->node[file].next)
    {
        const char *const path = json->text + json->node[file].key;
        for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = file, .index = at) != CLI_JSON_NONE;
             at += 1u)
        {
            if (*args->count >= CLI_BREAKPOINTS_MAX)
            {
                mmgr_line_put(args->err_msg, cli_message("breakpoints.more-breakpoints-than-table"));
                return 0;
            }
            const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                .json_read = json, .array = file, .index = at);
            CliBreakpoint *const staged = &args->staged[*args->count];
            unsigned long long line = 0ULL;
            (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                             .json = json,
                             .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = json, .object = one, .name = "line"),
                             .value_u64s = &line);
            // a line of a file is far inside what an unsigned int counts
            staged->line = (unsigned int)(line & 0xffffffffULL);
            int whole = EMBED_CALL(breakpoints_copied, BreakpointsCtx, .text = path, .capacity = CLI_PATH_MAX_LEN,
                                   .out = staged->path, .err_msg = args->err_msg);
            char *const outs[3] = {staged->condition, staged->hits, staged->log};
            for (unsigned int field = 0u; whole && (field < 3u); field += 1u)
            {
                whole = EMBED_CALL(breakpoints_copied, BreakpointsCtx,
                                   .text = EMBED_CALL(cli_debug_json_node_fallback_internal.text,
                                                      CliDebugJsonNodeFallbackCtx, .json = json,
                                                      .node = EMBED_CALL(cli_json_tree_object.json_member,
                                                                         CliJsonTreeObjectCfg, .json_read = json,
                                                                         .object = one, .name = s_names[field]),
                                                      .fallback = ""),
                                   .capacity = s_caps[field], .out = outs[field], .err_msg = args->err_msg);
            }
            if (!whole)
            {
                return 0;
            }
            *args->count += 1u;
        }
    }
    return 1;
}

int cli_breakpoints_read(const CliBreakpointsCfg *args)
{
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = args->text, .size = args->size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = args->err_msg, .owner = g_cli_debug_owner);
    // the breakpoints staged in a cell of the temporary tier, and the table taken from them where they read whole
    CliBreakpoint *const staged =
        (root != CLI_JSON_NONE)
            ? g_platform_guard->temporary_buf_alloc(sizeof(CliBreakpoint) * CLI_BREAKPOINTS_MAX, g_cli_debug_owner)
            : NULL;
    unsigned int count = 0u;
    const int read = (staged != NULL) && EMBED_CALL(breakpoints_staged, BreakpointsCtx, .json = &json, .node = root,
                                                    .staged = staged, .count = &count, .err_msg = args->err_msg);
    if (read)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_breakpoints, .src = staged, .bytes = sizeof(CliBreakpoint) * count});
        s_count = count;
        EMBED_CALL(breakpoints_saved, BreakpointsCtx, .err_msg = args->err_msg);
    }
    g_platform_guard->persistent_buf_release(staged, g_cli_debug_owner);
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    return read;
}

void cli_breakpoints_begin(const CliBreakpointsCfg *args)
{
    s_count = 0u;
    VerbaLinea root = {s_root, sizeof(s_root), 0ULL};
    mmgr_line_put(&root, (args->root != NULL) ? args->root : "");
    if (mmgr_line_finish(&root) == 0ULL)
    {
        s_root[0] = '\0';
        return;
    }
    char key[CLI_PATH_MAX_LEN + sizeof(BREAKPOINTS_KEY)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, BREAKPOINTS_KEY);
    mmgr_line_put(&keyed, s_root);
    if ((args->entries == NULL) || (mmgr_line_finish(&keyed) == 0ULL))
    {
        return;
    }
    // the saved text copied out of the entries for this call alone: a cell of the temporary tier
    const unsigned long long size = cli_state_entry_size(&(CliStateEntryCfg){.entries = args->entries, .key = key});
    char *const text =
        (size != 0ULL) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_debug_owner) : NULL;
    const char *const saved =
        (text != NULL) ? cli_state_entry_value(&(CliStateEntryCfg){
                             .entries = args->entries, .key = key, .out = text, .capacity = size + 1ULL})
                       : NULL;
    if (saved != NULL)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)cli_breakpoints_read(&(CliBreakpointsCfg){
            .text = saved, .size = cellul.len(&(CatenaFinitaCfg){.src = saved, .cap = size + 1ULL}),
            .err_msg = &err_msg});
    }
    g_platform_guard->persistent_buf_release(text, g_cli_debug_owner);
}

int cli_breakpoints_toggle(const CliBreakpointsCfg *args)
{
    const unsigned int at = EMBED_CALL(breakpoints_at, BreakpointsCtx, .path = args->path, .line = args->line);
    if (at < s_count)
    {
        (void)cli_breakpoints_remove(args);
        return 0;
    }
    return cli_breakpoints_set(&(CliBreakpointsCfg){
               .path = args->path, .line = args->line, .err_msg = args->err_msg})
               ? 1
               : -1;
}

int cli_breakpoints_set(const CliBreakpointsCfg *args)
{
    unsigned int at = EMBED_CALL(breakpoints_at, BreakpointsCtx, .path = args->path, .line = args->line);
    if ((at == s_count) && (s_count == CLI_BREAKPOINTS_MAX))
    {
        mmgr_line_put(args->err_msg, cli_message("breakpoints.project-maximum-number-breakpoints"));
        return 0;
    }
    // the breakpoint staged first, and the table takes it only where every text fits
    CliBreakpoint staged;
    staged.line = args->line;
    const int whole =
        EMBED_CALL(breakpoints_copied, BreakpointsCtx, .text = args->path, .capacity = CLI_PATH_MAX_LEN,
                   .out = staged.path, .err_msg = args->err_msg) &&
        EMBED_CALL(breakpoints_copied, BreakpointsCtx, .text = args->condition, .capacity = CLI_BREAKPOINT_CONDITION,
                   .out = staged.condition, .err_msg = args->err_msg) &&
        EMBED_CALL(breakpoints_copied, BreakpointsCtx, .text = args->hits, .capacity = CLI_BREAKPOINT_HITS,
                   .out = staged.hits, .err_msg = args->err_msg) &&
        EMBED_CALL(breakpoints_copied, BreakpointsCtx, .text = args->log, .capacity = CLI_BREAKPOINT_LOG,
                   .out = staged.log, .err_msg = args->err_msg);
    if (!whole)
    {
        return 0;
    }
    if (at == s_count)
    {
        s_count += 1u;
    }
    s_breakpoints[at] = staged;
    EMBED_CALL(breakpoints_saved, BreakpointsCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_breakpoints_remove(const CliBreakpointsCfg *args)
{
    const unsigned int at = EMBED_CALL(breakpoints_at, BreakpointsCtx, .path = args->path, .line = args->line);
    if (at == s_count)
    {
        return 0;
    }
    s_count -= 1u;
    s_breakpoints[at] = s_breakpoints[s_count];
    EMBED_CALL(breakpoints_saved, BreakpointsCtx, .err_msg = args->err_msg);
    return 1;
}

int cli_breakpoints_has(const CliBreakpointsCfg *args)
{
    return EMBED_CALL(breakpoints_at, BreakpointsCtx, .path = args->path, .line = args->line) < s_count;
}

void cli_breakpoints_json(const CliBreakpointsCfg *args)
{
    EMBED_CALL(breakpoints_written, BreakpointsCtx, .line_out = args->out);
}

unsigned int cli_breakpoints_count(void)
{
    return s_count;
}
