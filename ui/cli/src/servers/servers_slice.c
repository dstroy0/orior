// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_slice.c: the files that the editor has open whose server gets the tree's slice for the lines in view. The
// slice takes the place of the file's text (symbols_slice.c). The store keeps each by its key. It keeps the view that
// the panels last passed, and its first and last lines. It also keeps the lines that open the regions that its first
// line is inside. Last, it keeps the slice's map: the file and line that each line of the slice came from.
//
// A place in the file goes to the server as the slice's line that came from it. A place that the server answers about
// the slice comes back as the file and line that its line came from. It comes back as none for a bracket that the slice
// closes.
//
// The call cuts the slice again, and gives it as the file's next version, as its text changes and as the panels pass
// its view. The check slices a file a window at a time, and gives each window the same way.
//
// Each slice goes to its server in a job of the send ring. Its map goes into the store before the server gets it,
// with the version that the server gets it as. The jobs of the slices ring are only for the store and the read of
// the slices. None runs while a write to a server goes on. The thread that reads a server runs them. In one, that
// thread moves the diagnostics published of a version to the file's lines by the map of that version, or leaves
// them out.
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/servers/servers_internal.h"

// A sliced file's head as the store keeps it. It holds its view's first and last lines, how many lines open regions,
// and how many lines its slice has. It also holds the bytes of the tree's root and of the paths after it, and the
// number of the cut it is. A cut whose text is the same as the last keeps the last's number. Then it holds its text's
// hash, and the version of the file that its server got it as.
//
// Last, it holds the versions that its server got last, each at its version modulo CLI_SERVERS_SLICE_SENT, and the
// hash of the text of each. The openers, the lines, the root and the paths follow it in that order, with the file's own
// path in the tree first, at place 0
#define CLI_SERVERS_SLICE_SENT 8u
typedef struct
{
    unsigned int first;
    unsigned int last;
    unsigned int openers;
    unsigned int lines;
    unsigned long long root_size;
    unsigned long long paths_size;
    unsigned long long cut;
    unsigned long long hash;
    unsigned long long version;
    unsigned long long sent_version[CLI_SERVERS_SLICE_SENT];
    unsigned long long sent_hash[CLI_SERVERS_SLICE_SENT];
} CliServersSliceHead;
// A slice in its cut: its text, its lines' map and the paths they came from, each a line. Also the path that the walk
// gave the last line as, and its place among the paths. Last, how many lines the cut wrote
typedef struct
{
    PlatformText text;
    PlatformText map;
    PlatformText paths;
    const char *last_input;
    unsigned int last_position;
    unsigned int lines;
} CliServersSlicing;
// the last line in view of a file whose view the panels did not pass yet. Also the lines of each window that the check
// slices a file into, a view's height. Then the max lines that a view's openers name, and the max files sliced at once.
// Last, the max bytes that a slice's text, map and paths each grow to
#define CLI_SERVERS_SLICE_LAST 63u
#define CLI_SERVERS_SLICE_HEIGHT (CLI_SERVERS_SLICE_LAST + 1u)
#define CLI_SERVERS_SLICE_OPENERS 64u
#define CLI_SERVERS_SLICES 256u
#define CLI_SERVERS_SLICE_CAPACITY (4ULL << 20u)
#define CLI_SERVERS_SLICE_MAPPED_MORE 4096ULL

// One line of a slice: the place of the path it came from among the slice's paths, CLI_JSON_NONE for none, and its
// line there
typedef struct
{
    unsigned int path;
    unsigned int line;
} CliServersSliceLine;

// the sliced files, by their keys with their paths, and the last version of each that its server published diagnostics
// of. Also how many slices the calls cut, each cut's number. Each write of them runs in a job of the slices ring
// inside a job of the send ring. Last, the two rings: the call cuts a slice, stores it and gives it to its server in
// one job of the send ring
static CliKeyed s_slices = {"slices", {NULL}, 0u, CLI_SERVERS_SLICES};
static CliKeyed s_published = {"slices published", {NULL}, 0u, CLI_SERVERS_SLICES};
static unsigned long long s_cuts;
static CliJobRing s_slices_jobs = CLI_JOB_RING_INIT(s_slices_jobs);
static CliJobRing s_send_jobs = CLI_JOB_RING_INIT(s_send_jobs);

// `run` with `context` run as one job of the slices ring
static void slices_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_slices_jobs, run, context);
}

// `run` with `context` run as one job of the send ring, which may run jobs of the slices ring and is never run by one
static void send_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_send_jobs, run, context);
}

typedef struct
{
    CliServersSlicing *slicing;
    const char *path;
    const char *root;
    const char *key;
    CliServersSliceHead *head;
    const unsigned int *opener;
    const CliServersSlicing *slicing_read;
    unsigned long long version;
    int always;
    int *fresh;
    const char *text;
    unsigned long long size;
    unsigned long long *slice_size;
    VerbaLinea *err_msg;
    CliKeyedEntry entry;
    const CliServersSliceHead *head_read;
    char *root_out;
    unsigned int at;
    unsigned int line;
    unsigned int *into;
    const CliJson *json;
    unsigned int one;
    unsigned int from;
    unsigned int to;
    VerbaLinea *out;
    unsigned long long length;
    unsigned long long otherwise;
} ServersSliceCtx;
// the place of `path` among the paths of the slice in its cut. Where it is not among them, the call puts it after them.
// CLI_JSON_NONE for none
EMBED_INLINE unsigned int slice_path_position(const ServersSliceCtx *args)
{
    if (args->path == NULL)
    {
        return CLI_JSON_NONE;
    }
    if (args->path == args->slicing->last_input)
    {
        return args->slicing->last_position;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES});
    unsigned long long at = 0ULL;
    int found = 0;
    while (!found && (at < platform_text_size(&args->slicing->paths)))
    {
        const char *const one = args->slicing->paths.cell + at;
        const unsigned long long one_size = cellul.len(&(CatenaFinitaCfg){.src = one, .cap = CLI_POOL_BYTES});
        found = (one_size == size) &&
                (memor.cmp(&(MemoriaCfg){.src = one, .other = args->path, .bytes = (embed_word)size}) == 0);
        at += found ? 0ULL : (one_size + 1ULL);
    }
    if (!found)
    {
        // a path is below CLI_PATH_MAX_LEN bytes
        mmgr_line_put_n(&args->slicing->paths.line, args->path, (embed_word)size);
        mmgr_line_ch(&args->slicing->paths.line, '\0');
    }
    args->slicing->last_input = args->path;
    // the paths of one slice are below 2^32 bytes, its lines naming few files
    args->slicing->last_position = (unsigned int)at;
    return args->slicing->last_position;
}

// one line of the slice put after those before it, with where it came from
static void slice_line_append(const CliSliceLineCfg *args)
{
    const char *path = args->path;
    CliServersSlicing *const slicing = args->context;
    // a line of a text is below 2^32 bytes
    mmgr_line_put_n(&slicing->text.line, args->text, (embed_word)args->length);
    mmgr_line_ch(&slicing->text.line, '\n');
    const CliServersSliceLine one = {EMBED_CALL(slice_path_position, ServersSliceCtx, .slicing = slicing, .path = path),
                                     args->line};
    mmgr_line_put_n(&slicing->map.line, (const char *)&one, sizeof(one));
    slicing->lines += 1u;
}

// the slicing's lines begun, none written, each grown to what it holds: 1, or 0 where the cells cannot meet them, those
// begun ended with the rest
EMBED_INLINE int slice_lines_init(const ServersSliceCtx *args)
{
    CliServersSlicing *slicing = args->slicing;
    platform_text_begun(&slicing->text, CLI_SERVERS_SLICE_CAPACITY, platform_place_g_cli_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&slicing->map, CLI_SERVERS_SLICE_CAPACITY, platform_place_g_cli_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&slicing->paths, CLI_SERVERS_SLICE_CAPACITY, platform_place_g_cli_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    slicing->last_input = NULL;
    slicing->last_position = CLI_JSON_NONE;
    slicing->lines = 0u;
    return (slicing->text.cell != NULL) && (slicing->map.cell != NULL) && (slicing->paths.cell != NULL);
}

// the slice that `slicing` holds, stored by `key` with the view of `head`, its openers `opener`, and its map. The file
// is at `path` in the tree at `root`, and the call runs in a job of the slices ring. The slice keeps the number and
// version of `head` where its text is the text of the cut of `head`, and the call gets no `always`. Else it takes the
// next number and `version`, the version that its server gets it as, with `*fresh` 1. 1, or 0 where the cells cannot
// meet it
static int slice_save_run(const ServersSliceCtx *args)
{
    const char *key = args->key;
    unsigned long long version = args->version;
    int *fresh = args->fresh;
    args->head->lines = args->slicing_read->lines;
    args->head->root_size = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = CLI_POOL_BYTES}) + 1ULL;
    args->head->paths_size = platform_text_size(&args->slicing_read->paths);
    const unsigned long long map_size = platform_text_size(&args->slicing_read->map);
    const unsigned long long hash =
        EMBED_CALL(cli_servers_read_state_internal.hash_get, CliServersReadStateCtx,
                   .text = args->slicing_read->text.cell, .size = platform_text_size(&args->slicing_read->text));
    *fresh = args->always || (args->head->cut == 0ULL) || (args->head->hash != hash);
    // a file that its server opens afresh has no diagnostics published of it yet, and no versions sent before
    if (*fresh && (version == 1ULL))
    {
        EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_published, .key = key);
        memor.set(&(MemoriaCfg){.dst = args->head->sent_version, .val = 0, .bytes = sizeof(args->head->sent_version)});
        memor.set(&(MemoriaCfg){.dst = args->head->sent_hash, .val = 0, .bytes = sizeof(args->head->sent_hash)});
    }
    if (*fresh)
    {
        // the place is less than CLI_SERVERS_SLICE_SENT. Thus it fits an unsigned int
        const unsigned int sent_at = (unsigned int)(version % CLI_SERVERS_SLICE_SENT);
        args->head->sent_version[sent_at] = version;
        args->head->sent_hash[sent_at] = hash;
    }
    s_cuts += *fresh ? 1ULL : 0ULL;
    args->head->cut = *fresh ? s_cuts : args->head->cut;
    args->head->version = *fresh ? version : args->head->version;
    args->head->hash = hash;
    const unsigned long long openers_size = (unsigned long long)args->head->openers * sizeof(unsigned int);
    const unsigned long long stored_size =
        sizeof(*args->head) + openers_size + map_size + args->head->root_size + args->head->paths_size;
    char *const stored = g_platform_guard->temporary_buf_alloc(stored_size, g_cli_servers_owner);
    if (stored != NULL)
    {
        unsigned long long at = 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = stored, .src = args->head, .bytes = sizeof(*args->head)});
        at += sizeof(*args->head);
        // the openers are at max CLI_SERVERS_SLICE_OPENERS, and the call wrote each part below into a cell of its size
        memor.cpy(&(MemoriaCfg){.dst = stored + at, .src = args->opener, .bytes = (embed_word)openers_size});
        at += openers_size;
        memor.cpy(&(MemoriaCfg){.dst = stored + at, .src = args->slicing_read->map.cell, .bytes = map_size});
        at += map_size;
        memor.cpy(&(MemoriaCfg){.dst = stored + at, .src = args->root, .bytes = (embed_word)args->head->root_size});
        at += args->head->root_size;
        memor.cpy(
            &(MemoriaCfg){.dst = stored + at, .src = args->slicing_read->paths.cell, .bytes = args->head->paths_size});
    }
    const int saved = (stored != NULL) &&
                      EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_slices, .key = key,
                                 .adjacent_value = args->path, .text = stored, .size_value = stored_size);
    g_platform_guard->buf_release(stored, g_cli_servers_owner);
    return saved;
}

// One call of slice_save as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const ServersSliceCtx *args;
    int result;
} CliSlicesJobSliceSave;

// the job of slice_save, run by the thread that holds the claim of the slices
static void slice_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobSliceSave *const call = (CliSlicesJobSliceSave *)context;
    call->result = slice_save_run(call->args);
}

static int slice_save(const ServersSliceCtx *args)
{
    CliSlicesJobSliceSave call = {args, 0};
    slices_run(slice_save_job, &call);
    return call.result;
}

// the slice of the file at `path` in the tree at `root`, cut from `size` bytes of `text` for the view of `head` and its
// openers `opener`. The call stores it by `key` with the view and its map, as slice_save stores it. Its server gets it
// as `version` where `*fresh` is 1. The call returns its text, in a cell that the caller gives back with
// g_platform_guard->buf_release, and its size into `slice_size`. Or NULL, with why
static char *slice_cut(const ServersSliceCtx *args)
{
    const char *path = args->path;
    const unsigned int *opener = args->opener;
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long *slice_size = args->slice_size;
    VerbaLinea *err_msg = args->err_msg;
    char own[CLI_PATH_MAX_LEN];
    VerbaLinea own_line = {own, sizeof(own), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = args->root, .path = path,
               .out = &own_line);
    CliServersSlicing slicing;
    const int made =
        EMBED_CALL(slice_lines_init, ServersSliceCtx, .slicing = &slicing) && (mmgr_line_finish(&own_line) != 0ULL);
    if (made)
    {
        (void)EMBED_CALL(slice_path_position, ServersSliceCtx, .slicing = &slicing, .path = own);
    }
    const int cut = made && EMBED_CALL(cli_symbols_path.slice_each, CliSymbolsPathCfg, .path = own, .text = text,
                                       .size = size, .first = args->head->first, .last = args->head->last,
                                       .opener = opener, .openers = args->head->openers,
                                       .each_slice_line = slice_line_append, .context = &slicing, .err_msg = err_msg);
    const int integer =
        cut && mmgr_line_ok(&slicing.text.line) && mmgr_line_ok(&slicing.map.line) && mmgr_line_ok(&slicing.paths.line);
    const int saved =
        integer && EMBED_CALL(slice_save, ServersSliceCtx, .root = args->root, .path = path, .key = args->key,
                              .head = args->head, .opener = opener, .slicing_read = &slicing, .version = args->version,
                              .always = args->always, .fresh = args->fresh);
    platform_text_ended(&slicing.map);
    platform_text_ended(&slicing.paths);
    if (!saved)
    {
        // a walk that could not cut it gave why already
        if (!made || cut)
        {
            mmgr_line_put(err_msg, cli_message("servers-slice.not-enough-memory-cut"));
        }
        platform_text_ended(&slicing.text);
        return NULL;
    }
    // the caller gets the text's cell, and gives it back
    *slice_size = platform_text_size(&slicing.text);
    return slicing.text.cell;
}

// the slice stored by `key`, read in a job of the slices ring or of the send ring. The call gives its entry and the
// cell its bytes are in, and reads its head into `head`. The entry contains none where no slice is in the store
EMBED_INLINE CliKeyedEntry slice_store(const ServersSliceCtx *args)
{
    const char *key = args->key;
    CliKeyedEntry entry = {0, 0u, NULL, 0ULL, 0u, 0u, 0ULL, 0ULL};
    const unsigned int place =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_slices, .key = key);
    if (place == CLI_KEYED_NONE)
    {
        return entry;
    }
    entry = (CliKeyedEntry){0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_slices.page[place / CLI_KEYED_PAGE],
                            .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(entry),
                            .dst = &entry,
                            .bytes = sizeof(entry)});
    if (entry.text_size < sizeof(*args->head))
    {
        entry.used = 0;
        return entry;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = entry.cell, .offset = (embed_word)entry.text_at, .dst = args->head, .bytes = sizeof(*args->head)});
    return entry;
}

// where the tree's root of the slice stored as `entry` with `head` starts in the cell, the paths after it
EMBED_INLINE unsigned long long slice_root_at(const ServersSliceCtx *args)
{
    return args->entry.text_at + sizeof(*args->head_read) +
           ((unsigned long long)args->head_read->openers * sizeof(unsigned int)) +
           ((unsigned long long)args->head_read->lines * sizeof(CliServersSliceLine));
}

// the tree's root of the slice stored as `entry` with `head` read into `root_out`, CLI_PATH_MAX_LEN bytes: it
EMBED_INLINE const char *slice_root(const ServersSliceCtx *args)
{
    // the stored root is below CLI_PATH_MAX_LEN bytes, its 0 among them
    const unsigned long long bytes =
        (args->head_read->root_size < CLI_PATH_MAX_LEN) ? args->head_read->root_size : (CLI_PATH_MAX_LEN - 1ULL);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->entry.cell,
                            .offset = (embed_word)EMBED_CALL(slice_root_at, ServersSliceCtx, .entry = args->entry,
                                                             .head_read = args->head_read),
                            .dst = args->root_out,
                            .bytes = (embed_word)bytes});
    args->root_out[bytes] = '\0';
    return args->root_out;
}

// the path `at` bytes into the paths of the slice stored as `entry` with `head`, after its root, read into `root_out`,
// CLI_PATH_MAX_LEN bytes: it
EMBED_INLINE const char *slice_path(const ServersSliceCtx *args)
{
    const unsigned long long place =
        EMBED_CALL(slice_root_at, ServersSliceCtx, .entry = args->entry, .head_read = args->head_read) +
        args->head_read->root_size + args->at;
    const unsigned long long measured = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = args->entry.cell, .offset = (embed_word)place});
    const unsigned long long bytes = (measured < CLI_PATH_MAX_LEN) ? measured : (CLI_PATH_MAX_LEN - 1ULL);
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry.cell, .offset = (embed_word)place, .dst = args->root_out, .bytes = (embed_word)bytes});
    args->root_out[bytes] = '\0';
    return args->root_out;
}

// the line of the slice stored as `entry` with `head` that came from the file's own line `line`: 1 with it in
// `into`, or 0 where none did
EMBED_INLINE int slice_line_in(const ServersSliceCtx *args)
{
    unsigned int *into = args->into;
    for (unsigned int at = 0u; at < args->head_read->lines; at += 1u)
    {
        CliServersSliceLine one = {CLI_JSON_NONE, 0u};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->entry.cell,
            .offset = (embed_word)(args->entry.text_at + sizeof(*args->head_read) +
                                   ((unsigned long long)args->head_read->openers * sizeof(unsigned int)) +
                                   ((unsigned long long)at * sizeof(one))),
            .dst = &one,
            .bytes = sizeof(one)});
        if ((one.path == 0u) && (one.line == args->line))
        {
            *into = at;
            return 1;
        }
    }
    return 0;
}

static int cli_servers_slice_send_run(const CliServersPathSizeRootCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    VerbaLinea *err_msg = args->err_msg;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    CliServersSliceHead head = {0u, CLI_SERVERS_SLICE_LAST, 0u, 0u, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    unsigned int opener[CLI_SERVERS_SLICE_OPENERS];
    char stored_root[CLI_PATH_MAX_LEN] = "";
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    const int known = stored.used;
    if (known)
    {
        // the stored view's openers are at max CLI_SERVERS_SLICE_OPENERS
        for (unsigned int at = 0u; at < head.openers; at += 1u)
        {
            opener[at] = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = stored.cell,
                                    .offset = (embed_word)(stored.text_at + sizeof(head) + (at * sizeof(opener[at]))),
                                    .dst = &opener[at],
                                    .bytes = sizeof(opener[at])});
        }
        (void)EMBED_CALL(slice_root, ServersSliceCtx, .entry = stored, .head_read = &head, .root_out = stored_root);
    }
    // the call slices a file first as it opens, with the tree it opens in, and gives it whole as it opens. A change
    // outside the slice leaves the server's text as it was, and the server gets nothing
    const unsigned long long version =
        (args->id != NULL)
            ? 1ULL
            : (EMBED_CALL(cli_lsp_path_out.version, CliLspPathOutCfg, .lsp = args->server, .path = path) + 1ULL);
    int fresh = 0;
    unsigned long long slice_size = 0ULL;
    char *slice;
    if ((args->root != NULL) || known)
    {
        slice = EMBED_CALL(slice_cut, ServersSliceCtx, .root = (args->root != NULL) ? args->root : stored_root,
                           .path = path, .key = key, .head = &head, .opener = opener, .text = text, .size = args->size,
                           .version = version, .always = args->id != NULL, .fresh = &fresh, .slice_size = &slice_size,
                           .err_msg = err_msg);
    }
    else
    {
        slice = NULL;
    }
    const int sent =
        (slice != NULL) &&
        (!fresh || ((args->id != NULL)
                        ? EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = args->server, .path = path,
                                     .language_id = args->id, .text = slice, .length = slice_size, .err_msg = err_msg)
                        : EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = args->server,
                                     .path = path, .text = slice, .length = slice_size, .err_msg = err_msg)));
    g_platform_guard->buf_release(slice, g_cli_servers_owner);
    if (sent && fresh)
    {
        EMBED_CALL(cli_servers_internal.request_note, CliServersCtx, .server_read = args->server);
    }
    return sent;
}

// One call of cli_servers_slice_send as a job of the send: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathSizeRootCtx *args;
    int result;
} CliSendJobServersSliceSend;

// the job of cli_servers_slice_send, run by the thread that holds the claim of the send
static void cli_servers_slice_send_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSendJobServersSliceSend *const call = (CliSendJobServersSliceSend *)context;
    call->result = cli_servers_slice_send_run(call->args);
}

int cli_servers_slice_send(const CliServersPathSizeRootCtx *args)
{
    CliSendJobServersSliceSend call = {args, 0};
    send_run(cli_servers_slice_send_job, &call);
    return call.result;
}

// A window's slice of a file that the check gives its server in slices. It holds the tree's root, the file's path, its
// path in the tree and its key. Also the window's head and openers, and its slice's lines. Last, where each window
// goes, and whether the cells refused a window
struct CliServersCut
{
    const char *root;
    const char *path;
    char own[CLI_PATH_MAX_LEN];
    char key[CLI_PATH_MAX_LEN];
    CliServersSliceHead head;
    unsigned int opener[CLI_SERVERS_SLICE_OPENERS];
    CliServersSlicing slicing;
    CliServersWindow window;
    void *context;
    int refused;
};

// one line of a window's slice put after those before it
static void slices_line_append(const CliSliceLineCfg *args)
{
    EMBED_CALL(slice_line_append, CliSliceLineCfg, .context = &((CliServersCut *)args->context)->slicing,
               .path = args->path, .line = args->line, .text = args->text, .length = args->length);
}

// a window's slice passed on with its view, and its lines begun again for the next, the file's own path the first of
// its paths
static int slices_window(const CliSliceWindowCfg *args)
{
    CliServersCut *const cut = (CliServersCut *)args->context;
    const unsigned int named = (args->openers < CLI_SERVERS_SLICE_OPENERS) ? args->openers : CLI_SERVERS_SLICE_OPENERS;
    // the openers named are at max CLI_SERVERS_SLICE_OPENERS
    memor.cpy(
        &(MemoriaCfg){.dst = cut->opener, .src = args->opener, .bytes = (embed_word)named * sizeof(unsigned int)});
    cut->head = (CliServersSliceHead){args->first, args->last, named, 0u, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    cut->refused = !mmgr_line_ok(&cut->slicing.text.line) || !mmgr_line_ok(&cut->slicing.map.line) ||
                   !mmgr_line_ok(&cut->slicing.paths.line);
    const int going = !cut->refused && EMBED_CALL(cut->window, CliServersWindowCfg, .context = cut->context, .cut = cut,
                                                  .first = args->first, .last = args->last);
    platform_text_reset(&cut->slicing.text);
    platform_text_reset(&cut->slicing.map);
    platform_text_reset(&cut->slicing.paths);
    cut->slicing.last_input = NULL;
    cut->slicing.last_position = CLI_JSON_NONE;
    cut->slicing.lines = 0u;
    (void)EMBED_CALL(slice_path_position, ServersSliceCtx, .slicing = &cut->slicing, .path = cut->own);
    return going;
}

int cli_servers_slices_cut(const CliServersPathSizeRootErrMsgCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    CliServersWindow window = args->window;
    void *context = args->context;
    // the call cuts each window's slice and passes it on as the walk reaches it. The cut keeps the walk's cells in a
    // cell of its own while it goes on
    CliServersCut *const cut = g_platform_guard->temporary_buf_alloc(sizeof(CliServersCut), g_cli_servers_owner);
    if (cut == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("servers-slice.not-enough-memory-cut-2"));
        return 0;
    }
    cut->root = root;
    cut->path = path;
    cut->window = window;
    cut->context = context;
    cut->refused = 0;
    VerbaLinea own_line = {cut->own, sizeof(cut->own), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = root, .path = path,
               .out = &own_line);
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = cut->key);
    const int made = EMBED_CALL(slice_lines_init, ServersSliceCtx, .slicing = &cut->slicing) &&
                     (mmgr_line_finish(&own_line) != 0ULL);
    if (made)
    {
        (void)EMBED_CALL(slice_path_position, ServersSliceCtx, .slicing = &cut->slicing, .path = cut->own);
    }
    const int walked = made && EMBED_CALL(cli_symbols_path_text_size_context_err_msg.slices_each,
                                          CliSymbolsPathTextSizeContextErrMsgCfg, .path = cut->own, .text = args->text,
                                          .size = args->size, .height = CLI_SERVERS_SLICE_HEIGHT,
                                          .each_slice_line = slices_line_append, .window = slices_window,
                                          .context = cut, .err_msg = args->err_msg);
    const int integer = walked && !cut->refused;
    // a walk that could not cut them gave why already
    if (!made || cut->refused)
    {
        mmgr_line_put(args->err_msg, cli_message("servers-slice.not-enough-memory-cut-2"));
    }
    platform_text_ended(&cut->slicing.text);
    platform_text_ended(&cut->slicing.map);
    platform_text_ended(&cut->slicing.paths);
    g_platform_guard->buf_release(cut, g_cli_servers_owner);
    return integer;
}

static int cli_servers_cut_send_run(const CliServersErrMsgServerCtx *args)
{
    VerbaLinea *err_msg = args->err_msg;
    CliServersSliceHead head = args->cut->head;
    const unsigned long long version =
        (args->id != NULL)
            ? 1ULL
            : (EMBED_CALL(cli_lsp_path_out.version, CliLspPathOutCfg, .lsp = args->server, .path = args->cut->path) +
               1ULL);
    int fresh = 0;
    const int saved = EMBED_CALL(slice_save, ServersSliceCtx, .root = args->cut->root, .path = args->cut->path,
                                 .key = args->cut->key, .head = &head, .opener = args->cut->opener,
                                 .slicing_read = &args->cut->slicing, .version = version, .always = 1, .fresh = &fresh);
    const int sent =
        saved &&
        ((args->id != NULL)
             ? EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = args->server, .path = args->cut->path,
                          .language_id = args->id, .text = args->cut->slicing.text.cell,
                          .length = platform_text_size(&args->cut->slicing.text), .err_msg = err_msg)
             : EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = args->server,
                          .path = args->cut->path, .text = args->cut->slicing.text.cell,
                          .length = platform_text_size(&args->cut->slicing.text), .err_msg = err_msg));
    if (sent)
    {
        EMBED_CALL(cli_servers_internal.request_note, CliServersCtx, .server_read = args->server);
    }
    if (!saved)
    {
        mmgr_line_put(err_msg, cli_message("servers-slice.not-enough-memory-keep"));
    }
    return sent;
}

// One call of cli_servers_cut_send as a job of the send: its arguments, and its result as the job ends
typedef struct
{
    const CliServersErrMsgServerCtx *args;
    int result;
} CliSendJobServersCutSend;

// the job of cli_servers_cut_send, run by the thread that holds the claim of the send
static void cli_servers_cut_send_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSendJobServersCutSend *const call = (CliSendJobServersCutSend *)context;
    call->result = cli_servers_cut_send_run(call->args);
}

int cli_servers_cut_send(const CliServersErrMsgServerCtx *args)
{
    CliSendJobServersCutSend call = {args, 0};
    send_run(cli_servers_cut_send_job, &call);
    return call.result;
}

static int cli_servers_slice_run(const CliServersPathLspCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    return EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_slices, .key = key) !=
           CLI_KEYED_NONE;
}

// One call of cli_servers_slice as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLspCtx *args;
    int result;
} CliSlicesJobServersSlice;

// the job of cli_servers_slice, run by the thread that holds the claim of the slices
static void cli_servers_slice_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSlice *const call = (CliSlicesJobServersSlice *)context;
    call->result = cli_servers_slice_run(call->args);
}

int cli_servers_slice(const CliServersPathLspCtx *args)
{
    CliSlicesJobServersSlice call = {args, 0};
    slices_run(cli_servers_slice_job, &call);
    return call.result;
}

static void cli_servers_slice_close_stored(const CliServersPathLspCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_slices, .key = key);
    EMBED_CALL(cli_keyed_key_adjacent.remove, CliKeyedKeyAdjacentCfg, .keyed_out = &s_published, .key = key);
}

// One call of cli_servers_slice_close as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLspCtx *args;
} CliSlicesJobServersSliceClose;

// the job of cli_servers_slice_close, run by the thread that holds the claim of the slices
static void cli_servers_slice_close_stored_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliSlicesJobServersSliceClose *const call = (const CliSlicesJobServersSliceClose *)context;
    cli_servers_slice_close_stored(call->args);
}

static void cli_servers_slice_close_run(const CliServersPathLspCtx *args)
{
    CliSlicesJobServersSliceClose call = {args};
    slices_run(cli_servers_slice_close_stored_job, &call);
}

// One call of cli_servers_slice_close as a job of the send: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLspCtx *args;
} CliSendJobServersSliceClose;

// the job of cli_servers_slice_close, run by the thread that holds the claim of the send
static void cli_servers_slice_close_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliSendJobServersSliceClose *const call = (const CliSendJobServersSliceClose *)context;
    cli_servers_slice_close_run(call->args);
}

void cli_servers_slice_close(const CliServersPathLspCtx *args)
{
    CliSendJobServersSliceClose call = {args};
    send_run(cli_servers_slice_close_job, &call);
}

// One sliced file read for whether it owes its diagnostics, and whether any does
typedef struct
{
    int pending;
} CliServersOwing;

// a sliced file stored as `text`, `size` bytes. It owes its diagnostics where its version is above the last version
// published
static void slice_owing(const CliEachKeyedEntryCfg *args)
{
    CliServersOwing *const owing = (CliServersOwing *)args->context;
    CliServersSliceHead head;
    if (owing->pending || (args->entry.text_size < sizeof(head)))
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry.cell, .offset = (embed_word)args->entry.text_at, .dst = &head, .bytes = sizeof(head)});
    // the slice's key read out of its cell, a path's length at max
    char key[CLI_PATH_MAX_LEN];
    const unsigned long long key_bytes =
        (args->entry.key_size < sizeof(key)) ? args->entry.key_size : (sizeof(key) - 1ULL);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
    key[key_bytes] = '\0';
    const unsigned int published =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &s_published, .key = key);
    unsigned long long version = 0ULL;
    if (published != CLI_KEYED_NONE)
    {
        CliKeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_published.page[published / CLI_KEYED_PAGE],
                                .offset = (embed_word)(published % CLI_KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        if (one.text_size == sizeof(version))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &version, .bytes = sizeof(version)});
        }
    }
    owing->pending = head.version > version;
}

static int cli_servers_slices_pending_run(void)
{
    CliServersOwing owing = {0};
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &s_slices, .each = slice_owing, .context = &owing);
    return owing.pending;
}

// One call of cli_servers_slices_pending as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliSlicesJobServersSlicesPending;

// the job of cli_servers_slices_pending, run by the thread that holds the claim of the slices
static void cli_servers_slices_pending_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSlicesPending *const call = (CliSlicesJobServersSlicesPending *)context;
    call->result = cli_servers_slices_pending_run();
}

int cli_servers_slices_pending(void)
{
    CliSlicesJobServersSlicesPending call = {0};
    slices_run(cli_servers_slices_pending_job, &call);
    return call.result;
}

// the slice of the viewer's lines alone, cut from `size` bytes of `text` of the file at `path` in the tree at `root`.
// It holds the lines that `opener` names, `head->openers` of them, then the lines `head->first` to `head->last`, each
// with its line. The call stores it by `key` as slice_save stores it. Where `*fresh` is 1, its server gets it as
// `version`. The call returns its text, in a cell that the caller gives back with
// g_platform_guard->buf_release, and its size into `slice_size`. Or NULL, with why
static char *slice_view_cut(const ServersSliceCtx *args)
{
    char own[CLI_PATH_MAX_LEN];
    VerbaLinea own_line = {own, sizeof(own), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = args->root,
               .path = args->path, .out = &own_line);
    CliServersSlicing slicing;
    const int made =
        EMBED_CALL(slice_lines_init, ServersSliceCtx, .slicing = &slicing) && (mmgr_line_finish(&own_line) != 0ULL);
    if (made)
    {
        (void)EMBED_CALL(slice_path_position, ServersSliceCtx, .slicing = &slicing, .path = own);
    }
    // the call reads each line of the text once, and passes on the openers' lines and the view's lines as it reaches
    // them
    unsigned int opener_at = 0u;
    unsigned int line = 0u;
    unsigned long long at = 0ULL;
    while (made && (at <= args->size) && (line <= args->head->last))
    {
        const char *const newline =
            (at < args->size)
                ? memor.chr(&(MemoriaCfg){.src = args->text + at, .val = '\n', .bytes = (embed_word)(args->size - at)})
                : NULL;
        const unsigned long long end = (newline != NULL) ? (unsigned long long)(newline - args->text) : args->size;
        // a line drops a carriage return before its newline
        const unsigned long long stop = ((end > at) && (args->text[end - 1ULL] == '\r')) ? (end - 1ULL) : end;
        while ((opener_at < args->head->openers) && (args->opener[opener_at] < line))
        {
            opener_at += 1u;
        }
        const int opens =
            (opener_at < args->head->openers) && (args->opener[opener_at] == line) && (line < args->head->first);
        if (opens || (line >= args->head->first))
        {
            EMBED_CALL(slice_line_append, CliSliceLineCfg, .context = &slicing, .path = own, .line = line,
                       .text = args->text + at, .length = stop - at);
        }
        if (newline == NULL)
        {
            break;
        }
        at = end + 1ULL;
        line += 1u;
    }
    const int integer = made && mmgr_line_ok(&slicing.text.line) && mmgr_line_ok(&slicing.map.line) &&
                        mmgr_line_ok(&slicing.paths.line);
    const int saved =
        integer && EMBED_CALL(slice_save, ServersSliceCtx, .root = args->root, .path = args->path, .key = args->key,
                              .head = args->head, .opener = args->opener, .slicing_read = &slicing,
                              .version = args->version, .always = 0, .fresh = args->fresh);
    platform_text_ended(&slicing.map);
    platform_text_ended(&slicing.paths);
    if (!saved)
    {
        mmgr_line_put(args->err_msg, cli_message("servers-slice.not-enough-memory-cut"));
        platform_text_ended(&slicing.text);
        return NULL;
    }
    // the caller gets the text's cell, and gives it back
    *args->slice_size = platform_text_size(&slicing.text);
    return slicing.text.cell;
}

// A gather put in the queue after a view's lines went to the server. It holds the file's whole path and the tree's
// root, and the view's head and openers that the gather is for
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    char root[CLI_PATH_MAX_LEN];
    CliServersSliceHead head;
    unsigned int opener[CLI_SERVERS_SLICE_OPENERS];
} CliServersGather;

// the gather on a thread of the servers. The call cuts into the slice what the view's lines need, and gives it to the
// server as the file's next version. It does this only where the view in the store is still the view that the gather is
// for
static void slice_gather_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(CliServersGather))
    {
        return;
    }
    const CliServersGather *const gather = (const CliServersGather *)args->job;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = gather->path, .key_out = key);
    CliServersSliceHead head;
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    int same = stored.used && (head.first == gather->head.first) && (head.last == gather->head.last) &&
               (head.openers == gather->head.openers);
    for (unsigned int at = 0u; same && (at < head.openers); at += 1u)
    {
        unsigned int was = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored.cell,
                                .offset = (embed_word)(stored.text_at + sizeof(head) + (at * sizeof(was))),
                                .dst = &was,
                                .bytes = sizeof(was)});
        same = was == gather->opener[at];
    }
    CliLsp *const server =
        same ? EMBED_CALL(cli_servers_path_lsp_internal.owner_start, CliServersPathLspCtx, .path = gather->path) : NULL;
    unsigned long long size = 0ULL;
    char *const text = (server != NULL)
                           ? EMBED_CALL(cli_servers_path_size_type_internal.text_alloc, CliServersPathSizeTypeCtx,
                                        .path = gather->path, .size_pointer = &size)
                           : NULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int fresh = 0;
    unsigned long long slice_size = 0ULL;
    char *const slice =
        (text != NULL) ? EMBED_CALL(slice_cut, ServersSliceCtx, .root = gather->root, .path = gather->path, .key = key,
                                    .head = &head, .opener = gather->opener, .text = text, .size = size,
                                    .version = EMBED_CALL(cli_lsp_path_out.version, CliLspPathOutCfg, .lsp = server,
                                                          .path = gather->path) +
                                               1ULL,
                                    .always = 0, .fresh = &fresh, .slice_size = &slice_size, .err_msg = &err_msg)
                       : NULL;
    if ((slice != NULL) && fresh &&
        EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = server, .path = gather->path, .text = slice,
                   .length = slice_size, .err_msg = &err_msg))
    {
        EMBED_CALL(cli_servers_internal.request_note, CliServersCtx, .server_read = server);
    }
    g_platform_guard->buf_release(slice, g_cli_servers_owner);
    g_platform_guard->buf_release(text, g_cli_servers_owner);
    if (server != NULL)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    }
}

static int cli_servers_view_run(const CliServersPathOutErrMsgCfg *args)
{
    const char *path = args->path;
    VerbaLinea *err_msg = args->err_msg;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = path, .key_out = key);
    CliLsp *const server =
        EMBED_CALL(cli_servers_path_lsp_internal.slice, CliServersPathLspCtx, .path = path)
            ? EMBED_CALL(cli_servers_path_lsp_internal.owner_start, CliServersPathLspCtx, .path = path)
            : NULL;
    unsigned long long size = 0ULL;
    char *const text = (server != NULL) ? EMBED_CALL(cli_servers_path_size_type_internal.text_alloc,
                                                     CliServersPathSizeTypeCtx, .path = path, .size_pointer = &size)
                                        : NULL;
    if (text == NULL)
    {
        if (server != NULL)
        {
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
        }
        mmgr_line_put(args->out, "false");
        return 1;
    }
    const unsigned int named = (args->openers < CLI_SERVERS_SLICE_OPENERS) ? args->openers : CLI_SERVERS_SLICE_OPENERS;
    CliServersSliceHead head;
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    const int known = stored.used;
    // the call cuts the slice of a view again only as the text changes, where the server last got that view's slice
    int same = known && (head.first == args->first) && (head.last == args->last) && (head.openers == named);
    unsigned int at = 0u;
    while (same && (at < named))
    {
        unsigned int was = 0u;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored.cell,
                                .offset = (embed_word)(stored.text_at + sizeof(head) + (at * sizeof(was))),
                                .dst = &was,
                                .bytes = sizeof(was)});
        same = was == args->opener[at];
        at += 1u;
    }
    char root[CLI_PATH_MAX_LEN];
    if (known && !same)
    {
        (void)EMBED_CALL(slice_root, ServersSliceCtx, .entry = stored, .head_read = &head, .root_out = root);
    }
    // a view whose slice is the slice the server was last given leaves the server's text as it was
    int sent = 1;
    int cut = 0;
    if (known && !same)
    {
        // the view's lines are new. The cut, the hash, the version and the versions sent stay as the store has them
        head.first = args->first;
        head.last = (args->last >= args->first) ? args->last : args->first;
        head.openers = named;
        head.lines = 0u;
        head.root_size = 0ULL;
        head.paths_size = 0ULL;
        // the viewer's lines go to the server first, as they are. The gather for what they need goes into the queue
        // after them
        unsigned long long slice_size = 0ULL;
        char *const slice = EMBED_CALL(
            slice_view_cut, ServersSliceCtx, .root = root, .path = path, .key = key, .head = &head,
            .opener = args->opener, .text = text, .size = size,
            .version = EMBED_CALL(cli_lsp_path_out.version, CliLspPathOutCfg, .lsp = server, .path = path) + 1ULL,
            .fresh = &cut, .slice_size = &slice_size, .err_msg = err_msg);
        cut = (slice != NULL) && cut;
        sent = (slice != NULL) &&
               (!cut || EMBED_CALL(cli_lsp_err_msg_text.change, CliLspErrMsgTextCfg, .lsp = server, .path = path,
                                   .text = slice, .length = slice_size, .err_msg = err_msg));
        g_platform_guard->buf_release(slice, g_cli_servers_owner);
        if (sent)
        {
            CliServersGather gather;
            memor.set(&(MemoriaCfg){.dst = &gather, .val = 0, .bytes = sizeof(gather)});
            memor.cpy(&(MemoriaCfg){
                .dst = gather.path,
                .src = path,
                .bytes = (embed_word)cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(gather.path) - 1u})});
            memor.cpy(&(MemoriaCfg){
                .dst = gather.root,
                .src = root,
                .bytes = (embed_word)cellul.len(&(CatenaFinitaCfg){.src = root, .cap = sizeof(gather.root) - 1u})});
            gather.head = head;
            // the openers named are at max CLI_SERVERS_SLICE_OPENERS
            memor.cpy(&(MemoriaCfg){
                .dst = gather.opener, .src = args->opener, .bytes = (embed_word)named * sizeof(unsigned int)});
            (void)EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = slice_gather_job, .job = &gather,
                             .size = sizeof(gather));
        }
    }
    if (sent && cut)
    {
        EMBED_CALL(cli_servers_internal.request_note, CliServersCtx, .server_read = server);
    }
    g_platform_guard->buf_release(text, g_cli_servers_owner);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    if (!sent)
    {
        return 0;
    }
    mmgr_line_put(args->out, cut ? "true" : "false");
    return 1;
}

// One call of cli_servers_view as a job of the send: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathOutErrMsgCfg *args;
    int result;
} CliSendJobServersView;

// the job of cli_servers_view, run by the thread that holds the claim of the send
static void cli_servers_view_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSendJobServersView *const call = (CliSendJobServersView *)context;
    call->result = cli_servers_view_run(call->args);
}

int cli_servers_view(const CliServersPathOutErrMsgCfg *args)
{
    CliSendJobServersView call = {args, 0};
    send_run(cli_servers_view_job, &call);
    return call.result;
}

static int cli_servers_slice_in_run(const CliServersPathLineCtx *args)
{
    unsigned int *into = args->into;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    CliServersSliceHead head;
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    *into = args->line;
    const int found = !stored.used || EMBED_CALL(slice_line_in, ServersSliceCtx, .entry = stored, .head_read = &head,
                                                 .line = args->line, .into = into);
    return found;
}

// One call of cli_servers_slice_in as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLineCtx *args;
    int result;
} CliSlicesJobServersSliceIn;

// the job of cli_servers_slice_in, run by the thread that holds the claim of the slices
static void cli_servers_slice_in_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSliceIn *const call = (CliSlicesJobServersSliceIn *)context;
    call->result = cli_servers_slice_in_run(call->args);
}

int cli_servers_slice_in(const CliServersPathLineCtx *args)
{
    CliSlicesJobServersSliceIn call = {args, 0};
    slices_run(cli_servers_slice_in_job, &call);
    return call.result;
}

static int cli_servers_slice_out_run(const CliServersPathLineFromCtx *args)
{
    unsigned int *line = args->line_pointer;
    VerbaLinea from_line = {args->from_capacity, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&from_line, args->path);
    (void)mmgr_line_finish(&from_line);
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    CliServersSliceHead head;
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    int moved = 1;
    if (stored.used)
    {
        CliServersSliceLine one = {CLI_JSON_NONE, 0u};
        if (*line < head.lines)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = stored.cell,
                                    .offset = (embed_word)(stored.text_at + sizeof(head) +
                                                           ((unsigned long long)head.openers * sizeof(unsigned int)) +
                                                           ((unsigned long long)(*line) * sizeof(one))),
                                    .dst = &one,
                                    .bytes = sizeof(one)});
        }
        if (one.path == CLI_JSON_NONE)
        {
            moved = 0;
        }
        else if (one.path == 0u)
        {
            moved = 1;
        }
        else
        {
            moved = 2;
        }
        *line = one.line;
        if (moved == 2)
        {
            char root[CLI_PATH_MAX_LEN];
            char relative[CLI_PATH_MAX_LEN];
            (void)EMBED_CALL(slice_root, ServersSliceCtx, .entry = stored, .head_read = &head, .root_out = root);
            (void)EMBED_CALL(slice_path, ServersSliceCtx, .entry = stored, .head_read = &head, .at = one.path,
                             .root_out = relative);
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = relative,
                       .joined = args->from_capacity);
        }
    }
    return moved;
}

// One call of cli_servers_slice_out as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLineFromCtx *args;
    int result;
} CliSlicesJobServersSliceOut;

// the job of cli_servers_slice_out, run by the thread that holds the claim of the slices
static void cli_servers_slice_out_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSliceOut *const call = (CliSlicesJobServersSliceOut *)context;
    call->result = cli_servers_slice_out_run(call->args);
}

int cli_servers_slice_out(const CliServersPathLineFromCtx *args)
{
    CliSlicesJobServersSliceOut call = {args, 0};
    slices_run(cli_servers_slice_out_job, &call);
    return call.result;
}

// the object `one` written with the lines `from` and `to` in place of those of its range, its other members as they are
EMBED_INLINE void slice_ranged_write(const ServersSliceCtx *args)
{
    const CliJson *json = args->json;
    VerbaLinea *out = args->out;
    const unsigned int range = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->one, .name = "range");
    const CliTextPosition start =
        EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = range, .name = "start"));
    const CliTextPosition end =
        EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = range, .name = "end"));
    mmgr_line_put(out, "{\"range\":{\"start\":{\"line\":");
    mmgr_line_decimal(out, args->from, 1u);
    mmgr_line_put(out, ",\"character\":");
    mmgr_line_decimal(out, start.col, 1u);
    mmgr_line_put(out, "},\"end\":{\"line\":");
    mmgr_line_decimal(out, args->to, 1u);
    mmgr_line_put(out, ",\"character\":");
    mmgr_line_decimal(out, end.col, 1u);
    mmgr_line_put(out, "}}");
    for (unsigned int member = json->node[args->one].first; member != CLI_JSON_NONE; member = json->node[member].next)
    {
        const char *const name = json->text + json->node[member].key;
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "range", .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        mmgr_line_ch(out, ',');
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = out, .text = name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}));
        mmgr_line_ch(out, ':');
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = member,
                   .out = out, .indent = 0u, .sorted = 0);
    }
    mmgr_line_ch(out, '}');
}

static int cli_servers_slice_ranged_in_run(const CliServersPathJsonCtx *args)
{
    const unsigned int range = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                          .json_read = args->json, .object = args->one, .name = "range");
    const CliTextPosition start =
        EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = range, .name = "start"));
    const CliTextPosition end =
        EMBED_CALL(cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = range, .name = "end"));
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    CliServersSliceHead head;
    const CliKeyedEntry stored = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    unsigned int from = start.line;
    unsigned int to = end.line;
    const int inside = !stored.used || (EMBED_CALL(slice_line_in, ServersSliceCtx, .entry = stored, .head_read = &head,
                                                   .line = start.line, .into = &from) &&
                                        EMBED_CALL(slice_line_in, ServersSliceCtx, .entry = stored, .head_read = &head,
                                                   .line = end.line, .into = &to));
    if (inside)
    {
        EMBED_CALL(slice_ranged_write, ServersSliceCtx, .json = args->json, .one = args->one, .from = from, .to = to,
                   .out = args->out);
    }
    return inside;
}

// One call of cli_servers_slice_ranged_in as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathJsonCtx *args;
    int result;
} CliSlicesJobServersSliceRangedIn;

// the job of cli_servers_slice_ranged_in, run by the thread that holds the claim of the slices
static void cli_servers_slice_ranged_in_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSliceRangedIn *const call = (CliSlicesJobServersSliceRangedIn *)context;
    call->result = cli_servers_slice_ranged_in_run(call->args);
}

int cli_servers_slice_ranged_in(const CliServersPathJsonCtx *args)
{
    CliSlicesJobServersSliceRangedIn call = {args, 0};
    slices_run(cli_servers_slice_ranged_in_job, &call);
    return call.result;
}

// the number `length` bytes of `text` write, `otherwise` where they write none
EMBED_INLINE unsigned long long slice_number(const ServersSliceCtx *args)
{
    const char *text = args->text;
    unsigned long long value = 0ULL;
    int any = 0;
    const unsigned long long lead =
        EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = text, .size = args->length);
    unsigned long long end = lead;
    value = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text, .at = lead, .size = args->length,
                       .end = &end);
    any = end > lead;
    return any ? value : args->otherwise;
}

static char *cli_servers_slice_diagnostics_run(const CliServersPathSizeCtx *args)
{
    unsigned long long size = args->size;
    unsigned long long *mapped_size = args->mapped_size;
    // diagnostics of a version older than the slice in the store are of a slice that the map no longer gives. A later
    // version with no slice in the store for it is the same text given again. An older version with the same text as
    // the stored slice is also the stored slice. Its server does not publish the same text again. Thus its diagnostics
    // stand for the stored version
    unsigned long long version_at = 0ULL;
    unsigned long long version_length = 0ULL;
    const int versioned =
        EMBED_CALL(cli_lsp_body.member, CliLspBodyCfg, .body = args->params_text, .size_value = args->params_size,
                   .name = "version", .start = &version_at, .length_pointer = &version_length);
    const unsigned long long version =
        versioned ? EMBED_CALL(slice_number, ServersSliceCtx, .text = args->params_text + version_at,
                               .length = version_length, .otherwise = 0ULL)
                  : 0ULL;
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    CliServersSliceHead head = {0u};
    const CliKeyedEntry found = EMBED_CALL(slice_store, ServersSliceCtx, .key = key, .head = &head);
    // the place is less than CLI_SERVERS_SLICE_SENT. Thus it fits an unsigned int
    const unsigned int sent_at = (unsigned int)(version % CLI_SERVERS_SLICE_SENT);
    const int same_text = found.used && versioned && (version < head.version) &&
                          (head.sent_version[sent_at] == version) && (head.sent_hash[sent_at] == head.hash);
    const int stored = found.used && (!versioned || (version >= head.version) || same_text);
    const unsigned long long published = same_text ? head.version : version;
    if (stored && versioned)
    {
        (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_published, .key = key,
                         .adjacent_value = "", .text = (const char *)&published, .size_value = sizeof(published));
    }
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
    const unsigned int array =
        stored ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                            .text = args->all, .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &ignored,
                            .owner = g_cli_servers_owner)
               : CLI_JSON_NONE;
    // a diagnostic's numbers written again are at max as long again as those it came with
    const unsigned long long mapped_capacity = (2ULL * size) + CLI_SERVERS_SLICE_MAPPED_MORE;
    char *const mapped_cell = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &json,
                                         .node = array, .type = CFG_JSON_ARRAY)
                                  ? g_platform_guard->temporary_buf_alloc(mapped_capacity, args->owner)
                                  : NULL;
    VerbaLinea mapped = mmgr_line_over(mapped_cell, mapped_capacity);
    const int made = mapped_cell != NULL;
    if (made)
    {
        mmgr_line_ch(&mapped, '[');
        int written = 0;
        for (unsigned int one = json.node[array].first; one != CLI_JSON_NONE; one = json.node[one].next)
        {
            const unsigned int range = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                  .json_read = &json, .object = one, .name = "range");
            const CliTextPosition start = EMBED_CALL(
                cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = &json,
                .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                   .object = range, .name = "start"));
            const CliTextPosition end = EMBED_CALL(
                cli_servers_json_node_otherwise_internal.place, CliServersJsonNodeOtherwiseCtx, .json = &json,
                .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                   .object = range, .name = "end"));
            CliServersSliceLine from = {CLI_JSON_NONE, 0u};
            if (start.line < head.lines)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = found.cell,
                    .offset = (embed_word)(found.text_at + sizeof(head) +
                                           ((unsigned long long)head.openers * sizeof(unsigned int)) +
                                           ((unsigned long long)(start.line) * sizeof(from))),
                    .dst = &from,
                    .bytes = sizeof(from)});
            }
            CliServersSliceLine to = {CLI_JSON_NONE, 0u};
            if (end.line < head.lines)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = found.cell,
                    .offset = (embed_word)(found.text_at + sizeof(head) +
                                           ((unsigned long long)head.openers * sizeof(unsigned int)) +
                                           ((unsigned long long)(end.line) * sizeof(to))),
                    .dst = &to,
                    .bytes = sizeof(to)});
            }
            // a diagnostic on a line of another file, or on a bracket the slice closes, is of the slice and not the
            // file
            if ((from.path != 0u) || (to.path != 0u) || (to.line < from.line))
            {
                continue;
            }
            mmgr_line_put(&mapped, written ? "," : "");
            EMBED_CALL(slice_ranged_write, ServersSliceCtx, .json = &json, .one = one, .from = from.line, .to = to.line,
                       .out = &mapped);
            written = 1;
        }
        mmgr_line_ch(&mapped, ']');
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (!made || !mmgr_line_ok(&mapped))
    {
        g_platform_guard->buf_release(mapped.out, args->owner);
        return NULL;
    }
    *mapped_size = mapped.at;
    return mapped.out;
}

// One call of cli_servers_slice_diagnostics as a job of the slices: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathSizeCtx *args;
    char *result;
} CliSlicesJobServersSliceDiagnostics;

// the job of cli_servers_slice_diagnostics, run by the thread that holds the claim of the slices
static void cli_servers_slice_diagnostics_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSlicesJobServersSliceDiagnostics *const call = (CliSlicesJobServersSliceDiagnostics *)context;
    call->result = cli_servers_slice_diagnostics_run(call->args);
}

char *cli_servers_slice_diagnostics(const CliServersPathSizeCtx *args)
{
    CliSlicesJobServersSliceDiagnostics call = {args, NULL};
    slices_run(cli_servers_slice_diagnostics_job, &call);
    return call.result;
}
