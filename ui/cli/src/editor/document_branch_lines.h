// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_lines.h: the calls of document_branch.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in document_branch.c.
#ifndef EDITOR_DOCUMENT_BRANCH_LINES_H
#define EDITOR_DOCUMENT_BRANCH_LINES_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_branch_states.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

#define CLI_DOC_STEP 256u

#define CLI_DOC_ALL_BYTES 0xffffffffffffffffULL

// what the walk saves of a line: how many runs it found, and the column that the line ends at. Then the columns of the
// runs, and their names
#define CLI_DOC_RECORD_HEAD 2u

void *document_branch_work_room(const DocumentBranchCtx *args);

unsigned int *document_branch_record_alloc(const DocumentBranchCtx *args);

unsigned int *document_branch_line_record(const DocumentBranchCtx *args);

// `bytes` of zeros written from `at` of the movable cell `cell`, a block at a time
void document_branch_cell_zeroed(const DocumentBranchCtx *args);

void document_branch_units_utf8(const DocumentBranchCtx *args);

void document_branch_line_append(const DocumentBranchCtx *args);

void document_branch_lines_write(const DocumentBranchCtx *args);

unsigned long long document_branch_lines_measure(const DocumentBranchCtx *args);

void document_branch_runs_append(const DocumentBranchCtx *args);

int document_branch_runs_capacity(const DocumentBranchCtx *args);

void document_branch_runs_save(const DocumentBranchCtx *args);

int document_branch_runs_existing(const DocumentBranchCtx *args);

// the lines that the view mirrors, moved to those from `from` to before `to`. The lines of a paged text that the view
// lets go let their runs go with them. The walk colors again a line that the view comes to mirror and that saves no
// runs that exist, as it comes to it. The return is the count of those lines
unsigned int document_branch_cache_moved(const DocumentBranchCtx *args);

// how many lines in order from `at` of the `count` at `number` follow one another
unsigned long long document_branch_lines_following(const DocumentBranchCtx *args);

// the place of the record of runs the line `line` saves in the text's runs cell: DOC_NO_RUNS where it saves none
unsigned int document_branch_runs_place(const DocumentBranchCtx *args);

// how many runs the record at `place` holds, those that start at or past `columns` left off where it is not 0
unsigned int document_branch_record_runs(const DocumentBranchCtx *args);

// the line asked of the text `one_read`, or the count of its lines where it is past them. A line of a text is among
// the lines that it counts, which an unsigned int counts
unsigned int document_branch_line_asked(const DocumentBranchCtx *args);

// the bars of the line that a record saves, arranged on the map. A run with a name gets a bar, and the empty name a
// gap. The gap that opens the line is `tab` cells for each unit
void document_branch_map_line(const DocumentBranchCtx *args);

// the lines asked of a stored text, `first_u64` to `last_u64` cut to the text, into `first_pointer` and `end_pointer`,
// the last of them. The own state of the colorer that the walk enters the first in goes into `entered`, with the scope
// after its mark left out. The call writes the lines into `out`, with a newline between each two. For a paged text, it
// writes its key into `text_out`, NAME_MAX_LEN bytes. Then a reader reads its lines through the pages outside the
// jobs of the store
void document_branch_lines_stored(const DocumentBranchCtx *args);

// the lines `from` to `to` of the paged text under the key `text` read through its pages and written into `out`, a
// newline between each two
void document_branch_lines_paged(const DocumentBranchCtx *args);

// the lines of `line_characters` from `first` to before `to` that the bytes of the range reach, counted, one at the
// least. The call takes the bytes spent from those of the range, where it counts them. It puts their bytes, each with
// its newline, into `units_pointer`, and those of the longest into `max_pointer`
unsigned int document_branch_lines_spent(const DocumentBranchCtx *args);

// the run of lines of `one` to color about `at`, below the origin of the walk where `down` is 1. The call puts its
// first line, and the line after its last, into `first` and `end`. That is no more than CLI_DOC_STEP of them that reach
// from `at`, down or up. It is none outside the lines from `low` to before `high` that the walk colors. Where
// `yielding` is 1, it is none that a coloring under way claims. A run down whose line above ends in no known state
// reaches as far above as DOC_PREFIX lines to color reach
void document_branch_run_get(const DocumentBranchCtx *args);

void document_branch_bounds(const DocumentBranchCtx *args);

#endif
