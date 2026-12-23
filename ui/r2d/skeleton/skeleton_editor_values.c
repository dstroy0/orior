// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_values.c: the number fields of the transform tools in the toolbar, as in Spine. They show the values
// of the selected bone or attachment in the picked axes. Rotate has one, and Translate, Scale and Shear have two each
// (edit.h).
//
// A press opens a field with its number selected. Enter or Tab puts the text. A `+` before a number adds it to the
// value, `+-` takes it away, `*` multiplies and `/` divides. The arrow keys, the wheel over a field and a drag up or
// down change the value by steps, and Shift makes the steps smaller. With no field open, the arrow keys change the
// value of the picked tool. Left and Right take the first number, and Up and Down the second.
//
// Scale in the axes World shows the scale of the bone with that of its parents. While a field of Scale is open, both
// show the scale of the bone alone, and a change works on that.
// A change works on each selected bone and attachment, with the number of each. In the axes World, a bone under another
// selected bone moves with it where the change adds to a place.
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
#define VALUES_MARKS 8u
// the kinds of a selection with numbers: a bone, a region, and an attachment with vertices
#define VALUES_BONE 0u
#define VALUES_REGION 1u
#define VALUES_VERTICES 2u
// the pixels of a drag for one step of the value
#define VALUES_PIXELS 4.0f
// the share of a step with Shift
#define VALUES_FINE 0.1f

_Static_assert((REDDO2D_AXES_LOCAL == 0u) && (REDDO2D_AXES_WORLD + 1u == VALUES_AXES),
               "skeleton_editor_values.c: the numbers have a row for each of the axes");
_Static_assert((REDDO2D_TOOL_ROTATE == 0u) && ((2u * REDDO2D_TOOLS) - 1u == R2D_SKELETON_VALUES),
               "skeleton_editor_values.c: Rotate has one field, and each tool after it has two");

// First come the marks of the last read, whether the selection has numbers, and its kind of VALUES_*. The line of its
// statement from 0 and the selected vertices follow, then its numbers in each of the axes, with their texts. Then comes
// the drag of a field: the field from 1, 0 for none, and the place of the press in pixels. Then come the value at the
// press, the steps that the drag made, whether it moved, and whether it wrote. Last come the matrices of the selection
// for the handles of the tools
typedef struct
{
    unsigned long long marks[VALUES_MARKS];
    int present;
    unsigned int kind;
    unsigned long long line;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS];
    float number[VALUES_AXES][R2D_SKELETON_VALUES];
    char text[VALUES_AXES][R2D_SKELETON_VALUES][R2D_SKELETON_FIELD_BYTES];
    unsigned int held;
    float from;
    float base;
    float steps;
    int moved;
    int written;
    Reddo2dEditDrag drag;
} SkeletonValues;

static SkeletonValues s_values;
// the change of the last put, for each bone that takes it
static SkeletonEditorBones s_values_set;

// The read of the text for a bone: the line of its statement from 0. For a put, 1, the field and its number for an
// attachment. For a bone comes the act on the number, one of `=`, `+`, `*` and `/`. The number that it
// takes follows, and whether the put is a further move of a drag. Then come whether the text has the bone, its kind of
// VALUES_*, and its drag at the begin. Last come its place, its new values, and the bits of those that change
typedef struct
{
    unsigned long long line;
    int puts;
    unsigned int at;
    float number;
    char act;
    float operand;
    int continues;
    int found;
    unsigned int kind;
    int together;
    Reddo2dEditDrag drag;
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

// The axes of the number of the field `at` that a change works on. No one edits the scale in the world, and thus the
// change of a scale works on the scale of the bone, as in Spine
static unsigned int values_axes(unsigned int at)
{
    const unsigned int axes = g_skeleton_editor.axes;
    const int world = (axes == REDDO2D_AXES_WORLD) && (values_tool(at) == REDDO2D_TOOL_SCALE);
    return world ? REDDO2D_AXES_LOCAL : axes;
}

// the degrees `turn` as setup mode of Spine shows them, 0 to 360 without 360
static float values_circled(float turn)
{
    const float circled = turn - (arith_floor_f32(turn / 360.0f) * 360.0f);
    return (circled < 360.0f) ? circled : 0.0f;
}

// the number `number` of the field `at` as the fields show it: setup mode turns a rotation into 0 to 360
static float values_shown(unsigned int at, float number)
{
    const int setup = g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP;
    return ((at == 0u) && setup) ? values_circled(number) : number;
}

// the number `value` after the act `act` with the number `operand`. The act `=` puts the operand in its place
float skeleton_editor_number_acted(char act, float value, float operand)
{
    const float sum = (act == '+') ? (value + operand) : operand;
    const float product = (act == '*') ? (value * operand) : sum;
    return (act == '/') ? (value / operand) : product;
}

void skeleton_editor_number_put(float number, double places, char *text)
{
    // a rounded 0 below 0 adds 0 and loses its sign
    const double rounded = ((double)arith_round_f32((float)((double)number * places)) / places) + 0.0;
    VerbaLinea line = mmgr_line_over(text, R2D_SKELETON_FIELD_BYTES);
    mmgr_line_general(&line, rounded, 9u, 0u, EMBED_FALSE);
    (void)mmgr_line_finish(&line);
}

// The text of the number `number` of the field `at` into `text`. A scale has three places after the point at most, and
// a place and a turn have two
static void values_text_put(unsigned int at, float number, char *text)
{
    skeleton_editor_number_put(number, (values_tool(at) == REDDO2D_TOOL_SCALE) ? 1000.0 : 100.0, text);
}

// the numbers of the bone of `drag` in each of the axes, with their texts
static void values_kept(const Reddo2dPose *pose, Reddo2dEditDrag *drag)
{
    s_values.drag = *drag;
    for (unsigned int axes = 0u; axes < VALUES_AXES; axes += 1u)
    {
        for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
        {
            float value[2];
            (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = pose, .drag = drag,
                             .tool = values_tool(at), .axes = axes, .transform_out = value);
            s_values.number[axes][at] = values_shown(at, value[values_second(at)]);
            values_text_put(at, s_values.number[axes][at], s_values.text[axes][at]);
        }
    }
}

// The new values of the bone or the attachment that `drag` keeps, after the act of `read` on its own number, into
// `values`. The answer has the bits of those that change
static unsigned int values_one_put(const Reddo2dPose *pose, const ValuesRead *read, Reddo2dEditDrag *drag,
                                   Reddo2dPoseValues *values)
{
    const unsigned int tool = values_tool(read->at);
    const unsigned int second = values_second(read->at);
    float value[2];
    (void)EMBED_CALL(reddo2d_edit_values.read, Reddo2dEditCfg, .pose_read = pose, .drag = drag, .tool = tool,
                     .axes = values_axes(read->at), .transform_out = value);
    const float number = skeleton_editor_number_acted(read->act, values_shown(read->at, value[second]), read->operand);
    return EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = pose, .drag = drag, .tool = tool,
                      .axes = g_skeleton_editor.axes, .options = second, .x = values_shown(read->at, number),
                      .values_out = values);
}

// each kept attachment of the selection put into the set of the put `read`
static void values_items_put(const Reddo2dPose *pose, const ValuesRead *read)
{
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_editor_items_kept(0u, &own);
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        Reddo2dPoseValues values;
        const unsigned int changed = values_one_put(pose, read, kept, &values);
        skeleton_editor_items_put(&s_values_set, own, &kept->local, &values, changed);
        kept = skeleton_editor_items_kept(at, &own);
    }
}

// The set of a put of `read` on the bone `bone`, or REDDO2D_NONE for an attachment, and on the rest of the selection.
// An act that adds works from the selection as it was at the first move. Else each one takes its number under its
// parent after the change of that parent
static void values_set_made(const Reddo2dSkeleton *skeleton, Reddo2dPose *pose, const ValuesRead *read,
                            unsigned int bone)
{
    const int adds = read->act == '+';
    const SkeletonEditorPress press = {.skeleton = skeleton,
                                       .pose = pose,
                                       .bone = bone,
                                       .attachment = REDDO2D_NONE,
                                       // a line of a text under REDDO2D_FILE_BYTES fits an unsigned int
                                       .line = (unsigned int)read->line + 1u,
                                       .tool = values_tool(read->at),
                                       .axes = g_skeleton_editor.axes,
                                       .every = !adds};
    if (!read->continues)
    {
        skeleton_editor_bones_begun(&press);
    }
    s_values_set.count = 0u;
    s_values_set.items = 0u;
    s_values_set.line = skeleton_editor_bones_line();
    unsigned int own = REDDO2D_NONE;
    Reddo2dEditDrag *kept = skeleton_editor_bones_kept(0u, &own);
    // the kept bones have the order of the table, and there a parent stands before its children
    for (unsigned int at = 1u; kept != NULL; at += 1u)
    {
        if (!adds)
        {
            EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = own, .tool = press.tool,
                       .axes = press.axes, .drag = kept);
        }
        Reddo2dPoseValues values;
        const unsigned int changed = values_one_put(pose, read, kept, &values);
        skeleton_editor_bones_put(&s_values_set, own, &kept->local, &values, changed);
        if (!adds)
        {
            pose->bones[own].local = values;
            EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = pose);
        }
        kept = skeleton_editor_bones_kept(at, &own);
    }
    if (!adds)
    {
        // the attachments take their numbers on the changed bones
        skeleton_editor_bones_begun(&press);
    }
    values_items_put(pose, read);
}

// The bone whose statement is at the line of the read, posed as the editor shows it. Else it is the region there in
// setup mode, or else the selected attachment with vertices.
// A put takes its new values, and else the fields take its numbers
static void values_posed(const Reddo2dSkeleton *skeleton, void *context)
{
    ValuesRead *const read = (ValuesRead *)context;
    unsigned int bone = REDDO2D_NONE;
    // the lines of a skeleton count from 1
    for (unsigned int at = 0u; at < skeleton->count.bones; at += 1u)
    {
        bone = ((unsigned long long)skeleton->bones[at].line == (read->line + 1ULL)) ? at : bone;
    }
    unsigned int region = REDDO2D_NONE;
    const unsigned int regions =
        (g_skeleton_editor.mode == R2D_SKELETON_EDITOR_SETUP) ? skeleton->count.attachments : 0u;
    for (unsigned int at = 0u; at < regions; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int own = ((unsigned long long)attachment->line == (read->line + 1ULL)) &&
                        (attachment->type == REDDO2D_ATTACHMENT_REGION);
        region = own ? at : region;
    }
    const int owned = (bone != REDDO2D_NONE) || (region != REDDO2D_NONE);
    Reddo2dPose *const pose =
        (owned || (g_skeleton_editor.shape != 0u)) ? skeleton_editor_vertices_posed(skeleton) : NULL;
    if (pose == NULL)
    {
        return;
    }
    Reddo2dEditDrag *const drag = &read->drag;
    int found = 1;
    if (bone != REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_edit.begun, Reddo2dEditCfg, .pose_read = pose, .bone = bone, .tool = values_tool(read->at),
                   .axes = g_skeleton_editor.axes, .drag = drag);
    }
    else if (region != REDDO2D_NONE)
    {
        found = EMBED_CALL(reddo2d_edit_region.begun, Reddo2dEditCfg, .pose_read = pose, .attachment = region,
                           .tool = values_tool(read->at), .axes = g_skeleton_editor.axes, .drag = drag);
    }
    else
    {
        found = skeleton_editor_vertices_numbered(skeleton, pose, g_skeleton_editor.shape - 1u,
                                                  g_skeleton_editor.vertex_picks, drag);
    }
    read->together = (bone != REDDO2D_NONE) || skeleton_editor_picks_several();
    if (found && read->puts && read->together)
    {
        values_set_made(skeleton, pose, read, bone);
    }
    else if (found && read->puts)
    {
        read->changed = EMBED_CALL(reddo2d_edit_values.put, Reddo2dEditCfg, .pose_read = pose, .drag = drag,
                                   .tool = values_tool(read->at), .axes = g_skeleton_editor.axes,
                                   .options = values_second(read->at), .x = read->number, .values_out = &read->values);
    }
    else if (found)
    {
        values_kept(pose, drag);
    }

    const unsigned int attached = (region != REDDO2D_NONE) ? VALUES_REGION : VALUES_VERTICES;
    read->kind = (bone != REDDO2D_NONE) ? VALUES_BONE : attached;
    read->found = found;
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
                                                   editor->count,
                                                   editor->shape};
    if ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = seen, .other = s_values.marks, .bytes = sizeof(seen)) == 0) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = editor->vertex_picks, .other = s_values.picks,
                    .bytes = sizeof(s_values.picks)) == 0))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values.marks, .src = seen, .bytes = sizeof(seen));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values.picks, .src = editor->vertex_picks,
               .bytes = sizeof(s_values.picks));
    ValuesRead read = {.line = cursor.line};
    if (placed)
    {
        (void)EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = editor->key, .each = values_text_read,
                         .context = &read);
    }
    const int changes = read.found || s_values.present;
    s_values.present = read.found;
    s_values.kind = read.kind;
    s_values.line = cursor.line;
    return changes;
}

const Reddo2dEditDrag *skeleton_editor_values_drag(unsigned int *attached)
{
    // the kinds of a selection with numbers are those of the handles
    _Static_assert((VALUES_BONE == 0u) && (VALUES_REGION == R2D_SKELETON_HANDLE_REGION) &&
                       (VALUES_VERTICES == R2D_SKELETON_HANDLE_VERTICES),
                   "skeleton_editor_values.c: the kinds are the attachments of the handles");
    *attached = s_values.kind;
    return s_values.present ? &s_values.drag : NULL;
}

// 1 where the toolbar shows the field `at`. An attachment has no shear
static int values_showing(unsigned int at)
{
    return s_values.present && (at < R2D_SKELETON_VALUES) && (g_skeleton_editor.axes < VALUES_AXES) &&
           ((s_values.kind == VALUES_BONE) || (values_tool(at) != REDDO2D_TOOL_SHEAR));
}

void skeleton_editor_values_shown(const char **texts)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    // the open field, where it is one of the two of Scale
    const int scales = editor->field_open && (editor->field >= R2D_SKELETON_FIELD_VALUES) &&
                       (values_tool(editor->field - R2D_SKELETON_FIELD_VALUES) == REDDO2D_TOOL_SCALE);
    for (unsigned int at = 0u; at < R2D_SKELETON_VALUES; at += 1u)
    {
        texts[at] = values_showing(at) ? s_values.text[scales ? values_axes(at) : editor->axes][at] : NULL;
    }
}

// The act `act` with the number `operand` on the field `at` as the step of undo `drag`, from the number `base` that it
// shows. With `continues` at 1, the put is a further move of a drag of the field. 1 where the selection changed
static int values_put(unsigned int at, char act, float operand, float base, unsigned int drag, int continues)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const int setup = editor->mode == R2D_SKELETON_EDITOR_SETUP;
    ValuesRead read = {.line = s_values.line,
                       .puts = 1,
                       .at = at,
                       .number = values_shown(at, skeleton_editor_number_acted(act, base, operand)),
                       .act = act,
                       .operand = operand,
                       .continues = continues};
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
    if (read.together)
    {
        // the bones on show follow the change of animate mode, also where no key takes it
        changed = skeleton_editor_bones_changed(editor->key, &s_values_set, drag) || !setup;
        // the drag of a field keeps its press until the release
        if (s_values.held == 0u)
        {
            skeleton_editor_compensate_released();
        }
    }
    else if (read.kind == VALUES_VERTICES)
    {
        changed =
            skeleton_editor_vertices_number_put(editor->key, values_tool(at), &read.drag, &read.values, continues);
        // the drag of a field keeps its press until the release
        if (s_values.held == 0u)
        {
            skeleton_editor_vertices_released();
        }
    }
    else
    {
        skeleton_editor_region_snapped(&read.values, read.changed);
        changed = skeleton_editor_line_written(editor->key, read.line, &read.values, read.changed, drag);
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

int skeleton_editor_number_read(const char *text, unsigned long long length, char *act, float *number)
{
    const char first = (length != 0ULL) ? text[0] : '\0';
    const int relative = (first == '+') || (first == '*') || (first == '/');
    const unsigned long long from = relative ? 1ULL : 0ULL;
    *act = relative ? first : '=';
    return values_number_read(text + from, length - from, number) && ((first != '/') || (*number != 0.0f));
}

const char *skeleton_editor_value_text(unsigned int at)
{
    return values_showing(at) ? s_values.text[values_axes(at)][at] : NULL;
}

int skeleton_editor_value_typed(unsigned int at, const char *text, unsigned long long length)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float value = s_values.number[values_axes(at)][at];
    char act = '=';
    float number = 0.0f;
    return skeleton_editor_number_read(text, length, &act, &number) &&
           values_put(at, act, number, value, VIEW_DRAG_NONE, 0);
}

int skeleton_editor_value_stepped(unsigned int at, float steps, int fine)
{
    if (skeleton_editor_value_text(at) == NULL)
    {
        return 0;
    }
    const float step = values_step(at) * (fine ? VALUES_FINE : 1.0f);
    return values_put(at, '+', steps * step, s_values.number[values_axes(at)][at], VIEW_DRAG_NONE, 0);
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
    s_values.base = s_values.number[values_axes(args->at)][args->at];
    s_values.steps = 0.0f;
    s_values.moved = 0;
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
    const int changed = values_put(at, '+', steps * values_step(at), s_values.base,
                                   s_values.written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN, s_values.moved);
    s_values.moved = 1;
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

int r2d_skeleton_value_keyed(const R2dSkeletonEditorCfg *args)
{
    // each arrow key, with 1 for the second number of the tool, its steps, and 1 for the smaller steps of Shift
    static const struct
    {
        const char *name;
        unsigned int second;
        float steps;
        int fine;
    } s_arrows[8] = {{"Up", 1u, 1.0f, 0},          {"Down", 1u, -1.0f, 0},      {"Right", 0u, 1.0f, 0},
                     {"Left", 0u, -1.0f, 0},       {"Shift+Up", 1u, 1.0f, 1},   {"Shift+Down", 1u, -1.0f, 1},
                     {"Shift+Right", 0u, 1.0f, 1}, {"Shift+Left", 0u, -1.0f, 1}};
    const unsigned int tool = g_skeleton_editor.tool;
    if ((tool >= REDDO2D_TOOLS) || !s_values.present)
    {
        return 0;
    }
    int answer = 0;
    for (unsigned int each = 0u; each < 8u; each += 1u)
    {
        if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->name, .other = s_arrows[each].name, .cap = 16ULL))
        {
            const unsigned int at = (tool == REDDO2D_TOOL_ROTATE) ? 0u : ((2u * tool) - 1u + s_arrows[each].second);
            // a place grows down the screen, and Up moves the bone up
            const int down = (tool == REDDO2D_TOOL_TRANSLATE) && (s_arrows[each].second != 0u);
            const float steps = down ? -s_arrows[each].steps : s_arrows[each].steps;
            answer = skeleton_editor_value_stepped(at, steps, s_arrows[each].fine) ? 2 : 1;
        }
    }
    return answer;
}

void skeleton_editor_values_released(void)
{
    s_values.held = 0u;
}
