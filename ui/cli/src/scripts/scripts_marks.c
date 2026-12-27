// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_marks.c: the marks that the script plugins put on the lines of files. A plugin's marks on one file are a set,
// and the plugin's next set on that file takes the whole place of the last. A set with no marks takes the last out.
//
// The thread of the call writes the set's marks into a movable cell of their count, in the order of their lines. A
// job of the marks' ring then puts the cell in the table of the sets. The table is a static array at
// CLI_SCRIPTS_MARKED. Only a job of the ring reads and writes it. The editor reads the marks of the lines in view once
// for each frame
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/text/messages/messages.h"
#include "scripts_internal.h"

// One set: the plugin's id, the file's path from the tree's top, the cell of its marks and their count
typedef struct
{
    char id[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    const CarcerMovableEntry *cell;
    unsigned int count;
} ScriptsMarked;

// The sets and their count, and 1 where a set changed after the last step. Only a job of the ring reads and writes them
static ScriptsMarked s_marked[CLI_SCRIPTS_MARKED];
static unsigned int s_marked_count;
static int s_marks_moved;

// the job ring of the marks
static JobRing s_marks_jobs = JOB_RING_INIT(s_marks_jobs);

// One call of the marks as a job: what the caller asks, the cell that goes back after the job, and the result
typedef struct
{
    const CliScriptsMarksCfg *args;
    const CarcerMovableEntry *cell;
    const CarcerMovableEntry *released;
    unsigned int result;
} ScriptsMarksJob;

typedef struct
{
    const ScriptsMarked *marked;
    unsigned long long line;
} ScriptsMarksCtx;

// the place in a set's cell of the mark `at_`
#define CLI_SCRIPTS_MARK_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliScriptsMark))

// two marks in the order of their lines
static int marks_order(const void *one, const void *other)
{
    const CliScriptsMark *const first = (const CliScriptsMark *)one;
    const CliScriptsMark *const second = (const CliScriptsMark *)other;
    if (first->line != second->line)
    {
        return (first->line < second->line) ? -1 : 1;
    }
    return 0;
}

// the first mark of the set `marked` at the line `line` or after it, the set's count where none is. The marks of a set
// are in the order of their lines, and the search halves them
EMBED_INLINE unsigned int marks_first(const ScriptsMarksCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->marked->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        unsigned long long line = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->marked->cell,
                                                                     .offset = CLI_SCRIPTS_MARK_AT(middle),
                                                                     .dst = &line,
                                                                     .bytes = EMBED_SIZEOF(line)});
        if (line < args->line)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the set `at` is of the file at `path`, and of the plugin `id` where `id` is not EMBED_NULL
EMBED_INLINE int marks_set_is(const ScriptsMarksJob *job, unsigned int at)
{
    const int same_path =
        cellul.eq(&(CatenaFinitaCfg){.src = s_marked[at].path, .other = job->args->path, .cap = PATH_MAX_LEN});
    return same_path &&
           ((job->args->id == EMBED_NULL) ||
            cellul.eq(&(CatenaFinitaCfg){.src = s_marked[at].id, .other = job->args->id, .cap = NAME_MAX_LEN}));
}

// The job of a set: the cell put in the place of the plugin's last set on the file. That set's cell goes back after
// the job. A set with no marks takes the last out, and its place takes the table's last set. The result is 0 where the
// set is new and CLI_SCRIPTS_MARKED sets fill the table, and the new cell goes back
static void marks_set_job(void *context)
{
    ScriptsMarksJob *const job = context;
    unsigned int found = s_marked_count;
    for (unsigned int at = 0u; at < s_marked_count; at += 1u)
    {
        if (marks_set_is(job, at))
        {
            found = at;
            break;
        }
    }
    job->result = 1u;
    if (found < s_marked_count)
    {
        job->released = s_marked[found].cell;
        if (job->args->count == 0u)
        {
            s_marked_count -= 1u;
            s_marked[found] = s_marked[s_marked_count];
        }
        else
        {
            s_marked[found].cell = job->cell;
            s_marked[found].count = job->args->count;
        }
        s_marks_moved = 1;
        return;
    }
    if (job->args->count == 0u)
    {
        return;
    }
    if (s_marked_count == CLI_SCRIPTS_MARKED)
    {
        job->released = job->cell;
        job->result = 0u;
        return;
    }
    ScriptsMarked *const marked = &s_marked[s_marked_count];
    VerbaLinea id = {marked->id, EMBED_SIZEOF(marked->id), 0ULL};
    mmgr_line_put(&id, job->args->id);
    (void)mmgr_line_finish(&id);
    VerbaLinea path = {marked->path, EMBED_SIZEOF(marked->path), 0ULL};
    mmgr_line_put(&path, job->args->path);
    (void)mmgr_line_finish(&path);
    marked->cell = job->cell;
    marked->count = job->args->count;
    s_marked_count += 1u;
    s_marks_moved = 1;
}

int cli_scripts_marks_set(const CliScriptsMarksCfg *args)
{
    ScriptsMarksJob job = {args, EMBED_NULL, EMBED_NULL, 0u};
    if (args->count != 0u)
    {
        job.cell = g_platform_guard->movable_buf_alloc(CLI_SCRIPTS_MARK_AT(args->count), g_scripts_owner);
        if (job.cell == EMBED_NULL)
        {
            mmgr_line_put(args->err_msg, command_line_message("scripts-calls.no-memory-call"));
            return 0;
        }
        EMBED_CALL(sort_records, SortRecordsCfg, .base = args->marks, .count = args->count,
                   .size = EMBED_SIZEOF(CliScriptsMark), .order = marks_order);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = job.cell, .offset = 0ULL, .src = args->marks, .bytes = CLI_SCRIPTS_MARK_AT(args->count)});
    }
    job_ring_run(&s_marks_jobs, marks_set_job, &job);
    if (job.released != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(job.released, g_scripts_owner);
    }
    if (job.result == 0u)
    {
        mmgr_line_put(args->err_msg, command_line_message("scripts-calls.too-many-marked-files"));
    }
    return (int)job.result;
}

// The job of a count or a read: the marks of every set on the file at `path`, on the lines from `line` for `lines`.
// A read copies them into `marks_out` up to `capacity`, where `marks_out` is not EMBED_NULL. The result is their count
static void marks_lines_job(void *context)
{
    ScriptsMarksJob *const job = context;
    const CliScriptsMarksCfg *const args = job->args;
    job->result = 0u;
    for (unsigned int at = 0u; (args->path != EMBED_NULL) && (at < s_marked_count); at += 1u)
    {
        if (!marks_set_is(job, at))
        {
            continue;
        }
        const unsigned int first =
            EMBED_CALL(marks_first, ScriptsMarksCtx, .marked = &s_marked[at], .line = args->line);
        const unsigned int end =
            EMBED_CALL(marks_first, ScriptsMarksCtx, .marked = &s_marked[at], .line = args->line + args->lines);
        for (unsigned int mark = first; mark < end; mark += 1u)
        {
            if (args->marks_out != EMBED_NULL)
            {
                if (job->result == args->capacity)
                {
                    return;
                }
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_marked[at].cell,
                                                                             .offset = CLI_SCRIPTS_MARK_AT(mark),
                                                                             .dst = &args->marks_out[job->result],
                                                                             .bytes = EMBED_SIZEOF(CliScriptsMark)});
            }
            job->result += 1u;
        }
    }
}

unsigned int cli_scripts_marks_counted(const CliScriptsMarksCfg *args)
{
    const CliScriptsMarksCfg asked = {.path = args->path, .line = args->line, .lines = args->lines};
    ScriptsMarksJob job = {&asked, EMBED_NULL, EMBED_NULL, 0u};
    job_ring_run(&s_marks_jobs, marks_lines_job, &job);
    return job.result;
}

unsigned int cli_scripts_marks_read(const CliScriptsMarksCfg *args)
{
    const CliScriptsMarksCfg asked = {.path = args->path,
                                      .line = args->line,
                                      .lines = args->lines,
                                      .marks_out = args->marks_out,
                                      .capacity = args->capacity};
    ScriptsMarksJob job = {&asked, EMBED_NULL, EMBED_NULL, 0u};
    job_ring_run(&s_marks_jobs, marks_lines_job, &job);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = args->marks_out, .count = job.result,
               .size = EMBED_SIZEOF(CliScriptsMark), .order = marks_order);
    return job.result;
}

// the job of a step: whether a set changed after the last step, and none has after
static void marks_step_job(void *context)
{
    ScriptsMarksJob *const job = context;
    job->result = (unsigned int)s_marks_moved;
    s_marks_moved = 0;
}

int cli_scripts_marks_step(void)
{
    ScriptsMarksJob job = {EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u};
    job_ring_run(&s_marks_jobs, marks_step_job, &job);
    return (int)job.result;
}
