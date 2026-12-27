// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs_choice.h: the calls of job_runs.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in job_runs.c.
#ifndef RUNS_JOB_RUNS_CHOICE_H
#define RUNS_JOB_RUNS_CHOICE_H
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

// A report on its way: its type, its run, the stream of its line, and its text after the record in its movable
// cell. For an end, its code where it has one, and whether a stop ended the run
typedef struct
{
    unsigned int type;
    unsigned int stream;
    unsigned long long run;
    unsigned long long length;
    long long code;
    int has_code;
    int stopped;
} JobRunsReport;

typedef struct
{
    const JobRunsReport *report;
    const char *text;
    unsigned int at;
    unsigned long long run;
    JobRunsRun *copy;
    JobRunsRings *rings;
    JobRunsReport *popped;
} JobRunsCtx;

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

typedef struct
{
    unsigned int param;
    const char *bytes;
    unsigned long long length;
    const char *type;
    const char *text;
    unsigned int text_at;
    unsigned int *starts;
} FormCtx;

// the copy's state written anew from what the run reports: `#n running`, `#n stopped`, `#n exit N` or `#n ended`,
// the place of the word after the number located beside it
void job_runs_state_written(const JobRunsCtx *args);

// the copy's cells let go: its id, and its set of rings made free where it took one
void job_runs_run_cells_released(const JobRunsCtx *args);

// the rings' oldest line released: its bytes consumed from the text ring, its spans' segments and its record's
// released
void job_runs_oldest_released(const JobRunsCtx *args);

// each event of a run stored as a report
void job_runs_emit(const EachEventCfg *args);

// whether `type` is one of the param types whose choices are the value itself
int job_runs_type_chosen(const RowsCtx *args);

// whether the `length` bytes at `text` are as one of the words of the `other_length` bytes at `other`, a space
// between them
int job_runs_word_among(const RowsCtx *args);

// the label of the choice of the `length` bytes at `text` from the message catalog, or EMBED_NULL where the choice has
// none: a binary search of s_choice_labels
const char *job_runs_choice_label(const RowsCtx *args);

// whether `type` is the param type `text`
int job_runs_form_type_is(const FormCtx *args);

#endif
