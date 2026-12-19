// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_fields.c: the fields of the bar of the Dopesheet and the loop range, as Spine gives them. The frame
// field shows the frame on show. The boxes of Loop Start and End show the ends of the loop range, and each is empty
// while the range has no such end.
//
// A press on a field opens it with its number selected. A digit goes over the selection, or after the digits. Backspace
// erases, Enter or Tab puts the number, and Escape closes the field with no change. An empty box clears its end.
//
// Loop Start and End set their end to the frame on show, and a second press clears it. While the range has both ends
// and Repeat is on, a playback stays inside the range. The range is not part of the text
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// the digits that a field takes
#define FIELD_DIGITS "0123456789"

// the number that the field `field` shows, REDDO2D_NONE for an end that the loop range does not hold
static unsigned int field_number(unsigned int field)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int ends[CLI_SKELETON_FIELDS] = {editor->at, editor->loop_ends[0], editor->loop_ends[1]};
    return ends[(field < CLI_SKELETON_FIELDS) ? field : 0u];
}

void cli_skeleton_field_opened(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at >= CLI_SKELETON_FIELDS) || (editor->mode != CLI_SKELETON_EDITOR_ANIMATE))
    {
        return;
    }
    const unsigned int number = field_number(args->at);
    VerbaLinea line = {editor->field_text, sizeof(editor->field_text), 0u, NULL, NULL, 0u};
    if (number != REDDO2D_NONE)
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    editor->field = args->at;
    editor->field_open = 1;
    // a frame has a few digits at most, far inside an unsigned int
    editor->field_length = (unsigned int)line.at;
    editor->field_selected = 1;
}

int cli_skeleton_field_typed(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->field_open)
    {
        return 0;
    }
    const unsigned long long digits =
        cellul.span(&(CatenaFinitaCfg){.src = args->text, .cap = args->length, .other = FIELD_DIGITS});
    const unsigned int kept = editor->field_selected ? 0u : editor->field_length;
    // a typed text of digits that has no room or holds another byte changes nothing
    if ((digits != args->length) || (args->length > (unsigned long long)(CLI_SKELETON_FIELD_BYTES - 1u - kept)))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->field_text + kept, .src = args->text, .bytes = args->length);
    // the digits are fewer than CLI_SKELETON_FIELD_BYTES, far inside an unsigned int
    editor->field_length = kept + (unsigned int)args->length;
    editor->field_selected = 0;
    return 1;
}

// The number of the open field put. The frame field shows its frame, and a box sets its end of the loop range, or
// clears it where it is empty. Each end is the last frame at most
static void field_put(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int field = editor->field;
    editor->field_open = 0;
    if ((field >= CLI_SKELETON_FIELDS) || (editor->span.frames == 0u))
    {
        return;
    }
    editor->field_text[editor->field_length] = '\0';
    const unsigned long long asked = cellul.to_ulong(&(TransfiguroCfg){.src = editor->field_text});
    const unsigned int last = editor->span.frames - 1u;
    // the number is the last frame at most, inside an unsigned int
    const unsigned int frame = (asked < (unsigned long long)last) ? (unsigned int)asked : last;
    if (field == CLI_SKELETON_FIELD_FRAME)
    {
        (void)((editor->field_length != 0u) &&
               EMBED_CALL(cli_skeleton_sheet.framed, CliSkeletonEditorCfg, .at = frame));
        return;
    }
    editor->loop_ends[field - CLI_SKELETON_FIELD_START] = (editor->field_length != 0u) ? frame : REDDO2D_NONE;
}

int cli_skeleton_field_key(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->field_open)
    {
        return 0;
    }
    const int erases = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL});
    const int puts = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Tab", .cap = 16ULL});
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        editor->field_open = 0;
    }
    if (erases)
    {
        editor->field_length = editor->field_selected ? 0u : (editor->field_length - (editor->field_length != 0u));
        editor->field_selected = 0;
    }
    if (puts)
    {
        field_put();
    }
    return 1;
}

void cli_skeleton_field_closed(const CliSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.field_open = 0;
}

void cli_skeleton_loop_set(const CliSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at > 1u) || (editor->mode != CLI_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
    {
        return;
    }
    unsigned int *const end = &editor->loop_ends[args->at];
    *end = (*end == REDDO2D_NONE) ? editor->at : REDDO2D_NONE;
}

int skeleton_editor_loop_range(unsigned int *start_out, unsigned int *end_out)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int last = (editor->span.frames != 0u) ? (editor->span.frames - 1u) : 0u;
    const unsigned int start = editor->loop_ends[0];
    const unsigned int end = editor->loop_ends[1];
    const int set = (start != REDDO2D_NONE) && (end != REDDO2D_NONE) && (start < end) && (end <= last);
    *start_out = set ? start : 0u;
    *end_out = set ? end : last;
    return set;
}
