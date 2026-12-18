// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_calls.c: the calls of `orior.*` that a host sends as `orior/call` {name, args} (scripts_internal.h). Each
// call has its entry in a table, and an entry can need a right. The right's list of plugin.json must then name the
// call's target: the path or host of its first argument, or the host of its url. The reader must allow the right. A
// call of a right that the reader did not answer waits. The window asks the reader, and the answer goes back to the
// host when the reader answers
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/editor/document.h"
#include "../editor/files.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/machine/net.h"
#include "../../../../includes/machine/report.h"
#include "../../../../includes/messages/messages.h"
#include "../requests/requests_internal.h"
#include "../../../../includes/servers/lsp.h"
#include "../../../../includes/servers/servers.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "scripts_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

// The most words that a server's start puts before the words of its plugin.json. Then how long a request to a
// plugin's server waits for its answer, in milliseconds
#define CLI_SCRIPTS_SERVER_WORDS 32u
#define CLI_SCRIPTS_SERVER_WAIT_MS 30000ULL

// The most calls that wait on the reader at once, and the most bytes of the params that one wait keeps. Then the most
// bytes of a file that a call reads, and the right of an entry that needs no right
#define CLI_SCRIPTS_HELD 32u
#define CLI_SCRIPTS_HELD_PARAMS (1ULL << 20u)
#define CLI_SCRIPTS_FILE_MAX (CLI_LSP_ANSWERED / 8ULL)
#define CLI_SCRIPTS_NO_RIGHT CLI_SCRIPTS_RIGHTS

// the bytes of the copy that a read of the keychain reads one secret into, its 0 with them
#define CLI_SCRIPTS_SECRET_MAX 4096u

// the states of a place of the calls that wait: free, or a call that waits on the reader
#define CLI_SCRIPTS_HELD_FREE 0u
#define CLI_SCRIPTS_HELD_WAITING 1u

// One call that waits on the reader: the state of its place, its plugin, and the right that it needs. Then the
// server that waits on its answer, the request's id as JSON, and its params in a cell of the call's own
typedef struct
{
    unsigned int state;
    char id[CLI_NAME_MAX_LEN];
    unsigned int right;
    CliLsp *lsp;
    char request[64];
    char *params;
    unsigned long long size;
} ScriptsHeld;

// The tree, the calls that wait, and the ring of their jobs. Only a job reads and writes the tree and the places. Then
// the question that shows now, its plugin and its right, which the window's thread alone reads and writes
static char s_root[CLI_PATH_MAX_LEN];
static int s_rooted;
static ScriptsHeld s_held[CLI_SCRIPTS_HELD];
static CliJobRing s_calls_jobs = CLI_JOB_RING_INIT(s_calls_jobs);
static int s_asking;
static char s_asking_id[CLI_NAME_MAX_LEN];
static unsigned int s_asking_right;

// The open that waits for the window, and what wakes the window's thread as a call gives the window work, NULL until
// the window starts. Only a job reads and writes them: whether an open waits, its path and its place, and the wake
static int s_opening;
static char s_opening_path[CLI_PATH_MAX_LEN];
static CliPosition s_opening_place;
static void (*s_calls_woken)(void);

// One call that waits for the window's answer: the server that waits on it and the request's id as JSON
typedef struct
{
    CliLsp *lsp;
    char request[64];
} ScriptsWindowAsk;

// the calls that wait for the window's answer, at most CLI_SCRIPTS_HELD, and their count. Only a job reads and writes
// them
static ScriptsWindowAsk s_window_asks[CLI_SCRIPTS_HELD];
static unsigned int s_window_asked;

// One plugin's chrome: the plugin's id, its badge and its accent, each empty for none
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    char badge[CLI_SCRIPTS_BADGE];
    char accent[CLI_SCRIPTS_ACCENT];
} ScriptsChrome;

// the chromes of the plugins in the order that they came, their count, and 1 where one changed after the window's
// last take. Only a job reads and writes them
static ScriptsChrome s_chromes[CLI_SCRIPTS_CHROMES];
static unsigned int s_chromed;
static int s_chrome_moved;

// One job on the tree or on the calls that wait. It holds the tree that the job sets, or the copy that the job reads.
// Then it holds the place, and the call that goes into a place or comes out of it. Then it holds the plugin and the
// right that the call matches, and the result as the job ends.
//
// A job on an open holds the path and the place of the open that goes in. Or it holds the copy of the path that comes
// out, sized for CLI_PATH_MAX_LEN. Last, it holds the window's wake that goes in, or the copy that comes out
typedef struct
{
    const char *root;
    char *tree_out;
    unsigned int at;
    ScriptsHeld *held;
    const char *id;
    unsigned int right;
    int result;
    const char *path;
    char *path_out;
    CliPosition place;
    void (*woken)(void);
    ScriptsWindowAsk *asks;
    const ScriptsChrome *chrome;
    char *badge_out;
    char *accent_out;
} ScriptsCallsJob;

// the job of a set of the tree: the tree's top kept, or no tree where `root` is NULL or does not fit
static void calls_tree_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsCallsJob *const call = (const ScriptsCallsJob *)context;
    // the copy cuts a root past its room and counts what it kept, at most the room less one. Thus the length, read up
    // to the room, says whether the root fits
    s_rooted = (call->root != NULL) &&
               (cellul.len(&(CatenaFinitaCfg){.src = call->root, .cap = CLI_PATH_MAX_LEN}) < CLI_PATH_MAX_LEN);
    if (s_rooted)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_root, .src = call->root, .cap = CLI_PATH_MAX_LEN});
    }
}

// the job of a read of the tree: the tree's top copied into `tree_out`, sized for CLI_PATH_MAX_LEN. The result is 1,
// or 0 where no tree is open
static void calls_tree_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = s_rooted;
    if (s_rooted)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = call->tree_out, .src = s_root, .cap = CLI_PATH_MAX_LEN});
    }
}

// the job of a call that waits: the call put whole in the first free place. The result is 1, or 0 where none is free
static void calls_held_added_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = 0;
    for (unsigned int at = 0u; !call->result && (at < CLI_SCRIPTS_HELD); at += 1u)
    {
        if (s_held[at].state == CLI_SCRIPTS_HELD_FREE)
        {
            memor.cpy(&(MemoriaCfg){.dst = &s_held[at], .src = call->held, .bytes = sizeof(s_held[at])});
            s_held[at].state = CLI_SCRIPTS_HELD_WAITING;
            call->result = 1;
        }
    }
}

// the job of the pick of a question: the plugin and the right of the first call that waits copied into `held`. The
// result is 1, or 0 where no call waits
static void calls_question_picked_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = 0;
    for (unsigned int at = 0u; !call->result && (at < CLI_SCRIPTS_HELD); at += 1u)
    {
        if (s_held[at].state == CLI_SCRIPTS_HELD_WAITING)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = call->held->id, .src = s_held[at].id, .cap = CLI_NAME_MAX_LEN});
            call->held->right = s_held[at].right;
            call->result = 1;
        }
    }
}

// the job of a take: the call at the place `at` copied into `held` and its place freed, where it waits for the right
// `right` of the plugin `id`. The result is 1, or 0 where the place holds no such call
static void calls_held_taken_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    ScriptsHeld *const place = &s_held[call->at];
    call->result = (place->state == CLI_SCRIPTS_HELD_WAITING) && (place->right == call->right) &&
                   cellul.eq(&(CatenaFinitaCfg){.src = place->id, .other = call->id, .cap = CLI_NAME_MAX_LEN});
    if (call->result)
    {
        memor.cpy(&(MemoriaCfg){.dst = call->held, .src = place, .bytes = sizeof(*place)});
        place->state = CLI_SCRIPTS_HELD_FREE;
    }
}

// the job of an open: its path and its place kept for the window, in place of an open that waits. The window's wake
// goes into `woken`, for the caller to call after the job
static void calls_open_put_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_opening_path, .src = call->path, .cap = CLI_PATH_MAX_LEN});
    s_opening_place = call->place;
    s_opening = 1;
    call->woken = s_calls_woken;
}

// the job of a call that waits for the window: the call put after those that wait, with the window's wake copied into
// `woken`. The result is 1, or 0 where CLI_SCRIPTS_HELD calls wait
static void calls_window_ask_put_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = (s_window_asked < CLI_SCRIPTS_HELD);
    if (call->result)
    {
        s_window_asks[s_window_asked] = call->asks[0];
        s_window_asked += 1u;
    }
    call->woken = s_calls_woken;
}

// the job of the window's take: each call that waits copied into `asks`, sized for CLI_SCRIPTS_HELD, and none waits
// after. The result is their count in `at`
static void calls_window_asks_taken_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->at = s_window_asked;
    memor.cpy(
        &(MemoriaCfg){.dst = call->asks, .src = s_window_asks, .bytes = s_window_asked * sizeof(s_window_asks[0])});
    s_window_asked = 0u;
}

// the job of the window's look: the count of the calls that wait, in `at`
static void calls_window_asks_counted_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->at = s_window_asked;
}

// The job of chrome.set: the plugin's chrome put in the place of its last, or after the last chrome. A chrome with no
// badge and no accent takes the last out, and the last chrome of the table takes its place. The window's wake goes
// into `woken`. The result is 0 where the chrome is new and CLI_SCRIPTS_CHROMES chromes fill the table
static void calls_chrome_put_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    const ScriptsChrome *const chrome = call->chrome;
    call->woken = s_calls_woken;
    unsigned int found = s_chromed;
    for (unsigned int at = 0u; at < s_chromed; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_chromes[at].id, .other = chrome->id, .cap = CLI_NAME_MAX_LEN}))
        {
            found = at;
            break;
        }
    }
    const int none = (chrome->badge[0] == '\0') && (chrome->accent[0] == '\0');
    call->result = (found < s_chromed) || none || (s_chromed < CLI_SCRIPTS_CHROMES);
    if (!call->result)
    {
        return;
    }
    // A chrome of no badge and no accent goes where the table holds it, the last in its place. The table holds it, and
    // so holds one chrome at the least. One that the table does not hold changes nothing
    if (none)
    {
        if (found < s_chromed)
        {
            s_chromed -= 1u;
            s_chromes[found] = s_chromes[s_chromed];
            s_chrome_moved = 1;
        }
        return;
    }
    s_chromes[found] = *chrome;
    s_chromed += (found == s_chromed) ? 1u : 0u;
    s_chrome_moved = 1;
}

// The job of the window's take of the chromes, where one changed after its last take. The badges go into `badge_out`,
// sized for CLI_SCRIPTS_BADGES, two spaces between them. The last accent goes into `accent_out`, sized for
// CLI_SCRIPTS_ACCENT. The result is 1, or 0 where no chrome changed and the call writes nothing
static void calls_chrome_taken_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = s_chrome_moved;
    if (!s_chrome_moved)
    {
        return;
    }
    s_chrome_moved = 0;
    VerbaLinea badges = {call->badge_out, CLI_SCRIPTS_BADGES, 0ULL};
    VerbaLinea accent = {call->accent_out, CLI_SCRIPTS_ACCENT, 0ULL};
    const char *last = "";
    for (unsigned int at = 0u; at < s_chromed; at += 1u)
    {
        if (s_chromes[at].badge[0] != '\0')
        {
            mmgr_line_put(&badges, (badges.at != 0ULL) ? "  " : "");
            mmgr_line_put(&badges, s_chromes[at].badge);
        }
        last = (s_chromes[at].accent[0] != '\0') ? s_chromes[at].accent : last;
    }
    mmgr_line_put(&accent, last);
    (void)mmgr_line_finish(&badges);
    (void)mmgr_line_finish(&accent);
}

// the job of a call that changes what the window draws: the window's wake copied into `woken`
static void calls_woken_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->woken = s_calls_woken;
}

// the job of the window's start: its wake kept
static void calls_woken_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsCallsJob *const call = (const ScriptsCallsJob *)context;
    s_calls_woken = call->woken;
}

// the job of the window's take: the open that waits copied into `path_out` and `place`, and no open waits after it. The
// result is 1, or 0 where no open waited
static void calls_open_taken_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsCallsJob *const call = (ScriptsCallsJob *)context;
    call->result = s_opening;
    if (s_opening)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = call->path_out, .src = s_opening_path, .cap = CLI_PATH_MAX_LEN});
        call->place = s_opening_place;
    }
    s_opening = 0;
}

// One call: its plugin, its host, its params, and its answer. Then the call's JSON, and `tree`, the copy of the tree's
// top that the call read as it began, NULL where no tree is open. The rest are the arguments of each step
typedef struct
{
    const char *id;
    const char *tree;
    CliLsp *lsp;
    const char *params;
    unsigned long long size;
    VerbaLinea *answer;
    const CliJson *json;
    unsigned int root;
    unsigned int args;
    unsigned int index;
    unsigned int right;
    const char *name;
    const char *why;
    char *path_out;
    int may_wait;
    int asks_answer;
} ScriptsCallsCtx;

// an answer of the error `why`, as the host rejects a call's promise with it
EMBED_INLINE void calls_refused(const ScriptsCallsCtx *args)
{
    mmgr_line_put(args->answer, "{\"oriorError\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)args->why,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->why, .cap = CLI_ERR_MSG_MAX_LEN}));
    mmgr_line_put(args->answer, "}");
}

// the string at the place `index` of the call's args, NULL where it is no string
EMBED_INLINE const char *calls_string(const ScriptsCallsCtx *args)
{
    const unsigned int node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = args->json, .array = args->args, .index = args->index);
    return EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = node, .length_pointer = NULL);
}

// the host of the address `url` of the object at the place `index` of the call's args, into `path_out`, sized for
// CLI_PATH_MAX_LEN. NULL where the object holds no such string, or the address names no host
EMBED_INLINE const char *calls_url_host(const ScriptsCallsCtx *args)
{
    const unsigned int object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = args->json, .array = args->args, .index = args->index);
    const char *const url =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = object, .name = "url"),
                   .length_pointer = NULL);
    if (url == NULL)
    {
        return NULL;
    }
    args->path_out[0] = '\0';
    EMBED_CALL(cli_net_address_host.host_get, CliNetAddressHostCfg, .address = url, .host = args->path_out);
    return (args->path_out[0] != '\0') ? args->path_out : NULL;
}

// the whole number of the node `node` of `json` into `number`: 1, or 0 where it is no whole number. The tree keeps a
// number's text as the JSON writes it
static int calls_node_number(const CliJson *json, unsigned int node, unsigned long long *number)
{
    const int is_number = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                     .node = node, .type = CFG_JSON_NUMBER);
    const char *const text = is_number ? json->text + json->node[node].text : NULL;
    const char *end = text;
    *number = is_number ? cellul.to_ulong_in(&(TransfiguroCfg){.src = text, .end = &end, .base = 10u}) : 0ULL;
    return is_number && (end == text + json->node[node].length);
}

// the whole number at the place `index` of the call's args into `number`: 1, or 0 where it is no whole number
static int calls_number(const ScriptsCallsCtx *args, unsigned long long *number)
{
    return calls_node_number(args->json,
                             EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                        .json_read = args->json, .array = args->args, .index = args->index),
                             number);
}

// the full path of the tree's file `name` into `path_out`, sized for CLI_PATH_MAX_LEN: 1, or 0 where no tree is open
EMBED_INLINE int calls_full(const ScriptsCallsCtx *args)
{
    if (args->tree == NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->tree, .relative = args->name,
               .joined = args->path_out);
    return 1;
}

// files.read(path): the text of the tree's file, as a JSON string
static void calls_files_read(const ScriptsCallsCtx *args)
{
    const char *const name =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    char path[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(calls_full, ScriptsCallsCtx, .tree = args->tree, .name = name, .path_out = path))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-project-open"));
        return;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const text = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                 .size_pointer = &size, .owner = g_cli_scripts_owner);
    if ((text == NULL) || (size > CLI_SCRIPTS_FILE_MAX))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why =
                       cli_message((text == NULL) ? "scripts-calls.cannot-read-file" : "scripts-calls.file-too-large"));
    }
    else
    {
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
                   .text_bytes = text, .length = size);
    }
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_scripts_owner);
}

// files.write(path, text): the text written as the tree's file, null after
static void calls_files_write(const ScriptsCallsCtx *args)
{
    const char *const name =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    const unsigned int node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = args->json, .array = args->args, .index = 1u);
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = node, .length_pointer = &length);
    char path[CLI_PATH_MAX_LEN];
    if (text == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.text-write-not-string"));
    }
    else if (!EMBED_CALL(calls_full, ScriptsCallsCtx, .tree = args->tree, .name = name, .path_out = path))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-project-open"));
    }
    else if (!EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = length))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.cannot-write-file"));
    }
    else
    {
        mmgr_line_put(args->answer, "null");
    }
}

// One listing of the tree's files into an answer: the answer, and the plugin whose reads hold the list. Then whether a
// path went into the answer before
typedef struct
{
    VerbaLinea *answer;
    const char *id;
    int listed;
} ScriptsListing;

// One file of the tree that the plugin's reads names, written into the answer as a JSON string. A comma comes before
// each file but the first
static void calls_tree_listed(const CliEachPathLengthCfg *args)
{
    ScriptsListing *const listing = (ScriptsListing *)args->context;
    if (!EMBED_CALL(cli_scripts_rights.named, CliScriptsRightsCfg, .id = listing->id, .right = CLI_SCRIPTS_READS,
                    .name = args->path))
    {
        return;
    }
    if (listing->listed)
    {
        mmgr_line_ch(listing->answer, ',');
    }
    listing->listed = 1;
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = listing->answer,
               .text_bytes = (const unsigned char *)args->path, .length = args->length);
}

// tree.files(): the tree's files that the plugin's reads names, as a JSON array, each its path from the top with `/`
// between its folders. Git gives the list where git reads the tree. The call refuses a list that does not fit in one
// answer, and never cuts it
static void calls_tree_files(const ScriptsCallsCtx *args)
{
    if (args->tree == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-project-open"));
        return;
    }
    const unsigned long long before = args->answer->at;
    ScriptsListing listing = {args->answer, args->id, 0};
    mmgr_line_ch(args->answer, '[');
    int git = 0;
    const int whole = EMBED_CALL(cli_files_root_each_context.list, CliFilesRootEachContextCfg, .root = args->tree,
                                 .each = calls_tree_listed, .context = &listing, .git_pointer = &git);
    mmgr_line_ch(args->answer, ']');
    if (!whole || !mmgr_line_ok(args->answer))
    {
        args->answer->at = before;
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message(whole ? "scripts-calls.files-answer-too-large" : "scripts-calls.too-many-files"));
    }
}

// tree.relative(path): the path from the tree's top of a whole path, with `/` between its folders, as a JSON string. A
// file of a mount is under the mount's name. null where the path is outside the tree and its mounts
static void calls_tree_relative(const ScriptsCallsCtx *args)
{
    const char *const path =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (path == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.path-not-string"));
        return;
    }
    if (args->tree == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-project-open"));
        return;
    }
    char relative[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .path = path, .root = args->tree,
               .relative_out = relative);
    // a path outside the tree and its mounts comes back whole, with a top of its own
    if (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = relative) != 0ULL)
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)relative,
               .length = cellul.len(&(CatenaFinitaCfg){.src = relative, .cap = CLI_PATH_MAX_LEN}));
}

// the keychain's service of the plugin `id` into `path_out`, sized for CLI_NAME_MAX_LEN * 2: "plugin " and the id
EMBED_INLINE void calls_secret_service(const ScriptsCallsCtx *args)
{
    VerbaLinea service = {args->path_out, CLI_NAME_MAX_LEN * 2u, 0ULL};
    mmgr_line_put(&service, "plugin ");
    mmgr_line_put(&service, args->id);
    (void)mmgr_line_finish(&service);
}

// secrets.read(key): the secret that the plugin stored under `key` in the system's keychain, as a JSON string, null
// where it stored none
static void calls_secrets_read(const ScriptsCallsCtx *args)
{
    const char *const key =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (key == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.key-not-string"));
        return;
    }
    char service[CLI_NAME_MAX_LEN * 2u];
    EMBED_CALL(calls_secret_service, ScriptsCallsCtx, .id = args->id, .path_out = service);
    char secret[CLI_SCRIPTS_SECRET_MAX];
    if (!EMBED_CALL(cli_service_internal.keychain_read, CliServiceCtx, .service = service, .account = key,
                    .out = secret, .capacity = sizeof(secret)))
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)secret,
               .length = cellul.len(&(CatenaFinitaCfg){.src = secret, .cap = sizeof(secret)}));
}

// secrets.write(key, secret): the secret stored under `key` in the system's keychain, or forgotten where it is null,
// null after. The keychain refuses a secret past what it keeps, with the system's reason
static void calls_secrets_write(const ScriptsCallsCtx *args)
{
    const char *const key =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    const unsigned int node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = args->json, .array = args->args, .index = 1u);
    const int forgets = (node == CLI_JSON_NONE) || (args->json->node[node].type == CFG_JSON_NULL);
    const char *const secret = forgets ? NULL
                                       : EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                    .json_read = args->json, .node = node, .length_pointer = NULL);
    if (key == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.key-not-string"));
        return;
    }
    if (!forgets && (secret == NULL))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.secret-not-string-null"));
        return;
    }
    char service[CLI_NAME_MAX_LEN * 2u];
    EMBED_CALL(calls_secret_service, ScriptsCallsCtx, .id = args->id, .path_out = service);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int done = forgets ? EMBED_CALL(cli_err_msg_service_internal.keychain_forget, CliErrMsgServiceCtx,
                                          .service = service, .account = key, .err_msg = &err_msg)
                             : EMBED_CALL(cli_err_msg_service_internal.keychain_store, CliErrMsgServiceCtx,
                                          .service = service, .account = key, .secret = secret, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    if (!done)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
        return;
    }
    mmgr_line_put(args->answer, "null");
}

// the JSON of the place `index` of the call's args written on `out`, null where the call has no such place
EMBED_INLINE void calls_json(const ScriptsCallsCtx *args)
{
    const unsigned int node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = args->json, .array = args->args, .index = args->index);
    if (node == CLI_JSON_NONE)
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = args->json, .node = node,
               .out = args->answer, .indent = 0u, .sorted = 0);
}

// A JSON argument of the call written into a cell of the call's own, with its bytes into `size`. The cell takes twice
// the `size` bytes of the tree's texts, for the escapes that the writing adds. The cell, or NULL where no cell is free
// or the writing does not fit. The caller gives the cell back
static char *calls_json_alloc(const ScriptsCallsCtx *args, unsigned long long *size)
{
    const unsigned long long capacity = (args->size * 2ULL) + 64ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_cli_scripts_owner);
    VerbaLinea written = mmgr_line_over(text, (text != NULL) ? capacity : 0ULL);
    EMBED_CALL(calls_json, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = args->index,
               .answer = &written);
    *size = mmgr_line_ok(&written) ? written.at : 0ULL;
    if ((text != NULL) && !mmgr_line_ok(&written))
    {
        g_platform_guard->buf_release(text, g_cli_scripts_owner);
        return NULL;
    }
    return text;
}

// the path of the plugin's own settings into `path_out`, sized for CLI_PATH_MAX_LEN: plugin_settings/<id>.json in
// orior's own folder, which the sync of the settings carries. 1, or 0 with why in `answer` as a refusal
EMBED_INLINE int calls_settings_path(const ScriptsCallsCtx *args)
{
    char name[CLI_NAME_MAX_LEN + 8u];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, args->id);
    mmgr_line_put(&named, ".json");
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int found = (mmgr_line_finish(&named) != 0ULL) &&
                      EMBED_CALL(cli_scripts_internal.path, CliScriptsPathCtx, .leaf = "plugin_settings", .name = name,
                                 .path_out = args->path_out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    if (!found)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
    }
    return found;
}

// settings.read(): the plugin's own settings, as the JSON that the last settings.write wrote, null where it wrote none
static void calls_settings_read(const ScriptsCallsCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(calls_settings_path, ScriptsCallsCtx, .id = args->id, .path_out = path, .answer = args->answer))
    {
        return;
    }
    unsigned long long size = 0ULL;
    const char *const text = (const char *)EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                      .size_pointer = &size, .owner = g_cli_scripts_owner);
    if ((text == NULL) || (size == 0ULL))
    {
        mmgr_line_put(args->answer, "null");
        g_platform_guard->buf_release((void *)(embed_word)text, g_cli_scripts_owner);
        return;
    }
    // the file goes back as the tree writes it, so that a file that is no JSON never reaches the host
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = (size > CLI_SCRIPTS_FILE_MAX)
                                  ? CLI_JSON_NONE
                                  : EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = text, .size = size, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_scripts_owner);
    if (root == CLI_JSON_NONE)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message((size > CLI_SCRIPTS_FILE_MAX) ? "scripts-calls.file-too-large"
                                                                    : "scripts-calls.cannot-read-file"));
    }
    else
    {
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = &json, .node = root,
                   .out = args->answer, .indent = 0u, .sorted = 0);
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    }
    g_platform_guard->buf_release((void *)(embed_word)text, g_cli_scripts_owner);
}

// settings.write(values): the JSON `values` written whole as the plugin's own settings, null after
static void calls_settings_write(const ScriptsCallsCtx *args)
{
    char path[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(calls_settings_path, ScriptsCallsCtx, .id = args->id, .path_out = path, .answer = args->answer))
    {
        return;
    }
    unsigned long long length = 0ULL;
    char *const values = calls_json_alloc(
        &(ScriptsCallsCtx){.json = args->json, .args = args->args, .index = 0u, .size = args->json->used}, &length);
    const int written = (values != NULL) && EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx,
                                                       .path = path, .bytes = values, .size = length, .fresh = 1);
    g_platform_guard->buf_release(values, g_cli_scripts_owner);
    if (!written)
    {
        EMBED_CALL(
            calls_refused, ScriptsCallsCtx, .answer = args->answer,
            .why = cli_message((values == NULL) ? "scripts-calls.no-memory-call" : "scripts-calls.cannot-write-file"));
        return;
    }
    mmgr_line_put(args->answer, "null");
}

// One read of a view's text into a call's answer: the answer, and whether the text is in the bound of a call's file
typedef struct
{
    VerbaLinea *answer;
    int fit;
} ScriptsViewText;

// the text of a view written into the answer as a JSON string, where it is in the bound of a call's file
static void calls_editor_texted(const CliEachTextLengthCfg *args)
{
    ScriptsViewText *const text = (ScriptsViewText *)args->context;
    text->fit = (args->length <= CLI_SCRIPTS_FILE_MAX);
    if (text->fit)
    {
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = text->answer,
                   .text_bytes = (const unsigned char *)args->text, .length = args->length);
    }
}

// editor.text(path): the text of the tree's file `path` in the editor, saved or not, as a JSON string. The answer is
// null where no view holds the whole text of the file. Then the plugin reads the file with files.read
static void calls_editor_text(const ScriptsCallsCtx *args)
{
    const char *const name =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (name == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.path-not-string"));
        return;
    }
    char key[CLI_PATH_MAX_LEN + sizeof(CLI_VIEW_KEY_HEAD)];
    VerbaLinea keyed = {key, sizeof(key), 0ULL};
    mmgr_line_put(&keyed, CLI_VIEW_KEY_HEAD);
    mmgr_line_put(&keyed, name);
    ScriptsViewText text = {args->answer, 1};
    const int held =
        (mmgr_line_finish(&keyed) != 0ULL) && EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = key,
                                                         .each = calls_editor_texted, .context = &text);
    if (!held)
    {
        mmgr_line_put(args->answer, "null");
    }
    else if (!text.fit)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.file-too-large"));
    }
}

// editor.active(): the path of the file on display as a JSON string, from the tree's top, with `/` between its
// folders. The answer is null where no file shows
static void calls_editor_active(const ScriptsCallsCtx *args)
{
    const int displayed = cli_view_displayed();
    char path[CLI_PATH_MAX_LEN];
    if ((displayed < 0) || !cli_view_path_at(&(CliViewAtCfg){.at = (unsigned int)displayed, .path_out = path}) ||
        (path[0] == '\0'))
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN}));
}

// browse(address): the address opened in the reader's browser, null after. The call opens only an address of http or
// https with a host, as a request of a file of requests takes it apart
static void calls_browse(const ScriptsCallsCtx *args)
{
    const char *const address =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (address == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.address-not-string"));
        return;
    }
    CliRequestsAddress *const parts =
        (CliRequestsAddress *)g_platform_guard->temporary_buf_alloc(sizeof(CliRequestsAddress), g_cli_scripts_owner);
    if (parts == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-memory-call"));
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int opened = EMBED_CALL(cli_requests_err_msg_url_internal.address, CliRequestsErrMsgUrlCtx,
                                  .err_msg = &err_msg, .url = address, .address = parts) &&
                       EMBED_CALL(cli_report_err_msg.open_url, CliReportErrMsgCfg, .err_msg = &err_msg, .url = address);
    g_platform_guard->buf_release(parts, g_cli_scripts_owner);
    (void)mmgr_line_finish(&err_msg);
    if (!opened)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
        return;
    }
    mmgr_line_put(args->answer, "null");
}

// git.ignored(path): true where git ignores the whole path `path` in the tree, else false. A tree that git does not
// read ignores no path
static void calls_git_ignored(const ScriptsCallsCtx *args)
{
    const char *const path =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (path == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.path-not-string"));
        return;
    }
    if (args->tree == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.no-project-open"));
        return;
    }
    const char *const paths[1] = {path};
    unsigned char ignored = 0u;
    EMBED_CALL(cli_files_root_paths.ignored_read, CliFilesRootPathsCfg, .root = args->tree, .paths = paths, .count = 1u,
               .ignored = &ignored);
    mmgr_line_put(args->answer, (ignored != 0u) ? "true" : "false");
}

// The path that is the call's first argument, NULL with the call refused where it is no string or does not fit in
// CLI_PATH_MAX_LEN
static const char *calls_path(const ScriptsCallsCtx *args)
{
    const char *const path =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    if (path == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.path-not-string"));
        return NULL;
    }
    if (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN}) >= CLI_PATH_MAX_LEN)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "files.path-too-long",
                                         .out = &err_msg,
                                         .names = (const char *const[]){"path"},
                                         .values = (const char *const[]){path},
                                         .count = 1u});
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
        return NULL;
    }
    return path;
}

// open(path, line, col): the file `path` opened in the editor, null after. The path is a whole path in the tree or a
// path from its top. The cursor goes to the line `line` and the column `col`, each from 0, and 0 where a number is
// absent. The window opens the file at its next step, and a later open takes the place of an open that waits
static void calls_open(const ScriptsCallsCtx *args)
{
    const char *const path = calls_path(args);
    if (path == NULL)
    {
        return;
    }
    ScriptsCallsJob call = {.path = path};
    if (!calls_number(&(ScriptsCallsCtx){.json = args->json, .args = args->args, .index = 1u}, &call.place.line))
    {
        call.place.line = 0ULL;
    }
    if (!calls_number(&(ScriptsCallsCtx){.json = args->json, .args = args->args, .index = 2u}, &call.place.col))
    {
        call.place.col = 0ULL;
    }
    cli_job_ring_run(&s_calls_jobs, calls_open_put_job, &call);
    if (call.woken != NULL)
    {
        call.woken();
    }
    mmgr_line_put(args->answer, "null");
}

// what calls_member_line finds: the member's line kept, a member that is no string, and a line past the room
#define CLI_SCRIPTS_LINE_KEPT 0u
#define CLI_SCRIPTS_LINE_NOT_STRING 1u
#define CLI_SCRIPTS_LINE_TOO_LONG 2u

// The member `name` of the object `object` of `json`, a string or absent, into `out` of `capacity` bytes. The call
// keeps the string to its first line end, and an absent member is empty. The result is CLI_SCRIPTS_LINE_KEPT, or
// what stops the copy
static unsigned int calls_member_line(const CliJson *json, unsigned int object, const char *name, char *out,
                                      unsigned long long capacity)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    unsigned long long length = 0ULL;
    const char *const text = (member == CLI_JSON_NONE)
                                 ? ""
                                 : EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                              .json_read = json, .node = member, .length_pointer = &length);
    if (text == NULL)
    {
        return CLI_SCRIPTS_LINE_NOT_STRING;
    }
    const char *const end =
        (length != 0ULL) ? memor.chr(&(MemoriaCfg){.src = text, .val = '\n', .bytes = (embed_word)length}) : NULL;
    // Explicit cast reads the distance from the text to its line end, which is not negative, as a count of bytes
    const unsigned long long line_length = (end != NULL) ? (unsigned long long)(end - text) : length;
    if (line_length >= capacity)
    {
        return CLI_SCRIPTS_LINE_TOO_LONG;
    }
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = (embed_word)line_length});
    out[line_length] = '\0';
    return CLI_SCRIPTS_LINE_KEPT;
}

// One mark of marks.set read out of the item `item` of `json` into `mark`. Its member `line` is a whole number, and
// its member `text` is a string or absent. The mark keeps the text to its first line end. NULL, or the message's id
// of why the call refuses the mark
static const char *calls_mark_read(const CliJson *json, unsigned int item, CliScriptsMark *mark)
{
    if (!calls_node_number(json,
                           EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = item, .name = "line"),
                           &mark->line))
    {
        return "scripts-calls.mark-line-not-number";
    }
    const unsigned int kept = calls_member_line(json, item, "text", mark->text, sizeof(mark->text));
    if (kept == CLI_SCRIPTS_LINE_NOT_STRING)
    {
        return "scripts-calls.mark-text-not-string";
    }
    return (kept == CLI_SCRIPTS_LINE_TOO_LONG) ? "scripts-calls.mark-text-too-long" : NULL;
}

// marks.set(path, marks): the plugin's marks on the file `path`, a path from the tree's top, null after. Each mark is
// {line, text}, its line from 0. The marks take the place of the plugin's last marks on the file, and no marks take
// them out. The window draws each mark's sign in the gutter and its text after the line's end
static void calls_marks_set(const ScriptsCallsCtx *args)
{
    const char *const path = calls_path(args);
    if (path == NULL)
    {
        return;
    }
    const unsigned int list = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                         .json_read = args->json, .array = args->args, .index = 1u);
    const int is_array = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                                    .node = list, .type = CFG_JSON_ARRAY);
    const unsigned int count = is_array ? args->json->node[list].count : 0u;
    const char *refused = is_array ? NULL : "scripts-calls.marks-not-array";
    refused = ((refused == NULL) && (count > CLI_SCRIPTS_MARKS)) ? "scripts-calls.too-many-marks" : refused;
    CliScriptsMark *const marks = ((refused == NULL) && (count != 0u))
                                      ? g_platform_guard->temporary_buf_alloc(
                                            (unsigned long long)count * sizeof(CliScriptsMark), g_cli_scripts_owner)
                                      : NULL;
    refused = ((refused == NULL) && (count != 0u) && (marks == NULL)) ? "scripts-calls.no-memory-call" : refused;
    unsigned int item = (refused == NULL) ? args->json->node[list].first : CLI_JSON_NONE;
    unsigned int at = 0u;
    while ((refused == NULL) && (at < count))
    {
        refused = calls_mark_read(args->json, item, &marks[at]);
        item = args->json->node[item].next;
        at += 1u;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (refused != NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = cli_message(refused));
    }
    else if (!cli_scripts_marks_set(&(CliScriptsMarksCfg){
                 .id = args->id, .path = path, .marks = marks, .count = count, .err_msg = &err_msg}))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
    }
    else
    {
        ScriptsCallsJob call = {.woken = NULL};
        cli_job_ring_run(&s_calls_jobs, calls_woken_read_job, &call);
        if (call.woken != NULL)
        {
            call.woken();
        }
        mmgr_line_put(args->answer, "null");
    }
    g_platform_guard->buf_release(marks, g_cli_scripts_owner);
}

// Whether `text` is a color as #rrggbb or #rrggbbaa, in hex digits of either case
EMBED_INLINE int calls_color(const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_SCRIPTS_ACCENT});
    const unsigned long long digits =
        (text[0] == '#')
            ? cellul.span(&(CatenaFinitaCfg){.src = text + 1, .cap = length - 1ULL, .other = "0123456789abcdefABCDEF"})
            : 0ULL;
    return (digits == (length - 1ULL)) && ((digits == 6ULL) || (digits == 8ULL));
}

// chrome.set({badge, accent}): the plugin's chrome, null after. The badge is one line of text, which the status bar
// shows as an item before the memory reading. The accent is a color as #rrggbb or #rrggbbaa, which takes the place of
// the window's accent. Each is absent or empty for none, and a chrome with neither takes the plugin's last out
static void calls_chrome_set(const ScriptsCallsCtx *args)
{
    const unsigned int object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = args->json, .array = args->args, .index = 0u);
    ScriptsChrome chrome;
    memor.set(&(MemoriaCfg){.dst = &chrome, .val = 0, .bytes = sizeof(chrome)});
    VerbaLinea id = {chrome.id, sizeof(chrome.id), 0ULL};
    mmgr_line_put(&id, args->id);
    (void)mmgr_line_finish(&id);
    const char *refused = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                                     .node = object, .type = CFG_JSON_OBJECT)
                              ? NULL
                              : "scripts-calls.chrome-not-object";
    const unsigned int badge = (refused == NULL)
                                   ? calls_member_line(args->json, object, "badge", chrome.badge, sizeof(chrome.badge))
                                   : CLI_SCRIPTS_LINE_KEPT;
    refused = (badge == CLI_SCRIPTS_LINE_NOT_STRING) ? "scripts-calls.badge-not-string" : refused;
    refused = (badge == CLI_SCRIPTS_LINE_TOO_LONG) ? "scripts-calls.badge-too-long" : refused;
    const unsigned int accent =
        (refused == NULL) ? calls_member_line(args->json, object, "accent", chrome.accent, sizeof(chrome.accent))
                          : CLI_SCRIPTS_LINE_KEPT;
    const int colored = (accent == CLI_SCRIPTS_LINE_KEPT) && ((chrome.accent[0] == '\0') || calls_color(chrome.accent));
    refused = ((refused == NULL) && !colored) ? "scripts-calls.accent-not-color" : refused;
    ScriptsCallsJob call = {.chrome = &chrome};
    if (refused == NULL)
    {
        cli_job_ring_run(&s_calls_jobs, calls_chrome_put_job, &call);
        refused = call.result ? NULL : "scripts-calls.too-many-chromes";
    }
    if (refused != NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = cli_message(refused));
        return;
    }
    if (call.woken != NULL)
    {
        call.woken();
    }
    mmgr_line_put(args->answer, "null");
}

// One refusal of panels.show: the message's id, and the member that the message names
typedef struct
{
    const char *id;
    const char *member;
} ScriptsPanelRefused;

// the answer of the refusal `refused`, with its member in the place of {member} in the message
static void calls_panel_refused(const ScriptsCallsCtx *args, const ScriptsPanelRefused *refused)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = refused->id,
                                     .out = &err_msg,
                                     .names = (const char *const[]){"member"},
                                     .values = (const char *const[]){refused->member},
                                     .count = 1u});
    (void)mmgr_line_finish(&err_msg);
    EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
}

// The member `name` of `object` as one line into `out` of `capacity` bytes, and an absent member is empty. 1, or 0 with
// the refusal in `refused`
static int calls_panel_line(const CliJson *json, unsigned int object, const char *name, char *out,
                            unsigned long long capacity, ScriptsPanelRefused *refused)
{
    const unsigned int kept = calls_member_line(json, object, name, out, capacity);
    refused->member = name;
    refused->id = (kept == CLI_SCRIPTS_LINE_NOT_STRING) ? "scripts-calls.member-not-string"
                  : (kept == CLI_SCRIPTS_LINE_TOO_LONG) ? "scripts-calls.member-too-long"
                                                        : NULL;
    return refused->id == NULL;
}

// The member `value` of `object` written as JSON into `out` of CLI_SCRIPTS_PANEL_VALUE bytes, and an absent member is
// empty. 1, or 0 with the refusal in `refused` where the JSON does not fit
static int calls_panel_value(const CliJson *json, unsigned int object, char *out, ScriptsPanelRefused *refused)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = "value");
    VerbaLinea line = {out, CLI_SCRIPTS_PANEL_VALUE, 0ULL};
    if (member != CLI_JSON_NONE)
    {
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = member,
                   .out = &line);
    }
    refused->member = "value";
    refused->id = (mmgr_line_ok(&line) && (line.at < CLI_SCRIPTS_PANEL_VALUE)) ? NULL : "scripts-calls.member-too-long";
    (void)mmgr_line_finish(&line);
    return refused->id == NULL;
}

// whether the member `name` of `object` is true
EMBED_INLINE int calls_panel_true(const CliJson *json, unsigned int object, const char *name)
{
    return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                         .object = object, .name = name),
                      .type = CFG_JSON_TRUE);
}

// whether the node `node` of `json` is an object. Where it is not, the refusal names `kind`
static int calls_panel_object(const CliJson *json, unsigned int node, const char *kind, ScriptsPanelRefused *refused)
{
    const int is_object = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                     .node = node, .type = CFG_JSON_OBJECT);
    refused->member = kind;
    refused->id = is_object ? NULL : "scripts-calls.member-not-object";
    return is_object;
}

// The member `name` of `object`: absent, or a list of `most` items at most. Its first item goes into `first`, and its
// count into `count`, 0 where it is absent. 1, or 0 with the refusal in `refused`
static int calls_panel_list(const CliJson *json, unsigned int object, const char *name, unsigned int most,
                            unsigned int *first, unsigned int *count, ScriptsPanelRefused *refused)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    const int is_array =
        (member != CLI_JSON_NONE) && EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                .json_read = json, .node = member, .type = CFG_JSON_ARRAY);
    *count = is_array ? json->node[member].count : 0u;
    *first = is_array ? json->node[member].first : CLI_JSON_NONE;
    refused->member = name;
    refused->id = ((member != CLI_JSON_NONE) && !is_array) ? "scripts-calls.member-not-array"
                  : (*count > most)                        ? "scripts-calls.member-too-many"
                                                           : NULL;
    return refused->id == NULL;
}

// One tab or action of panels.show read out of the item `item` of `json` into `part`, an object of `kind`: 1, or 0
// with the refusal in `refused`. Its label, its command and its value, and for a tab whether the plugin chose it
static int calls_panel_part(const CliJson *json, unsigned int item, const char *kind, CliScriptsPanelPart *part,
                            ScriptsPanelRefused *refused)
{
    memor.set(&(MemoriaCfg){.dst = part, .val = 0, .bytes = sizeof(*part)});
    if (!calls_panel_object(json, item, kind, refused))
    {
        return 0;
    }
    part->chosen = calls_panel_true(json, item, "chosen");
    return calls_panel_line(json, item, "label", part->label, sizeof(part->label), refused) &&
           calls_panel_line(json, item, "command", part->command, sizeof(part->command), refused) &&
           calls_panel_value(json, item, part->value, refused);
}

// One row of panels.show read out of the item `item` of `json` into `row`: 1, or 0 with the refusal in `refused`. Its
// type is heading, item or field, and an item where it is absent
static int calls_panel_row(const CliJson *json, unsigned int item, CliScriptsPanelRow *row,
                           ScriptsPanelRefused *refused)
{
    memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
    char type[CLI_NAME_MAX_LEN];
    if (!calls_panel_object(json, item, "row", refused) ||
        !calls_panel_line(json, item, "type", type, sizeof(type), refused))
    {
        return 0;
    }
    const int heading = cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "heading", .cap = sizeof(type)});
    const int field = cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "field", .cap = sizeof(type)});
    if (!heading && !field && (type[0] != '\0') &&
        !cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "item", .cap = sizeof(type)}))
    {
        refused->id = "scripts-calls.row-type-unknown";
        return 0;
    }
    row->type = heading ? CLI_SCRIPTS_ROW_HEADING : (field ? CLI_SCRIPTS_ROW_FIELD : CLI_SCRIPTS_ROW_ITEM);
    row->failed = calls_panel_true(json, item, "failed");
    row->secret = calls_panel_true(json, item, "secret");
    return calls_panel_line(json, item, "name", row->name, sizeof(row->name), refused) &&
           calls_panel_line(json, item, "status", row->status, sizeof(row->status), refused) &&
           calls_panel_line(json, item, "detail", row->detail, sizeof(row->detail), refused) &&
           calls_panel_line(json, item, "command", row->command, sizeof(row->command), refused) &&
           calls_panel_value(json, item, row->value, refused);
}

// The tabs or the actions of panels.show, `count` items from `first`, read into `parts`: 1, or 0 with the refusal in
// `refused`
static int calls_panel_parts(const CliJson *json, unsigned int first, unsigned int count, const char *kind,
                             CliScriptsPanelPart *parts, ScriptsPanelRefused *refused)
{
    unsigned int item = first;
    int read = 1;
    for (unsigned int at = 0u; read && (at < count); at += 1u)
    {
        read = calls_panel_part(json, item, kind, &parts[at], refused);
        item = json->node[item].next;
    }
    return read;
}

// the panel's id, the string at the place 0 of the call's args, into `panel`: 1, or 0 with the refusal in `refused`
static int calls_panel_id(const ScriptsCallsCtx *args, char *panel, ScriptsPanelRefused *refused)
{
    const char *const text =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    const unsigned long long length =
        (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_NAME_MAX_LEN}) : 0ULL;
    refused->member = "id";
    refused->id = (text == NULL)                 ? "scripts-calls.member-not-string"
                  : (length >= CLI_NAME_MAX_LEN) ? "scripts-calls.member-too-long"
                                                 : NULL;
    if (refused->id == NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = panel, .src = text, .bytes = (embed_word)length + 1u});
    }
    return refused->id == NULL;
}

// the window woken after a call that moved what it draws
static void calls_window_woken(void)
{
    ScriptsCallsJob call = {.woken = NULL};
    cli_job_ring_run(&s_calls_jobs, calls_woken_read_job, &call);
    if (call.woken != NULL)
    {
        call.woken();
    }
}

// panels.show(panel, {title, tabs, actions, rows}): the plugin's panel `panel` shown in the Plugins tool, null after.
// The tabs and the actions are {label, command, value}, and the head lights a tab with chosen true. A row is {type,
// name, status, detail, failed, secret, command, value}, its type heading, item or field. A field's name is its key,
// its status its label and its detail its text, which the reader types. A press sends the command, the value and the
// panel's fields to the handler of commands.on. The show takes the whole place of the panel's last show
static void calls_panels_show(const ScriptsCallsCtx *args)
{
    char panel[CLI_NAME_MAX_LEN];
    char title[CLI_SCRIPTS_PANEL_TITLE];
    CliScriptsPanelPart tabs[CLI_SCRIPTS_PANEL_PARTS];
    CliScriptsPanelPart actions[CLI_SCRIPTS_PANEL_PARTS];
    unsigned int tab_first = CLI_JSON_NONE;
    unsigned int tab_count = 0u;
    unsigned int action_first = CLI_JSON_NONE;
    unsigned int action_count = 0u;
    unsigned int row_first = CLI_JSON_NONE;
    unsigned int row_count = 0u;
    ScriptsPanelRefused refused = {NULL, ""};
    const unsigned int object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = args->json, .array = args->args, .index = 1u);
    const int read =
        calls_panel_id(args, panel, &refused) && calls_panel_object(args->json, object, "panel", &refused) &&
        calls_panel_line(args->json, object, "title", title, sizeof(title), &refused) &&
        calls_panel_list(args->json, object, "tabs", CLI_SCRIPTS_PANEL_PARTS, &tab_first, &tab_count, &refused) &&
        calls_panel_list(args->json, object, "actions", CLI_SCRIPTS_PANEL_PARTS, &action_first, &action_count,
                         &refused) &&
        calls_panel_list(args->json, object, "rows", CLI_SCRIPTS_PANEL_ROWS, &row_first, &row_count, &refused) &&
        calls_panel_parts(args->json, tab_first, tab_count, "tab", tabs, &refused) &&
        calls_panel_parts(args->json, action_first, action_count, "action", actions, &refused);
    CliScriptsPanelRow *const rows =
        (read && (row_count != 0u))
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)row_count * sizeof(CliScriptsPanelRow),
                                                    g_cli_scripts_owner)
            : NULL;
    int whole = read;
    if (whole && (row_count != 0u) && (rows == NULL))
    {
        refused = (ScriptsPanelRefused){"scripts-calls.no-memory-call", ""};
        whole = 0;
    }
    unsigned int item = row_first;
    for (unsigned int at = 0u; whole && (at < row_count); at += 1u)
    {
        whole = calls_panel_row(args->json, item, &rows[at], &refused);
        item = args->json->node[item].next;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!whole)
    {
        calls_panel_refused(args, &refused);
    }
    else if (!cli_scripts_panels_show(&(CliScriptsPanelsCfg){.id = args->id,
                                                             .panel = panel,
                                                             .title = title,
                                                             .tabs = tabs,
                                                             .tab_count = tab_count,
                                                             .actions = actions,
                                                             .action_count = action_count,
                                                             .rows = rows,
                                                             .row_count = row_count,
                                                             .err_msg = &err_msg}))
    {
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = why);
    }
    else
    {
        calls_window_woken();
        mmgr_line_put(args->answer, "null");
    }
    g_platform_guard->buf_release(rows, g_cli_scripts_owner);
}

// panels.hide(panel): the plugin's panel `panel` hidden, where it shows, null after
static void calls_panels_hide(const ScriptsCallsCtx *args)
{
    char panel[CLI_NAME_MAX_LEN];
    ScriptsPanelRefused refused = {NULL, ""};
    if (!calls_panel_id(args, panel, &refused))
    {
        calls_panel_refused(args, &refused);
        return;
    }
    cli_scripts_panels_hide(&(CliScriptsPanelsCfg){.id = args->id, .panel = panel});
    calls_window_woken();
    mmgr_line_put(args->answer, "null");
}

// The member `name` of the request `object` as a string, with its bytes into `length`. `absent` where the request has
// no such member, and NULL where the member is not a string
static const char *calls_request_string(const CliJson *json, unsigned int object, const char *name, const char *absent,
                                        unsigned long long *length)
{
    const unsigned int node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                         .object = object, .name = name);
    *length = 0ULL;
    if ((node == CLI_JSON_NONE) && (absent != NULL))
    {
        *length = cellul.len(&(CatenaFinitaCfg){.src = absent, .cap = CLI_NAME_MAX_LEN});
        return absent;
    }
    return EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json, .node = node,
                      .length_pointer = length);
}

// net.request({url, method, headers, body}): the request sent from impero, with its redirects followed. The method is
// GET where the request gives none, and the body is empty. Each header's value is a string. The answer goes back as
// the window reads one, with its status, its headers and its body. The call refuses an answer that does not fit in
// one answer, and never cuts it
static void calls_net_request(const ScriptsCallsCtx *args)
{
    const CliJson *const json = args->json;
    const unsigned int object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = json, .array = args->args, .index = 0u);
    const char *refused = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                     .node = object, .type = CFG_JSON_OBJECT)
                              ? NULL
                              : "scripts-calls.request-not-object";
    unsigned long long url_length = 0ULL;
    unsigned long long method_length = 0ULL;
    unsigned long long body_length = 0ULL;
    const char *const url = (refused == NULL) ? calls_request_string(json, object, "url", NULL, &url_length) : NULL;
    refused = ((refused == NULL) && (url == NULL)) ? "scripts-calls.address-not-string" : refused;
    const char *const method =
        (refused == NULL) ? calls_request_string(json, object, "method", "GET", &method_length) : NULL;
    refused = ((refused == NULL) && (method == NULL)) ? "scripts-calls.no-method" : refused;
    const char *const body = (refused == NULL) ? calls_request_string(json, object, "body", "", &body_length) : NULL;
    refused = ((refused == NULL) && (body == NULL)) ? "scripts-calls.body-not-string" : refused;
    const unsigned int headers = (refused == NULL) ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                                .json_read = json, .object = object, .name = "headers")
                                                   : CLI_JSON_NONE;
    const int has_headers = (headers != CLI_JSON_NONE);
    refused = (has_headers && !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                          .node = headers, .type = CFG_JSON_OBJECT))
                  ? "scripts-calls.headers-not-object"
                  : refused;
    const unsigned int count = ((refused == NULL) && has_headers) ? json->node[headers].count : 0u;
    refused = (count > CLI_REQUESTS_HEADERS) ? "scripts-calls.too-many-headers" : refused;
    const char *header_name[CLI_REQUESTS_HEADERS];
    const char *header_value[CLI_REQUESTS_HEADERS];
    unsigned int member = ((refused == NULL) && has_headers) ? json->node[headers].first : CLI_JSON_NONE;
    unsigned int at = 0u;
    while ((refused == NULL) && (at < count))
    {
        header_name[at] = json->text + json->node[member].key;
        header_value[at] = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                      .json_read = json, .node = member, .length_pointer = NULL);
        refused = (header_value[at] == NULL) ? "scripts-calls.header-not-string" : NULL;
        member = json->node[member].next;
        at += 1u;
    }
    if (refused != NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer, .why = cli_message(refused));
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long before = args->answer->at;
    const int answered = EMBED_CALL(cli_requests_send_table.sent, CliRequestsSendCfg, .method = method, .url = url,
                                    .header_name = header_name, .header_value = header_value, .headers = count,
                                    .body = body, .body_size = body_length, .out = args->answer, .err_msg = &err_msg);
    if (answered && mmgr_line_ok(args->answer))
    {
        return;
    }
    args->answer->at = before;
    if (!answered)
    {
        (void)mmgr_line_finish(&err_msg);
    }
    EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
               .why = answered ? cli_message("scripts-calls.net-answer-too-large") : why);
}

// theme.colors(): the window answers it at its next step with the colors of its palette (calls_window_held). This
// answer goes back only where the call cannot wait for the window, and it is null
static void calls_theme_colors(const ScriptsCallsCtx *args)
{
    mmgr_line_put(args->answer, "null");
}

// server.start(options, words): the plugin's server started at the tree's top, with the JSON `options` as its first
// options. The strings of `words` come before the words of its plugin.json. Its messages go to the plugin's host
static void calls_server_start(const ScriptsCallsCtx *args)
{
    unsigned long long length = 0ULL;
    char *const options = calls_json_alloc(
        &(ScriptsCallsCtx){.json = args->json, .args = args->args, .index = 0u, .size = args->json->used}, &length);
    const unsigned int words = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = args->args, .index = 1u);
    const char *first[CLI_SCRIPTS_SERVER_WORDS];
    unsigned int firsts = 0u;
    int more = 1;
    while (more && (firsts < CLI_SCRIPTS_SERVER_WORDS))
    {
        first[firsts] =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = words, .index = firsts),
                       .length_pointer = NULL);
        // the words end at the first item that is no string
        more = first[firsts] != NULL;
        firsts += more ? 1u : 0u;
    }
    CliServersSink sink = cli_servers_problems_sink(&(CliServersProblemsCfg){.root = args->tree});
    sink.emit = cli_scripts_server_emit;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int started = (args->tree != NULL) && (options != NULL) &&
                        EMBED_CALL(cli_servers_plugin_start_table.plugin_start, CliServersRootSinkCfg,
                                   .root = args->tree, .sink = &sink, .err_msg = &err_msg, .id = args->id,
                                   .options = options, .length = length, .first_characters = first, .firsts = firsts);
    g_platform_guard->buf_release(options, g_cli_scripts_owner);
    (void)mmgr_line_finish(&err_msg);
    if (started)
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
               .why = (args->tree == NULL) ? cli_message("scripts-calls.no-project-open") : why);
}

// server.stop(): the plugin's server stopped, where it runs
static void calls_server_stop(const ScriptsCallsCtx *args)
{
    EMBED_CALL(cli_servers_root_sink.plugin_stop, CliServersRootSinkCfg, .id = args->id);
    mmgr_line_put(args->answer, "null");
}

// server.request(method, params) and server.notify(method, params): a request to the plugin's server, its result the
// call's answer, or a notification, null after
EMBED_INLINE void calls_server_sent(const ScriptsCallsCtx *args)
{
    const char *const method =
        EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = args->args, .index = 0u);
    unsigned long long length = 0ULL;
    char *const params = calls_json_alloc(
        &(ScriptsCallsCtx){.json = args->json, .args = args->args, .index = 1u, .size = args->json->used}, &length);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned long long before = args->answer->at;
    const int sent =
        (method != NULL) && (params != NULL) &&
        (args->asks_answer ? EMBED_CALL(cli_servers_err_msg.plugin_request, CliServersErrMsgCfg, .err_msg = &err_msg,
                                        .id = args->id, .length = length, .method = method, .params = params,
                                        .wait = CLI_SCRIPTS_SERVER_WAIT_MS, .result = args->answer)
                           : EMBED_CALL(cli_servers_err_msg.plugin_notify, CliServersErrMsgCfg, .err_msg = &err_msg,
                                        .id = args->id, .length = length, .method = method, .params = params));
    g_platform_guard->buf_release(params, g_cli_scripts_owner);
    (void)mmgr_line_finish(&err_msg);
    if (sent && args->asks_answer && (args->answer->at == before))
    {
        mmgr_line_put(args->answer, "null");
    }
    else if (sent && !args->asks_answer)
    {
        mmgr_line_put(args->answer, "null");
    }
    else if (!sent)
    {
        args->answer->at = before;
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = (method == NULL) ? cli_message("scripts-calls.no-method") : why);
    }
}

static void calls_server_request(const ScriptsCallsCtx *args)
{
    EMBED_CALL(calls_server_sent, ScriptsCallsCtx, .id = args->id, .json = args->json, .args = args->args,
               .answer = args->answer, .asks_answer = 1);
}

static void calls_server_notify(const ScriptsCallsCtx *args)
{
    EMBED_CALL(calls_server_sent, ScriptsCallsCtx, .id = args->id, .json = args->json, .args = args->args,
               .answer = args->answer, .asks_answer = 0);
}

// the calls of a plugin's programs, each given the call's plugin, host, tree, args and answer (scripts_processes.c)
static void calls_process_start(const ScriptsCallsCtx *args)
{
    cli_scripts_process_start(&(CliScriptsProcessCtx){.id = args->id,
                                                      .lsp = args->lsp,
                                                      .root = args->tree,
                                                      .json = args->json,
                                                      .args = args->args,
                                                      .answer = args->answer});
}

static void calls_process_write(const ScriptsCallsCtx *args)
{
    cli_scripts_process_write(&(CliScriptsProcessCtx){
        .id = args->id, .lsp = args->lsp, .json = args->json, .args = args->args, .answer = args->answer});
}

static void calls_process_close(const ScriptsCallsCtx *args)
{
    cli_scripts_process_close(&(CliScriptsProcessCtx){
        .id = args->id, .lsp = args->lsp, .json = args->json, .args = args->args, .answer = args->answer});
}

static void calls_process_kill(const ScriptsCallsCtx *args)
{
    cli_scripts_process_kill(&(CliScriptsProcessCtx){
        .id = args->id, .lsp = args->lsp, .json = args->json, .args = args->args, .answer = args->answer});
}

// what the right's list of an entry must name: the first argument of the call, or the host of its url
#define CLI_SCRIPTS_TARGETS_FIRST 1
#define CLI_SCRIPTS_TARGETS_HOST 2

// where an entry runs: at once on the host's thread, on a thread of its own, or on the window's thread at its next step
#define CLI_SCRIPTS_RUNS_AT_ONCE 0
#define CLI_SCRIPTS_RUNS_THREAD 1
#define CLI_SCRIPTS_RUNS_WINDOW 2

// One entry of the calls: its name, the right that it needs, and what it does. Then where it runs. An entry that
// waits on a server runs on a thread of its own, and an entry that reads the window waits for the window. Each of them
// answers the host later. Last, what the right's list must name: nothing, the first argument, or the host of the first
// argument's url. An entry of a right that names nothing holds itself to the list
typedef struct
{
    const char *name;
    unsigned int right;
    void (*run)(const ScriptsCallsCtx *args);
    int later;
    int targeted;
} ScriptsCallEntry;

static const ScriptsCallEntry s_calls[] = {
    {"files.read", CLI_SCRIPTS_READS, calls_files_read, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"files.write", CLI_SCRIPTS_WRITES, calls_files_write, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"server.start", CLI_SCRIPTS_NO_RIGHT, calls_server_start, CLI_SCRIPTS_RUNS_THREAD, 0},
    {"server.stop", CLI_SCRIPTS_NO_RIGHT, calls_server_stop, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"server.request", CLI_SCRIPTS_NO_RIGHT, calls_server_request, CLI_SCRIPTS_RUNS_THREAD, 0},
    {"server.notify", CLI_SCRIPTS_NO_RIGHT, calls_server_notify, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"tree.files", CLI_SCRIPTS_READS, calls_tree_files, CLI_SCRIPTS_RUNS_THREAD, 0},
    {"tree.relative", CLI_SCRIPTS_NO_RIGHT, calls_tree_relative, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"secrets.read", CLI_SCRIPTS_SECRETS, calls_secrets_read, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"secrets.write", CLI_SCRIPTS_SECRETS, calls_secrets_write, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"settings.read", CLI_SCRIPTS_NO_RIGHT, calls_settings_read, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"settings.write", CLI_SCRIPTS_NO_RIGHT, calls_settings_write, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"browse", CLI_SCRIPTS_NO_RIGHT, calls_browse, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"editor.text", CLI_SCRIPTS_READS, calls_editor_text, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"editor.active", CLI_SCRIPTS_NO_RIGHT, calls_editor_active, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"git.ignored", CLI_SCRIPTS_NO_RIGHT, calls_git_ignored, CLI_SCRIPTS_RUNS_THREAD, 0},
    {"open", CLI_SCRIPTS_NO_RIGHT, calls_open, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"theme.colors", CLI_SCRIPTS_NO_RIGHT, calls_theme_colors, CLI_SCRIPTS_RUNS_WINDOW, 0},
    {"marks.set", CLI_SCRIPTS_NO_RIGHT, calls_marks_set, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"chrome.set", CLI_SCRIPTS_NO_RIGHT, calls_chrome_set, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"panels.show", CLI_SCRIPTS_NO_RIGHT, calls_panels_show, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"panels.hide", CLI_SCRIPTS_NO_RIGHT, calls_panels_hide, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"net.request", CLI_SCRIPTS_REACHES, calls_net_request, CLI_SCRIPTS_RUNS_THREAD, CLI_SCRIPTS_TARGETS_HOST},
    {"process.start", CLI_SCRIPTS_STARTS, calls_process_start, CLI_SCRIPTS_RUNS_AT_ONCE, CLI_SCRIPTS_TARGETS_FIRST},
    {"process.write", CLI_SCRIPTS_NO_RIGHT, calls_process_write, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"process.close", CLI_SCRIPTS_NO_RIGHT, calls_process_close, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
    {"process.kill", CLI_SCRIPTS_NO_RIGHT, calls_process_kill, CLI_SCRIPTS_RUNS_AT_ONCE, 0},
};

// The call put whole in the first free place of the calls that wait, as a job, with its server kept. 1, or 0 where no
// place is free
static int calls_held_added(const ScriptsCallsCtx *args, unsigned int right, const char *request, char *params)
{
    ScriptsHeld held = {CLI_SCRIPTS_HELD_WAITING, {0}, right, args->lsp, {0}, params, args->size};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = held.id, .src = args->id, .cap = CLI_NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = held.request, .src = request, .cap = sizeof(held.request)});
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = args->lsp);
    ScriptsCallsJob call = {NULL, NULL, 0u, &held, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_held_added_job, &call);
    if (!call.result)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = args->lsp);
    }
    return call.result;
}

// the call kept until the reader answers the right `right`: its params copied, the server kept, and the request left
// unanswered. 1, or 0 where no place or cell is free
EMBED_INLINE int calls_held(const ScriptsCallsCtx *args)
{
    const unsigned int right = args->right;
    char request[64];
    if ((args->size > CLI_SCRIPTS_HELD_PARAMS) || (args->lsp == NULL) ||
        !EMBED_CALL(cli_lsp.answer_later, CliLspCfg, .id = request, .capacity = sizeof(request)))
    {
        return 0;
    }
    char *const params = g_platform_guard->persistent_buf_alloc(args->size + 1ULL, g_cli_scripts_owner);
    if (params == NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = params, .src = args->params, .bytes = (embed_word)args->size});
    params[args->size] = '\0';
    if (!calls_held_added(args, right, request, params))
    {
        g_platform_guard->buf_release(params, g_cli_scripts_owner);
        return 0;
    }
    return 1;
}

// One call that runs on a thread of its own: the thread, the call's plugin, and the server that waits on its answer.
// Then the request's id as JSON, and the call's params in the cell of the record
typedef struct
{
    CliThread thread;
    char id[CLI_NAME_MAX_LEN];
    CliLsp *lsp;
    char request[64];
    unsigned long long size;
    char params[];
} ScriptsLater;

static void calls_later_run(void *context);

// the call run on a thread of its own: its params copied, the server kept, and the request left unanswered. 1, or 0
// where the call cannot wait, and the caller runs it at once
EMBED_INLINE int calls_later(const ScriptsCallsCtx *args)
{
    char request[64];
    if ((args->lsp == NULL) || !EMBED_CALL(cli_lsp.answer_later, CliLspCfg, .id = request, .capacity = sizeof(request)))
    {
        return 0;
    }
    // the answer of a refusal, its reason from the catalog
    char refusal[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea refusal_line = {refusal, sizeof(refusal), 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    ScriptsLater *const later = (ScriptsLater *)g_platform_guard->persistent_buf_alloc(
        sizeof(ScriptsLater) + args->size + 1ULL, g_cli_scripts_owner);
    if (later == NULL)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = &refusal_line,
                   .why = cli_message("scripts-calls.no-memory-call"));
        (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = args->lsp, .id = request,
                         .result = refusal, .size = refusal_line.at, .err_msg = &err_msg);
        return 1;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = later->id, .src = args->id, .cap = CLI_NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = later->request, .src = request, .cap = sizeof(later->request)});
    later->lsp = args->lsp;
    later->size = args->size;
    memor.cpy(&(MemoriaCfg){.dst = later->params, .src = args->params, .bytes = (embed_word)args->size});
    later->params[args->size] = '\0';
    later->thread = (CliThread){calls_later_run, later, 0u};
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = args->lsp);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &later->thread))
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = args->lsp);
        g_platform_guard->buf_release(later, g_cli_scripts_owner);
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = &refusal_line,
                   .why = cli_message("scripts-calls.no-thread-call"));
        (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = args->lsp, .id = request,
                         .result = refusal, .size = refusal_line.at, .err_msg = &err_msg);
    }
    return 1;
}

// The call kept until the window answers it, with the server kept and the request left unanswered. The window's thread
// wakes. 1, or 0 where the call cannot wait or CLI_SCRIPTS_HELD calls wait, and the caller runs it at once
EMBED_INLINE int calls_window_held(const ScriptsCallsCtx *args)
{
    ScriptsWindowAsk ask = {args->lsp, {0}};
    if ((args->lsp == NULL) ||
        !EMBED_CALL(cli_lsp.answer_later, CliLspCfg, .id = ask.request, .capacity = sizeof(ask.request)))
    {
        return 0;
    }
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = args->lsp);
    ScriptsCallsJob call = {.asks = &ask};
    cli_job_ring_run(&s_calls_jobs, calls_window_ask_put_job, &call);
    if (!call.result)
    {
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = args->lsp);
        char refusal[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea refusal_line = {refusal, sizeof(refusal), 0ULL};
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = &refusal_line,
                   .why = cli_message("scripts-calls.no-memory-call"));
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = args->lsp, .id = ask.request,
                         .result = refusal, .size = refusal_line.at, .err_msg = &err_msg);
        return 1;
    }
    if (call.woken != NULL)
    {
        call.woken();
    }
    return 1;
}

// The call run, its JSON already read with its root at `root`: its entry found, its right checked, and the entry run.
// 1 where the call's answer is in `answer`, and 0 where the call waits on the reader
EMBED_INLINE int calls_run(const ScriptsCallsCtx *args)
{
    const unsigned int root = args->root;
    const char *const name =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = root, .name = "name"),
                   .length_pointer = NULL);
    const unsigned int call_args = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = args->json, .object = root, .name = "args");
    unsigned int at = 0u;
    const unsigned int count = (unsigned int)(sizeof(s_calls) / sizeof(s_calls[0]));
    while ((name != NULL) && (at < count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_calls[at].name, .cap = CLI_NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if ((name == NULL) || (at == count))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.window-answers-no-such"));
        return 1;
    }
    const unsigned int right = s_calls[at].right;
    // the target of a right is the path, the host or the key of the call's first argument, or the host of its url
    char host[CLI_PATH_MAX_LEN];
    const int targeted = (right == CLI_SCRIPTS_NO_RIGHT) ? 0 : s_calls[at].targeted;
    const char *const target =
        (targeted == CLI_SCRIPTS_TARGETS_FIRST)
            ? EMBED_CALL(calls_string, ScriptsCallsCtx, .json = args->json, .args = call_args, .index = 0u)
        : (targeted == CLI_SCRIPTS_TARGETS_HOST) ? EMBED_CALL(calls_url_host, ScriptsCallsCtx, .json = args->json,
                                                              .args = call_args, .index = 0u, .path_out = host)
                                                 : NULL;
    if ((targeted == CLI_SCRIPTS_TARGETS_HOST) && (target == NULL))
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.address-not-string"));
        return 1;
    }
    if (right != CLI_SCRIPTS_NO_RIGHT)
    {
        const int named =
            !s_calls[at].targeted || ((target != NULL) && EMBED_CALL(cli_scripts_rights.named, CliScriptsRightsCfg,
                                                                     .id = args->id, .right = right, .name = target));
        const unsigned int answer =
            named ? EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg, .id = args->id, .right = right)
                  : CLI_SCRIPTS_REFUSED;
        if (!named)
        {
            EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                       .why = cli_message("scripts-calls.plugin-s-plugin-json"));
            return 1;
        }
        if (answer == CLI_SCRIPTS_REFUSED)
        {
            EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                       .why = cli_message("scripts-calls.user-refused-permission"));
            return 1;
        }
        if ((answer == CLI_SCRIPTS_UNASKED) && args->may_wait &&
            EMBED_CALL(calls_held, ScriptsCallsCtx, .id = args->id, .lsp = args->lsp, .params = args->params,
                       .size = args->size, .right = right))
        {
            return 0;
        }
        if (answer == CLI_SCRIPTS_UNASKED)
        {
            EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                       .why = cli_message("scripts-calls.user-did-not-answer"));
            return 1;
        }
    }
    if ((s_calls[at].later == CLI_SCRIPTS_RUNS_THREAD) && args->may_wait &&
        EMBED_CALL(calls_later, ScriptsCallsCtx, .id = args->id, .lsp = args->lsp, .params = args->params,
                   .size = args->size))
    {
        return 0;
    }
    if ((s_calls[at].later == CLI_SCRIPTS_RUNS_WINDOW) && args->may_wait &&
        EMBED_CALL(calls_window_held, ScriptsCallsCtx, .lsp = args->lsp))
    {
        return 0;
    }
    EMBED_CALL(s_calls[at].run, ScriptsCallsCtx, .id = args->id, .tree = args->tree, .lsp = args->lsp,
               .json = args->json, .args = call_args, .answer = args->answer);
    return 1;
}

// the call's params read into a tree and the call run: 1 where its answer is in `answer`, 0 where it waits
EMBED_INLINE int calls_read_run(const ScriptsCallsCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = args->params, .size = args->size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_scripts_owner);
    if (root == CLI_JSON_NONE)
    {
        EMBED_CALL(calls_refused, ScriptsCallsCtx, .answer = args->answer,
                   .why = cli_message("scripts-calls.call-not-json"));
        return 1;
    }
    // the call reads the tree's top once as it begins, and a set of the tree after that does not move it
    char tree[CLI_PATH_MAX_LEN];
    ScriptsCallsJob read = {NULL, tree, 0u, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_tree_job, &read);
    const int answered = EMBED_CALL(calls_run, ScriptsCallsCtx, .id = args->id, .tree = read.result ? tree : NULL,
                                    .lsp = args->lsp, .params = args->params, .size = args->size,
                                    .answer = args->answer, .json = &json, .root = root, .may_wait = args->may_wait);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    return answered;
}

// The thread of one call: the call run, its answer sent to the server that waits on it, and the record given back. No
// caller waits for the thread, and the call works in cells of the pool. Thus it holds a pass of the pool. Where the
// pool closed before the call began, the process ends, and the call does nothing
static void calls_later_run(void *context)
{
    ScriptsLater *const later = (ScriptsLater *)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    char *const answer_text = g_platform_guard->temporary_buf_alloc(CLI_LSP_ANSWERED, g_cli_scripts_owner);
    VerbaLinea answer = mmgr_line_over(answer_text, (answer_text != NULL) ? CLI_LSP_ANSWERED : 0ULL);
    (void)EMBED_CALL(calls_read_run, ScriptsCallsCtx, .id = later->id, .lsp = later->lsp, .params = later->params,
                     .size = later->size, .answer = &answer, .may_wait = 0);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = later->lsp, .id = later->request,
                     .result = answer_text, .size = mmgr_line_ok(&answer) ? answer.at : 0ULL, .err_msg = &err_msg);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = later->lsp);
    g_platform_guard->buf_release(answer_text, g_cli_scripts_owner);
    g_platform_guard->buf_release(later, g_cli_scripts_owner);
    platform_pool_pass_left(&pass);
}

void cli_scripts_call(const CliScriptsCallCtx *args)
{
    (void)EMBED_CALL(calls_read_run, ScriptsCallsCtx, .id = args->id, .lsp = args->lsp, .params = args->params,
                     .size = args->size, .answer = args->answer, .may_wait = 1);
}

void cli_scripts_set_tree(const CliScriptsTreeCfg *args)
{
    ScriptsCallsJob call = {args->root, NULL, 0u, NULL, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_tree_set_job, &call);
}

void cli_scripts_window_begin(const CliScriptsWindowCfg *args)
{
    ScriptsCallsJob call = {.woken = args->woken};
    cli_job_ring_run(&s_calls_jobs, calls_woken_set_job, &call);
}

unsigned int cli_scripts_window_colors_asked(void)
{
    ScriptsCallsJob call = {.at = 0u};
    cli_job_ring_run(&s_calls_jobs, calls_window_asks_counted_job, &call);
    return call.at;
}

void cli_scripts_window_colors_answered(const CliScriptsWindowCfg *args)
{
    ScriptsWindowAsk asks[CLI_SCRIPTS_HELD];
    ScriptsCallsJob call = {.asks = asks};
    cli_job_ring_run(&s_calls_jobs, calls_window_asks_taken_job, &call);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    for (unsigned int at = 0u; at < call.at; at += 1u)
    {
        err_msg.at = 0ULL;
        (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = asks[at].lsp,
                         .id = asks[at].request, .result = args->colors, .size = args->colors_length,
                         .err_msg = &err_msg);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = asks[at].lsp);
    }
}

int cli_scripts_window_chrome(const CliScriptsWindowCfg *args)
{
    ScriptsCallsJob call = {.badge_out = args->badge_out, .accent_out = args->accent_out};
    cli_job_ring_run(&s_calls_jobs, calls_chrome_taken_job, &call);
    return call.result;
}

int cli_scripts_window_opened(const CliScriptsWindowCfg *args)
{
    ScriptsCallsJob call = {.path_out = args->path_out};
    cli_job_ring_run(&s_calls_jobs, calls_open_taken_job, &call);
    *args->line_out = call.place.line;
    *args->column_out = call.place.col;
    return call.result;
}

// The question of the first call that waits shown, where none shows, on the window's thread. 1 where it shows now, 0
// where one showed before or no call waits
static int calls_question_picked(void)
{
    if (s_asking)
    {
        return 0;
    }
    ScriptsHeld picked;
    ScriptsCallsJob call = {NULL, NULL, 0u, &picked, NULL, 0u, 0};
    cli_job_ring_run(&s_calls_jobs, calls_question_picked_job, &call);
    if (call.result)
    {
        s_asking = 1;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_asking_id, .src = picked.id, .cap = CLI_NAME_MAX_LEN});
        s_asking_right = picked.right;
    }
    return s_asking;
}

// The call at the place `at` taken out where it waits for the right of the question, on the window's thread: 1 with it
// in `held_out`. A call for another right stays where it waits
static int calls_held_taken(unsigned int at, ScriptsHeld *held_out)
{
    ScriptsCallsJob call = {NULL, NULL, at, held_out, s_asking_id, s_asking_right, 0};
    cli_job_ring_run(&s_calls_jobs, calls_held_taken_job, &call);
    return call.result;
}

int cli_scripts_question(const CliScriptsQuestionCfg *args)
{
    if (!calls_question_picked())
    {
        return 0;
    }
    // the catalog IDs of the title and of the body of each right
    static const char *const s_titles[CLI_SCRIPTS_RIGHTS] = {
        "scripts-calls.right-reads", "scripts-calls.right-writes", "scripts-calls.right-reaches",
        "scripts-calls.right-secrets", "scripts-calls.right-starts"};
    static const char *const s_bodies[CLI_SCRIPTS_RIGHTS] = {
        "scripts-calls.right-reads-body", "scripts-calls.right-writes-body", "scripts-calls.right-reaches-body",
        "scripts-calls.right-secrets-body", "scripts-calls.right-starts-body"};
    cli_message_put(&(CliMessageCfg){.id = s_titles[s_asking_right],
                                     .out = args->title,
                                     .names = (const char *const[]){"plugin"},
                                     .values = (const char *const[]){s_asking_id},
                                     .count = 1u});
    cli_message_put(&(CliMessageCfg){.id = "scripts-calls.until-you-allow-each",
                                     .out = args->body,
                                     .names = (const char *const[]){"bodies"},
                                     .values = (const char *const[]){cli_message(s_bodies[s_asking_right])},
                                     .count = 1u});
    return 1;
}

void cli_scripts_question_answered(const CliScriptsQuestionCfg *args)
{
    if (!s_asking)
    {
        return;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (args->answer != CLI_SCRIPTS_UNASKED)
    {
        (void)EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = s_asking_id, .right = s_asking_right,
                         .answer = args->answer, .err_msg = &err_msg);
    }
    char *const answer_text = g_platform_guard->temporary_buf_alloc(CLI_LSP_ANSWERED, g_cli_scripts_owner);
    unsigned int at = 0u;
    while (at < CLI_SCRIPTS_HELD)
    {
        ScriptsHeld held;
        if (calls_held_taken(at, &held))
        {
            VerbaLinea answer = mmgr_line_over(answer_text, (answer_text != NULL) ? CLI_LSP_ANSWERED : 0ULL);
            (void)EMBED_CALL(calls_read_run, ScriptsCallsCtx, .id = held.id, .lsp = held.lsp, .params = held.params,
                             .size = held.size, .answer = &answer, .may_wait = 0);
            err_msg.at = 0ULL;
            (void)EMBED_CALL(cli_lsp_answered_table.answered, CliLspAnsweredCfg, .lsp = held.lsp, .id = held.request,
                             .result = answer_text, .size = mmgr_line_ok(&answer) ? answer.at : 0ULL,
                             .err_msg = &err_msg);
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = held.lsp);
            g_platform_guard->buf_release(held.params, g_cli_scripts_owner);
        }
        at += 1u;
    }
    g_platform_guard->buf_release(answer_text, g_cli_scripts_owner);
    // the question ends, and the next call that waits may show
    s_asking = 0;
}
