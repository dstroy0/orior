// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs_rows.c: the Run pane's rows (job_runs.h). The rows are in sections, set out in order. Each section holds its
// first row, its rows, their type, the item they read, and the flags of its one row. Each is a cell of the store's, set
// out anew as the store changes, with the cells past those set out given back.
//
// The sections are a group's, a job's, the chosen job's file and about, and a param's. Also the choices of the focused
// param, a run's, and the lines of the displayed run and its end. A binary search over the sections' starts finds a
// row. Its texts point into the catalog, or into the rows' own buffers. Those hold what the call copied out of the
// store's cells for the row last read.
#include "../../../../includes/runner/job_runs_internal.h"

#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

// A choice that the pane shows by a label from the message catalog. The value is what the job stores and the command
// line takes, and the label is the catalog ID of its text
typedef struct
{
    const char *value;
    const char *label;
} RowsChoiceLabel;

// the choices with a label, in the byte order of their values for the binary search. A choice of no entry shows its
// value, as a name that a tool gives does
static const RowsChoiceLabel s_choice_labels[] = {
    {"as Go chooses", "job-runs-rows.choice-go-default"},
    {"build", "job-runs-rows.choice-build"},
    {"files", "job-runs-rows.choice-one-folder"},
    {"one file", "job-runs-rows.choice-one-file"},
    {CLI_TRACE_QUIET, "job-runs-rows.choice-quiet"},
    {"run", "job-runs-rows.choice-run"},
    {"run as the system runs it", "job-runs-rows.choice-run-system-path"},
    {"this machine", "job-runs-rows.choice-host"},
    {CLI_TRACE_VERBOSE, "job-runs-rows.choice-verbose"},
};

typedef struct
{
    int write;
    unsigned int at;
    unsigned int start;
    unsigned int count;
    unsigned int type;
    unsigned int item;
    unsigned int flags;
    unsigned int row_at;
    unsigned int job;
    const char *text;
    unsigned long long length;
    const char *other;
    unsigned long long other_length;
} RowsCtx;

// the group, the run, the line's text and its spans, and the param's value of the row or line last read. The call
// copies each out of the store's cells, and a reader reads them before the next row
static CliJobRunsGroup s_row_group;
static CliJobRunsRun s_row_run;
static char s_row_text[CLI_JOB_RUNS_LINE_MAX];
static char s_row_value[CLI_JOB_RUNS_FIELD_MAX];
static char s_line_text[CLI_JOB_RUNS_LINE_MAX];
static CliTerminalXtermSpan s_line_spans[CLI_JOB_RUNS_LINE_SPANS];

// the section `at` written where the call writes the sections, from the row `start`, with `count` rows of `type` that
// read `item`
EMBED_INLINE void section_put(const RowsCtx *args)
{
    if (args->write && (args->at < CLI_JOB_RUNS_SECTIONS_MAX))
    {
        const CliJobRunsSection section = {args->start, args->count, args->type, args->item, args->flags};
        (void)EMBED_CALL(cli_job_runs_cells.section_write, CliJobRunsCellCfg, .at = args->at, .section = &section);
    }
}

// whether a run of the job `job` goes
EMBED_INLINE int job_live(const RowsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        CliJobRunsRun run;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        if (run.live && (run.job == args->job))
        {
            return 1;
        }
    }
    return 0;
}

// the flags of the run `item`: live, ended with 0, ended otherwise or stopped, and displayed
EMBED_INLINE unsigned int run_flags(const RowsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    CliJobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[args->item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    const int failed = !run.live && (run.stopped || (run.has_code && (run.code != 0LL)));
    const int ok = !run.live && !run.stopped && run.has_code && (run.code == 0LL);
    return (run.live ? CLI_JOB_RUN_LIVE : 0u) | (ok ? CLI_JOB_RUN_OK : 0u) | (failed ? CLI_JOB_RUN_FAILED : 0u) |
           ((run.run == store->displayed) ? CLI_JOB_RUN_DISPLAYED : 0u);
}

// whether `type` is one of the param types whose choices are the value itself
EMBED_INLINE int type_chosen(const RowsCtx *args)
{
    return cellul.eq(
               &(CatenaFinitaCfg){.src = args->text, .other = CLI_JOB_RUNS_TYPE_CHOICE, .cap = CLI_NAME_MAX_LEN}) ||
           cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = CLI_JOB_RUNS_TYPE_MANY, .cap = CLI_NAME_MAX_LEN});
}

// the chosen job's sections positioned from `start` from the section `at`, written where `write` is: how many
EMBED_INLINE unsigned int chosen_positioned(const RowsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    const CliJob *const job = &store->catalog->job[args->job];
    unsigned int at = args->at;
    unsigned int row = args->start;
    EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
               .type = CLI_JOB_RUN_ABOUT, .item = args->job);
    at += 1u;
    row += 1u;
    for (unsigned int param = 0u; param < store->form_params; param += 1u)
    {
        const CliParam *const one = &store->catalog->param[job->param_first + param];
        const unsigned int flags =
            (one->required ? CLI_JOB_RUN_REQUIRED : 0u) | ((param == store->focus) ? CLI_JOB_RUN_FOCUSED : 0u);
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                   .type = CLI_JOB_RUN_PARAM, .item = param, .flags = flags);
        at += 1u;
        row += 1u;
        if ((param == store->focus) && (one->choices != 0u))
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = one->choices,
                       .type = CLI_JOB_RUN_CHOICE, .item = param);
            at += 1u;
            row += one->choices;
        }
    }
    for (unsigned int run = 0u; run < store->runs; run += 1u)
    {
        CliJobRunsRun one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[run], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        if (one.job != args->job)
        {
            continue;
        }
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                   .type = CLI_JOB_RUN_RUN, .item = run, .flags = EMBED_CALL(run_flags, RowsCtx, .item = run));
        at += 1u;
        row += 1u;
        if (one.run != store->displayed)
        {
            continue;
        }
        // the lines in flight are at max CLI_LINES_MAX, inside an unsigned int
        const unsigned int lines = (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &one.rings->line});
        if (lines != 0u)
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = lines,
                       .type = CLI_JOB_RUN_LINE, .item = run);
            at += 1u;
            row += lines;
        }
        if (!one.live)
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                       .type = CLI_JOB_RUN_END, .item = run, .flags = EMBED_CALL(run_flags, RowsCtx, .item = run));
            at += 1u;
        }
    }
    return at - args->at;
}

// every section positioned in order, written into the store's cell where `write` is: how many
EMBED_INLINE unsigned int sections_positioned(const RowsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    const int filtered = store->filter.length != 0ULL;
    unsigned int at = 0u;
    unsigned int row = 0u;
    for (unsigned int group = 0u; group < store->groups; group += 1u)
    {
        CliJobRunsGroup one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.group[group], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        if (filtered && (one.listed == 0u))
        {
            continue;
        }
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                   .type = CLI_JOB_RUN_GROUP, .item = group, .flags = one.open ? CLI_JOB_RUN_OPEN : 0u);
        at += 1u;
        row += 1u;
        for (unsigned int member = 0u; one.open && (member < one.count); member += 1u)
        {
            unsigned int job = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_job_runs_store.order,
                                    .offset = (unsigned long long)(one.first + member) * sizeof(job),
                                    .dst = &job,
                                    .bytes = sizeof(job)});
            unsigned char passes_1 = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = g_cli_job_runs_store.passes, .offset = job, .dst = &passes_1, .bytes = sizeof(passes_1)});

            if (!passes_1)
            {
                continue;
            }
            const unsigned int flags = ((job == store->chosen) ? CLI_JOB_RUN_CHOSEN : 0u) |
                                       (EMBED_CALL(job_live, RowsCtx, .job = job) ? CLI_JOB_RUN_LIVE : 0u);
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                       .type = CLI_JOB_RUN_JOB, .item = job, .flags = flags);
            at += 1u;
            row += 1u;
            if (job != store->chosen)
            {
                continue;
            }
            const unsigned int positioned =
                EMBED_CALL(chosen_positioned, RowsCtx, .write = args->write, .at = at, .start = row, .job = job);
            // the call reads the rows that the chosen job's sections take as it sets them out. A count of sections
            // alone reads no rows
            for (unsigned int each = 0u; args->write && (each < positioned) && (at + each < CLI_JOB_RUNS_SECTIONS_MAX);
                 each += 1u)
            {
                CliJobRunsSection section;
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = g_cli_job_runs_store.section[at + each],
                                        .offset = 0ULL,
                                        .dst = &section,
                                        .bytes = sizeof(section)});
                row += section.count;
            }
            at += positioned;
        }
    }
    return at;
}

// the place of the section the row `row_at` is in: the last whose first row is at max it
EMBED_INLINE unsigned int section_at(const RowsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    unsigned int low = 0u;
    unsigned int high = store->sections;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliJobRunsSection section;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.section[middle], .offset = 0ULL, .dst = &section, .bytes = sizeof(section)});
        if (section.start <= args->row_at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the `length` bytes at `text` are as one of the words of the `other_length` bytes at `other`, a space
// between them
EMBED_INLINE int word_among(const RowsCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->other_length;)
    {
        // the word's end at the next space, found a word at a time
        const unsigned long long end =
            EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->other, .at = at,
                       .size = args->other_length, .set = " ");
        if (((end - at) == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = args->other + at, .other = args->text, .bytes = args->length}) == 0))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

// the label of the choice of the `length` bytes at `text` from the message catalog, or NULL where the choice has none:
// a binary search of s_choice_labels
EMBED_INLINE const char *choice_label(const RowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = (unsigned int)(sizeof(s_choice_labels) / sizeof(s_choice_labels[0]));
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const value = s_choice_labels[middle].value;
        const unsigned long long value_length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = CLI_NAME_MAX_LEN});
        const unsigned long long shorter = (value_length < args->length) ? value_length : args->length;
        // the first different byte orders the two, and else the shorter goes first
        const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = value, .other = args->text, .bytes = shorter});
        const embed_iword order =
            (bytes != 0) ? bytes : ((value_length < args->length) ? -1 : ((value_length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return cli_message(s_choice_labels[middle].label);
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

void cli_job_runs_sections_settle(const CliJobRunsCtx *args)
{
    (void)args;
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    const unsigned int was_rows = store->rows;
    const unsigned int was_sections = store->sections;
    const unsigned int count = EMBED_CALL(sections_positioned, RowsCtx, .write = 0);
    store->sections = (count <= CLI_JOB_RUNS_SECTIONS_MAX) ? count : CLI_JOB_RUNS_SECTIONS_MAX;
    if (store->sections != 0u)
    {
        (void)EMBED_CALL(sections_positioned, RowsCtx, .write = 1);
    }
    for (unsigned int at = store->sections; at < was_sections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->section[at], g_cli_job_runs_owner);
        store->section[at] = NULL;
    }
    CliJobRunsSection last = {0};
    if (store->sections != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_cli_job_runs_store.section[store->sections - 1u],
                                .offset = 0ULL,
                                .dst = &last,
                                .bytes = sizeof(last)});
    }
    store->rows = last.start + last.count;
    store->rows_before = (store->rows > was_rows) ? was_rows : store->rows;
}

unsigned int cli_job_runs_row_count(const CliJobRunsRowCfg *args)
{
    (void)args;
    return g_cli_job_runs_store.rows;
}

int cli_job_runs_row_read(const CliJobRunsRowCfg *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    CliJobRunsSection section;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
        .offset = 0ULL,
        .dst = &section,
        .bytes = sizeof(section)});
    const unsigned int offset = args->row_at - section.start;
    const CliCatalog *const catalog = store->catalog;
    CliJobRunRow *const row = args->row_out;
    *row = (CliJobRunRow){0};
    row->type = section.type;
    row->flags = section.flags;
    switch (section.type)
    {
    case CLI_JOB_RUN_GROUP:
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_job_runs_store.group[section.item],
                                                                     .offset = 0ULL,
                                                                     .dst = &s_row_group,
                                                                     .bytes = sizeof(s_row_group)});
        row->text = s_row_group.name;
        row->second = s_row_group.listed_text;
        row->second_length = s_row_group.listed_length;
        row->number = s_row_group.listed;
        break;
    case CLI_JOB_RUN_JOB: {
        const CliJob *const job = &catalog->job[section.item];
        const char *const title =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->title);
        row->text = (title[0] != '\0') ? title
                                       : EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg,
                                                    .catalog_read = catalog, .text_u32 = job->id);
        row->depth = 1u;
        break;
    }
    case CLI_JOB_RUN_ABOUT: {
        const CliJob *const job = &catalog->job[section.item];
        row->text =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->file);
        row->second =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = job->about);
        row->depth = 2u;
        break;
    }
    case CLI_JOB_RUN_PARAM:
    case CLI_JOB_RUN_CHOICE: {
        const CliParam *const param = &catalog->param[catalog->job[store->chosen].param_first + section.item];
        const unsigned long long length = EMBED_CALL(cli_job_runs_internal.form_value, CliJobRunsCtx,
                                                     .param = section.item, .value_out = s_row_value);
        // a choice of many holds its values as words with a space between them, and a choice of one holds one value
        const int many =
            cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = CLI_JOB_RUNS_TYPE_MANY, .cap = CLI_NAME_MAX_LEN});
        if (section.type == CLI_JOB_RUN_CHOICE)
        {
            const char *const choice = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                                  .text_u32 = catalog->list[param->first + offset]);
            const unsigned long long choice_length =
                cellul.len(&(CatenaFinitaCfg){.src = choice, .cap = CLI_JOB_RUNS_FIELD_MAX});
            const int chosen =
                many ? EMBED_CALL(word_among, RowsCtx, .text = choice, .length = choice_length, .other = s_row_value,
                                  .other_length = length)
                     : ((length == choice_length) &&
                        (memor.cmp(&(MemoriaCfg){.src = s_row_value, .other = choice, .bytes = length}) == 0));
            row->flags |= chosen ? CLI_JOB_RUN_CHOSEN : 0u;
            const char *const label = EMBED_CALL(choice_label, RowsCtx, .text = choice, .length = choice_length);
            row->text = (label != NULL) ? label : choice;
            row->depth = 3u;
            break;
        }
        row->text =
            EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog, .text_u32 = param->key);
        row->second = s_row_value;
        row->second_length = length;
        if (length == 0ULL)
        {
            row->second = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                     .text_u32 = param->fallback);
            row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second, .cap = CLI_JOB_RUNS_FIELD_MAX});
            row->flags |= (row->second_length != 0ULL) ? CLI_JOB_RUN_DEFAULTED : 0u;
        }
        // the value of a choice of one shows its label where it has one
        const int one = cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "choice", .cap = CLI_NAME_MAX_LEN});
        const char *const label =
            one ? EMBED_CALL(choice_label, RowsCtx, .text = row->second, .length = row->second_length) : NULL;
        if (label != NULL)
        {
            row->second = label;
            row->second_length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_POOL_BYTES});
        }
        row->depth = 2u;
        break;
    }
    case CLI_JOB_RUN_RUN:
    case CLI_JOB_RUN_END: {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_job_runs_store.run[section.item],
                                                                     .offset = 0ULL,
                                                                     .dst = &s_row_run,
                                                                     .bytes = sizeof(s_row_run)});
        const unsigned int from = (section.type == CLI_JOB_RUN_END) ? s_row_run.word_at : 0u;
        row->text = s_row_run.state + from;
        row->text_length = s_row_run.state_length - from;
        row->number = s_row_run.run;
        row->depth = (section.type == CLI_JOB_RUN_END) ? 3u : 2u;
        break;
    }
    default: {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_job_runs_store.run[section.item],
                                                                     .offset = 0ULL,
                                                                     .dst = &s_row_run,
                                                                     .bytes = sizeof(s_row_run)});
        CliJobRunsRings *const rings = s_row_run.rings;
        // the line's record is the segment `offset` past the line ring's front
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front});
        CliJobRunsLine line;
        memor.cpy(&(MemoriaCfg){.dst = &line,
                                .src = anularis.seg_at(&(AnularisCfg){
                                    .ring = &rings->line, .index = MMGR_RING_WRAP(front + offset, CLI_LINES_MAX)}),
                                .bytes = sizeof(line)});
        row->text = s_row_text;
        // the line's plain bytes out of the text ring. They are ahead of its tail by the bytes put before them, less
        // the bytes consumed since. That difference wraps right in the unsigned int
        const unsigned long long text_length =
            (line.length < CLI_JOB_RUNS_LINE_MAX) ? line.length : CLI_JOB_RUNS_LINE_MAX - 1ULL;
        anularis.peek(&(AnularisCfg){.ring = &rings->text,
                                     .offset = line.start - rings->text_taken,
                                     .dst = (embed_u8 *)(void *)s_row_text,
                                     .bytes = text_length});
        s_row_text[text_length] = '\0';
        row->text_length = text_length;
        row->stream = line.stream;
        row->number = s_row_run.run;
        row->depth = 3u;
        row->flags |= cli_job_runs_selected() ? CLI_JOB_RUN_SELECTED : 0u;
        break;
    }
    }
    // a text that is not a run's or a value's carries its end, its bytes counted to it
    if ((row->text != NULL) && (row->text_length == 0ULL) && (section.type != CLI_JOB_RUN_LINE))
    {
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = CLI_LINES_TEXT});
    }
    if ((row->second != NULL) && (row->second_length == 0ULL))
    {
        row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second, .cap = CLI_LINES_TEXT});
    }
    return 1;
}

int cli_job_runs_line_read(const CliJobRunsRowCfg *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    CliJobRunsSection section;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
        .offset = 0ULL,
        .dst = &section,
        .bytes = sizeof(section)});
    if (section.type != CLI_JOB_RUN_LINE)
    {
        return 0;
    }
    CliJobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[section.item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    CliJobRunsRings *const rings = run.rings;
    // the line's record is the segment `row_at - start` past the line ring's front
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front});
    CliJobRunsLine line;
    memor.cpy(&(MemoriaCfg){
        .dst = &line,
        .src = anularis.seg_at(&(AnularisCfg){
            .ring = &rings->line, .index = MMGR_RING_WRAP(front + (args->row_at - section.start), CLI_LINES_MAX)}),
        .bytes = sizeof(line)});
    // the line's plain bytes out of the text ring. They are ahead of its tail by the bytes put before them, less the
    // bytes consumed since. That difference wraps right in the unsigned int. Also its spans, one segment each from its
    // first
    const unsigned long long length =
        (line.length < CLI_JOB_RUNS_LINE_MAX) ? line.length : CLI_JOB_RUNS_LINE_MAX - 1ULL;
    anularis.peek(&(AnularisCfg){.ring = &rings->text,
                                 .offset = line.start - rings->text_taken,
                                 .dst = (embed_u8 *)(void *)s_line_text,
                                 .bytes = length});
    s_line_text[length] = '\0';
    const unsigned int spans = (line.spans < CLI_JOB_RUNS_LINE_SPANS) ? line.spans : CLI_JOB_RUNS_LINE_SPANS;
    for (unsigned int at = 0u; at < spans; at += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = &s_line_spans[at],
            .src = anularis.seg_at(&(AnularisCfg){
                .ring = &rings->span, .index = MMGR_RING_WRAP(line.span_first + at, CLI_JOB_RUNS_SPANS_MAX)}),
            .bytes = sizeof(s_line_spans[0])});
    }
    *args->line_out = (CliJobRunLine){s_line_text, length, (spans != 0u) ? s_line_spans : NULL, spans, line.stream};
    return 1;
}

// The job `job` chosen, with its id and its end in the store, and its newest run displayed. Where `write` is 1 and the
// job is the chosen one, the call lets it go instead. The form starts empty
EMBED_INLINE void job_choose(const RowsCtx *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    store->chosen = (args->write && (store->chosen == args->job)) ? CLI_CATALOG_NONE : args->job;
    const char *const id =
        (store->chosen != CLI_CATALOG_NONE)
            ? EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = store->catalog,
                         .text_u32 = store->catalog->job[args->job].id)
            : NULL;
    const unsigned long long length =
        (id != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_PATH_MAX_LEN - 1ULL}) : 0ULL;
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = store->chosen_id, .src = id, .bytes = length});
    }
    store->chosen_id[length] = '\0';
    store->displayed = 0ULL;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        CliJobRunsRun run;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        store->displayed = (run.job == store->chosen) ? run.run : store->displayed;
    }
    EMBED_CALL(cli_job_runs_internal.form_clear, CliJobRunsCtx, .values = NULL);
}

int cli_job_runs_choose(const CliJobRunsRowCfg *args)
{
    const CliCatalog *const catalog = g_cli_job_runs_store.catalog;
    if ((catalog == NULL) || (args->id == NULL))
    {
        return 0;
    }
    for (unsigned int job = 0u; job < catalog->jobs; job += 1u)
    {
        const char *const id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                          .text_u32 = catalog->job[job].id);
        if (cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->id, .cap = CLI_PATH_MAX_LEN}))
        {
            if (!args->chosen_stays)
            {
                EMBED_CALL(job_choose, RowsCtx, .job = job, .write = 0);
                EMBED_CALL(cli_job_runs_internal.sections_settle, CliJobRunsCtx, .values = NULL);
            }
            if (args->path_out != NULL)
            {
                VerbaLinea path = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
                mmgr_line_put(&path, EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->job[job].file));
                (void)mmgr_line_finish(&path);
            }
            return 1;
        }
    }
    return 0;
}

int cli_job_runs_menu(const CliJobRunsRowCfg *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    CliJobRunsSection section;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
        .offset = 0ULL,
        .dst = &section,
        .bytes = sizeof(section)});
    if (section.type == CLI_JOB_RUN_JOB)
    {
        // the rows run with the job's id, which each row copies
        const char *const id = EMBED_CALL(cli_catalog_text_table.at, CliCatalogTextCfg, .catalog_read = store->catalog,
                                          .text_u32 = store->catalog->job[section.item].id);
        cli_menus_own_begin();
        (void)cli_menus_own_named(&(CliMenusCfg){.command = "job-start", .item_args = id});
        if (EMBED_CALL(job_live, RowsCtx, .job = section.item))
        {
            (void)cli_menus_own_named(&(CliMenusCfg){.command = "job-stop", .item_args = id});
        }
        cli_menus_own_line();
        (void)cli_menus_own_named(&(CliMenusCfg){.command = "job-edit", .item_args = id});
        (void)cli_menus_own_named(&(CliMenusCfg){.command = "job-copy-path", .item_args = id});
        return 1;
    }
    if (section.type != CLI_JOB_RUN_LINE)
    {
        return 0;
    }
    // Copy runs with the row's number, and Copy all and Select all with no word
    char number[24];
    VerbaLinea line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&line, args->row_at, 1u);
    (void)mmgr_line_finish(&line);
    cli_menus_own_begin();
    (void)cli_menus_own_named(&(CliMenusCfg){.command = "output-copy", .item_args = number});
    (void)cli_menus_own_named(&(CliMenusCfg){.command = "output-copy-all", .item_args = ""});
    (void)cli_menus_own_named(&(CliMenusCfg){.command = "output-select-all", .item_args = ""});
    return 1;
}

void cli_job_runs_select_all(void)
{
    g_cli_job_runs_store.lines_selected = g_cli_job_runs_store.displayed;
}

int cli_job_runs_selected(void)
{
    return (g_cli_job_runs_store.lines_selected != 0ULL) &&
           (g_cli_job_runs_store.lines_selected == g_cli_job_runs_store.displayed);
}

int cli_job_runs_row_press(const CliJobRunsRowCfg *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    store->lines_selected = 0ULL;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    CliJobRunsSection section;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
        .offset = 0ULL,
        .dst = &section,
        .bytes = sizeof(section)});
    const unsigned int item = section.item;
    switch (section.type)
    {
    case CLI_JOB_RUN_GROUP: {
        CliJobRunsGroup group;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.group[item], .offset = 0ULL, .dst = &group, .bytes = sizeof(group)});
        group.open = !group.open;
        (void)EMBED_CALL(cli_job_runs_cells.group_write, CliJobRunsCellCfg, .at = item, .group = &group);
        break;
    }
    case CLI_JOB_RUN_JOB:
        EMBED_CALL(job_choose, RowsCtx, .job = item, .write = 1);
        break;
    case CLI_JOB_RUN_PARAM: {
        store->focus = item;
        EMBED_CALL(cli_job_runs_internal.sections_settle, CliJobRunsCtx, .values = NULL);
        const CliParam *const param = &store->catalog->param[store->catalog->job[store->chosen].param_first + item];
        return !EMBED_CALL(type_chosen, RowsCtx, .text = param->type);
    }
    case CLI_JOB_RUN_CHOICE:
        EMBED_CALL(cli_job_runs_internal.choice_take, CliJobRunsCtx, .param = item,
                   .choice = args->row_at - section.start);
        return 0;
    case CLI_JOB_RUN_RUN: {
        CliJobRunsRun run;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        store->displayed = run.run;
        break;
    }
    default:
        return 0;
    }
    EMBED_CALL(cli_job_runs_internal.sections_settle, CliJobRunsCtx, .values = NULL);
    return 0;
}

unsigned int cli_job_runs_follow(const CliJobRunsScrollCfg *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    const int was_last = (args->scroll_top + args->capacity) >= store->rows_before;
    return (was_last && (store->rows > args->capacity)) ? store->rows - args->capacity : args->scroll_top;
}
