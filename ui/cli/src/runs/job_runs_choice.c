// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs_choice.c: the calls of job_runs_choice.h, with the steps that only they take
#include "job_runs_choice.h"
#include "../../../../includes/develop/runner/job_runs.h"
#include "../../../../includes/develop/runner/job_runs_internal.h"
#include "../../../../includes/develop/runner/runner.h"
#include "../../../../includes/program/command_line/command_line_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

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
    {TRACE_QUIET, "job-runs-rows.choice-quiet"},
    {"run", "job-runs-rows.choice-run"},
    {"run as the system runs it", "job-runs-rows.choice-run-system-path"},
    {"this machine", "job-runs-rows.choice-host"},
    {TRACE_VERBOSE, "job-runs-rows.choice-verbose"},
};

// the copy's state written anew from what the run reports: `#n running`, `#n stopped`, `#n exit N` or `#n ended`,
// the place of the word after the number located beside it
void job_runs_state_written(const JobRunsCtx *args)
{
    JobRunsRun *const run = args->copy;
    VerbaLinea line = {run->state, EMBED_SIZEOF(run->state), 0ULL};
    mmgr_line_ch(&line, '#');
    mmgr_line_decimal(&line, run->run, 1u);
    mmgr_line_ch(&line, ' ');
    // the state's bytes are fewer than its array's, far inside an unsigned int
    run->word_at = (unsigned int)line.at;
    if (run->live)
    {
        mmgr_line_put(&line, "running");
    }
    else if (run->stopped)
    {
        mmgr_line_put(&line, "stopped");
    }
    else if (run->has_code)
    {
        mmgr_line_put(&line, "exit ");
        mmgr_line_put(&line, (run->code < 0LL) ? "-" : "");
        // the code's magnitude is a long long's, read as unsigned
        mmgr_line_decimal(&line, (unsigned long long)((run->code < 0LL) ? -run->code : run->code), 1u);
    }
    else
    {
        mmgr_line_put(&line, "ended");
    }
    // the state's bytes are fewer than its array's
    run->state_length = mmgr_line_ok(&line) ? (unsigned int)line.at : 0u;
}

// the copy's cells let go: its id, and its set of rings made free where it took one
void job_runs_run_cells_released(const JobRunsCtx *args)
{
    (void)g_platform_guard->movable_buf_release(args->copy->job_id, g_job_runs_owner);
    if (args->copy->rings_taken != EMBED_NULL)
    {
        *args->copy->rings_taken = 0u;
    }
}

// the rings' oldest line released: its bytes consumed from the text ring, its spans' segments and its record's
// released
void job_runs_oldest_released(const JobRunsCtx *args)
{
    JobRunsRings *const rings = args->rings;
    embed_word front = 0u;
    if (!anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front}))
    {
        return;
    }
    // a segment of the line ring is one line record, positioned at the record's alignment
    const JobRunsLine *const line =
        (const JobRunsLine *)(const void *)anularis.seg_at(&(AnularisCfg){.ring = &rings->line, .index = front});
    anularis.consume(&(AnularisCfg){.ring = &rings->text, .bytes = line->length});
    rings->text_taken += line->length;
    for (unsigned int at = 0u; at < line->spans; at += 1u)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &rings->span});
    }
    anularis.seg_release(&(AnularisCfg){.ring = &rings->line});
}

// what a run of the pane reports on its own thread, as a report of the store. Its type and its stream come from the
// words of the runner
void job_runs_emit(const EachEventCfg *args)
{
    const RunEvent *const event = args->event;
    const int stderr_stream = (event->stream != EMBED_NULL) &&
                              cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "stderr", .cap = 8ULL});
    const int command_stream = (event->stream != EMBED_NULL) &&
                               cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "command", .cap = 8ULL});
    EMBED_CALL(job_runs_report.store, JobRunsReportCfg,
               .type = (event->type == RUN_EVENT_START)  ? JOB_RUNS_STARTED
                       : (event->type == RUN_EVENT_LINE) ? JOB_RUNS_LINE
                                                         : JOB_RUNS_ENDED,
               .run = event->run, .job = event->job,
               .stream = stderr_stream ? JOB_RUN_STDERR : (command_stream ? JOB_RUN_COMMAND : JOB_RUN_STDOUT),
               .text = event->text, .has_code = event->has_code, .code = event->code, .stopped = event->stopped);
}

// whether `type` is one of the param types whose choices are the value itself
int job_runs_type_chosen(const RowsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = JOB_RUNS_TYPE_CHOICE, .cap = NAME_MAX_LEN}) ||
           cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = JOB_RUNS_TYPE_MANY, .cap = NAME_MAX_LEN});
}

// whether the `length` bytes at `text` are as one of the words of the `other_length` bytes at `other`, a space
// between them
int job_runs_word_among(const RowsCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->other_length;)
    {
        // the word's end at the next space, found a word at a time
        const unsigned long long end =
            EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->other, .at = at,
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

// the label of the choice of the `length` bytes at `text` from the message catalog, or EMBED_NULL where the choice has
// none: a binary search of s_choice_labels
const char *job_runs_choice_label(const RowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = (unsigned int)(EMBED_SIZEOF(s_choice_labels) / EMBED_SIZEOF(s_choice_labels[0]));
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const value = s_choice_labels[middle].value;
        const unsigned long long value_length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = NAME_MAX_LEN});
        const unsigned long long shorter = (value_length < args->length) ? value_length : args->length;
        // the first different byte orders the two, and else the shorter goes first
        const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = value, .other = args->text, .bytes = shorter});
        const embed_iword order =
            (bytes != 0) ? bytes : ((value_length < args->length) ? -1 : ((value_length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return command_line_message(s_choice_labels[middle].label);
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
    return EMBED_NULL;
}

// whether `type` is the param type `text`
int job_runs_form_type_is(const FormCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = args->text, .cap = NAME_MAX_LEN});
}
