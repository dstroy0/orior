// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_act.c: a quick fix or a refactor carried out. The edits of orior's own go back to the caller for a write. For
// a server's action, the server first fills in its edits where it left them out, and they go back for a write. Then its
// command runs, and the server asks for that command's edits on its own. A plugin server carries out its own action,
// and passes to its plugin a command that it does not run itself. This file does not run a fix that runs a line in the
// terminal.
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../editor/view_edits.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/servers/servers_internal.h"

typedef struct
{
    const CliJson *json;
    unsigned int edit;
    const char *name;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *tree;
    const char *path;
    unsigned int edits;
    CliLsp *server;
    const char *plugin;
    unsigned int command;
    unsigned int action;
    const char *raw;
    unsigned long long size;
    unsigned int wrapped;
} ServersActCtx;

// One file's edits of a workspace edit's JSON: the tree, the node of the file, and what the caller asked
typedef struct
{
    const CliJson *json;
    unsigned int file;
    const CliServersEditsCfg *cfg;
} ActEditsCtx;

// the view open on the tree's file at `path`: its place, or the views' count where none is
EMBED_INLINE unsigned int act_view_of(const ServersActCtx *args)
{
    const unsigned int count = cli_view_count();
    char open[CLI_PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cli_view_path_at(&(CliViewAtCfg){.at = at, .path_out = open}) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = open, .cap = CLI_PATH_MAX_LEN, .other = args->path, .other_cap = CLI_PATH_MAX_LEN}))
        {
            return at;
        }
    }
    return count;
}

// a whole number of the member `name` of the node `edit`, 0 where it has none
EMBED_INLINE unsigned long long act_member_number(const ServersActCtx *args)
{
    return EMBED_CALL(cli_servers_json_node_otherwise_internal.integer, CliServersJsonNodeOtherwiseCtx,
                      .json = args->json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->edit, .name = args->name),
                      .otherwise = 0ULL);
}

// The file's edits written into its view as one step, from the last to the first. A file that no view holds opens as
// one first, and saves and closes after. The edits go in a cell of the temporary tier for this call alone. How many it
// wrote, or -1 with why given
EMBED_INLINE int act_file_written(const ActEditsCtx *args)
{
    const CliJson *const json = args->json;
    const CliServersEditsCfg *const cfg = args->cfg;
    unsigned long long length = 0ULL;
    const char *const named =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->file, .name = "path"),
                   .length_pointer = &length);
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea path_line = {path, sizeof(path), 0ULL};
    if (named != NULL)
    {
        mmgr_line_put_n(&path_line, named, length);
    }
    if ((named == NULL) || (mmgr_line_finish(&path_line) == 0ULL))
    {
        mmgr_line_put(cfg->err_msg, cli_message("servers-act.edit-names-no-file"));
        return -1;
    }
    const unsigned int edits = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->file, .name = "edits");
    const unsigned int count = (edits != CLI_JSON_NONE) ? json->node[edits].count : 0u;
    if (count == 0u)
    {
        return 0;
    }
    CliEdit *const edit =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(CliEdit), g_cli_servers_owner);
    if (edit == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "servers-act.not-enough-memory-edits",
                                         .out = cfg->err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
        return -1;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = edits, .index = at);
        const unsigned int from = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                             .object = one, .name = "from");
        const unsigned int to = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = one, .name = "to");
        unsigned long long text_length = 0ULL;
        const char *const text =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = one, .name = "text"),
                       .length_pointer = &text_length);
        edit[at] = (CliEdit){{EMBED_CALL(act_member_number, ServersActCtx, .json = json, .edit = from, .name = "line"),
                              EMBED_CALL(act_member_number, ServersActCtx, .json = json, .edit = from, .name = "col")},
                             {EMBED_CALL(act_member_number, ServersActCtx, .json = json, .edit = to, .name = "line"),
                              EMBED_CALL(act_member_number, ServersActCtx, .json = json, .edit = to, .name = "col")},
                             (text != NULL) ? text : "",
                             (text != NULL) ? text_length : 0ULL};
    }
    unsigned int at = EMBED_CALL(act_view_of, ServersActCtx, .path = path);
    const int opened_here = at == cli_view_count();
    int written = -1;
    if (opened_here)
    {
        const int opened = cli_view_file_open(cfg->root, path, cfg->rows, cfg->columns, NULL, cfg->err_msg);
        // a view's place is far inside what an unsigned int counts
        at = (opened >= 0) ? (unsigned int)opened : at;
    }
    char key[CLI_NAME_MAX_LEN];
    if ((at < cli_view_count()) && cli_view_key(&(CliViewAtCfg){.at = at, .key_out = key}) &&
        EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = key, .edit = edit, .count = count,
                   .err_msg = cfg->err_msg))
    {
        // the edits are far fewer than an int counts
        written = (int)count;
    }
    // the call writes a file that no tab had open and closes its view again, as the rename writes the files it changes
    if (opened_here && (at < cli_view_count()))
    {
        char full[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = cfg->root, .relative = path, .joined = full);
        if ((written >= 0) &&
            !EMBED_CALL(cli_view_save_table.save, CliViewSaveCfg, .key = key, .full = full, .err_msg = cfg->err_msg))
        {
            written = -1;
        }
        cli_view_file_close(&(CliViewAtCfg){.at = at});
    }
    g_platform_guard->buf_release(edit, g_cli_servers_owner);
    return written;
}

int cli_servers_edits_write(const CliServersEditsCfg *args)
{
    CliJson json;
    const unsigned int top = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                        .json = &json, .text = args->text, .size = args->size, .err_msg = args->err_msg,
                                        .owner = g_cli_servers_owner, .nodes_more = 0u, .text_more = 0ULL);
    int written = (top != CLI_JSON_NONE) ? 0 : -1;
    unsigned int files = 0u;
    for (unsigned int at = 0u; (written >= 0) && (top != CLI_JSON_NONE) && (at < json.node[top].count); at += 1u)
    {
        const unsigned int file = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = &json, .array = top, .index = at);
        const int file_written = EMBED_CALL(act_file_written, ActEditsCtx, .json = &json, .file = file, .cfg = args);
        written = (file_written < 0) ? -1 : written + file_written;
        files += 1u;
    }
    if (args->files_out != NULL)
    {
        *args->files_out = files;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    return written;
}

// The edits that servers asked the window to write, until its step takes them: one JSON array of each file's edits, on
// the movable tier. The array is empty until its first add. A reading thread adds to it and the window's thread takes
// it, each as a job of the edits' ring
static CliJobRing s_edits_jobs = CLI_JOB_RING_INIT(s_edits_jobs);
static PlatformText s_edits_waiting;
static int s_edits_begun;

// One add or take of the edits that the window did not take yet: `size` bytes of `json` to add, a JSON array. For a
// take, the copy of those edits that the take gets, in a cell of the persistent tier, with its size into `size`
typedef struct
{
    const char *json;
    unsigned long long size;
    char *copy;
} ActWaiting;

// the array's items added after the items that the text holds, with one array around them all
static void act_edits_add_job(void *context)
{
    // Explicit cast reads the context as the add
    const ActWaiting *const add = (const ActWaiting *)context;
    if (!s_edits_begun)
    {
        platform_text_begun(&s_edits_waiting, CLI_SERVERS_ANSWER, platform_place_g_cli_servers_owner,
                            PLATFORM_TIER_MOVABLE);
        s_edits_begun = 1;
    }
    const unsigned long long waiting = platform_text_size(&s_edits_waiting);
    if (waiting == 0ULL)
    {
        mmgr_line_put_n(&s_edits_waiting.line, add->json, add->size);
        return;
    }
    // the text's last `]` gives way to a comma and the new array's items
    platform_text_cut(&s_edits_waiting, waiting - 1ULL);
    mmgr_line_ch(&s_edits_waiting.line, ',');
    mmgr_line_put_n(&s_edits_waiting.line, add->json + 1, add->size - 1ULL);
}

// The edits copied into a cell of the persistent tier for the take, and their text ended. The cell of the
// copy outlives the job, which another thread can run. The take gives it back
static void act_edits_take_job(void *context)
{
    // Explicit cast reads the context as the take
    ActWaiting *const take = (ActWaiting *)context;
    if (!s_edits_begun)
    {
        return;
    }
    const unsigned long long size = platform_text_size(&s_edits_waiting);
    const char *const bytes = (size > 0ULL) ? platform_text_bytes(&s_edits_waiting) : NULL;
    take->copy = (bytes != NULL) ? g_platform_guard->persistent_buf_alloc(size + 1ULL, g_cli_servers_owner) : NULL;
    if (take->copy != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = take->copy, .src = bytes, .bytes = size + 1ULL});
        take->size = size;
    }
    platform_text_ended(&s_edits_waiting);
    s_edits_begun = 0;
}

void cli_servers_edits_wait(const CliEachEventJsonSizeCfg *args)
{
    // an array with no file, `[]`, adds nothing
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->event, .other = "lsp-edits", .cap = CLI_NAME_MAX_LEN}) &&
        (args->size > 2ULL))
    {
        ActWaiting add = {args->json, args->size, NULL};
        cli_job_ring_run(&s_edits_jobs, act_edits_add_job, &add);
    }
}

int cli_servers_edits_take(const CliServersEditsCfg *args)
{
    ActWaiting take = {NULL, 0ULL, NULL};
    cli_job_ring_run(&s_edits_jobs, act_edits_take_job, &take);
    if (take.copy == NULL)
    {
        return 0;
    }
    const int written = cli_servers_edits_write(&(CliServersEditsCfg){.root = args->root,
                                                                      .text = take.copy,
                                                                      .size = take.size,
                                                                      .rows = args->rows,
                                                                      .columns = args->columns,
                                                                      .files_out = args->files_out,
                                                                      .err_msg = args->err_msg});
    g_platform_guard->buf_release(take.copy, g_cli_servers_owner);
    return written;
}
