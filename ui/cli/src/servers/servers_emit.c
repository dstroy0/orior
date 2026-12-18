// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_emit.c: each file's diagnostics as its server last gave them, and the checkers' findings. Also what a build
// tool gives a file, and what each Python class's family sets. Also a file's diagnostics passed on whole. First come
// its server's, less its reports of an attribute that a class's family sets and of a name that a build tool gives it.
// Then come each checker's, the checkers in the order of their ids
#include "../builds/builds.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "embed_types.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/command_line/cli_internal.h"

#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the max files whose diagnostics the code stores, and the max bytes that a report writes for each stored byte of it.
// An empty report and its comma are 3 bytes, and it writes every member of a diagnostic
#define CLI_SERVERS_PUBLISHED_MAX (1u << 16u)
#define CLI_SERVERS_EMIT_WIDER 64ULL

CliKeyed g_cli_servers_published = {"published diagnostics", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};
CliKeyed g_cli_servers_checked = {"checkers' findings", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};
CliKeyed g_cli_servers_input = {"names build tools give", {NULL}, 0u, 4096u};
CliKeyed g_cli_servers_supplied = {"names supplied", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};

// The jobs of the stores, one at a time, on a claim and job ring of their own
static CliJobRing s_stores_jobs = CLI_JOB_RING_INIT(s_stores_jobs);

void cli_servers_stores_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_stores_jobs, run, context);
}

// One put to a store: its record, and whether it went in
typedef struct
{
    const CliKeyedKeyAdjacentCfg *put;
    int put_in;
} StoresPut;

// the put made, as a job of the stores ring
static void stores_put_job(void *context)
{
    // Explicit cast reads the context as the put
    StoresPut *const put = (StoresPut *)context;
    put->put_in = cli_keyed_append(put->put);
}

int cli_servers_store_put(const CliKeyedKeyAdjacentCfg *args)
{
    StoresPut put = {args, 0};
    cli_servers_stores_run(stores_put_job, &put);
    return put.put_in;
}

// the remove made, as a job of the stores ring
static void stores_removed_job(void *context)
{
    // Explicit cast reads the context as the remove's record
    cli_keyed_remove((const CliKeyedKeyAdjacentCfg *)context);
}

void cli_servers_store_removed(const CliKeyedKeyAdjacentCfg *args)
{
    // the job reads a copy of the call's own, which outlives it: the run returns as the job ends
    CliKeyedKeyAdjacentCfg removed = *args;
    cli_servers_stores_run(stores_removed_job, &removed);
}

// the clear made, as a job of the stores ring
static void stores_cleared_job(void *context)
{
    // Explicit cast reads the context as the clear's record
    cli_keyed_clear((const CliKeyedNameCfg *)context);
}

void cli_servers_store_cleared(const CliKeyedNameCfg *args)
{
    // the job reads a copy of the call's own, which outlives it: the run returns as the job ends
    CliKeyedNameCfg cleared = *args;
    cli_servers_stores_run(stores_cleared_job, &cleared);
}

// the stores that the code reads a file's report from, in the order of its diagnostics: its server's and its checkers'
#define SERVERS_EMIT_STORES 2u

void cli_servers_uri_get(const CliServersPathUriCtx *args)
{
    const char *path = args->path;
    char *uri = args->uri_out;
    EMBED_CALL(cli_lsp_capacity_path.uri_get, CliLspCapacityPathCfg, .path = path, .uri_out = uri,
               .capacity = CLI_PATH_MAX_LEN);
}

void cli_servers_key_get(const CliServersPathKeyCtx *args)
{
    char *key = args->key_out;
    char uri[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_uri_internal.uri_get, CliServersPathUriCtx, .path = args->path, .uri_out = uri);
    EMBED_CALL(cli_lsp_length.key_get, CliLspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .key = key);
}

void cli_servers_tree_path(const CliServersPathErrMsgCtx *args)
{
    char full_path[CLI_PATH_MAX_LEN];
    char full_tree[CLI_PATH_MAX_LEN];
    if ((args->tree == NULL) || (args->tree[0] == '\0'))
    {
        mmgr_line_put(args->out, args->path);
        return;
    }
    const char *const integer = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full_path, .capacity = sizeof(full_path))
                                    ? full_path
                                    : args->path;
    const char *const top = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->tree,
                                       .full = full_tree, .capacity = sizeof(full_tree))
                                ? full_tree
                                : args->tree;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = top, .cap = CLI_POOL_BYTES});
    const int under =
        EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = integer, .other_pointer = top, .size = length) &&
        ((integer[length] == '\0') || (integer[length] == '/') || (integer[length] == '\\'));
    // a file of a folder mounted beside the tree goes by its mount's name
    const CliMounts mounts = cli_capacity_names_internal.mounts();
    int mounted = 0;
    for (unsigned int at = 0u; !under && !mounted && (at < mounts.count); at += 1u)
    {
        // each mount read out of the process's cell
        CliMount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(CliMount), .dst = &mount, .bytes = sizeof(mount)});
        const embed_word base = cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = CLI_PATH_MAX_LEN});
        mounted = EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = integer, .other_pointer = mount.path,
                             .size = base) &&
                  ((integer[base] == '\0') || (integer[base] == '/') || (integer[base] == '\\'));
    }
    if (!under && !mounted)
    {
        mmgr_line_put(args->out, integer);
        return;
    }
    char relative[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .root = top, .path = integer, .relative_out = relative);
    mmgr_line_put(args->out, relative);
}

typedef struct
{
    const CliJson *json;
    unsigned int item;
    unsigned long long *size_pointer;
    CliKeyedEntry entry;
    CliKeyedEntry *entry_out;
    unsigned long long at;
    unsigned long long size;
    const char *required;
    unsigned long long length;
    const char *also;
    unsigned long long also_length;
    const char *key;
    const char *uri;
    const CliKeyed *keyed;
    unsigned int hash;
    CliKeyed *keyed_out;
    unsigned int array;
    int filtered;
    int *written;
    VerbaLinea *out;
    CliServerDiagnostic *items;
    unsigned int capacity;
    unsigned int *positioned;
} ServersEmitCtx;
// the message of a server's report, NULL where it has none
EMBED_INLINE const char *emit_message_get(const ServersEmitCtx *args)
{
    const CliJson *json = args->json;
    const unsigned int message = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                            .object = args->item, .name = "message");
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = message, .length_pointer = args->size_pointer);
    return (text != NULL)
               ? text
               : EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                            .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = json, .object = message, .name = "value"),
                            .length_pointer = args->size_pointer);
}

// the bytes of a text stored as an entry that the code reads at a time, as it looks through the text's lines
#define SERVERS_EMIT_WINDOW 256u

// the end of the line from `at` of the text stored as `entry`: where its break is, or the text's end
EMBED_INLINE unsigned long long emit_line_end(const ServersEmitCtx *args)
{
    unsigned long long at = args->at;
    while (at < args->entry.text_size)
    {
        char window[SERVERS_EMIT_WINDOW];
        const unsigned long long left = args->entry.text_size - at;
        const unsigned long long bytes = (left < sizeof(window)) ? left : sizeof(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)(args->entry.text_at + at),
                                                                     .dst = window,
                                                                     .bytes = (embed_word)bytes});
        const char *const found =
            memor.chr(&(MemoriaCfg){.src = window, .bytes = (embed_word)bytes, .val = (unsigned char)'\n'});
        if (found != NULL)
        {
            return at + (unsigned long long)(found - window);
        }
        at += bytes;
    }
    return args->entry.text_size;
}

// whether the text stored as `entry`, names one to a line, contains a certain line. That line is `length` bytes of
// `required`, then `also` where the caller gives it, read in its cell
EMBED_INLINE int emit_has_line(const ServersEmitCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->entry.text_size)
    {
        const unsigned long long end = EMBED_CALL(emit_line_end, ServersEmitCtx, .entry = args->entry, .at = at);
        const unsigned long long start = args->entry.text_at + at;
        if ((end - at == args->length + args->also_length) &&
            (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                       .offset = (embed_word)start,
                                                                       .src = args->required,
                                                                       .bytes = (embed_word)args->length}) == 0) &&
            ((args->also_length == 0ULL) ||
             (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                        .offset = (embed_word)(start + args->length),
                                                                        .src = args->also,
                                                                        .bytes = (embed_word)args->also_length}) == 0)))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

int cli_servers_attribute_get(const CliServersLengthCtx *args)
{
    const char **name = args->name_pointer;
    unsigned long long *name_size = args->name_size;
    const char **class_name = args->class_name;
    unsigned long long *class_size = args->class_size;
    static const char s_head[] = "Cannot access attribute \"";
    static const char s_middle[] = "\" for class \"";
    if ((args->message == NULL) || !EMBED_CALL(cli_text_size_prefix.starts, CliTextSizePrefixCfg, .text = args->message,
                                               .size = args->length, .prefix = s_head))
    {
        return 0;
    }
    *name = args->message + sizeof(s_head) - 1u;
    const unsigned long long rest = args->length - (sizeof(s_head) - 1u);
    *name_size = 0ULL;
    *name_size = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = (*name), .at = *name_size,
                            .size = rest, .set = "\"");
    if ((*name_size == rest) || !EMBED_CALL(cli_text_size_prefix.starts, CliTextSizePrefixCfg,
                                            .text = *name + *name_size, .size = rest - *name_size, .prefix = s_middle))
    {
        return 0;
    }
    *class_name = *name + *name_size + sizeof(s_middle) - 1u;
    const unsigned long long class_remainder = rest - *name_size - (sizeof(s_middle) - 1u);
    *class_size = 0ULL;
    *class_size = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .size = class_remainder, .set = "\"");
    if (*class_size == class_remainder)
    {
        return 0;
    }
    {
        const unsigned long long lead = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                   .text = *class_name, .at = 0ULL, .size = *class_size, .set = "*");
        *class_name += lead;
        *class_size -= lead;
    }
    *class_size = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .set = "*");
    return 1;
}

// whether a server's report that a class has no such attribute names an attribute that the class's family sets. The
// code keeps what the file's family sets one to a line, as `class attribute`
EMBED_INLINE int emit_supplied_run(const ServersEmitCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const message =
        EMBED_CALL(emit_message_get, ServersEmitCtx, .json = args->json, .item = args->item, .size_pointer = &length);
    const char *name = NULL;
    unsigned long long name_size = 0ULL;
    const char *class_name = NULL;
    unsigned long long class_size = 0ULL;
    if (!EMBED_CALL(cli_servers_length_internal.attribute_get, CliServersLengthCtx, .message = message,
                    .length = length, .name_pointer = &name, .name_size = &name_size, .class_name = &class_name,
                    .class_size = &class_size))
    {
        return 0;
    }
    static char s_attribute[1024];
    if (name_size + 1ULL >= sizeof(s_attribute))
    {
        return 0;
    }
    s_attribute[0] = ' ';
    memor.cpy(&(MemoriaCfg){.dst = s_attribute + 1u, .src = name, .bytes = (embed_word)name_size});
    return EMBED_CALL(emit_has_line, ServersEmitCtx, .entry = args->entry, .required = class_name, .length = class_size,
                      .also = s_attribute, .also_length = name_size + 1ULL);
}

// One call of emit_supplied as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
    int result;
} CliStoresJobEmitSupplied;

// the job of emit_supplied, run by the thread that holds the claim of the stores
static void emit_supplied_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobEmitSupplied *const call = (CliStoresJobEmitSupplied *)context;
    call->result = emit_supplied_run(call->args);
}

EMBED_INLINE int emit_supplied(const ServersEmitCtx *args)
{
    CliStoresJobEmitSupplied call = {args, 0};
    cli_servers_stores_run(emit_supplied_job, &call);
    return call.result;
}

// whether a server's report that a name has no definition names one of `names`, as pyright writes it:
// `"name" is not defined`
EMBED_INLINE int emit_free(const ServersEmitCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const message =
        EMBED_CALL(emit_message_get, ServersEmitCtx, .json = args->json, .item = args->item, .size_pointer = &length);
    static const char s_tail[] = "\" is not defined";
    if ((message == NULL) || (length < sizeof(s_tail)) || (message[0] != '"') ||
        !EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = message, .size = length, .suffix = s_tail))
    {
        return 0;
    }
    return EMBED_CALL(emit_has_line, ServersEmitCtx, .entry = args->entry, .required = message + 1u,
                      .length = length - sizeof(s_tail), .also = "", .also_length = 0ULL);
}

// a name a build tool gives a file counted with the break after it
static void emit_name_measured(const CliEachNameSizeCfg *args)
{
    unsigned long long *const bytes = args->context;
    *bytes += args->size + 1ULL;
}

// a name a build tool gives a file put on its own line
static void emit_name_append(const CliEachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}

// the names that a build tool gives the file of `key` and `uri`, one to a line. The call gives 1 with their entry into
// `entry_out`, or 0 for a file of no build tool that gives names. The code records them as it checks the text. For a
// file that the editor does not have open, it records them as it reads the text from the disk
EMBED_INLINE int emit_input_names_run(const ServersEmitCtx *args)
{
    const char *key = args->key;
    const char *uri = args->uri;
    CliKeyedEntry *const entry = args->entry_out;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES});
    static const char s_construct[] = "/sconstruct";
    static const char s_script[] = "/sconscript";
    int construct = (length >= sizeof(s_construct) - 1u);
    int script = (length >= sizeof(s_script) - 1u);
    {
        unsigned int at = 0u;
        while (construct && (at < sizeof(s_construct) - 1u))
        {
            const char one = uri[length - (sizeof(s_construct) - 1u) + at];
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            construct = (lower == s_construct[at]);
            at += 1u;
        }
    }
    {
        unsigned int at = 0u;
        while (script && (at < sizeof(s_script) - 1u))
        {
            const char one = uri[length - (sizeof(s_script) - 1u) + at];
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            script = (lower == s_script[at]);
            at += 1u;
        }
    }
    if (!construct && !script)
    {
        return 0;
    }
    const unsigned int stored =
        EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_input, .key = key);
    if (stored != CLI_KEYED_NONE)
    {
        *entry = (CliKeyedEntry){0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_input.page[stored / CLI_KEYED_PAGE],
                                .offset = (embed_word)(stored % CLI_KEYED_PAGE) * sizeof(*entry),
                                .dst = entry,
                                .bytes = sizeof(*entry)});
        return 1;
    }
    char path[CLI_PATH_MAX_LEN];
    // cli_servers_emit_file read the same URI as a path before it called here, and so the read does not fail
    if (!EMBED_CALL(cli_lsp_length_uri.path_get, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                    CliLspLengthUriCfg, .uri = uri, .length = length, .path_out = path))
    {
        return 0; // GCOVR_EXCL_LINE
    }
    unsigned long long build_size = 0ULL;
    const unsigned char *const build = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                  .size_pointer = &build_size, .owner = g_cli_servers_owner);
    if (build == NULL)
    {
        return 0;
    }
    // Each name and a break after it, measured first. A build tool gives names that its file does not hold, as
    // SCons gives its globals, and so the text's size does not bound them
    unsigned long long capacity = 1ULL;
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = (const char *)build,
               .size = build_size, .each = emit_name_measured, .context = &capacity);
    char *const joined = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    VerbaLinea supplied = mmgr_line_over(joined, capacity);
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = (const char *)build,
               .size = build_size, .each = emit_name_append, .context = &supplied);
    g_platform_guard->buf_release((void *)(embed_word)build, g_cli_servers_owner);
    const int integer = mmgr_line_ok(&supplied);
    const int put = EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &g_cli_servers_input,
                               .key = key, .adjacent_value = "", .text = integer ? supplied.out : "",
                               .size_value = integer ? supplied.at : 0ULL);
    g_platform_guard->buf_release(joined, g_cli_servers_owner);
    const unsigned int placed =
        put ? EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg, .keyed = &g_cli_servers_input, .key = key)
            : CLI_KEYED_NONE;
    if (placed != CLI_KEYED_NONE)
    {
        *entry = (CliKeyedEntry){0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_input.page[placed / CLI_KEYED_PAGE],
                                .offset = (embed_word)(placed % CLI_KEYED_PAGE) * sizeof(*entry),
                                .dst = entry,
                                .bytes = sizeof(*entry)});
    }
    return placed != CLI_KEYED_NONE;
}

// One call of emit_input_names as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
    int result;
} CliStoresJobEmitInputNames;

// the job of emit_input_names, run by the thread that holds the claim of the stores
static void emit_input_names_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobEmitInputNames *const call = (CliStoresJobEmitInputNames *)context;
    call->result = emit_input_names_run(call->args);
}

EMBED_INLINE int emit_input_names(const ServersEmitCtx *args)
{
    CliStoresJobEmitInputNames call = {args, 0};
    cli_servers_stores_run(emit_input_names_job, &call);
    return call.result;
}

// the diagnostics in the array `array` of `json`: its count, 0 where it is no array
EMBED_INLINE unsigned int emit_array_count(const ServersEmitCtx *args)
{
    return EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                      .node = args->array, .type = CFG_JSON_ARRAY)
               ? args->json->node[args->array].count
               : 0u;
}

// each report of an array written as orior's diagnostic, after those written, those the filter refuses left out where
// `filtered`
EMBED_INLINE void emit_items_position_run(const ServersEmitCtx *args)
{
    const char *key = args->key;
    const CliJson *const json = args->json;
    // where the filter asks, the entries of the names supplied for the file and of those its build tool gives, read in
    // their cells
    CliKeyedEntry supplied = {0, 0u, NULL, 0ULL, 0u, 0u, 0ULL, 0ULL};
    CliKeyedEntry names = {0, 0u, NULL, 0ULL, 0u, 0u, 0ULL, 0ULL};
    if (args->filtered)
    {
        const unsigned int place = EMBED_CALL(cli_keyed_key_adjacent.find, CliKeyedKeyAdjacentCfg,
                                              .keyed = &g_cli_servers_supplied, .key = key);
        if (place != CLI_KEYED_NONE)
        {
            supplied = (CliKeyedEntry){0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_servers_supplied.page[place / CLI_KEYED_PAGE],
                                    .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(supplied),
                                    .dst = &supplied,
                                    .bytes = sizeof(supplied)});
        }
        (void)EMBED_CALL(emit_input_names, ServersEmitCtx, .key = key, .uri = args->uri, .entry_out = &names);
    }
    for (unsigned int item = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                        .node = args->array, .type = CFG_JSON_ARRAY)
                                 ? json->node[args->array].first
                                 : CLI_JSON_NONE;
         item != CLI_JSON_NONE; item = json->node[item].next)
    {
        if (args->filtered)
        {
            int dropped = supplied.used &&
                          EMBED_CALL(emit_supplied, ServersEmitCtx, .json = json, .item = item, .entry = supplied);
            dropped = dropped ||
                      (names.used && EMBED_CALL(emit_free, ServersEmitCtx, .json = json, .item = item, .entry = names));
            if (dropped)
            {
                continue;
            }
        }
        // the capacity is the count of every report that the arrays hold, and so each report has a place
        if (*args->positioned < args->capacity) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            EMBED_CALL(cli_servers_json_internal.diagnostic_get, CliServersJsonCtx, .json = json, .one = item,
                       .diagnostic = args->items + *args->positioned);
            *args->positioned += 1u;
        }
    }
}

// One call of emit_items_position as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
} CliStoresJobEmitItemsPosition;

// the job of emit_items_position, run by the thread that holds the claim of the stores
static void emit_items_position_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliStoresJobEmitItemsPosition *const call = (const CliStoresJobEmitItemsPosition *)context;
    emit_items_position_run(call->args);
}

EMBED_INLINE void emit_items_position(const ServersEmitCtx *args)
{
    CliStoresJobEmitItemsPosition call = {args};
    cli_servers_stores_run(emit_items_position_job, &call);
}

// A file's stored texts copied out: its key and the key's hash. Then each store's text in a cell of the temporary
// tier, with its size and its tokens. Last, the nodes, the most tokens and the bytes of the tree that reads them
typedef struct
{
    const char *key;
    unsigned int hash;
    char *stored[SERVERS_EMIT_STORES];
    unsigned long long sizes[SERVERS_EMIT_STORES];
    unsigned int tokens[SERVERS_EMIT_STORES];
    unsigned int nodes;
    unsigned int tokens_max;
    unsigned long long bytes;
} EmitStored;

// One copy of a file's published diagnostics. It holds the file's key and the hash that finds it. It also holds the
// owner of the copy, and the copy with its size
typedef struct
{
    const char *key;
    unsigned int hash;
    const CellOwner *owner;
    char *copy;
    unsigned long long size;
} EmitPublished;

// the file's published diagnostics copied out, as a job of the stores ring
static void emit_published_job(void *context)
{
    // Explicit cast reads the context as the copy
    EmitPublished *const published = (EmitPublished *)context;
    const unsigned int place = EMBED_CALL(cli_keyed_key.find_hash, CliKeyedKeyCfg, .keyed = &g_cli_servers_published,
                                          .key = published->key, .hash = published->hash);
    CliKeyedEntry one = {0};
    if (place != CLI_KEYED_NONE)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_servers_published.page[place / CLI_KEYED_PAGE],
                                .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
    }
    published->size = one.used ? one.text_size : 0ULL;
    published->copy =
        (published->size > 0ULL) ? g_platform_guard->temporary_buf_alloc(published->size, published->owner) : NULL;
    if (published->copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one.cell,
                                                                     .offset = (embed_word)one.text_at,
                                                                     .dst = published->copy,
                                                                     .bytes = (embed_word)published->size});
    }
}

char *cli_servers_published_alloc(const CliServersPathSizeCtx *args)
{
    char key[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_servers_path_key_internal.key_get, CliServersPathKeyCtx, .path = args->path, .key_out = key);
    EmitPublished published = {key, EMBED_CALL(cli_keyed_key_adjacent.hash, CliKeyedKeyAdjacentCfg, .key = key),
                               args->owner, NULL, 0ULL};
    cli_servers_stores_run(emit_published_job, &published);
    *args->mapped_size = (published.copy != NULL) ? published.size : 0ULL;
    return published.copy;
}

// the file's text of each store copied out, as a job of the stores ring
static void emit_stored_job(void *context)
{
    // Explicit cast reads the context as the copy
    EmitStored *const copied = (EmitStored *)context;
    CliKeyed *const stores[SERVERS_EMIT_STORES] = {&g_cli_servers_published, &g_cli_servers_checked};
    for (unsigned int store = 0u; store < SERVERS_EMIT_STORES; store += 1u)
    {
        copied->sizes[store] = 0ULL;
        // each text stored read out of its cell into the JSON reader's own cell for this call
        const unsigned int place = EMBED_CALL(cli_keyed_key.find_hash, CliKeyedKeyCfg, .keyed = stores[store],
                                              .key = copied->key, .hash = copied->hash);
        CliKeyedEntry one = {0};
        if (place != CLI_KEYED_NONE)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = stores[store]->page[place / CLI_KEYED_PAGE],
                                    .offset = (embed_word)(place % CLI_KEYED_PAGE) * sizeof(one),
                                    .dst = &one,
                                    .bytes = sizeof(one)});
        }
        copied->sizes[store] = one.used ? one.text_size : 0ULL;
        copied->stored[store] = (copied->sizes[store] > 0ULL)
                                    ? g_platform_guard->temporary_buf_alloc(copied->sizes[store], g_cli_servers_owner)
                                    : NULL;
        if (copied->stored[store] != NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one.cell,
                                                                         .offset = (embed_word)one.text_at,
                                                                         .dst = copied->stored[store],
                                                                         .bytes = (embed_word)copied->sizes[store]});
        }
        // the code copies only a text of some size, and thus each copy has a size
        copied->tokens[store] = ((copied->stored[store] != NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                                 (copied->sizes[store] > 0ULL))
                                    ? (EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg,
                                                  .text = copied->stored[store], .size = copied->sizes[store]) +
                                       1u)
                                    : 0u;
        copied->nodes += copied->tokens[store];
        copied->bytes += (copied->tokens[store] != 0u) ? copied->sizes[store] : 0ULL;
        copied->tokens_max = (copied->tokens[store] > copied->tokens_max) ? copied->tokens[store] : copied->tokens_max;
    }
}

void cli_servers_emit_file(const CliServersSinkKeyCtx *args)
{
    const char *uri = args->uri;
    char path[CLI_PATH_MAX_LEN];
    if ((args->sink->diagnostics == NULL) ||
        !EMBED_CALL(cli_lsp_length_uri.path_get, CliLspLengthUriCfg, .uri = uri,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}), .path_out = path))
    {
        return;
    }
    const unsigned int hash = EMBED_CALL(cli_keyed_key_adjacent.hash, CliKeyedKeyAdjacentCfg, .key = args->key);
    char displayed[CLI_PATH_MAX_LEN];
    VerbaLinea where = {displayed, sizeof(displayed), 0ULL};
    EMBED_CALL(cli_servers_path_err_msg_internal.tree_path, CliServersPathErrMsgCtx, .tree = args->sink->tree,
               .path = path, .out = &where);
    const unsigned long long displayed_length = mmgr_line_finish(&where);
    // the file's stored texts, the server's and the checkers', copied out in a job. Also the nodes and bytes of the
    // tree that the code reads them into. That is a node for each token and the bytes of each text, as a tree read
    // whole takes
    EmitStored copied = {args->key, hash, {NULL, NULL}, {0ULL, 0ULL}, {0u, 0u}, 0u, 0u, 0ULL};
    cli_servers_stores_run(emit_stored_job, &copied);
    char *const *const stored = copied.stored;
    const unsigned long long *const sizes = copied.sizes;
    const unsigned int *const tokens = copied.tokens;
    const unsigned int nodes = copied.nodes;
    const unsigned int tokens_max = copied.tokens_max;
    const unsigned long long bytes = copied.bytes;
    // the texts decoded once into one tree of the report's own, each read added to its end
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    CfgJsonToken *const scanned = (tokens_max != 0u)
                                      ? g_platform_guard->temporary_buf_alloc(
                                            (unsigned long long)tokens_max * sizeof(CfgJsonToken), g_cli_servers_owner)
                                      : NULL;
    const int reserved =
        (nodes == 0u) ||
        ((scanned != NULL) && EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = &json,
                                         .nodes_max = nodes, .text_max = bytes, .owner = g_cli_servers_owner));
    unsigned int roots[SERVERS_EMIT_STORES] = {CLI_JSON_NONE, CLI_JSON_NONE};
    for (unsigned int store = 0u; reserved && (store < SERVERS_EMIT_STORES); store += 1u)
    {
        char quiet[256];
        VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
        roots[store] = (tokens[store] != 0u)
                           ? EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg,
                                        .json = &json, .text = stored[store], .size = sizes[store], .tokens = scanned,
                                        .tokens_max = tokens[store], .err_msg = &ignored)
                           : CLI_JSON_NONE;
    }
    g_platform_guard->buf_release(scanned, g_cli_servers_owner);
    for (unsigned int store = 0u; store < SERVERS_EMIT_STORES; store += 1u)
    {
        g_platform_guard->buf_release(stored[store], g_cli_servers_owner);
    }
    // The path of a file URI is whole and below a path's room, and the tree or a mount only shortens it. Thus the shown
    // path is never empty. A reserve that the pool refuses holds no nodes (json_taken.c), and so the tree holds none
    // here
    if (!reserved || (displayed_length == 0ULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        // GCOVR_EXCL_START
        if (json.node != NULL)
        {
            g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
            EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                       .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        }
        // GCOVR_EXCL_STOP
        return;
    }
    // the diagnostics the tree contains at max: the server's and each checker's array
    unsigned int max = EMBED_CALL(emit_array_count, ServersEmitCtx, .json = &json, .array = roots[0]);
    const unsigned int first_checker = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                  .json_read = &json, .node = roots[1], .type = CFG_JSON_OBJECT)
                                           ? json.node[roots[1]].first
                                           : CLI_JSON_NONE;
    for (unsigned int id = first_checker; id != CLI_JSON_NONE; id = json.node[id].next)
    {
        max += EMBED_CALL(emit_array_count, ServersEmitCtx, .json = &json, .array = id);
    }
    // the diagnostics positioned in a cell of this call, their messages in the tree's texts
    CliServerDiagnostic *const items = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)max * sizeof(CliServerDiagnostic), g_cli_servers_owner);
    unsigned int positioned = 0u;
    if (items != NULL)
    {
        EMBED_CALL(emit_items_position, ServersEmitCtx, .json = &json, .array = roots[0], .filtered = 1,
                   .key = args->key, .uri = uri, .items = items, .capacity = max, .positioned = &positioned);
        for (unsigned int id = first_checker; id != CLI_JSON_NONE; id = json.node[id].next)
        {
            EMBED_CALL(emit_items_position, ServersEmitCtx, .json = &json, .array = id, .filtered = 0, .key = args->key,
                       .uri = uri, .items = items, .capacity = max, .positioned = &positioned);
        }
    }
    // the report's cell: its head, its diagnostics with their messages' places, its path, then the messages
    unsigned long long message_bytes = 0ULL;
    for (unsigned int at = 0u; at < positioned; at += 1u)
    {
        message_bytes += items[at].message_length + 1ULL;
    }
    const unsigned long long path_at = CLI_SERVER_REPORT_ITEM_AT(positioned);
    const unsigned long long messages_at = path_at + displayed_length + 1ULL;
    const CarcerMovableEntry *const report =
        (items != NULL) ? g_platform_guard->movable_buf_alloc(messages_at + message_bytes, g_cli_servers_owner) : NULL;
    if (report != NULL)
    {
        const CliServerReportHead head = {positioned, path_at};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = report, .offset = path_at, .src = displayed, .bytes = displayed_length + 1ULL});
        unsigned long long message_at = messages_at;
        for (unsigned int at = 0u; at < positioned; at += 1u)
        {
            const CliServerStoredDiagnostic diagnostic = {
                items[at].from_line, items[at].from_col, items[at].to_line,       items[at].to_col,
                items[at].severity,  message_at,         items[at].message_length};
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = report,
                                                                          .offset = CLI_SERVER_REPORT_ITEM_AT(at),
                                                                          .src = &diagnostic,
                                                                          .bytes = sizeof(diagnostic)});
            const char zero = '\0';
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = report, .offset = message_at, .src = items[at].message, .bytes = items[at].message_length});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = report, .offset = message_at + items[at].message_length, .src = &zero, .bytes = 1ULL});
            message_at += items[at].message_length + 1ULL;
        }
    }
    if (report != NULL)
    {
        int taken = 0;
        EMBED_CALL(args->sink->diagnostics, CliServerDiagnosticsCfg, .context = args->sink->context, .path = displayed,
                   .item = items, .count = positioned, .report = report, .taken = &taken);
        if (!taken)
        {
            cli_servers_report_release(&(CliServersReportCfg){.report = report});
        }
    }
    g_platform_guard->buf_release(items, g_cli_servers_owner);
    if (json.node != NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&json),
                   .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    }
}

void cli_servers_report_release(const CliServersReportCfg *args)
{
    if (args->report != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->report, g_cli_servers_owner);
    }
}

// a file recorded among those whose server reports an attribute, where it does. The code puts its key, then its URI,
// each ended by a 0, on the line that is `context`
static void emit_reporting(const CliEachKeyedEntryCfg *args)
{
    VerbaLinea *const reporting = args->context;
    static const char s_report[] = "Cannot access attribute \\\"";
    const unsigned long long needle = sizeof(s_report) - 1u;
    // the report looked for at each place of the text, in its cell
    int found = 0;
    for (unsigned long long at = 0ULL; !found && (at + needle <= args->entry.text_size); at += 1ULL)
    {
        found =
            g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                      .offset = (embed_word)(args->entry.text_at + at),
                                                                      .src = s_report,
                                                                      .bytes = (embed_word)needle}) == 0;
    }
    if (found)
    {
        // the key and the URI beside it, each a path's length at max, read out of the cell with their 0
        char key[CLI_PATH_MAX_LEN];
        char uri[CLI_PATH_MAX_LEN];
        const unsigned long long key_bytes =
            (args->entry.key_size < sizeof(key)) ? (args->entry.key_size + 1ULL) : sizeof(key);
        const unsigned long long uri_bytes =
            (args->entry.adjacent_size < sizeof(uri)) ? (args->entry.adjacent_size + 1ULL) : sizeof(uri);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)args->entry.key_size + 1u,
                                                                     .dst = uri,
                                                                     .bytes = (embed_word)uri_bytes});
        key[key_bytes - 1ULL] = '\0';
        uri[uri_bytes - 1ULL] = '\0';
        mmgr_line_put_n(reporting, key, key_bytes);
        mmgr_line_put_n(reporting, uri, uri_bytes);
    }
}

// the key and URI of each file that the published diagnostics name, copied into a line of a cell of the temporary
// tier. The call runs as a job of the stores ring
static void emit_reporting_job(void *context)
{
    // Explicit cast reads the context as the line
    VerbaLinea *const line = (VerbaLinea *)context;
    const unsigned long long capacity =
        EMBED_CALL(cli_keyed_table.listed_size, CliKeyedCfg, .keyed = &g_cli_servers_published) + 1ULL;
    char *const reporting = g_platform_guard->temporary_buf_alloc(capacity, g_cli_servers_owner);
    *line = mmgr_line_over(reporting, capacity);
    EMBED_CALL(cli_keyed_each_table.each, CliKeyedEachCfg, .keyed = &g_cli_servers_published, .each = emit_reporting,
               .context = line);
}

void cli_servers_emit_reporting_attributes(const CliServersSinkKeyCtx *args)
{
    // the keys and URIs of the files reporting copied out in a job, and each file emitted after it
    VerbaLinea line = {NULL, 0ULL, 0ULL};
    cli_servers_stores_run(emit_reporting_job, &line);
    char *const reporting = line.out;
    const unsigned long long size = mmgr_line_ok(&line) ? line.at : 0ULL;
    for (unsigned long long at = 0ULL; at < size;)
    {
        const char *const key = reporting + at;
        const char *const uri = key + cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}) + 1u;
        EMBED_CALL(cli_servers_sink_key_internal.emit_file, CliServersSinkKeyCtx, .key = key, .uri = uri,
                   .sink = args->sink);
        at += cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}) + 1u +
              cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = CLI_POOL_BYTES}) + 1u;
    }
    g_platform_guard->buf_release(reporting, g_cli_servers_owner);
}
