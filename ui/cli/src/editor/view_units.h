// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_units.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_UNITS_H
#define EDITOR_VIEW_UNITS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_types.h"
#include "vim.h"

void *view_cell_copy(const ViewCtx *args);

char *view_edit_text_copy(const ViewCtx *args);

unsigned short *view_units_copy(const ViewCtx *args);

// the first character of the string node `node` as a unit, 0 where the node is no string or it is empty
unsigned int view_character_get(const ViewCtx *args);

// 1 where the units from `from_u64` to before `to_u64` of `units_read` are spaces and tabs alone. They go into a
// temporary cell as UTF-8, and a span of blanks measures them there
int view_units_blank(const ViewCtx *args);

// The units of the line `line` into a temporary cell, and their count into `capacity_pointer`. A paged text reads
// the line through the pages. The caller gives the cell back. The call gives NULL where no cell is there
unsigned short *view_units_alloc(const ViewCtx *args);

unsigned long long view_units_get(const ViewCtx *args);

int view_word_unit(const ViewCtx *args);

int view_blank_unit(const ViewCtx *args);

Position view_position_end(const ViewCtx *args);

// A character in its other case: with `upper` its capital, else its small character. This covers the characters of
// ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic, and any other stays as it is. Each stays as many bytes of UTF-8
// as it was
unsigned int view_unit_case(const ViewCtx *args);

// whether a unit is a character, and whether it carries a title's word on, a character, a digit or an apostrophe
int view_unit_character(const ViewCtx *args);

int view_unit_word_on(const ViewCtx *args);

#endif
