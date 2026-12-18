// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line.c: what the command line's parts share. That is a line written to the output or the errors, and the
// terminal's width. Also a text cut to it and broken into lines at it, and a word quoted for the runner's shell words.
// Then the tree's jobs read, and a job found by the word that names it. Last, the values that a run's words give a job,
// and a stage job's subject
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "embed_types.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

static CliCatalog s_catalog;

// The jobs of the catalog, on a claim and job ring of their own. Only a job takes, empties and reads the catalog
static CliJobRing s_catalog_jobs = CLI_JOB_RING_INIT(s_catalog_jobs);

void cli_out_line(const CliCommandLineTextSizeCtx *args)
{
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = args->text,
               .length = args->size);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = "\n", .length = 1ULL);
}

void cli_err_line(const CliCommandLineTextSizeCtx *args)
{
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = args->text,
               .length = args->size);
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = "\n", .length = 1ULL);
}

void cli_out(const CliCommandLineCtx *args)
{
    const char *text = args->text;
    EMBED_CALL(cli_command_line_text_size_internal.out_line, CliCommandLineTextSizeCtx, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}));
}

void cli_err(const CliCommandLineCtx *args)
{
    const char *text = args->text;
    EMBED_CALL(cli_command_line_text_size_internal.err_line, CliCommandLineTextSizeCtx, .text = text,
               .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}));
}

unsigned int cli_width(void)
{
    char columns[32];
    unsigned long long width = 0ULL;
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "COLUMNS",
                   .value_out = columns, .capacity = sizeof(columns)))
    {
        const unsigned long long read =
            EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = columns, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = columns, .cap = CLI_POOL_BYTES}), .end = NULL);
        width = (read < 100000ULL) ? read : 100ULL;
    }
    // the width is under 100000 here, as the read checked it
    return (width >= 40ULL) ? (unsigned int)width : 100u;
}

void cli_cut(const CliCommandLineTextSizeCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    if (EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = text, .size = size) <= args->max)
    {
        mmgr_line_put_n(args->out, text, size);
        return;
    }
    const unsigned long long displayed = (args->max > 3ULL) ? args->max - 3ULL : 0ULL;
    unsigned long long at = 0ULL;
    for (unsigned long long character = 0ULL; character < displayed; character += 1ULL)
    {
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = size, .at = at, .length = &length);
        at += (length > 0ULL) ? length : 1ULL;
    }
    mmgr_line_put_n(args->out, text,
                    EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = text, .size = at));
    mmgr_line_put(args->out, "...");
}

void cli_wrap(const CliCommandLineTextCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    char line_text[1u << 16u];
    const unsigned long long comment_prefix_size =
        cellul.len(&(CatenaFinitaCfg){.src = args->lead, .cap = CLI_POOL_BYTES});
    VerbaLinea line = {line_text, sizeof(line_text), 0ULL};
    mmgr_line_put(&line, args->lead);
    unsigned long long at = 0ULL;
    unsigned long long word_text = 0ULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(cli_text_size_length.word_text, CliTextSizeLengthCfg, .text = text, .size = size,
                      .at_pointer = &at, .word_text = &word_text, .length = &length))
    {
        const int started = (line.at > comment_prefix_size);
        if (started && (line.at + 1ULL + length > args->max))
        {
            EMBED_CALL(args->each, CliEachLineSizeCfg, .context = args->context, .line = line_text, .size = line.at);
            line.at = comment_prefix_size;
        }
        mmgr_line_put(&line, (line.at > comment_prefix_size) ? " " : "");
        mmgr_line_put_n(&line, text + word_text, length);
    }
    if (line.at > comment_prefix_size)
    {
        EMBED_CALL(args->each, CliEachLineSizeCfg, .context = args->context, .line = line_text, .size = line.at);
    }
}

int cli_contains_word(const CliCommandLineCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->word_text, .cap = CLI_POOL_BYTES});
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES});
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

void cli_quoted_word(const CliCommandLineOutCtx *args)
{
    VerbaLinea *out = args->out;
    mmgr_line_ch(out, '"');
    EMBED_CALL(cli_text_size_set.append_mark, CliTextSizeSetCfg, .out = out, .text = args->word_text, .set = "\\\"",
               .mark = '\\');
    mmgr_line_ch(out, '"');
}

static void cli_command_line_catalog_alloc_run(void)
{
    if (s_catalog.job != NULL)
    {
        return;
    }
    EMBED_CALL(cli_catalog_jobs_max.begin, CliCatalogJobsMaxCfg, .catalog = (&s_catalog), .jobs = NULL, .jobs_max = 0u,
               .params = NULL, .params_max = 0u, .steps = NULL, .steps_max = 0u, .request = NULL, .args_max = 0u,
               .lists = NULL, .lists_max = 0u, .text_out = NULL, .text_max = 0u);
    EMBED_CALL(cli_catalog_cells.take, CliCatalogCellsCfg, .catalog = &s_catalog, .cells = g_cli_line_catalog_owner,
               .jobs_max = CLI_LINE_JOBS);
}

// cli_command_line_catalog_alloc as a job, with no context
static void cli_command_line_catalog_alloc_job(void *context)
{
    (void)context;
    cli_command_line_catalog_alloc_run();
}

void cli_command_line_catalog_alloc(void)
{
    cli_job_ring_run(&s_catalog_jobs, cli_command_line_catalog_alloc_job, NULL);
}

static CliCatalog *cli_command_line_catalog_run(const CliCommandLineWordCtx *args)
{
    const char *root = args->root;
    // the catalog's cell is for the process: each read empties it and reads the tree's jobs into it again
    if (s_catalog.job == NULL)
    {
        cli_command_line_catalog_alloc_run();
    }
    else
    {
        EMBED_CALL(cli_catalog_cells.emptied, CliCatalogCellsCfg, .catalog = &s_catalog);
    }
    EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = root, .catalog = &s_catalog);
    return &s_catalog;
}

// One cli_command_line_catalog as a job: what the caller asks, and the catalog read
typedef struct
{
    const CliCommandLineWordCtx *args;
    CliCatalog *out;
} CliCommandLineCatalogJob;

static void cli_command_line_catalog_job(void *context)
{
    CliCommandLineCatalogJob *const job = context;
    job->out = cli_command_line_catalog_run(job->args);
}

CliCatalog *cli_command_line_catalog(const CliCommandLineWordCtx *args)
{
    CliCommandLineCatalogJob job = {args, NULL};
    cli_job_ring_run(&s_catalog_jobs, cli_command_line_catalog_job, &job);
    return job.out;
}

// What one call of cli_job_by_name works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    unsigned int many[CLI_LINE_JOBS];
} CliJobByNameCell;

// cli_job_by_name, working in `cell`
static unsigned int cli_job_by_name_with(const CliCommandLineCatalogAmongCtx *args, CliJobByNameCell *cell)
{
    const CliCatalog *catalog = args->catalog;
    const unsigned int jobs = (args->among != NULL) ? args->among_count : catalog->jobs;
    for (unsigned int one = 0u; one < jobs; one += 1u)
    {
        const unsigned int at = (args->among != NULL) ? args->among[one] : one;
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = catalog, .text_u32 = catalog->job[at].id),
                                         .other = args->name,
                                         .cap = CLI_POOL_BYTES}))
        {
            return at;
        }
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES});
    unsigned int found = CLI_CATALOG_NONE;
    unsigned int count = 0u;
    for (unsigned int one = 0u; one < jobs; one += 1u)
    {
        const unsigned int at = (args->among != NULL) ? args->among[one] : one;
        const char *const id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                          .text_u32 = catalog->job[at].id);
        const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_POOL_BYTES});
        const int tail =
            (size > length) && (id[size - length - 1u] == '/') &&
            (cellul.eq(&(CatenaFinitaCfg){.src = id + size - length, .other = args->name, .cap = CLI_POOL_BYTES}));
        if (tail || (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                                    .catalog_read = catalog,
                                                                    .text_u32 = catalog->job[at].title),
                                                  .other = args->name,
                                                  .cap = CLI_POOL_BYTES})))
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
        cli_message_put(&(CliMessageCfg){.id = "command-line.no-job-imp-list",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){args->name},
                                         .count = 1u});
        return CLI_CATALOG_NONE;
    }
    cli_message_put(&(CliMessageCfg){.id = "command-line.job-name-ambiguous",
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
        mmgr_line_put(args->err_msg, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->job[cell->many[at]].id));
    }
    return CLI_CATALOG_NONE;
}

unsigned int cli_job_by_name(const CliCommandLineCatalogAmongCtx *args)
{
    CliJobByNameCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_line_catalog_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const unsigned int done = cli_job_by_name_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_line_catalog_owner);
    return done;
}

typedef struct
{
    const CliCatalog *catalog;
    unsigned int job;
    const char *key;
    VerbaLinea *err_msg;
} CommandLineCtx;
// whether the job at `job` takes the param `key`: 1, or 0 with what it takes given
EMBED_INLINE int values_know(const CommandLineCtx *args)
{
    const CliCatalog *catalog = args->catalog;
    const CliJob *const one = &catalog->job[args->job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                           .catalog_read = catalog,
                                                           .text_u32 = catalog->param[one->param_first + at].key),
                                         .other = args->key,
                                         .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    const char *const job =
        EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = one->id);
    cli_message_put(&(CliMessageCfg){.id = (one->params == 0u) ? "command-line.job-takes-no-values"
                                                               : "command-line.job-value-unknown",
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
        mmgr_line_put(args->err_msg, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->param[one->param_first + at].key));
    }
    return 0;
}

int cli_job_values(const CliCommandLineCatalogCtx *args)
{
    const CliCatalog *catalog = args->catalog;
    unsigned int count = args->count;
    CliValues *values = args->values;
    EMBED_CALL(cli_catalog_key_values.values_begin, CliCatalogKeyValuesCfg, .values_out = values);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->words[at], .other = "--", .cap = CLI_POOL_BYTES}))
        {
            if (!EMBED_CALL(values_know, CommandLineCtx, .catalog = catalog, .job = args->job, .key = "arguments",
                            .err_msg = args->err_msg))
            {
                return 0;
            }
            char free_text[1u << 16u];
            VerbaLinea free = {free_text, sizeof(free_text), 0ULL};
            for (unsigned int word_text = at + 1u; word_text < count; word_text += 1u)
            {
                mmgr_line_put(&free, (word_text > at + 1u) ? " " : "");
                EMBED_CALL(cli_command_line_out_internal.quoted_word, CliCommandLineOutCtx,
                           .word_text = args->words[word_text], .out = &free);
            }
            (void)mmgr_line_finish(&free);
            EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = values,
                       .key = "arguments", .value = free_text);
            break;
        }
        const char *const equals =
            cellul.chr(&(CatenaFinitaCfg){.src = args->words[at], .cap = CLI_POOL_BYTES, .byte = '='});
        if (equals == NULL)
        {
            cli_message_put(&(CliMessageCfg){.id = "command-line.not-key-value-words",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"words"},
                                             .values = (const char *const[]){args->words[at]},
                                             .count = 1u});
            return 0;
        }
        char key[CLI_NAME_MAX_LEN];
        const embed_word size = (embed_word)(equals - args->words[at]);
        if (size >= sizeof(key))
        {
            cli_message_put(&(CliMessageCfg){.id = "command-line.not-key-value-words",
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
        EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = values, .key = key,
                   .value = equals + 1);
    }
    const CliJob *const one = &catalog->job[args->job];
    for (unsigned int at = 0u; at < one->params; at += 1u)
    {
        const CliParam *const param = &catalog->param[one->param_first + at];
        const char *const key =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = param->key);
        const char *const fallback = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = param->fallback);
        unsigned int supplied = 0u;
        (void)EMBED_CALL(cli_catalog_key.values_get, CliCatalogKeyCfg, .values = values, .key = key,
                         .count = &supplied);
        if ((fallback[0] != '\0') && (supplied == 0u))
        {
            EMBED_CALL(cli_catalog_key_values.values_append, CliCatalogKeyValuesCfg, .values_out = values, .key = key,
                       .value = fallback);
        }
    }
    return 1;
}

void cli_job_subject(const CliCommandLineCatalogJobCtx *args)
{
    const CliCatalog *catalog = args->catalog;
    const char *const file = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                        .text_u32 = catalog->job[args->job].file);
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = file, .cap = CLI_POOL_BYTES, .byte = '/'});
    const char *const from = (slash != NULL) ? slash + 1 : file;
    const char *const end =
        (slash != NULL) ? cellul.chr(&(CatenaFinitaCfg){.src = from, .cap = CLI_POOL_BYTES, .byte = '/'}) : NULL;
    const embed_word size =
        (end != NULL) ? (embed_word)(end - from) : cellul.len(&(CatenaFinitaCfg){.src = from, .cap = CLI_POOL_BYTES});
    const embed_word copied_len = (size < CLI_NAME_MAX_LEN) ? size : CLI_NAME_MAX_LEN - 1u;
    memor.cpy(&(MemoriaCfg){.dst = args->subject, .src = from, .bytes = copied_len});
    args->subject[copied_len] = '\0';
}

int cli_command_line_tree(const CliCommandLineNamedCfg *args)
{
    char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    const int found = (args->named != NULL) ? EMBED_CALL(cli_path_err_msg_full_internal.tree_at, CliPathErrMsgFullCtx,
                                                         .path = args->named, .full = root, .err_msg = err_msg)
                                            : EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = root);
    if (!found && (args->named == NULL))
    {
        mmgr_line_put(err_msg, cli_message("command-line.no-orior-project-here"));
    }
    if (found)
    {
        EMBED_CALL(cli_toolchains_root.set_tree, CliToolchainsRootCfg, .root = root);
    }
    return found;
}
