// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// catalog.c: a catalog's jobs made, found, copied and written, and the values that a job runs with
#include "catalog.h"
#include "../json_tree/json_tree.h"

void catalog_begin(const CatalogJobsMaxCfg *args)
{
    CatalogJob *jobs = args->jobs;
    unsigned int jobs_max = args->jobs_max;
    Param *params = args->params;
    unsigned int params_max = args->params_max;
    CatalogStep *steps = args->steps;
    unsigned int steps_max = args->steps_max;
    Arg *arguments = args->request;
    unsigned int args_max = args->args_max;
    unsigned int *lists = args->lists;
    unsigned int lists_max = args->lists_max;
    char *text = args->text_out;
    unsigned int text_max = args->text_max;
    args->catalog->job = jobs;
    args->catalog->jobs = 0u;
    args->catalog->jobs_max = jobs_max;
    args->catalog->param = params;
    args->catalog->params = 0u;
    args->catalog->params_max = params_max;
    args->catalog->step = steps;
    args->catalog->steps = 0u;
    args->catalog->steps_max = steps_max;
    args->catalog->arg = arguments;
    args->catalog->args = 0u;
    args->catalog->args_max = args_max;
    args->catalog->list = lists;
    args->catalog->lists = 0u;
    args->catalog->lists_max = lists_max;
    args->catalog->text = text;
    args->catalog->used = 0u;
    args->catalog->text_max = text_max;
    args->catalog->full = 0;
    args->catalog->cells = NULL;
    // the text at 0 is the empty one
    if (text_max != 0u)
    {
        text[0] = '\0';
        args->catalog->used = 1u;
    }
}

// the max jobs, params, steps, arguments and list items, and the bytes of text, of a catalog read
#define CATALOG_LIST_MAX 16384u
#define CATALOG_TEXT_MAX (4u << 20u)

void command_line_catalog_emptied(const CatalogCellsCfg *args)
{
    Catalog *const catalog = args->catalog;
    const CellOwner *const cells = catalog->cells;
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = catalog, .jobs = catalog->job,
               .jobs_max = catalog->jobs_max, .params = catalog->param, .params_max = catalog->params_max,
               .steps = catalog->step, .steps_max = catalog->steps_max, .request = catalog->arg,
               .args_max = catalog->args_max, .lists = catalog->list, .lists_max = catalog->lists_max,
               .text_out = catalog->text, .text_max = catalog->text_max);
    catalog->cells = cells;
}

void catalog_alloc(const CatalogCellsCfg *args)
{
    const CellOwner *cells = args->cells;
    unsigned int jobs_max = args->jobs_max;
    EMBED_CALL(catalog_jobs_max.begin, CatalogJobsMaxCfg, .catalog = args->catalog, .jobs = NULL, .jobs_max = 0u,
               .params = NULL, .params_max = 0u, .steps = NULL, .steps_max = 0u, .request = NULL, .args_max = 0u,
               .lists = NULL, .lists_max = 0u, .text_out = NULL, .text_max = 0u);
    const unsigned long long job_bytes = (unsigned long long)CATALOG_LIST_MAX * sizeof(CatalogJob);
    const unsigned long long param_bytes = (unsigned long long)CATALOG_LIST_MAX * sizeof(Param);
    const unsigned long long step_bytes = (unsigned long long)CATALOG_LIST_MAX * sizeof(CatalogStep);
    const unsigned long long arg_bytes = (unsigned long long)CATALOG_LIST_MAX * sizeof(Arg);
    const unsigned long long list_bytes = (unsigned long long)CATALOG_LIST_MAX * sizeof(unsigned int);
    // the catalog's cell is the process's own internal take, persistent, taken as the process starts and never given
    // back
    char *const cell = g_platform_guard->persistent_buf_alloc(
        job_bytes + param_bytes + step_bytes + arg_bytes + list_bytes + CATALOG_TEXT_MAX, cells);
    args->catalog->cells = cells;
    args->catalog->full = cell == NULL;
    if (cell == NULL)
    {
        return;
    }
    args->catalog->job = (CatalogJob *)(void *)cell;
    args->catalog->jobs_max = (jobs_max < CATALOG_LIST_MAX) ? jobs_max : CATALOG_LIST_MAX;
    args->catalog->param = (Param *)(void *)(cell + job_bytes);
    args->catalog->params_max = CATALOG_LIST_MAX;
    args->catalog->step = (CatalogStep *)(void *)(cell + job_bytes + param_bytes);
    args->catalog->steps_max = CATALOG_LIST_MAX;
    args->catalog->arg = (Arg *)(void *)(cell + job_bytes + param_bytes + step_bytes);
    args->catalog->args_max = CATALOG_LIST_MAX;
    args->catalog->list = (unsigned int *)(void *)(cell + job_bytes + param_bytes + step_bytes + arg_bytes);
    args->catalog->lists_max = CATALOG_LIST_MAX;
    args->catalog->text = cell + job_bytes + param_bytes + step_bytes + arg_bytes + list_bytes;
    args->catalog->text_max = CATALOG_TEXT_MAX;
    // the text at 0 is the empty one
    args->catalog->text[0] = '\0';
    args->catalog->used = 1u;
}

unsigned int command_line_catalog_text(const CatalogTextProgramCfg *args)
{
    if (args->text == NULL)
    {
        return CATALOG_NONE;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    if ((args->catalog->used + size) > args->catalog->text_max)
    {
        args->catalog->full = 1;
        return 0u;
    }
    const unsigned int at = args->catalog->used;
    memor.cpy(&(MemoriaCfg){.dst = args->catalog->text + at, .src = args->text, .bytes = size});
    // the texts are below the capacity passed, which an unsigned int counts
    args->catalog->used += (unsigned int)size;
    return at;
}

const char *catalog_at(const CatalogTextCfg *args)
{
    return ((args->text_u32 == CATALOG_NONE) || (args->text_u32 >= args->catalog_read->used))
               ? ""
               : (args->catalog_read->text + args->text_u32);
}

unsigned int catalog_job(const CatalogIdGroupCfg *args)
{
    const char *id = args->id;
    const char *group = args->group;
    const char *title = args->title;
    const char *file = args->file;
    const char *about = args->about;
    const char *opens = args->opens;
    if (args->catalog->jobs >= args->catalog->jobs_max)
    {
        args->catalog->full = 1;
        return CATALOG_NONE;
    }
    CatalogJob *const job = &args->catalog->job[args->catalog->jobs];
    job->id = EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = id);
    job->group = group;
    job->title =
        EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = title);
    job->file =
        EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = file);
    job->about =
        EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = about);
    job->param_first = args->catalog->params;
    job->params = 0u;
    job->opens = opens;
    job->step_first = args->catalog->steps;
    job->steps = 0u;
    args->catalog->jobs += 1u;
    return args->catalog->jobs - 1u;
}

void catalog_param(const CatalogKeyTypeCfg *args)
{
    if ((args->catalog->jobs == 0u) || (args->catalog->params >= args->catalog->params_max))
    {
        args->catalog->full = 1;
        return;
    }
    const Param param = {EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg,
                                       .catalog = args->catalog, .text = args->key),
                            args->type,
                            args->catalog->lists,
                            0u,
                            0u,
                            args->required};
    args->catalog->param[args->catalog->params] = param;
    args->catalog->params += 1u;
    args->catalog->job[args->catalog->jobs - 1u].params += 1u;
}

typedef struct
{
    Catalog *catalog;
    unsigned int text;
    const Catalog *from;
    VerbaLinea *out;
    const char *text_text;
} CatalogCtx;
// a text put after the lists
EMBED_INLINE void on_list(const CatalogCtx *args)
{
    if (args->catalog->lists >= args->catalog->lists_max)
    {
        args->catalog->full = 1;
        return;
    }
    args->catalog->list[args->catalog->lists] = args->text;
    args->catalog->lists += 1u;
}

// A choice of a choice's param is its default where it is the first
void catalog_choice(const CatalogChoiceCfg *args)
{
    if (args->catalog->params == 0u)
    {
        args->catalog->full = 1;
        return;
    }
    Param *const param = &args->catalog->param[args->catalog->params - 1u];
    const unsigned int text = EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg,
                                         .catalog = args->catalog, .text = args->choice);
    if ((param->choices == 0u) &&
        (cellul.starts(&(CatenaFinitaCfg){.src = param->type, .other = "choice", .cap = POOL_BYTES})))
    {
        param->fallback = text;
    }
    EMBED_CALL(on_list, CatalogCtx, .catalog = args->catalog, .text = text);
    param->choices += 1u;
}

void catalog_step(const CatalogTextProgramCfg *args)
{
    if ((args->catalog->jobs == 0u) || (args->catalog->steps >= args->catalog->steps_max))
    {
        args->catalog->full = 1;
        return;
    }
    const CatalogStep step = {args->program,
                          catalog_text_program.text(args),
                          EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog,
                                     .text = args->tool_program),
                          args->system,
                          args->catalog->args,
                          0u};
    args->catalog->step[args->catalog->steps] = step;
    args->catalog->steps += 1u;
    args->catalog->job[args->catalog->jobs - 1u].steps += 1u;
}

void catalog_arg(const CatalogTypeCfg *args)
{
    if ((args->catalog->steps == 0u) || (args->catalog->args >= args->catalog->args_max))
    {
        args->catalog->full = 1;
        return;
    }
    const Arg arg = {
        args->type_u32,
        {EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = args->a),
         EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = args->b),
         EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog, .text = args->c),
         EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog,
                    .text = args->d)},
        args->separated,
        args->catalog->lists,
        0u};
    args->catalog->arg[args->catalog->args] = arg;
    args->catalog->args += 1u;
    args->catalog->step[args->catalog->steps - 1u].args += 1u;
}

void catalog_word(const CatalogWordCfg *args)
{
    if (args->catalog->args == 0u)
    {
        args->catalog->full = 1;
        return;
    }
    EMBED_CALL(on_list, CatalogCtx, .catalog = args->catalog,
               .text = EMBED_CALL(catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->catalog,
                                  .text = args->word_text));
    args->catalog->arg[args->catalog->args - 1u].words += 1u;
}

void catalog_words(const CatalogChoiceCfg *args)
{
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = args->catalog, .key = "arguments",
               .type = "words", .required = 0);
}

void catalog_trace(const CatalogChoiceCfg *args)
{
    EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = args->catalog, .key = TRACE,
               .type = "choice", .required = 1);
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = args->catalog,
               .choice = TRACE_VERBOSE);
    EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = args->catalog,
               .choice = TRACE_QUIET);
}

unsigned int catalog_find(const CatalogIdCfg *args)
{
    for (unsigned int at = 0u; at < args->catalog_read->jobs; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg,
                                                           .catalog_read = args->catalog_read,
                                                           .text_u32 = args->catalog_read->job[at].id),
                                         .other = args->id,
                                         .cap = POOL_BYTES}))
        {
            return at;
        }
    }
    return CATALOG_NONE;
}

// a text of `from` stored in `to`
EMBED_INLINE const char *command_line_from(const CatalogCtx *args)
{
    unsigned int text = args->text;
    return (text == CATALOG_NONE)
               ? NULL
               : EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = args->from, .text_u32 = text);
}

unsigned int catalog_copy(const CatalogFromCfg *args)
{
    const CatalogJob *const job = &args->from->job[args->index];
    const unsigned int made = EMBED_CALL(
        catalog_id_group.job, CatalogIdGroupCfg, .catalog = args->to,
        .id = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = job->id), .group = job->group,
        .title = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = job->title),
        .file = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = job->file),
        .about = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = job->about),
        .opens = job->opens);
    for (unsigned int at = 0u; (made != CATALOG_NONE) && (at < job->params); at += 1u)
    {
        const Param *const param = &args->from->param[job->param_first + at];
        EMBED_CALL(catalog_key_type.param, CatalogKeyTypeCfg, .catalog = args->to,
                   .key = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = param->key),
                   .type = param->type, .required = param->required);
        for (unsigned int each = 0u; each < param->choices; each += 1u)
        {
            EMBED_CALL(catalog_choice_table.choice, CatalogChoiceCfg, .catalog = args->to,
                       .choice = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from,
                                            .text = args->from->list[param->first + each]));
        }
        if (args->to->params != 0u)
        {
            args->to->param[args->to->params - 1u].fallback = EMBED_CALL(
                catalog_text_program.text, CatalogTextProgramCfg, .catalog = args->to,
                .text = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = param->fallback));
        }
    }
    for (unsigned int at = 0u; (made != CATALOG_NONE) && (at < job->steps); at += 1u)
    {
        const CatalogStep *const step = &args->from->step[job->step_first + at];
        EMBED_CALL(catalog_text_program.step, CatalogTextProgramCfg, .catalog = args->to, .program = step->program,
                   .text = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = step->text),
                   .tool_program =
                       EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = step->tool_program),
                   .system = step->system);
        for (unsigned int each = 0u; each < step->args; each += 1u)
        {
            const Arg *const arg = &args->from->arg[step->first + each];
            EMBED_CALL(command_line_catalog_type.arg, CatalogTypeCfg, .catalog = args->to, .type_u32 = arg->type,
                       .a = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = arg->text[0]),
                       .b = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = arg->text[1]),
                       .c = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = arg->text[2]),
                       .d = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from, .text = arg->text[3]),
                       .separated = arg->separated);
            for (unsigned int word_text = 0u; word_text < arg->words; word_text += 1u)
            {
                EMBED_CALL(catalog_word_table.word_text, CatalogWordCfg, .catalog = args->to,
                           .word_text = EMBED_CALL(command_line_from, CatalogCtx, .from = args->from,
                                                   .text = args->from->list[arg->first + word_text]));
            }
        }
    }
    return args->to->full ? CATALOG_NONE : made;
}

// the bytes a text of `from` takes stored again, its 0 among them, none where it is none
EMBED_INLINE unsigned long long command_line_stored_size(const CatalogCtx *args)
{
    unsigned int text = args->text;
    return (text == CATALOG_NONE)
               ? 0ULL
               : (cellul.len(&(CatenaFinitaCfg){.src = EMBED_CALL(catalog_text_table.at, CatalogTextCfg,
                                                                  .catalog_read = args->from, .text_u32 = text),
                                                .cap = POOL_BYTES}) +
                  1ULL);
}

void catalog_job_extent(const CatalogFromIndexCfg *args)
{
    CatalogExtent *extent = args->extent;
    const CatalogJob *const job = &args->from->job[args->index];
    *extent = (CatalogExtent){job->params, job->steps, 0u, 0u, 16ULL};
    extent->text += EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = job->id) +
                    EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = job->title) +
                    EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = job->file) +
                    EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = job->about);
    for (unsigned int at = 0u; at < job->params; at += 1u)
    {
        const Param *const param = &args->from->param[job->param_first + at];
        extent->text += EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = param->key) +
                        EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = param->fallback);
        extent->lists += param->choices;
        for (unsigned int each = 0u; each < param->choices; each += 1u)
        {
            extent->text += EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from,
                                       .text = args->from->list[param->first + each]);
        }
    }
    for (unsigned int at = 0u; at < job->steps; at += 1u)
    {
        const CatalogStep *const step = &args->from->step[job->step_first + at];
        extent->text +=
            EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = step->text) +
            EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = step->tool_program);
        extent->args += step->args;
        for (unsigned int each = 0u; each < step->args; each += 1u)
        {
            const Arg *const arg = &args->from->arg[step->first + each];
            for (unsigned int part = 0u; part < 4u; part += 1u)
            {
                extent->text +=
                    EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from, .text = arg->text[part]);
            }
            extent->lists += arg->words;
            for (unsigned int word_text = 0u; word_text < arg->words; word_text += 1u)
            {
                extent->text += EMBED_CALL(command_line_stored_size, CatalogCtx, .from = args->from,
                                           .text = args->from->list[arg->first + word_text]);
            }
        }
    }
}

void command_line_values_begin(const CatalogKeyValuesCfg *args)
{
    args->values_out->keys = 0u;
    args->values_out->items = 0u;
    args->values_out->used = 0u;
}

void command_line_values_append(const CatalogKeyValuesCfg *args)
{
    unsigned int at = 0u;
    while (
        (at < args->values_out->keys) &&
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->values_out->key[at], .other = args->key, .cap = POOL_BYTES})))
    {
        at += 1u;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = POOL_BYTES}) + 1ULL;
    if (((at == args->values_out->keys) && (args->values_out->keys >= VALUES_KEYS)) ||
        (args->values_out->items >= VALUES_ITEMS) || ((args->values_out->used + size) > VALUES_TEXT))
    {
        return;
    }
    if (at == args->values_out->keys)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->values_out->key[at],
                                .src = args->key,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES}) + 1u});
        args->values_out->first[at] = args->values_out->items;
        args->values_out->count[at] = 0u;
        args->values_out->keys += 1u;
    }
    // a key's values are together. The call moves those of the keys after it one along
    const unsigned int place = args->values_out->first[at] + args->values_out->count[at];
    for (unsigned int item = args->values_out->items; item > place; item -= 1u)
    {
        args->values_out->item[item] = args->values_out->item[item - 1u];
    }
    for (unsigned int other = 0u; other < args->values_out->keys; other += 1u)
    {
        args->values_out->first[other] += ((other != at) && (args->values_out->first[other] >= place)) ? 1u : 0u;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->values_out->text + args->values_out->used, .src = args->value, .bytes = size});
    args->values_out->item[place] = args->values_out->used;
    // the texts are below VALUES_TEXT
    args->values_out->used += (unsigned int)size;
    args->values_out->items += 1u;
    args->values_out->count[at] += 1u;
}

const unsigned int *command_line_values_get(const CatalogKeyCfg *args)
{
    unsigned int *count = args->count;
    for (unsigned int at = 0u; at < args->values->keys; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->values->key[at], .other = args->key, .cap = POOL_BYTES}))
        {
            *count = args->values->count[at];
            return args->values->item + args->values->first[at];
        }
    }
    *count = 0u;
    return NULL;
}

const char *command_line_values_first(const CatalogKeyCfg *args)
{
    unsigned int count = 0u;
    const unsigned int *const items = EMBED_CALL(catalog_key.values_get, CatalogKeyCfg, .values = args->values,
                                                 .key = args->key, .count = &count);
    return ((items != NULL) && (count != 0u)) ? (args->values->text + items[0]) : NULL;
}

const char *command_line_values_at(const CatalogTextValuesCfg *args)
{
    return args->values->text + args->text_u32;
}
