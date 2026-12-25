// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_lines.h: the calls of view.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in view.c.
#ifndef EDITOR_VIEW_LINES_H
#define EDITOR_VIEW_LINES_H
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
#include "view_cursors.h"
#include "view_edits.h"
#include "view_keys.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

// a comment's mark read off the string at `node` of the plugin's tree into `mark`, sized for `capacity`, empty where
// none
void view_comment_read(const ViewCtx *args);

// the node of the view's plugin's tree that the dotted key `key` reaches, JSON_NONE where it reaches none
unsigned int view_setting(const Plugin *plugin, const char *key);

unsigned long long view_lines(const ViewCtx *args);

unsigned int view_tab(const ViewCtx *args);

// The measured width in cells of the table column at index `count_u32`, the max width of the fields measured in it. It
// is 0 for an index at or past the column count
unsigned long long view_column_measured(const ViewCtx *args);

unsigned long long view_column_width(const ViewCtx *args);

// The cells a wrapped row holds: the view's columns less one, which leaves a cell for the cursor at a row's end
unsigned long long view_wrap_width(const ViewCtx *args);

unsigned int view_wrap_row_of(const ViewCtx *args);

// the indentation's step as text: a tab, or the step's spaces
unsigned long long view_step_write(const ViewCtx *args);

void view_lines_cover(const ViewCtx *args);

// The line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into `mark`
// from `at`. Where `deeper`, `count` tabs or spaces go before it. Else a tab, or as many spaces of a step of `width` as
// lead it, come out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`. A place at the line's
// start stays there where `selected`. Where the writing goes on
unsigned long long view_indent_line(const ViewCtx *args);

// the end of the line of `text`, `size` bytes, that starts at `from_u64`: its newline, or the text's end, found a
// word at a time
unsigned long long view_line_end(const ViewCtx *args);

// the first byte of `text` from `from_u64` to before `to_u64` that is neither a space nor a tab, `to_u64` where none is
unsigned long long view_line_blanks(const ViewCtx *args);

// The filled line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into
// `mark` from `at`. Its first filled byte is at `start_value`. It gets the language's line mark as a comment, `count`
// bytes and `units_u64` units, at the indentation `col`. Where `marked` already, the mark and a space after it come
// out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`, the anchor after the edit where
// `after`. Where the writing goes on
unsigned long long view_comment_line(const ViewCtx *args);

// This function reads the start and the length of `line` of the stored text `one` into `start` and `length`
void view_line_place(const CliStoredText *one, unsigned long long line, unsigned long long *start,
                     unsigned long long *length);

// what the file writer's line gets as a write of a text read whole: the text's lines put into it
int view_text_put(VerbaLinea *line, void *context);

#endif
