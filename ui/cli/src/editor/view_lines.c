// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_lines.c: the calls of view_lines.h, with the steps that only they take
#include "view_lines.h"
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
void view_comment_read(const ViewCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = node, .length_pointer = &length);
    VerbaLinea line = {args->mark, args->capacity, 0ULL};
    mmgr_line_put_n(&line, (text != EMBED_NULL) ? text : "", (text != EMBED_NULL) ? length : 0ULL);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        args->mark[0] = '\0';
    }
}

// the node of the view's plugin's tree that the dotted key `key` reaches, JSON_NONE where it reaches none
unsigned int view_setting(const Plugin *plugin, const char *key)
{
    return EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = plugin->json, .node = plugin->root,
                      .key = key);
}

// the text's lines: how many, as far as the pages' index read for a paged text
unsigned long long view_lines(const ViewCtx *args)
{
    if (args->view_read->paged)
    {
        unsigned long long lines = 0ULL;
        int whole = 0;
        return EMBED_CALL(cli_pages.count, CliPagesCfg, .key = args->view_read->key, .lines = &lines, .whole = &whole)
                   ? lines
                   : 0ULL;
    }
    EditorShape shape;
    return EMBED_CALL(document_text.shape, DocumentTextCfg, .key = args->view_read->key, .shape = &shape) ? shape.lines
                                                                                                          : 0ULL;
}

// the tab's width in cells and the indentation's step, as the indentation sets them
unsigned int view_tab(const ViewCtx *args)
{
    return (args->view_read->indent.sized && (args->view_read->indent.size != 0u)) ? args->view_read->indent.size
                                                                                   : VIEW_TAB;
}

// The measured width in cells of the table column at index `count_u32`, the max width of the fields measured in it. It
// is 0 for an index at or past the column count
unsigned long long view_column_measured(const ViewCtx *args)
{
    unsigned long long width = 0ULL;
    if ((args->view_read->column_width != EMBED_NULL) && (args->count_u32 < args->view_read->column_count))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->column_width,
                                                                     .offset = args->count_u32 * EMBED_SIZEOF(width),
                                                                     .dst = &width,
                                                                     .bytes = EMBED_SIZEOF(width)});
    }
    return width;
}

// The width in cells of the table column at index `count_u32`. It is the width a VIEW_COLUMN input set for it, or
// its measured width where none set one
unsigned long long view_column_width(const ViewCtx *args)
{
    unsigned long long width = 0ULL;
    if ((args->view_read->column_set != EMBED_NULL) && (args->count_u32 < CLI_VIEW_TABLE_COLUMNS))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->column_set,
                                                                     .offset = args->count_u32 * EMBED_SIZEOF(width),
                                                                     .dst = &width,
                                                                     .bytes = EMBED_SIZEOF(width)});
    }
    return (width != 0ULL) ? width : view_column_measured(args);
}

// The cells a wrapped row holds: the view's columns less one, which leaves a cell for the cursor at a row's end
unsigned long long view_wrap_width(const ViewCtx *args)
{
    return (args->view_read->columns > 1u) ? args->view_read->columns - 1ULL : 1ULL;
}

unsigned int view_wrap_row_of(const ViewCtx *args)
{
    unsigned int row = 0u;
    while ((row + 1u < args->count_u32) && (args->wrap_out[row + 1u].from <= args->col))
    {
        row += 1u;
    }
    return row;
}

// the indentation's step as text: a tab, or the step's spaces
unsigned long long view_step_write(const ViewCtx *args)
{
    const unsigned long long begun = args->out->at;
    if (args->view_read->indent.tabs == 1)
    {
        mmgr_line_ch(args->out, '\t');
    }
    else
    {
        for (unsigned long long at = 0ULL; at < view_tab(args); at += 1ULL)
        {
            mmgr_line_ch(args->out, ' ');
        }
    }
    return args->out->at - begun;
}

// the lines the selection covers; a selection that ends at a later line's start leaves that line out
void view_lines_cover(const ViewCtx *args)
{
    unsigned long long *first = args->first_pointer;
    unsigned long long *last = args->last_pointer;
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view_read, .from_pointer = &from, .to_pointer = &to);
    *first = from.line;
    *last = ((to.line > from.line) && (to.col == 0ULL)) ? to.line - 1ULL : to.line;
}

// The line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into `mark`
// from `at`. Where `deeper`, `count` tabs or spaces go before it. Else a tab, or as many spaces of a step of `width` as
// lead it, come out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`. A place at the line's
// start stays there where `selected`. Where the writing goes on
unsigned long long view_indent_line(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    const char *const text = args->text;
    const unsigned long long read = args->from_u64;
    const unsigned long long end = args->to_u64;
    const unsigned long long line = args->line;
    unsigned long long at = args->at;
    unsigned long long cut = 0ULL;
    unsigned long long added = 0ULL;
    if (args->deeper)
    {
        added = args->count;
        memor.set(&(MemoriaCfg){.dst = args->mark + at, .val = args->tabs ? '\t' : ' ', .bytes = added});
        at += added;
    }
    else if ((read < end) && (text[read] == '\t'))
    {
        cut = 1ULL;
    }
    else
    {
        const unsigned long long room = ((end - read) < args->width) ? (end - read) : args->width;
        cut = cellul.span(&(CatenaFinitaCfg){.src = text + read, .cap = room, .other = " "});
    }
    memor.cpy(&(MemoriaCfg){.dst = args->mark + at, .src = text + read + cut, .bytes = end - read - cut});
    at += end - read - cut;
    if ((added == 0ULL) && (cut == 0ULL))
    {
        return at;
    }
    const Position from = {line, 0ULL};
    const Position to = {line, cut};
    const Position ends = {line, added};
    if (view->cursor.line == line)
    {
        *args->cursor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->cursor, .from = from, .to = to,
                                           .end = ends, .after = (view->cursor.col > 0ULL) || !args->selected);
    }
    if (view->anchor.line == line)
    {
        *args->anchor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->anchor, .from = from, .to = to,
                                           .end = ends, .after = (view->anchor.col > 0ULL) || !args->selected);
    }
    return at;
}

// the end of the line of `text`, `size` bytes, that starts at `from_u64`: its newline, or the text's end, found a
// word at a time
unsigned long long view_line_end(const ViewCtx *args)
{
    return EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text, .at = args->from_u64,
                      .size = args->size, .set = "\n");
}

// the first byte of `text` from `from_u64` to before `to_u64` that is neither a space nor a tab, `to_u64` where none is
unsigned long long view_line_blanks(const ViewCtx *args)
{
    const unsigned long long from = args->from_u64;
    return (from < args->to_u64) ? from + cellul.span(&(CatenaFinitaCfg){
                                              .src = &args->text[from], .cap = args->to_u64 - from, .other = " \t"})
                                 : from;
}

// The filled line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into
// `mark` from `at`. Its first filled byte is at `start_value`. It gets the language's line mark as a comment, `count`
// bytes and `units_u64` units, at the indentation `col`. Where `marked` already, the mark and a space after it come
// out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`, the anchor after the edit where
// `after`. Where the writing goes on
unsigned long long view_comment_line(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    const char *const text = args->text;
    const unsigned long long read = args->from_u64;
    const unsigned long long end = args->to_u64;
    const unsigned long long blanks = args->start_value;
    const unsigned long long token = args->count;
    const unsigned long long line = args->line;
    char *const put = args->mark;
    unsigned long long at = args->at;
    // the blanks are a byte a unit: a place among them is their count
    const unsigned long long place = args->marked ? blanks - read : args->col;
    const int spaced = (blanks + token < end) && (text[blanks + token] == ' ');
    const unsigned long long space_after = spaced ? 1ULL : 0ULL;
    const unsigned long long cut = args->marked ? (token + space_after) : 0ULL;
    const Position from = {line, place};
    const Position to = {line, place + (args->marked ? (cut - token) + args->units_u64 : 0ULL)};
    const Position ends = {line, args->marked ? place : place + args->units_u64 + 1ULL};
    if (view->cursor.line == line)
    {
        *args->cursor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->cursor, .from = from, .to = to,
                                           .end = ends, .after = 1);
    }
    if (view->anchor.line == line)
    {
        *args->anchor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->anchor, .from = from, .to = to,
                                           .end = ends, .after = args->after);
    }
    memor.cpy(&(MemoriaCfg){.dst = put + at, .src = text + read, .bytes = place});
    at += place;
    if (!args->marked)
    {
        memor.cpy(&(MemoriaCfg){.dst = put + at, .src = view->comment_line, .bytes = token});
        at += token;
        put[at] = ' ';
        at += 1ULL;
    }
    const unsigned long long rest = read + place + cut;
    memor.cpy(&(MemoriaCfg){.dst = put + at, .src = text + rest, .bytes = end - rest});
    return at + (end - rest);
}

// This function reads the start and the length of `line` of the stored text `one` into `start` and `length`
void view_line_place(const CliStoredText *one, unsigned long long line, unsigned long long *start,
                     unsigned long long *length)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->lines.starts, .offset = line * EMBED_SIZEOF(*start), .dst = start, .bytes = EMBED_SIZEOF(*start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one->lines.lengths,
                                                                 .offset = line * EMBED_SIZEOF(*length),
                                                                 .dst = length,
                                                                 .bytes = EMBED_SIZEOF(*length)});
}

// what the file writer's line gets as a write of a text read whole: the text's lines put into it
int view_text_put(VerbaLinea *line, void *context)
{
    const ViewSaveCfg *const saving = (const ViewSaveCfg *)context;
    return EMBED_CALL(document_out.file_put, DocumentOutCfg, .key = saving->key, .out = line,
                      .err_msg = saving->err_msg);
}
