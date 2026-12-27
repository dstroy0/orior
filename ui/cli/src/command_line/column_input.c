// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// column_input.c: the block of Column Selection Mode, the lines and the columns between the anchor and the cursor. An
// input over the block is one edit for each of its lines
#include "column_input.h"

#include "view_switches.h"

#include "../editor/view_edits.h"

#include "../../../../includes/base/system_calls/system_calls.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/platform/platform.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the block: its lines, the last among them, and its columns from `low` to before `high`
typedef struct
{
    unsigned long long first;
    unsigned long long last;
    unsigned long long low;
    unsigned long long high;
} ColumnBlock;

static int column_is(const ViewInput *input, const char *name)
{
    return (input->type == EDITOR_VIEW_KEY) &&
           cellul.eq(&(CatenaFinitaCfg){.src = input->name, .other = name, .cap = LABEL_MAX_LEN});
}

// the block of the view `key` into `block`. 1, or 0 where the mode is off or the selection is inside one line
static int column_block(const char *key, ColumnBlock *block)
{
    Position cursor = {0ULL, 0ULL};
    Position anchor = {0ULL, 0ULL};
    int on = 0;
    if (!EMBED_CALL(cli_view_switches.checked, CliViewSwitchesCfg, .name = "column-mode", .on_out = &on) || !on ||
        !view_cursor(&(ViewCursorCfg){.key = key, .cursor = &cursor, .anchor = &anchor}) ||
        (anchor.line == cursor.line))
    {
        return 0;
    }
    const int down = anchor.line < cursor.line;
    const int right = anchor.col < cursor.col;
    *block = (ColumnBlock){.first = down ? anchor.line : cursor.line,
                           .last = down ? cursor.line : anchor.line,
                           .low = right ? anchor.col : cursor.col,
                           .high = right ? cursor.col : anchor.col};
    return 1;
}

// the units that `size` bytes of `text` take
static unsigned long long column_units(const char *text, unsigned long long size)
{
    unsigned long long units = 0ULL;
    for (unsigned long long at = 0ULL; at < size;)
    {
        unsigned long long step = 0ULL;
        const unsigned int character =
            EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .at = at, .size = size, .length = &step);
        units += (character >= 0x10000u) ? 2ULL : 1ULL;
        at += (step != 0ULL) ? step : 1ULL;
    }
    return units;
}

// the selection of the view `key` from the column `col` of the line `first` to the same column of the line `last`
static void column_block_set(const char *key, unsigned long long first, unsigned long long last, unsigned long long col)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = first, .column = col}, .err_msg = &err_msg);
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key,
                     .input = &(ViewInput){.type = VIEW_POSITION, .row = last, .column = col, .shift = 1},
                     .err_msg = &err_msg);
}

// the span of each line of `block` in the clipboard, a line each
static void column_copied(const char *key, const ColumnBlock *block)
{
    const unsigned long long width = block->high - block->low;
    // a unit takes 3 bytes of UTF-8 at most, and each line its end
    const unsigned long long bytes = ((block->last - block->first + 1ULL) * ((width * 3ULL) + 1ULL)) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_view_owner);
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc((width + 1ULL) * EMBED_SIZEOF(unsigned short), g_view_owner);
    if ((text != EMBED_NULL) && (units != EMBED_NULL))
    {
        VerbaLinea out = {text, bytes, 0ULL};
        for (unsigned long long line = block->first; line <= block->last; line += 1ULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &count,
                             .dst = units, .capacity = width, .from = block->low);
            const unsigned long long past = (count > block->low) ? (count - block->low) : 0ULL;
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .units = units,
                       .count = (past < width) ? past : width, .out = &out);
            mmgr_line_put(&out, (line < block->last) ? "\n" : "");
        }
        const unsigned long long size = (mmgr_line_finish(&out) != 0ULL) ? out.at : 0ULL;
        (void)command_line_clipboard_text_write(&(SizeTextCtx){.size = size, .text = text});
    }
    g_platform_guard->buf_release(units, g_view_owner);
    g_platform_guard->buf_release(text, g_view_owner);
}

// Each line of `block` with its span taken out, and with the text of `input` in its place where `input` has text. The
// edits and the text of each line go in one cell of the temporary tier
static void column_edited(const char *key, const ColumnBlock *block, const ViewInput *input)
{
    const int typed = input->type == VIEW_TEXT;
    const int flat = block->low == block->high;
    const int back = flat && column_is(input, "Backspace");
    const int forward = flat && column_is(input, "Delete");
    const unsigned long long length = typed ? input->length : 0ULL;
    const unsigned long long lines = block->last - block->first + 1ULL;
    const unsigned long long text_bytes = typed ? (lines * (block->low + length + 1ULL)) : 1ULL;
    Edit *const edits = g_platform_guard->temporary_buf_alloc((lines * EMBED_SIZEOF(Edit)) + text_bytes, g_view_owner);
    if (edits == EMBED_NULL)
    {
        return;
    }
    char *const texts = (char *)(edits + lines);
    unsigned long long used = 0ULL;
    unsigned int count = 0u;
    for (unsigned long long line = block->first; line <= block->last; line += 1ULL)
    {
        unsigned long long size = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = key, .line = line, .count = &size,
                         .dst = EMBED_NULL, .capacity = 0ULL, .from = 0ULL);
        unsigned long long from = (block->low < size) ? block->low : size;
        unsigned long long to = (block->high < size) ? block->high : size;
        // a block of no width takes one unit before it or after it, where the line has one there
        from = (back && (block->low > 0ULL) && (block->low <= size)) ? (block->low - 1ULL) : from;
        to = (forward && (block->low < size)) ? (block->low + 1ULL) : to;
        if (!typed && (from == to))
        {
            continue;
        }
        const unsigned long long pad = (typed && (size < block->low)) ? (block->low - size) : 0ULL;
        char *const text = texts + used;
        memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = pad});
        memor.cpy(&(MemoriaCfg){.dst = text + pad, .src = typed ? input->text : "", .bytes = length});
        used += pad + length;
        // the lines are no more than the view holds, which an unsigned int counts
        edits[count] = (Edit){(Position){line, from}, (Position){line, to}, text, pad + length};
        count += 1u;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int applied = (count == 0u) || EMBED_CALL(cli_view_edits.apply, CliViewEditsCfg, .key = key, .edit = edits,
                                                    .count = count, .err_msg = &err_msg);
    g_platform_guard->buf_release(edits, g_view_owner);
    if (!applied)
    {
        const int known = mmgr_line_finish(&err_msg) != 0ULL;
        notice_post(
            &(NoticesCfg){.text = known ? why : command_line_message("window-notice.cannot-edit"), .failed = 1});
        return;
    }
    // the block stands after the text typed, or where its spans went
    const unsigned long long gone = (back && (block->low > 0ULL)) ? (block->low - 1ULL) : block->low;
    column_block_set(key, block->first, block->last, typed ? (block->low + column_units(input->text, length)) : gone);
}

int cli_column_input(const char *key, const ViewInput *input)
{
    ColumnBlock block;
    const int copies = column_is(input, "Mod+C");
    const int cuts = column_is(input, "Mod+X");
    const int edits = (input->type == VIEW_TEXT) || cuts || column_is(input, "Backspace") || column_is(input, "Delete");
    if ((!copies && !edits) || !column_block(key, &block))
    {
        return 0;
    }
    if (copies || cuts)
    {
        column_copied(key, &block);
    }
    if (edits)
    {
        column_edited(key, &block, input);
    }
    return 1;
}
