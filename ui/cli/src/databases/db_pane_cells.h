// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_pane_cells.h: the calls of db_pane.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in db_pane.c.
#ifndef DATABASES_DB_PANE_CELLS_H
#define DATABASES_DB_PANE_CELLS_H
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "db_grid.h"
#include "db_internal.h"
#include "db_pane.h"
#include "embed_atomic.h"
#include "embed_types.h"
#include "sql.h"

typedef struct
{
    const Json *json;
    unsigned int node;
    unsigned int at;
    const char *name;
    const char *table;
    unsigned long long bytes;
    char *text_out;
    unsigned long long capacity;
} DbPaneTreeCtx;

typedef struct
{
    const CliDbFailure *failure;
    const char *text;
    unsigned int at;
    CliDbOpen *open;
} DbPaneActCtx;

// One cli_db_pane_head_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneHeadCfg *args;
    unsigned int out;
} CliDbPaneHeadRowsJob;

// the bytes of a string member `name` of the object `node`, 0 where it has none
unsigned long long db_pane_member_length(const DbPaneTreeCtx *args);

// a movable cell of `bytes` bytes, taken with the first `at` bytes of `cell` copied in through a cell of this call. The
// new cell, or EMBED_NULL where the cells cannot meet it, with the old left as it is
const CarcerMovableEntry *db_pane_cell_grown(const DbPaneTreeCtx *args);

void cli_db_pane_head_rows_job(void *context);

// whether a failure is the server's refusal of the password
int db_pane_refused_password(const DbPaneActCtx *args);

#endif
