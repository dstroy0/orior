// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line.c: what the command line's parts share. That is a line written to the output or the errors, and the
// terminal's width. Also a text cut to it and broken into lines at it, and a word quoted for the runner's shell words.
// Then the tree's jobs read, and a job found by the word that names it. Last, the values that a run's words give a job,
// and a stage job's subject
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

static Catalog s_catalog;

// The jobs of the catalog, on a claim and job ring of their own. Only a job takes, empties and reads the catalog
static JobRing s_catalog_jobs = JOB_RING_INIT(s_catalog_jobs);

void command_line_out_line(const CommandLineTextSizeCtx *args)
{
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = args->text,
               .length = args->size);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = "\n", .length = 1ULL);
}

void command_line_err_line(const CommandLineTextSizeCtx *args)
{
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = args->text,
               .length = args->size);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = "\n", .length = 1ULL);
}

void command_line_out(const CommandLineCommandLineCtx *args)
{
    const char *text = args->text;
    EMBED_CALL(command_line_text_size_internal.out_line, CommandLineTextSizeCtx, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
}

void command_line_err(const CommandLineCommandLineCtx *args)
{
    const char *text = args->text;
    EMBED_CALL(command_line_text_size_internal.err_line, CommandLineTextSizeCtx, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}));
}

unsigned int command_line_width(void)
{
    char columns[32];
    unsigned long long width = 0ULL;
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "COLUMNS",
                   .value_out = columns, .capacity = EMBED_SIZEOF(columns)))
    {
        const unsigned long long read =
            EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = columns, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = columns, .cap = POOL_BYTES}), .end = EMBED_NULL);
        width = (read < 100000ULL) ? read : 100ULL;
    }
    // the width is under 100000 here, as the read checked it
    return (width >= 40ULL) ? (unsigned int)width : 100u;
}

void command_line_cut(const CommandLineTextSizeCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    if (EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = text, .size = size) <= args->max)
    {
        mmgr_line_put_n(args->out, text, size);
        return;
    }
    const unsigned long long displayed = (args->max > 3ULL) ? args->max - 3ULL : 0ULL;
    unsigned long long at = 0ULL;
    for (unsigned long long character = 0ULL; character < displayed; character += 1ULL)
    {
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = size, .at = at,
                         .length = &length);
        at += (length > 0ULL) ? length : 1ULL;
    }
    mmgr_line_put_n(args->out, text, EMBED_CALL(text_size_byte.trimmed_end, TextSizeByteCfg, .text = text, .size = at));
    mmgr_line_put(args->out, "...");
}

void command_line_wrap(const CommandLineTextCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    char line_text[1u << 16u];
    const unsigned long long comment_prefix_size = cellul.len(&(CatenaFinitaCfg){.src = args->lead, .cap = POOL_BYTES});
    VerbaLinea line = {line_text, EMBED_SIZEOF(line_text), 0ULL};
    mmgr_line_put(&line, args->lead);
    unsigned long long at = 0ULL;
    unsigned long long word_text = 0ULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(text_size_length.word_text, TextSizeLengthCfg, .text = text, .size = size, .at_pointer = &at,
                      .word_text = &word_text, .length = &length))
    {
        const int started = (line.at > comment_prefix_size);
        if (started && (line.at + 1ULL + length > args->max))
        {
            EMBED_CALL(args->each, EachLineSizeCfg, .context = args->context, .line = line_text, .size = line.at);
            line.at = comment_prefix_size;
        }
        mmgr_line_put(&line, (line.at > comment_prefix_size) ? " " : "");
        mmgr_line_put_n(&line, text + word_text, length);
    }
    if (line.at > comment_prefix_size)
    {
        EMBED_CALL(args->each, EachLineSizeCfg, .context = args->context, .line = line_text, .size = line.at);
    }
}

int command_line_contains_word(const CommandLineCommandLineCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = POOL_BYTES});
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    for (embed_word at = 0u; at + length <= size; at += 1u)
    {
        embed_word same = 0u;
        while (same < length)
        {
            const char one = args->text[at + same];
            const char other = args->word_text[same];
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            // Explicit cast reads the byte as its code point
            const char lower_other = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)other});
            if (lower != lower_other)
            {
                break;
            }
            same += 1u;
        }
        if (same == length)
        {
            return 1;
        }
    }
    return 0;
}

void command_line_quoted_word(const CommandLineOutCtx *args)
{
    VerbaLinea *out = args->out;
    mmgr_line_ch(out, '"');
    EMBED_CALL(text_size_set.append_mark, TextSizeSetCfg, .out = out, .text = args->word_text, .set = "\\\"",
               .mark = '\\');
    mmgr_line_ch(out, '"');
}

static void cli_command_line_catalog_alloc_run(void)
{
    if (s_catalog.job != EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = (&s_catalog), .jobs = EMBED_NULL, .jobs_max = 0u,
               .params = EMBED_NULL, .params_max = 0u, .steps = EMBED_NULL, .steps_max = 0u, .request = EMBED_NULL,
               .args_max = 0u, .lists = EMBED_NULL, .lists_max = 0u, .text_out = EMBED_NULL, .text_max = 0u);
    EMBED_CALL(catalog_cells.take, CatalogCellsCfg, .catalog = &s_catalog, .cells = g_line_catalog_owner,
               .jobs_max = LINE_JOBS);
}

// command_line_catalog_alloc as a job, with no context
static void cli_command_line_catalog_alloc_job(void *context)
{
    (void)context;
    cli_command_line_catalog_alloc_run();
}

void command_line_catalog_alloc(void)
{
    job_ring_run(&s_catalog_jobs, cli_command_line_catalog_alloc_job, EMBED_NULL);
}

static Catalog *cli_command_line_catalog_run(const CommandLineWordCtx *args)
{
    const char *root = args->root;
    // the catalog's cell is for the process: each read empties it and reads the tree's jobs into it again
    if (s_catalog.job == EMBED_NULL)
    {
        cli_command_line_catalog_alloc_run();
    }
    else
    {
        EMBED_CALL(catalog_cells.emptied, CatalogCellsCfg, .catalog = &s_catalog);
    }
    EMBED_CALL(catalog_root.read, CatalogRootCfg, .root = root, .catalog = &s_catalog);
    return &s_catalog;
}

// One command_line_catalog as a job: what the caller asks, and the catalog read
typedef struct
{
    const CommandLineWordCtx *args;
    Catalog *out;
} CliCommandLineCatalogJob;

static void cli_command_line_catalog_job(void *context)
{
    CliCommandLineCatalogJob *const job = context;
    job->out = cli_command_line_catalog_run(job->args);
}

Catalog *command_line_catalog(const CommandLineWordCtx *args)
{
    CliCommandLineCatalogJob job = {args, EMBED_NULL};
    job_ring_run(&s_catalog_jobs, cli_command_line_catalog_job, &job);
    return job.out;
}

// What one call of command_line_job_by_name works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int many[LINE_JOBS];
} CliJobByNameCell;

// command_line_job_by_name, working in `cell`
static unsigned int cli_job_by_name_with(const CommandLineCatalogAmongCtx *args, CliJobByNameCell *cell)
{
    const Catalog *catalog = args->catalog;
    const unsigned int jobs = (args->among != EMBED_NULL) ? args->among_count : catalog->jobs;
    for (unsigned int one = 0u; one < jobs; one += 1u)
    {
        const unsigned int at = (args->among != EMBED_NULL) ? args->among[one] : one;
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg,
                                                           .catalog_read = catalog, .text_u32 = catalog->job[at].id),
                                         .other = args->name,
                                         .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    unsigned int found = CATALOG_NONE;
    unsigned int count = 0u;
    for (unsigned int one = 0u; one < jobs; one += 1u)
    {
        const unsigned int at = (args->among != EMBED_NULL) ? args->among[one] : one;
        const char *const id =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = catalog->job[at].id);
        const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES});
        const int tail =
            (size > length) && (id[size - length - 1u] == '/') &&
            (cellul.eq(&(CatenaFinitaCfg){.src = id + size - length, .other = args->name, .cap = POOL_BYTES}));
        if (tail || (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg,
                                                                    .catalog_read = catalog,
                                                                    .text_u32 = catalog->job[at].title),
                                                  .other = args->name,
                                                  .cap = POOL_BYTES})))
        {
            found = at;
            cell->many[count] = at;
            count += 1u;
        }
    }
    if (count == 1u)
    {
        return found;
    }
    if (count == 0u)
    {
        command_line_message_put(&(MessageCfg){.id = "command-line.no-job-imp-list",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return CATALOG_NONE;
    }
    command_line_message_put(&(MessageCfg){.id = "command-line.job-name-ambiguous",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){count},
                                           .number_count = 1u});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(args->err_msg, "\n  ");
        mmgr_line_put(args->err_msg, EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->job[cell->many[at]].id));
    }
    return CATALOG_NONE;
}

unsigned int command_line_job_by_name(const CommandLineCatalogAmongCtx *args)
{
    CliJobByNameCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_line_catalog_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const unsigned int done = cli_job_by_name_with(args, cell);
    g_platform_guard->buf_release(cell, g_line_catalog_owner);
    return done;
}

typedef struct
{
    const Catalog *catalog;
    unsigned int job;
    const char *key;
    VerbaLinea *err_msg;
} CommandLineCtx;
// whether the job at `job` takes the param `key`: 1, or 0 with what it takes given
EMBED_INLINE int values_know(const CommandLineCtx *args)
{
    const Catalog *catalog = args->catalog;
    const CatalogJob *const one = &catalog->job[args->job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                     .text_u32 = catalog->param[one->param_first + at].key),
                                   .other = args->key,
                                   .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    const char *const job =
        EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = one->id);
    command_line_message_put(
        &(MessageCfg){.id = (one->params == 0u) ? "command-line.job-takes-no-values" : "command-line.job-value-unknown",
                      .out = args->err_msg,
                      .names = (const char *const[]){"job", "key"},
                      .values = (const char *const[]){job, args->key},
                      .count = 2u});
    if (one->params == 0u)
    {
        return 0;
    }
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        mmgr_line_put(args->err_msg, (at > 0u) ? ", " : "");
        mmgr_line_put(args->err_msg, EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->param[one->param_first + at].key));
    }
    return 0;
}

int command_line_job_values(const CommandLineCatalogCtx *args)
{
    const Catalog *catalog = args->catalog;
    unsigned int count = args->count;
    Values *values = args->values;
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = values);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--", .cap = POOL_BYTES}))
        {
            if (!EMBED_CALL(values_know, CommandLineCtx, .catalog = catalog, .job = args->job, .key = "arguments",
                            .err_msg = args->err_msg))
            {
                return 0;
            }
            char free_text[1u << 16u];
            VerbaLinea free = {free_text, EMBED_SIZEOF(free_text), 0ULL};
            for (unsigned int word_text = at + 1u; word_text < count; word_text += 1u)
            {
                mmgr_line_put(&free, (word_text > at + 1u) ? " " : "");
                EMBED_CALL(command_line_out_internal.quoted_word, CommandLineOutCtx,
                           .word_text = args->words[word_text], .out = &free);
            }
            (void)mmgr_line_finish(&free);
            EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = values, .key = "arguments",
                       .value = free_text);
            break;
        }
        const char *const equals =
            cellul.chr(&(CatenaFinitaCfg){.src = args->words[at], .cap = POOL_BYTES, .byte = '='});
        if (equals == EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "command-line.not-key-value-words",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"words"},
                                                   .values = (const char *const[]){args->words[at]},
                                                   .count = 1u});
            return 0;
        }
        char key[NAME_MAX_LEN];
        const embed_word size = (embed_word)(equals - args->words[at]);
        if (size >= EMBED_SIZEOF(key))
        {
            command_line_message_put(&(MessageCfg){.id = "command-line.not-key-value-words",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"words"},
                                                   .values = (const char *const[]){args->words[at]},
                                                   .count = 1u});
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = key, .src = args->words[at], .bytes = size});
        key[size] = '\0';
        if (!EMBED_CALL(values_know, CommandLineCtx, .catalog = catalog, .job = args->job, .key = key,
                        .err_msg = args->err_msg))
        {
            return 0;
        }
        EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = values, .key = key,
                   .value = equals + 1);
    }
    const CatalogJob *const one = &catalog->job[args->job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        const Param *const param = &catalog->param[one->param_first + at];
        const char *const key =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = param->key);
        const char *const fallback =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = param->fallback);
        unsigned int supplied = 0u;
        (void)EMBED_CALL(catalog_key.values_get, CatalogKeyCfg, .values = values, .key = key, .count = &supplied);
        if ((fallback[0] != '\0') && (supplied == 0u))
        {
            EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = values, .key = key,
                       .value = fallback);
        }
    }
    return 1;
}

void command_line_job_subject(const CommandLineCatalogJobCtx *args)
{
    const Catalog *catalog = args->catalog;
    const char *const file = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                        .text_u32 = catalog->job[args->job].file);
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = file, .cap = POOL_BYTES, .byte = '/'});
    const char *const from = (slash != EMBED_NULL) ? slash + 1 : file;
    const char *const end = (slash != EMBED_NULL)
                                ? cellul.chr(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES, .byte = '/'})
                                : EMBED_NULL;
    const embed_word size =
        (end != EMBED_NULL) ? (embed_word)(end - from) : cellul.len(&(CatenaFinitaCfg){.src = from, .cap = POOL_BYTES});
    const embed_word copied_len = (size < NAME_MAX_LEN) ? size : NAME_MAX_LEN - 1u;
    memor.cpy(&(MemoriaCfg){.dst = args->subject, .src = from, .bytes = copied_len});
    args->subject[copied_len] = '\0';
}

int command_line_tree(const CommandLineNamedCfg *args)
{
    char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    const int found = (args->named != EMBED_NULL) ? EMBED_CALL(path_err_msg_full_internal.tree_at, PathErrMsgFullCtx,
                                                               .path = args->named, .full = root, .err_msg = err_msg)
                                                  : EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = root);
    if (!found && (args->named == EMBED_NULL))
    {
        mmgr_line_put(err_msg, command_line_message("command-line.no-orior-project-here"));
    }
    if (found)
    {
        EMBED_CALL(toolchains_root.set_tree, ToolchainsRootCfg, .root = root);
    }
    return found;
}
