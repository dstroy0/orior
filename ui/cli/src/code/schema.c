// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema.c: a JSON file checked: the faults that stopped its read, then its root against the schema that it names
// or goes by. Also a schema that it names by a URL that impero stores nowhere, noted with the line that fetches it to
// orior's own folder. The call does not check a file larger than CLI_SCHEMA_LARGEST. One check or completion runs at a
// time
#include "../../../../includes/base/pool/pool.h"
#include "embed_types.h"
#include "schema_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the largest file checked
#define CLI_SCHEMA_LARGEST (2ULL << 20u)

CliSchemaWork *cli_schema_work_taken(void)
{
    // the work lives within one call: a cell of the temporary tier. Its head goes to zero, and its texts are scratch
    CliSchemaWork *const work = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*work), g_code_owner);
    if (work == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    // the head runs from the start of the record to its first text
    memor.set(&(MemoriaCfg){.dst = work, .val = 0, .bytes = (embed_word)((char *)&work->texts - (char *)work)});
    if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &work->store.json,
                    .nodes_max = CLI_SCHEMA_STORE_NODES_CAPACITY, .text_max = CLI_SCHEMA_STORE_TEXT_CAPACITY,
                    .owner = g_code_owner))
    {
        g_platform_guard->buf_release(work, g_code_owner);
        return EMBED_NULL;
    }
    return work;
}

void cli_schema_free(CliSchemaWork *work)
{
    cli_schema_complete_free(work);
    g_platform_guard->buf_release(work->read.node, g_schema_owner);
    g_platform_guard->buf_release(work->store.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), work->store.json.node));
    g_platform_guard->buf_release(work, g_code_owner);
}

int cli_schema_reads(const CliSchemaCfg *args)
{
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '.');
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '/');
    const char *const back =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '\\');
    if ((dot == EMBED_NULL) || ((slash != EMBED_NULL) && (slash > dot)) || ((back != EMBED_NULL) && (back > dot)) ||
        (dot == args->path) || (dot[-1] == '/') || (dot[-1] == '\\'))
    {
        return 0;
    }
    char lower[8] = {0};
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = dot + 1, .cap = POOL_BYTES});
    if (length >= EMBED_SIZEOF(lower))
    {
        return 0;
    }
    for (embed_word at = 0u; at < length; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        lower[at] = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)dot[1 + at]});
    }
    return (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "json", .cap = POOL_BYTES})) ||
           (cellul.eq(&(CatenaFinitaCfg){.src = lower, .other = "jsonc", .cap = POOL_BYTES}));
}

typedef struct
{
    const char *root;
    const char *key;
    const char *text;
    unsigned long long from;
    unsigned long long to;
    const CliBuildLines *lines;
    struct CliSchemaWork *work;
} SchemaCtx;
// a schema named by `key` and stored nowhere noted over `from` to `to`, with the line that fetches a URL's
EMBED_INLINE void schema_missing(const SchemaCtx *args)
{
    const char *root = args->root;
    const char *text = args->text;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    const CliBuildLines *lines = args->lines;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = &args->work->found);
    command_line_message_put(&(MessageCfg){.id = "schema.impero-stores-no-schema",
                                           .out = &msg,
                                           .names = (const char *const[]){"from"},
                                           .values = (const char *const[]){text + from},
                                           .sizes = (const unsigned long long[]){(unsigned long long)(to - from)},
                                           .count = 1u});
    const unsigned int finding =
        EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = &args->work->found, .message = &msg,
                   .lines = lines, .from = from, .to = to, .severity = CLI_BUILD_NOTE, .code = "schema-missing");
    char place[PATH_MAX_LEN];
    if ((!cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = "http", .cap = POOL_BYTES})) ||
        !EMBED_CALL(cli_schema_url_internal.cache_path, CliSchemaUrlCtx, .work = args->work, .url = args->key,
                    .out_capacity = place))
    {
        return;
    }
    EMBED_CALL(text_size_from.swap, TextSizeFromCfg, .text_out = place,
               .size = cellul.len(&(CatenaFinitaCfg){.src = place, .cap = POOL_BYTES}), .from = '\\', .to = '/');
    VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = &args->work->found);
    command_line_message_put(&(MessageCfg){.id = "schema.fetch-schema",
                                           .out = &title,
                                           .names = (const char *const[]){"place"},
                                           .values = (const char *const[]){place},
                                           .count = 1u});
    char line[PATH_MAX_LEN * 3u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, "curl -fsSL --create-dirs -o '");
    mmgr_line_put(&command, place);
    mmgr_line_put(&command, "' '");
    mmgr_line_put(&command, args->key);
    mmgr_line_ch(&command, '\'');
    char folder[PATH_MAX_LEN];
    EMBED_CALL(cli_builds_root.build_inside, CliBuildsRootCfg, .root = root, .folder = root, .out_capacity = folder);
    EMBED_CALL(cli_builds_found.build_run_fix, CliBuildsFoundCfg, .found = &args->work->found, .finding = finding,
               .title = &title, .folder = folder,
               .folder_size = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES}), .line_text = line,
               .line_size = command.at);
}

void cli_schema_check(const CliSchemaCfg *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    if (size > CLI_SCHEMA_LARGEST)
    {
        mmgr_line_put(out, "[]");
        return;
    }
    CliSchemaWork *const work = cli_schema_work_taken();
    if (work == EMBED_NULL)
    {
        mmgr_line_put(out, "[]");
        return;
    }
    EMBED_CALL(cli_builds_lines.build_findings_begin, CliBuildsLinesCfg, .found = &work->found);
    CliBuildLines lines;
    unsigned int *const starts = EMBED_CALL(cli_builds_text_size.build_lines_alloc, CliBuildsTextSizeCfg, .text = text,
                                            .size = size, .lines_out = &lines);
    CliSchemaRead *const read = (&work->read);
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = work, .text = text, .size = size,
               .read_out = read);
    for (unsigned int at = 0u; at < read->errors; at += 1u)
    {
        const CliSchemaError *const error = &read->error[at];
        const VerbaLinea msg = {read->pool + error->message_at, error->message_size + 1u, error->message_size};
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = &work->found, .message = &msg,
                         .lines = &lines, .from = error->from, .to = error->to, .severity = CLI_BUILD_ERROR,
                         .code = "json");
    }
    char key[PATH_MAX_LEN];
    int named = 0;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if ((read->root != CLI_SCHEMA_NONE) &&
        EMBED_CALL(cli_schema_read_internal.get, CliSchemaReadCtx, .work = work, .path = args->path, .read = read,
                   .key = key, .named = &named, .from = &from, .to = &to))
    {
        EMBED_CALL(cli_schema_store_internal.store_begin, CliSchemaStoreCtx, .work = work, .store = (&work->store));
        const unsigned int schema = EMBED_CALL(cli_schema_store_internal.load, CliSchemaStoreCtx, .work = work,
                                               .store = (&work->store), .key_read = key);
        if (schema != CLI_SCHEMA_NONE)
        {
            CliSchemaCheck check = {(&work->store), read, &lines, text, &work->found};
            const CliSchemaKey none = {0, 0ULL, 0ULL};
            EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = work, .check = &check,
                       .node = read->root, .schema = schema, .base = key, .key_schema_key = none, .depth = 0u);
            cli_schema_bases_free(work);
        }
        else if (named)
        {
            EMBED_CALL(schema_missing, SchemaCtx, .work = work, .root = args->root, .key = key, .text = text,
                       .from = from, .to = to, .lines = &lines);
        }
    }
    EMBED_CALL(cli_builds_table.build_findings_write, CliBuildsCfg, .found_read = &work->found, .out = out);
    g_platform_guard->buf_release(work->found.finding, g_build_owner);
    g_platform_guard->buf_release(starts, g_build_owner);
    cli_schema_free(work);
}
