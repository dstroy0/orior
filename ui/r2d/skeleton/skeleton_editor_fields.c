// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_fields.c: the fields of the bar of the Dopesheet and the loop range, as Spine gives them. The frame
// field shows the frame on show. The boxes of Loop Start and End show the ends of the loop range, and each is empty
// while the range has no such end.
//
// A press on a field opens it with its number selected. A digit goes over the selection, or after the digits. Backspace
// erases, Enter or Tab puts the number, and Escape closes the field with no change. An empty box clears its end.
// The number fields of the transform tools open and take text in the same way (skeleton_editor_values.c). So does the
// field of Length of a bone (skeleton_editor_bone_keys.c).
//
// Loop Start and End set their end to the frame on show, and a second press clears it. While the range has both ends
// and Repeat is on, a playback stays inside the range. The range is not part of the text
#include "skeleton_editor_internal.h"

#include "memoria_operor/memoria_operor.h"

// the bytes that a field of the bar takes, and those that a field of a transform tool takes
#define FIELD_DIGITS "0123456789"
#define FIELD_NUMBERS "0123456789+-*/."
// the bytes that no text of an event takes, as a quoted word of the grammar has no escape
#define FIELD_UNWORDED "\"\r\n\t"
// the share of a step of Length while Shift is down
#define FIELD_FINE 0.1f

// the number that the field `field` shows, REDDO2D_NONE for an end that the loop range does not hold
static unsigned int field_number(unsigned int field)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int ends[R2D_SKELETON_FIELDS] = {editor->at, editor->loop_ends[0], editor->loop_ends[1]};
    return ends[(field < R2D_SKELETON_FIELDS) ? field : 0u];
}

// 1 where the field `field` is one of an event
static int field_evented(unsigned int field)
{
    return (field >= R2D_SKELETON_FIELD_EVENT) && (field < R2D_SKELETON_FIELD_CONSTRAINT);
}

// 1 where the field `field` is one of a constraint
static int field_constrained(unsigned int field)
{
    return field >= R2D_SKELETON_FIELD_CONSTRAINT;
}

// 1 where the field `field` has a text of an event, which takes each byte but a quote and a control byte
static int field_worded(unsigned int field)
{
    return (field == (R2D_SKELETON_FIELD_EVENT + R2D_SKELETON_EVENT_STRING)) ||
           (field == (R2D_SKELETON_FIELD_EVENT + R2D_SKELETON_EVENT_AUDIO));
}

// the field `field` of a transform tool opened with its number selected, where the toolbar shows it
static void field_value_opened(unsigned int field)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const char *text = NULL;
    if (field == R2D_SKELETON_FIELD_COLOR)
    {
        text = skeleton_editor_bone_color_text();
    }
    else if (field == R2D_SKELETON_FIELD_LENGTH)
    {
        text = skeleton_editor_bone_length_text();
    }
    else if (field == R2D_SKELETON_FIELD_SPLIT)
    {
        text = skeleton_editor_split_text();
    }
    else if (field_evented(field))
    {
        text = skeleton_editor_event_text(field - R2D_SKELETON_FIELD_EVENT);
    }
    else if (field_constrained(field))
    {
        text = skeleton_editor_constraint_text(field - R2D_SKELETON_FIELD_CONSTRAINT);
    }
    else
    {
        text = skeleton_editor_value_text(field - R2D_SKELETON_FIELD_VALUES);
    }
    editor->field_open = text != NULL;
    if (text != NULL)
    {
        editor->field = field;
        // the text is shorter than R2D_SKELETON_FIELD_LONG, far inside an unsigned int
        editor->field_length =
            (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_LONG);
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = editor->field_text, .src = text,
                   .cap = R2D_SKELETON_FIELD_LONG);
        editor->field_selected = 1;
    }
}

void r2d_skeleton_field_opened(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (args->at >= R2D_SKELETON_FIELD_VALUES)
    {
        field_value_opened(args->at);
        return;
    }
    if (editor->mode != R2D_SKELETON_EDITOR_ANIMATE)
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

int r2d_skeleton_field_typed(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if (!editor->field_open)
    {
        return 0;
    }
    // the number of bones of Split has digits alone, as a frame has
    const int valued = (editor->field >= R2D_SKELETON_FIELD_VALUES) && (editor->field != R2D_SKELETON_FIELD_SPLIT);
    const int colored = editor->field == R2D_SKELETON_FIELD_COLOR;
    const unsigned int numbers = valued ? (R2D_SKELETON_FIELD_BYTES - 1u) : R2D_SKELETON_FIELD_DIGITS;
    // a color has its own count of digits
    const int worded = field_worded(editor->field);
    const unsigned int kinds = colored ? skeleton_editor_bone_color_digits() : numbers;
    const unsigned int room = worded ? (R2D_SKELETON_FIELD_LONG - 1u) : kinds;
    const char *const taken = colored ? R2D_SKELETON_COLOR_DIGITS : (valued ? FIELD_NUMBERS : FIELD_DIGITS);
    const unsigned long long digits =
        worded ? cellul.span_not(&(CatenaFinitaCfg){.src = args->text, .cap = args->length, .other = FIELD_UNWORDED})
               : cellul.span(&(CatenaFinitaCfg){.src = args->text, .cap = args->length, .other = taken});
    const unsigned int kept = editor->field_selected ? 0u : editor->field_length;
    // a typed text of digits that has no room or holds another byte changes nothing
    if ((digits != args->length) || (args->length > (unsigned long long)(room - kept)))
    {
        return 1;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = editor->field_text + kept, .src = args->text, .bytes = args->length);
    // the digits are fewer than R2D_SKELETON_FIELD_BYTES, far inside an unsigned int
    editor->field_length = kept + (unsigned int)args->length;
    editor->field_selected = 0;
    return 1;
}

// The number of the open field put. The frame field shows its frame, and a box sets its end of the loop range, or
// clears it where it is empty. Each end is the last frame at most. A field of a transform tool puts its value. 1 where
// a value changed
static int field_put(void)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int field = editor->field;
    editor->field_open = 0;
    editor->field_text[editor->field_length] = '\0';
    if (field == R2D_SKELETON_FIELD_COLOR)
    {
        return skeleton_editor_bone_color_typed(editor->field_text, editor->field_length);
    }
    if (field == R2D_SKELETON_FIELD_SPLIT)
    {
        skeleton_editor_split_typed(editor->field_text, editor->field_length);
        return 0;
    }
    if (field == R2D_SKELETON_FIELD_LENGTH)
    {
        return skeleton_editor_bone_length_typed(editor->field_text, editor->field_length);
    }
    if (field_evented(field))
    {
        return skeleton_editor_event_typed(field - R2D_SKELETON_FIELD_EVENT, editor->field_text, editor->field_length);
    }
    if (field_constrained(field))
    {
        return skeleton_editor_constraint_typed(field - R2D_SKELETON_FIELD_CONSTRAINT, editor->field_text,
                                                editor->field_length);
    }
    if (field >= R2D_SKELETON_FIELD_VALUES)
    {
        return skeleton_editor_value_typed(field - R2D_SKELETON_FIELD_VALUES, editor->field_text, editor->field_length);
    }
    if (editor->span.frames == 0u)
    {
        return 0;
    }
    const unsigned long long asked = cellul.to_ulong(&(TransfiguroCfg){.src = editor->field_text});
    const unsigned int last = editor->span.frames - 1u;
    // the number is the last frame at most, inside an unsigned int
    const unsigned int frame = (asked < (unsigned long long)last) ? (unsigned int)asked : last;
    if (field == R2D_SKELETON_FIELD_FRAME)
    {
        (void)((editor->field_length != 0u) &&
               EMBED_CALL(r2d_skeleton_sheet.framed, R2dSkeletonEditorCfg, .at = frame));
        return 0;
    }
    editor->loop_ends[field - R2D_SKELETON_FIELD_START] = (editor->field_length != 0u) ? frame : REDDO2D_NONE;
    return 0;
}

// The key `name` as a step of the open field of a transform tool: up adds one step, down takes one, and Shift makes it
// smaller. The field shows the new value, whole as the selection. 1 where the value changed
static int field_stepped(const char *name)
{
    static const char *const s_steps[4] = {"Up", "Down", "Shift+Up", "Shift+Down"};
    const unsigned int field = g_skeleton_editor.field;
    int changed = 0;
    // the digits of a color and a text have no step
    const int steps_on =
        (field >= R2D_SKELETON_FIELD_VALUES) && (field != R2D_SKELETON_FIELD_COLOR) && !field_worded(field);
    for (unsigned int at = 0u; steps_on && (at < 4u); at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_steps[at], .cap = 16ULL}))
        {
            const float steps = ((at % 2u) == 0u) ? 1.0f : -1.0f;
            const int fine = at >= 2u;
            if (field == R2D_SKELETON_FIELD_SPLIT)
            {
                skeleton_editor_split_stepped(steps > 0.0f);
                field_value_opened(field);
                continue;
            }
            const float share = fine ? (steps * FIELD_FINE) : steps;
            if (field_evented(field))
            {
                changed = skeleton_editor_event_stepped(field - R2D_SKELETON_FIELD_EVENT, share);
            }
            else if (field_constrained(field))
            {
                changed = skeleton_editor_constraint_stepped(field - R2D_SKELETON_FIELD_CONSTRAINT, share);
            }
            else
            {
                changed = (field == R2D_SKELETON_FIELD_LENGTH)
                              ? skeleton_editor_bone_length_stepped(share)
                              : skeleton_editor_value_stepped(field - R2D_SKELETON_FIELD_VALUES, steps, fine);
            }
            field_value_opened(field);
        }
    }
    return changed;
}

int r2d_skeleton_field_key(const R2dSkeletonEditorCfg *args)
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
        const unsigned int held = editor->field_selected ? 0u : editor->field_length;
        unsigned int left = held - (held != 0u);
        // a character of a text has 4 bytes at most, and each byte after its first begins with the bits 10
        for (unsigned int at = 0u; (at < 3u) && (left != 0u); at += 1u)
        {
            // a byte read with no sign
            left -= (unsigned int)(((unsigned char)editor->field_text[left] & 0xC0u) == 0x80u);
        }
        editor->field_length = left;
        editor->field_selected = 0;
    }
    const int changed = puts ? field_put() : field_stepped(args->name);
    return changed ? 2 : 1;
}

void r2d_skeleton_field_closed(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    g_skeleton_editor.field_open = 0;
}

void r2d_skeleton_loop_set(const R2dSkeletonEditorCfg *args)
{
    SkeletonEditor *const editor = &g_skeleton_editor;
    if ((args->at > 1u) || (editor->mode != R2D_SKELETON_EDITOR_ANIMATE) || (editor->span.frames == 0u))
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
