// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_check_one.c: one file of the tree's check. The check passes the file to its server as the disk stores it, and
// queries the server for its diagnostics. Where the server refuses a query, the check waits on it for them, and for any
// that it gives after them. Then the check lets the file go where it still opens it. It does not pass on the empty
// diagnostics that the server gives as the file closes.
//
// A server that gets the tree's slices gets the file a window at a time. The check cuts each window's slice as one walk
// of the file reaches it (servers_slice.c). It gathers the diagnostics on the window's own lines. It passes on the
// file's diagnostics, every window's, once it lets the file go.
//
// The check keeps by their URIs the files that a server has open for the check and not for the editor. The check and
// the editor write to a server about a file only while one of them has the file open. The check keeps what it receives
// apart, each file by its key. It keeps the file whose first diagnostics wake its checker, the file whose diagnostics
// it gathers, and the files that it let go. The check never takes its lock while a write to a server goes on, because
// the thread that reads a server takes it.
#include "../command_line/pool.h"
#include "servers_internal.h"

// A file that the check gives its server in slices. It holds its checker, path, URI and key, its server and language,
// and where the reports of the check go. Also whether the check gave a window of it, and whether it could not give one.
// Last, its diagnostics on every window's own lines, a line, and whether the check wrote one
typedef struct
{
    unsigned int checker;
    const char *path;
    const char *uri;
    const char *key;
    const CliServersWaiting *one;
    const CliServersSink *sink;
    int supplied;
    int stopped;
    PlatformText all;
    int written;
} CliServersCheckSliced;
// the max files open for the check, and let go by it, at once. Also the max servers that refuse a query for a file's
// diagnostics. Last, the bytes that hold a sliced file's diagnostics. The server's reader writes the gathered line
// while the checker copies it. Thus its cell does not move. The window's own line grows to its data
#define CLI_SERVERS_CHECK_OPEN_MAX (1u << 16u)
#define CLI_SERVERS_REFUSED 64u
#define CLI_SERVERS_GATHERED_CAPACITY (4ULL << 20u)

// A checker's wait: whether it waits, the key of the file it waits on, how often a wake came, and its wake. Also
// whether it gathers that file's diagnostics a window of its slices at a time. Last, the diagnostics that its server
// last gave, moved to the file's own lines, a line
typedef struct
{
    int waiting;
    char key[CLI_PATH_MAX_LEN];
    unsigned int signals;
    CliWake wake;
    int gathering;
    VerbaLinea gathered;
} CliServersWait;

static CliKeyed s_check_open = {"open checks", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};

static CliKeyed s_letting = {"checks let go", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};
static CliServersWait s_wait[CLI_SERVERS_CHECKING];

static unsigned long long s_refused[CLI_SERVERS_REFUSED];
static unsigned int s_refusing;

int cli_servers_check_open(const CliServersUriCtx *args)
{
    return EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_check_open, .key = args->uri) !=
           CLI_KEYED_NONE;
}

void cli_servers_check_open_set(const CliServersUriCtx *args)
{
    if (args->open)
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_check_open,
                         .key = args->uri, .adjacent_value = "", .text = "", .size_value = 0ULL);
        return;
    }
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_check_open, .key = args->uri);
}

void cli_servers_check_open_clear(void)
{
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &s_check_open);
}

void cli_servers_reread_open(const CliServersServerCommandCtx *args)
{
    unsigned long long size = 0ULL;
    char *const open = EMBED_CALL(cli_lsp_size.open_uris_alloc, CliLspSizeCfg, .lsp = args->server, .size = &size,
                                  .owner = g_cli_servers_owner);
    for (unsigned long long at = 0ULL; (open != NULL) && (at < size);
         at += cellul.len(&(CatenaFinitaCfg){.src = open + at, .cap = CLI_POOL_BYTES}) + 1u)
    {
        const char *const uri = open + at;
        char path[CLI_PATH_MAX_LEN];
        if (!EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri) &&
            EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .path_out = path))
        {
            char quiet[256];
            VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
            (void)EMBED_CALL(cli_lsp_err_msg_text.read_again, CliLspErrMsgTextCfg, .lsp = args->server, .path = path,
                             .err_msg = &ignored);
        }
    }
    g_platform_guard->persistent_buf_release(open, g_cli_servers_owner);
}

void cli_servers_let_go_clear(const CliServersKeyCheckerCtx *args)
{
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
}

void cli_servers_wake(const CliServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].waiting &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES})))
        {
            s_wait[at].signals += 1u;
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wait[at].wake);
        }
    }
}

int cli_servers_gather(const CliServersSizeKeyCtx *args)
{
    int gathered = 0;
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].gathering &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES})))
        {
            s_wait[at].gathered.at = 0u;
            // the diagnostics of one slice are below 2^32 bytes
            mmgr_line_put_n(&s_wait[at].gathered, args->all, (embed_word)args->size);
            s_wait[at].signals += 1u;
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wait[at].wake);
            gathered = 1;
        }
    }
    return gathered;
}

void cli_servers_gathering_end(const CliServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_CHECKING; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = CLI_POOL_BYTES}))
        {
            s_wait[at].gathering = 0;
        }
    }
}

int cli_servers_letting_go(const CliServersKeyCheckerCtx *args)
{
    const int letting = EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_letting,
                                   .key = args->key) != CLI_KEYED_NONE;
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
    return letting;
}

void cli_servers_wait_on(const CliServersKeyCheckerCtx *args)
{
    s_wait[args->checker].waiting = 1;
    s_wait[args->checker].signals = 0u;
    memor.cpy(&(MemoriaCfg){.dst = s_wait[args->checker].key,
                            .src = args->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = CLI_POOL_BYTES}) + 1u});
}

int cli_servers_was_wake(const CliServersKeyCheckerCtx *args)
{
    const int woken = s_wait[args->checker].signals > 0u;
    s_wait[args->checker].signals = 0u;
    s_wait[args->checker].waiting = 0;
    return woken;
}

void cli_servers_let_go_get(const CliServersKeyCheckerCtx *args)
{
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key,
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
}

typedef struct
{
    unsigned int checker;
    unsigned long long milliseconds;
    unsigned long long pid;
    int record;
    const char *path;
    const char *uri;
    const char *key;
    const CliServersWaiting *one;
    const char *text;
    unsigned long long size;
    const CliServersSink *sink;
    CliServersCheckSliced *sliced;
    const char *gathered;
    unsigned int first;
    unsigned int last;
} ServersCheckOneCtx;
// whether the checker `checker` was woken within `milliseconds`, its wakes counted off; under the received lock
EMBED_INLINE int check_one_woken_within(const ServersCheckOneCtx *args)
{
    unsigned long long milliseconds = args->milliseconds;
    const unsigned long long until = cli_clock_milliseconds() + milliseconds;
    while (s_wait[args->checker].signals == 0u)
    {
        const unsigned long long now = cli_clock_milliseconds();
        if (now >= until)
        {
            return 0;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_wait[args->checker].wake,
                         .milliseconds_u64 = until - now);
    }
    s_wait[args->checker].signals = 0u;
    return 1;
}

// the checker waited on its server to give a file's diagnostics, and for any it gives after them
EMBED_INLINE void check_one_wait(const ServersCheckOneCtx *args)
{
    if (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                   .milliseconds = CLI_SERVERS_PATIENCE))
    {
        while (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                          .milliseconds = CLI_SERVERS_QUIET))
        {
            // a wake inside the quiet starts the quiet again
        }
    }
}

// whether the server of process `pid` refused a query for a file's diagnostics. With `record`, the call adds it to the
// servers that refuse
EMBED_INLINE int check_one_reject(const ServersCheckOneCtx *args)
{
    int refused = 0;
    unsigned int at = 0u;
    while (!refused && (at < s_refusing))
    {
        refused = (s_refused[at] == args->pid);
        at += 1u;
    }
    if (args->record && !refused && (s_refusing < CLI_SERVERS_REFUSED))
    {
        s_refused[s_refusing] = args->pid;
        s_refusing += 1u;
    }
    return refused;
}

// the file passed to its server as the disk stores it, `size` bytes of `text`. 1, or 0 where the editor has it open or
// the call could not give it
EMBED_INLINE int check_one_free(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    const int open = EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = args->one->server, .path = path);
    if (open && !EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri))
    {
        return 0;
    }
    s_wait[args->checker].waiting = 1;
    memor.cpy(&(MemoriaCfg){.dst = s_wait[args->checker].key,
                            .src = key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}) + 1u});
    s_wait[args->checker].signals = 0u;
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = key);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        open ? EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .text = text, .length = args->size, .err_msg = &err_msg)
             : EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .language_id = args->one->id, .text = text, .length = args->size, .err_msg = &err_msg);
    if (!sent)
    {
        EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
        s_wait[args->checker].waiting = 0;
    }
    return sent;
}

// the server queried for the diagnostics of the file at `path`. The call keeps and passes on those that it gives whole.
// For a file that the server gets in slices, the call moves them to the file's own lines and gathers them with the
// window's. Where the server refuses a query, the call waits on it to give them
static void check_one_request(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const CliServersSink *sink = args->sink;
    const unsigned long long pid = EMBED_CALL(cli_lsp_size_type.pid, CliLspSizeTypeCfg, .lsp_read = args->one->server);
    if (EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 0))
    {
        check_one_wait(args);
        return;
    }
    char params_text[CLI_SERVERS_PARAMS];
    VerbaLinea params = {params_text, sizeof(params_text), 0ULL};
    mmgr_line_put(&params, "{\"textDocument\":{\"uri\":");
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &params, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&params, "}}");
    CliLspAnswer reply;
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(cli_servers_err_msg_internal.request, CliServersErrMsgCtx, .server = args->one->server,
                    .method = "textDocument/diagnostic", .params = &params, .wait = CLI_SERVERS_PATIENCE,
                    .answer = &reply, .err_msg = &err_msg))
    {
        unsigned long long at = 0ULL;
        if (!EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = why, .length_value = err_msg.at,
                        .required = "had no answer", .size = 13ULL, .at_pointer = &at))
        {
            (void)EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 1);
            check_one_wait(args);
        }
        return;
    }
    const char *const answer = reply.text;
    const unsigned long long size = reply.size;
    unsigned long long type_at = 0ULL;
    unsigned long long type_length = 0ULL;
    unsigned long long items_at = 0ULL;
    unsigned long long items_length = 0ULL;
    char type[16];
    if (!EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = answer, .size_value = size, .name = "type",
                    .start = &type_at, .length_pointer = &type_length) ||
        !EMBED_CALL(cli_lsp_capacity.string, CliLspCapacityCfg, .text = answer + type_at, .length = type_length,
                    .out_capacity = type, .capacity = sizeof(type)) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "full", .cap = CLI_POOL_BYTES})))
    {
        g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
        return;
    }
    const int has_items = EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = answer, .size_value = size,
                                     .name = "items", .start = &items_at, .length_pointer = &items_length) &&
                          (answer[items_at + EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg,
                                                        .text = answer + items_at, .size = items_length)] == '[');
    const char *const items = has_items ? answer + items_at : "[]";
    const unsigned long long items_size = has_items ? items_length : 2ULL;
    if (EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path))
    {
        unsigned long long mapped_size = 0ULL;
        char *const mapped = EMBED_CALL(cli_servers_path_size_internal.slice_diagnostics, CliServersPathSizeCtx,
                                        .path = path, .params_text = "{}", .params_size = 2ULL, .all = items,
                                        .size = items_size, .mapped_size = &mapped_size, .owner = g_cli_servers_owner);
        if (mapped != NULL)
        {
            (void)EMBED_CALL(cli_servers_size_key_internal.gather, CliServersSizeKeyCtx, .key = key, .all = mapped,
                             .size = mapped_size);
        }
        g_platform_guard->persistent_buf_release(mapped, g_cli_servers_owner);
        g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
        return;
    }
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_published,
                     .key = key, .adjacent_value = uri, .text = items, .size_value = items_size);
    g_platform_guard->persistent_buf_release(reply.message, g_cli_servers_owner);
    EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
}

// the diagnostics `gathered`, `size` bytes, those on the lines `first` to `last` put after those the file has
EMBED_INLINE void check_one_window_save(const ServersCheckOneCtx *args)
{
    unsigned long long size = args->size;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
    const unsigned int array = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                          .json = &json, .text = args->gathered, .size = size, .nodes_more = 0u,
                                          .text_more = 0ULL, .err_msg = &ignored, .owner = g_cli_servers_owner);
    for (unsigned int one = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                       .node = array, .type = CFG_JSON_ARRAY)
                                ? json.node[array].first
                                : CLI_JSON_NONE;
         one != CLI_JSON_NONE; one = json.node[one].next)
    {
        const unsigned int range = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = one, .name = "range");
        const CliTextPosition start =
            EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = &json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                          .object = range, .name = "start"));
        if ((start.line < args->first) || (start.line > args->last))
        {
            continue;
        }
        mmgr_line_put(&args->sliced->all.line, args->sliced->written ? "," : "");
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &json, .node = one,
                   .out = &args->sliced->all.line, .indent = 0u, .sorted = 0);
        args->sliced->written = 1;
    }
    g_platform_guard->persistent_buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// a window of the file that its server gets as its slice `cut`. The call queries the server or waits on it for its
// diagnostics, and saves those on the window's own lines. 1 to cut the next, 0 where the editor took the file or the
// call could not give it
static int check_one_window(const CliServersWindowCfg *args)
{
    const CliServersCut *cut = args->cut;
    unsigned int first = args->first;
    unsigned int last = args->last;
    CliServersCheckSliced *const sliced = (CliServersCheckSliced *)args->context;
    const unsigned int checker = sliced->checker;
    const int open =
        EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = sliced->one->server, .path = sliced->path);
    if (open && !EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = sliced->uri))
    {
        sliced->stopped = 1;
        return 0;
    }
    s_wait[checker].waiting = 1;
    memor.cpy(&(MemoriaCfg){.dst = s_wait[checker].key,
                            .src = sliced->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = sliced->key, .cap = CLI_POOL_BYTES}) + 1u});
    s_wait[checker].signals = 0u;
    s_wait[checker].gathering = 1;
    s_wait[checker].gathered.at = 0u;
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = sliced->key);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = sliced->uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        EMBED_CALL(cli_servers_err_msg_server_internal.cut_send, CliServersErrMsgServerCtx,
                   .server = sliced->one->server, .id = open ? NULL : sliced->one->id, .cut = cut, .err_msg = &err_msg);
    if (!sent && !open)
    {
        EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = sliced->uri, .open = 0);
    }
    if (!sent)
    {
        sliced->stopped = 1;
        return 0;
    }
    sliced->supplied = 1;
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = checker, .path = sliced->path, .uri = sliced->uri,
               .key = sliced->key, .one = sliced->one, .sink = sliced->sink);
    // the window's diagnostics taken from the wait, as the thread that reads the server may write them again
    const unsigned long long size = mmgr_line_ok(&s_wait[checker].gathered) ? s_wait[checker].gathered.at : 0ULL;
    char *const gathered = (size > 0ULL) ? g_platform_guard->temporary_buf_alloc(size, g_cli_servers_owner) : NULL;
    if (gathered != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = gathered, .src = s_wait[checker].gathered.out, .bytes = (embed_word)size});
    }
    if (gathered != NULL)
    {
        EMBED_CALL(check_one_window_save, ServersCheckOneCtx, .sliced = sliced, .gathered = gathered, .size = size,
                   .first = first, .last = last);
    }
    g_platform_guard->persistent_buf_release(gathered, g_cli_servers_owner);
    return 1;
}

// one file checked by the checker `checker` a window of its slices at a time, its `size` bytes of `text` as the disk
// stores them. Then the call lets it go where the check still opens it. It keeps and passes on its diagnostics, every
// window's
EMBED_INLINE void check_one_slice(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    unsigned long long size = args->size;
    const CliServersSink *sink = args->sink;
    CliServersCheckSliced sliced = {args->checker, path, uri, key, args->one, sink, 0, 0, {NULL}, 0};
    s_wait[args->checker].gathering = 0;
    char *const gathered_cell =
        g_platform_guard->temporary_buf_alloc(CLI_SERVERS_GATHERED_CAPACITY, g_cli_servers_owner);
    s_wait[args->checker].gathered = mmgr_line_over(gathered_cell, CLI_SERVERS_GATHERED_CAPACITY);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    platform_text_begun(&sliced.all, CLI_SERVERS_GATHERED_CAPACITY, platform_place_g_cli_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int made = (gathered_cell != NULL) && (sliced.all.cell != NULL);
    mmgr_line_ch(&sliced.all.line, '[');
    // the server stays held while the call slices the file, from its first window until the call lets the file go
    EMBED_CALL(cli_servers_internal.request_begin, CliServersCtx, .server_read = args->one->server);
    const int cut =
        made && EMBED_CALL(cli_servers_path_size_root_err_msg_internal.slices_cut, CliServersPathSizeRootErrMsgCtx,
                           .root = sink->tree, .path = path, .text = text, .size = size, .window = check_one_window,
                           .context = &sliced, .err_msg = &err_msg);
    // the call lets the file go before its gather ends. Thus the call drops the empty diagnostics that its server gives
    // as the file closes
    const int ours = EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri);
    const int editors =
        !ours && EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = args->one->server, .path = path);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
    s_wait[args->checker].waiting = 0;
    if (ours)
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = key,
                         .adjacent_value = "", .text = "", .size_value = 0ULL);
    }
    if (ours)
    {
        (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
        EMBED_CALL(cli_servers_path_lsp_internal.slice_close, CliServersPathLspCtx, .path = path);
    }
    s_wait[args->checker].gathering = 0;
    EMBED_CALL(cli_servers_internal.request_end, CliServersCtx, .server_read = args->one->server);
    mmgr_line_ch(&sliced.all.line, ']');
    if (cut && !sliced.stopped && !editors && mmgr_line_ok(&sliced.all.line))
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_published,
                         .key = key, .adjacent_value = uri, .text = sliced.all.cell,
                         .size_value = platform_text_size(&sliced.all));
        EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
    }
    platform_text_ended(&sliced.all);
    g_platform_guard->persistent_buf_release(s_wait[args->checker].gathered.out, g_cli_servers_owner);
    s_wait[args->checker].gathered = mmgr_line_over(NULL, 0u);
}

// one file checked by the checker `checker`, its `size` bytes of `text` as the disk stores them. Where `text` is NULL,
// the call could not read it whole, and the check lets it go
EMBED_INLINE void check_one_run(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    char uri[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(cli_lsp_length.key_get, CliLspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .key = key);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    if ((text == NULL) || (size > CLI_SERVERS_LARGEST) ||
        !EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = text, .size = size))
    {
        if (EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri))
        {
            EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
            (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                             .err_msg = &err_msg);
        }
        return;
    }
    if (EMBED_CALL(cli_servers_internal.slicing, CliServersCtx, .server_read = args->one->server))
    {
        EMBED_CALL(check_one_slice, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                   .text = text, .size = size, .one = args->one, .sink = args->sink);
        return;
    }
    if (!EMBED_CALL(check_one_free, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                    .one = args->one, .text = text, .size = size))
    {
        return;
    }
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
               .one = args->one, .sink = args->sink);
    const int ours = EMBED_CALL(cli_servers_uri_internal.check_open, CliServersUriCtx, .uri = uri);
    EMBED_CALL(cli_servers_uri_internal.check_open_set, CliServersUriCtx, .uri = uri, .open = 0);
    s_wait[args->checker].waiting = 0;
    if (ours)
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = key,
                         .adjacent_value = "", .text = "", .size_value = 0ULL);
    }
    if (ours)
    {
        (void)EMBED_CALL(cli_lsp_err_msg_text.close, CliLspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
    }
}

void cli_servers_check_one(const CliServersPathSinkCtx *args)
{
    // the call reads the file where it lies, for as long as the check goes on
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path,
                                                   .size_pointer = &size, .owner = g_cli_servers_owner);
    EMBED_CALL(check_one_run, ServersCheckOneCtx, .checker = args->checker, .path = args->path,
               .text = (const char *)mapped, .size = size, .one = args->one_servers_waiting_pointer,
               .sink = args->sink);
    g_platform_guard->persistent_buf_release((void *)(embed_word)mapped, g_cli_servers_owner);
}
