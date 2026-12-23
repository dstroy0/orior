// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_values.c: the number fields of the transform tools in the toolbar, as in Spine. They show the values
// of the selected bone in the picked axes: one for Rotate, and two for each of Translate, Scale and Shear (edit.h).
//
// A press opens a field with its number selected. Enter or Tab puts the text. A `+` before a number adds it to the
// value, `+-` takes it away, `*` multiplies and `/` divides. The arrow keys, the wheel over a field and a drag up or
// down change the value by steps, and Shift makes the steps smaller.
//
// In setup mode the statement of the bone takes the value, and Rotate shows 0 to 360. In animate mode the value is a
// change of the bone, which Auto Key or K keys, as a drag in the viewport is (skeleton_editor_drag.c)
#include "skeleton_editor_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/document.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the axes of the toolbar, and the marks of what the last read saw
#define VALUES_AXES 3u
#define VALUES_MARKS 7u
// the pixels of a drag for one step of the value
#define VALUES_PIXELS 4.0f
// the share of a step with Shift
#define VALUES_FINE 0.1f

_Static_assert((REDDO2D_AXES_LOCAL == 0u) && (REDDO2D_AXES_WORLD + 1u == VALUES_AXES),
               "skeleton_editor_values.c: the numbers have a row for each of the axes");
_Static_assert((REDDO2D_TOOL_ROTATE == 0u) && ((2u * REDDO2D_TOOLS) - 1u == R2D_SKELETON_VALUES),
               "skeleton_editor_values.c: Rotate has one field, and each tool after it has two");

// First come the marks of the last read, and whether a bone is the selection. The line of its statement from 0 and its
// numbers in each of the axes follow, with their texts. Then comes the drag of a field: the field from 1, 0 for none,
// and the place of the press in pixels. Last come the value at the press, the steps that the drag made, and whether it
// wrote
typedef struct
{
    unsigned long long marks[VALUES_MARKS];
    int present;
    unsigned long long line;
    float number[VALUES_AXES][R2D_SKELETON_VALUES];
    char text[VALUES_AXES][R2D_SKELETON_VALUES][R2D_SKELETON_FIELD_BYTES];
    unsigned int held;
    float from;
    float base;
    float steps;
    int written;
} SkeletonValues;

static SkeletonValues s_values;

// The read of the text for a bone: the line of its statement from 0. For a put, 1, the field and its number. Then come
// whether the text has the bone, its place, its new values, and the bits of those that change
typedef struct
{
    unsigned long long line;
    int puts;
    unsigned int at;
    float number;
    int found;
    unsigned int bone;
    Reddo2dPoseValues values;
    unsigned int changed;
} ValuesRead;

// the tool of the field `at`, and which of its two numbers the field holds
static unsigned int values_tool(unsigned int at)
{
    return (at + 1u) / 2u;
}

static unsigned int values_second(unsigned int at)
{
    return (at == 0u) ? 0u : ((at + 1u) % 2u);
}

// the step of the field `at`: a tenth for a scale, and 1 for a place and a turn
static float values_step(unsigned int at)
{
    return (values_tool(at) == REDDO2D_TOOL_SCALE) ? 0.1f : 1.0f;
}

// the degrees `turn` as setup mode of Spine shows them, 0 to 360 without 360
static float values_circled(float turn)
{
    const float circled = turn - (arith_floor_f32(turn / 360.0f) * 360.0f);
    return (circled < 360.0f) ? circled : 0.0f;
}

// The text of the number `number` of the field `at` into `text`. A scale has three places after the point at most, and
// a place and a turn have two
static void values_text_put(unsigned int at, float number, char *text)
{
    const double places = (values_tool(at) == REDDO2D_TOOL_SCALE) ? 1000.0 : 100.0;
    // a rounded 0 below 0 adds 0 and loses its sign
    const double rounded = ((double)arith_round_f32((float)((double)number * places)) / places) + 0.0;
    VerbaLinea line = mmgr_line_over(text, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_general(&line, rounded, 9u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&line);
}

// the numbers of the bone of `drag` in each of the axes, with their texts
static void values_kept(const Reddo2dPose *pose, Reddo2dEditDrag *drag)
{
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    for (unsigned int axes = 0u; axes < VALUES_AXES; axes += 1u)
    {
        for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
        {
            float value[2];
            (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = pose, .drag = drag,
                             .tool = values_tool(at), .axes = axes, .transform_out = value);
            const float number = value[values_second(at)];
            s_values.number[axes][at] = ((at == 0u) && setup) ? values_circled(number) : number;
            values_text_put(at, s_values.number[axes][at], s_values.text[axes][at]);
        }
    }
}

// The bone whose statement is at the line of the read, posed as the editor shows it. A put takes its new values, and
// else the fields take its numbers
static void values_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    ValuesRead *const read = (ValuesRead *)context;
    unsigned int bone = REDDO2D_NONE;
    // the lines of a skeleton count from 1
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        bone = ((unsigned long long)skeleton->bones[at].line == (read->line + 1ULL)) ? at : bone;
    }
    Reddo2dPose *const pose = (bone != REDDO2D_NONE) ? skeleton_editor_vertices_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    Reddo2dEditDrag drag;
    EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = values_tool(read->at),
               .axes = g_skeleton_editor.axes, .drag = &drag);
    if (read->puts)
    {
        read->changed = EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = pose, .drag = &drag,
                                   .tool = values_tool(read->at), .axes = g_skeleton_editor.axes,
                                   .options = values_second(read->at), .x = read->number, .values_out = &read->values);
    }
    else
    {
        values_kept(pose, &drag);
    }
    read->bone = bone;
    read->found = 1;
    g_platform_guard->buf_release(pose, g_skeleton_owner);
}

static void values_text_read(const EachTextLengthCfg *args)
{
    (void)skeleton_editor_read(&(SkeletonEditorRead){
        .text = args->text, .length = args->length, .use = values_posed, .context = args->context});
}

int skeleton_editor_values_followed(void)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // a playback shows a new frame each few milliseconds, and the fields follow it as it stops
    if (editor->playing || (editor->key[0] == '\0'))
    {
        return 0;
    }
    DocumentMarks marks;
    Position cursor = {0ULL, 0ULL};
    const int placed = document_marks(editor->key, &marks) &&
                       EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = editor->key, .cursor = &cursor);
    const unsigned long long seen[VALUES_MARKS] = {placed ? marks.serial : 0ULL,
                                                   placed ? (cursor.line + 1ULL) : 0ULL,
                                                   editor->mode,
                                                   editor->at,
                                                   editor->skin,
                                                   editor->change_serial,
                                                   editor->count};
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_values.marks, .bytes = sizeof(seen)) == 0)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values.marks, .src = seen, .bytes = sizeof(seen));
    ValuesRead read = {.line = cursor.line};
    if (placed)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = values_text_read,
                         .context = &read);
    }
    const int changes = read.found || s_values.present;
    s_values.present = read.found;
    s_values.line = cursor.line;
    return changes;
}

const char (*skeleton_editor_values_shown(void)) [R2D_SKELETON_FIELD_BYTES] {
    const unsigned int axes = g_skeleton_editor.axes;
    return (s_values.present && (axes < VALUES_AXES)) ? s_values.text[axes] : NULL;
}

// The number `number` put on the field `at` as the step of undo `drag`. 1 where the bone changed
static int values_put(unsigned int at, float number, unsigned int drag)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    ValuesRead read = {
        .line = s_values.line, .puts = 1, .at = at, .number = ((at == 0u) && setup) ? values_circled(number) : number};
    if (s_values.present)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = values_text_read,
                         .context = &read);
    }
    if (!read.found)
    {
        return 0;
    }
    int changed = 1;
    if (setup)
    {
        changed = skeleton_editor_line_written(editor->key, read.line, &read.values, read.changed, drag);
    }
    else
    {
        // the bones on show follow the change, also where no key takes it
        (void)skeleton_editor_dragged_keyed(read.bone, &read.values, read.changed, drag);
    }
    (void)skeleton_editor_values_followed();
    return changed;
}

// The `length` bytes of `text` read as a number into `number`: a sign, digits, and a point with digits. 1, or 0 for
// another text
static int values_number_read(const char *text, unsigned long long length, float *number)
{
    static const char s_digits[] = "0123456789";
    const unsigned long long sign = ((length != 0ULL) && (text[0] == '-')) ? 1ULL : 0ULL;
    const unsigned long long whole =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + sign, .cap = length - sign, .other = s_digits);
    const unsigned long long point = sign + whole;
    const unsigned long long dot = ((point < length) && (text[point] == '.')) ? 1ULL : 0ULL;
    const unsigned long long after = point + dot;
    const unsigned long long part =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = text + after, .cap = length - after, .other = s_digits);
    *number = EMBED_CALL(cellul.to_float, TransfiguroCfg, .src = text);
    return ((after + part) == length) && ((whole + part) != 0ULL);
}

const char *skeleton_editor_value_text(unsigned int at)
{
    const char (*const texts)[R2D_SKELETON_FIELD_BYTES] = skeleton_editor_values_shown();
    return ((texts != NULL) && (at < R2D_SKELETON_VALUES)) ? texts[at] : NULL;
}

int skeleton_editor_value_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float value = s_values.number[g_skeleton_editor.axes][at];
    const char first = (length != 0ULL) ? text[0] : '\0';
    const int relative = (first == '+') || (first == '*') || (first == '/');
    const unsigned long long from = relative ? 1ULL : 0ULL;
    float number = 0.0f;
    if (!values_number_read(text + from, length - from, &number) || ((first == '/') && (number == 0.0f)))
    {
        return 0;
    }
    number = (first == '+') ? (value + number) : number;
    number = (first == '*') ? (value * number) : number;
    number = (first == '/') ? (value / number) : number;
    return values_put(at, number, VIEW_DRAG_NONE);
}

int skeleton_editor_value_stepped(unsigned int at, float steps, int fine)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float step = values_step(at) * (fine ? VALUES_FINE : 1.0f);
    return values_put(at, s_values.number[g_skeleton_editor.axes][at] + (steps * step), VIEW_DRAG_NONE);
}

void r2d_skeleton_value_pressed(const R2dSkeletonEditorCfg *args)
{
    s_values.held = 0u;
    if (skeleton_editor_value_text(args->at) == NULL)
    {
        return;
    }
    EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_VALUES + args->at);
    s_values.held = args->at + 1u;
    s_values.from = args->y;
    s_values.base = s_values.number[g_skeleton_editor.axes][args->at];
    s_values.steps = 0.0f;
    s_values.written = 0;
}

int r2d_skeleton_value_held(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return s_values.held != 0u;
}

int r2d_skeleton_value_dragged(const R2dSkeletonEditorCfg *args)
{
    if (s_values.held == 0u)
    {
        return 0;
    }
    const unsigned int at = s_values.held - 1u;
    const float share = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? VALUES_FINE : 1.0f;
    // up on the screen is a smaller y, and it makes the value greater
    const float steps = arith_round_f32((s_values.from - args->y) / VALUES_PIXELS) * share;
    if (steps == s_values.steps)
    {
        return 0;
    }
    // the drag shows its value in place of the open field
    EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = NULL);
    s_values.steps = steps;
    const int changed =
        values_put(at, s_values.base + (steps * values_step(at)), s_values.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    s_values.written = s_values.written || changed;
    return changed;
}

int r2d_skeleton_value_turned(const R2dSkeletonEditorCfg *args)
{
    EMBED_CALL(r2d_skeleton_field.closed, R2dSkeletonEditorCfg, .key = NULL);
    // the wheel up turns a count of rows below 0, and it makes the value greater
    const float steps = (args->rows < 0) ? 1.0f : -1.0f;
    return (args->rows != 0) && skeleton_editor_value_stepped(args->at, steps, (args->keep & REDDO2D_EDIT_ANGLE) != 0u);
}

void skeleton_editor_values_released(void)
{
    s_values.held = 0u;
}
