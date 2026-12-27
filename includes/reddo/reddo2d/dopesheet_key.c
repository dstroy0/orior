// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_key.c: a key of a bone put among the keys of a take, as the key buttons of Spine set one. The key takes
// the values of the bone from its setup pose. A turn, a place and a shear take the setup away, and a scale divides by
// it. Translate, scale and shear key x and y together, or one of them alone for a bone with Separate on.
//
// The keys of the timelines of the tool on the bone at the frame go. The first of them gives its place, its time, its
// curve and the lines round its statement to the new key. Its curve of its own stays, and the write moves its handles
// with the new values. Else the new key goes after the last key, at the time of the frame. The write then puts each key
// in the order of its time (dopesheet_write.c).
//
// Adjust adds the change of a drag of the bone to each selected key of the timelines of the tool. The change is the
// difference of the values that a key would take before and after the drag
#include "dopesheet_internal.h"

#include "memoria_operor/memoria_operor.h"
#include "statement.h"

// the least scale of a setup pose that a key divides by
#define DOPESHEET_SMALL 0.0001

// the words of a key of each tool and axis after the name of its bone, up to its first value
static const char *const s_dopesheet_verbs[REDDO2D_TOOLS][3] = {
    {".rotate(deg ", ".rotate(deg ", ".rotate(deg "},
    {".translate(px ", ".translatex(px ", ".translatey(px "},
    {".scale(", ".scalex(", ".scaley("},
    {".shear(deg ", ".shearx(deg ", ".sheary(deg "}};

unsigned int reddo2d_dopesheet_tool(const Reddo2dDopesheetCfg *args)
{
    const unsigned int line = args->timeline;
    return (line == REDDO2D_TIMELINE_ROTATE)        ? REDDO2D_TOOL_ROTATE
           : (line <= REDDO2D_TIMELINE_TRANSLATE_Y) ? REDDO2D_TOOL_TRANSLATE
           : (line <= REDDO2D_TIMELINE_SCALE_Y)     ? REDDO2D_TOOL_SCALE
           : (line <= REDDO2D_TIMELINE_SHEAR_Y)     ? REDDO2D_TOOL_SHEAR
                                                    : REDDO2D_NONE;
}

// the share of `value` in the scale `setup` of a setup pose, 1 where the setup scale is near 0
static double dopesheet_share(float value, double setup)
{
    const int small = (setup < DOPESHEET_SMALL) && (setup > -DOPESHEET_SMALL);
    return small ? 1.0 : ((double)value / setup);
}

// the timeline of the key of each tool
static const unsigned int s_dopesheet_timelines[REDDO2D_TOOLS] = {REDDO2D_TIMELINE_ROTATE, REDDO2D_TIMELINE_TRANSLATE,
                                                                  REDDO2D_TIMELINE_SCALE, REDDO2D_TIMELINE_SHEAR};
_Static_assert((REDDO2D_TIMELINE_TRANSLATE_X == (REDDO2D_TIMELINE_TRANSLATE + 1u)) &&
                   (REDDO2D_TIMELINE_TRANSLATE_Y == (REDDO2D_TIMELINE_TRANSLATE + 2u)) &&
                   (REDDO2D_TIMELINE_SCALE_X == (REDDO2D_TIMELINE_SCALE + 1u)) &&
                   (REDDO2D_TIMELINE_SCALE_Y == (REDDO2D_TIMELINE_SCALE + 2u)) &&
                   (REDDO2D_TIMELINE_SHEAR_X == (REDDO2D_TIMELINE_SHEAR + 1u)) &&
                   (REDDO2D_TIMELINE_SHEAR_Y == (REDDO2D_TIMELINE_SHEAR + 2u)),
               "dopesheet_key.c: the timelines of X and of Y follow the timeline of both");

unsigned int dopesheet_bone_timeline(unsigned int tool, unsigned int axis)
{
    return s_dopesheet_timelines[tool] + ((tool != REDDO2D_TOOL_ROTATE) ? axis : 0u);
}

// The values of the key of the tool `tool` of the bone `bone` into `numbers`, from the setup pose of the bone
static void dopesheet_numbers(const Reddo2dDopesheetCfg *args, double *numbers)
{
    const double *const setup = args->skeleton_read->bones[args->bone].value;
    const Reddo2dPoseValues *const values = args->values_read;
    const double all[REDDO2D_TOOLS][2] = {
        {(double)values->rotation - setup[REDDO2D_BONE_ROTATION], 0.0},
        {(double)values->x - setup[REDDO2D_BONE_X], (double)values->y - setup[REDDO2D_BONE_Y]},
        {dopesheet_share(values->scale_x, setup[REDDO2D_BONE_SCALE_X]),
         dopesheet_share(values->scale_y, setup[REDDO2D_BONE_SCALE_Y])},
        {(double)values->shear_x - setup[REDDO2D_BONE_SHEAR_X], (double)values->shear_y - setup[REDDO2D_BONE_SHEAR_Y]}};
    numbers[0] = all[args->tool][0];
    numbers[1] = all[args->tool][1];
}

int dopesheet_bone_statement(const Reddo2dDopesheetCfg *args, const double *numbers, VerbaLinea *out)
{
    const unsigned int tool = args->tool;
    statement_name_put(out, args->skeleton_read->bones[args->bone].name);
    mmgr_line_put(out, s_dopesheet_verbs[tool][args->axis]);
    statement_value_put(out, numbers[(args->axis == 2u) ? 1u : 0u]);
    if ((tool != REDDO2D_TOOL_ROTATE) && (args->axis == 0u))
    {
        mmgr_line_ch(out, ' ');
        statement_value_put(out, numbers[1]);
    }
    mmgr_line_put(out, ")\n");
    return mmgr_line_ok(out) ? 1 : 0;
}

unsigned int dopesheet_bone_group(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int target = (REDDO2D_SKELETON_BONE << 24u) | args->bone;
    const unsigned int timeline = dopesheet_bone_timeline(args->tool, args->axis);
    const unsigned int pair = (args->bone * REDDO2D_TOOLS) + args->tool;
    // the groups of the axes come after those of the inherit keys (dopesheet_inherit.c)
    const unsigned int axes =
        REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + (2u * REDDO2D_SLOTS) + REDDO2D_BONES;
    unsigned int group = (args->axis == 0u) ? (REDDO2D_KEY_GROUPS + pair) : (axes + (2u * pair) + (args->axis - 1u));
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        const Reddo2dKey *const held = &skeleton->keys[place];
        group = ((held->target == target) && (held->timeline == timeline)) ? place : group;
    }
    return group;
}

// the place of the key whose statement is at `line` among the keys of the take, REDDO2D_NONE where none is
static unsigned int dopesheet_entry_found(const Reddo2dDopesheetCfg *args, unsigned int count, unsigned int line)
{
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        found = ((found == REDDO2D_NONE) && (args->entries[at].statement == line)) ? at : found;
    }
    return found;
}

// The keys at the place that `hit` finds, taken out of the take. The first of them in the take stays. Each key that
// goes loses its statement, then one pass keeps the others in their order. The answer is the place of the first key
// after the pass, REDDO2D_NONE where the take holds none of them. The new count goes into `count`
static unsigned int dopesheet_keys_gone(const Reddo2dDopesheetCfg *args, unsigned int *count, DopesheetKeyHit hit)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const unsigned int asked = (args->frame * REDDO2D_DOPESHEET_PARTS) + args->part;
    unsigned int first = REDDO2D_NONE;
    for (unsigned int key = 0u; key < animation->keys; key += 1u)
    {
        const Reddo2dKey *const held = &skeleton->keys[animation->first_key + key];
        const unsigned int stands =
            EMBED_CALL(reddo2d_dopesheet_rate.placed, Reddo2dDopesheetCfg, .seconds = held->time, .fps = skeleton->fps);
        const int found = (stands == asked) && hit(args, held);
        const unsigned int at = found ? dopesheet_entry_found(args, *count, held->line) : REDDO2D_NONE;
        if (at == REDDO2D_NONE)
        {
            continue;
        }
        const unsigned int gone = ((first == REDDO2D_NONE) || (at < first)) ? first : at;
        first = ((first == REDDO2D_NONE) || (at < first)) ? at : first;
        if (gone != REDDO2D_NONE)
        {
            args->entries[gone].statement = REDDO2D_NONE;
        }
    }
    unsigned int kept = 0u;
    unsigned int place = REDDO2D_NONE;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        args->entries[kept] = args->entries[at];
        place = (at == first) ? kept : place;
        // a key that keeps its statement stays, and so it adds 1, and a key that goes adds 0
        kept += (unsigned int)(args->entries[at].statement != REDDO2D_NONE);
    }
    *count = kept;
    return place;
}

// whether the line `line` is a line of `vertices`
static int dopesheet_vertices_line(StatementLine line)
{
    StatementWord words[REDDO2D_WORDS];
    unsigned int count = 0u;
    return (statement_words_split(line.text, line.length, words, &count) == REDDO2D_READ) && (count > 0u) &&
           statement_word_is(words[0], "vertices");
}

Reddo2dDopesheetEntry *dopesheet_key_placed(const Reddo2dDopesheetCfg *args, DopesheetKeyHit hit,
                                            DopesheetStatementPut put, unsigned int timeline)
{
    unsigned int count = args->entries_count;
    const unsigned int first = dopesheet_keys_gone(args, &count, hit);
    if ((first == REDDO2D_NONE) && (count >= args->entries_room))
    {
        return EMBED_NULL;
    }
    const unsigned int length = args->length;
    VerbaLinea out = mmgr_line_over(args->text_out + length, args->text_room - length);
    Reddo2dDopesheetEntry *const entry = &args->entries[(first != REDDO2D_NONE) ? first : count];
    const int replaced = first != REDDO2D_NONE;
    // a key in the take keeps the lines before and after its statement, and a new key has none
    const unsigned int from = replaced ? entry->from : length;
    const unsigned int end = replaced ? (entry->from + entry->bytes) : length;
    unsigned int at = from;
    for (unsigned int lead = 0u; replaced && (lead < entry->lead); lead += 1u)
    {
        at = statement_line(args->text_out, end, at).next;
    }
    const StatementLine statement = statement_line(args->text_out, end, at);
    // the lines of `vertices` under the statement give way to those of the new key
    unsigned int rest = replaced ? statement.next : end;
    StatementLine under = statement_line(args->text_out, end, rest);
    while ((rest < end) && dopesheet_vertices_line(under))
    {
        rest = under.next;
        under = statement_line(args->text_out, end, rest);
    }
    unsigned int after_lines = 0u;
    for (unsigned int walk = rest; walk < end; walk = statement_line(args->text_out, end, walk).next)
    {
        after_lines += 1u;
    }
    // the lines before the statement and its blanks lie inside the key, after its first byte
    const unsigned int before = replaced ? (unsigned int)(statement.text - (args->text_out + from)) : 0u;
    unsigned int lines = 0u;
    (void)mmgr_line_put_n(&out, args->text_out + from, before);
    const int written = put(args, &out, &lines);
    (void)mmgr_line_put_n(&out, args->text_out + rest, end - rest);
    if (!written || !mmgr_line_ok(&out))
    {
        return EMBED_NULL;
    }
    // A key of the take keeps its place, its curves and its selection. A curve of its own and the states of its
    // handles stay where the timeline stays. Its handles follow the new values at the write
    const Reddo2dDopesheetEntry kept = replaced ? *entry : (Reddo2dDopesheetEntry){0};
    *entry = (Reddo2dDopesheetEntry){.time = kept.time,
                                     .curve = kept.curve,
                                     .bezier = {kept.bezier[0], kept.bezier[1], kept.bezier[2], kept.bezier[3]},
                                     .lead = kept.lead,
                                     .statement = kept.statement,
                                     .selected = kept.selected,
                                     .owned = ((kept.owned != 0u) && (kept.timeline == timeline)) ? 1u : 0u,
                                     .own = kept.own,
                                     .span = kept.span,
                                     .automatic = (kept.timeline == timeline) ? kept.automatic : 0u,
                                     .separate = (kept.timeline == timeline) ? kept.separate : 0u};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->handles, .src = kept.handles, .bytes = EMBED_SIZEOF(kept.handles));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = entry->rise, .src = kept.rise, .bytes = EMBED_SIZEOF(kept.rise));
    if (!replaced)
    {
        // a frame of an animation is far inside the places of a double
        const double frames = (double)args->frame + ((double)args->part / (double)REDDO2D_DOPESHEET_PARTS);
        *entry = (Reddo2dDopesheetEntry){.time = frames / args->skeleton_read->fps,
                                         .curve = REDDO2D_CURVE_LINEAR,
                                         .bezier = {0.0f, 0.0f, 1.0f, 1.0f},
                                         .span = 1.0,
                                         .placed = 1u};
    }
    entry->lines = entry->lead + lines + after_lines;
    entry->from = length;
    entry->bytes = (unsigned int)out.at;
    entry->timeline = timeline;
    *args->entries_count_out = count + (replaced ? 0u : 1u);
    // the text of the take is far below 4 GB, and so is the place after the new key
    *args->length_out = length + (unsigned int)out.at;
    return entry;
}

// whether the key `key` is a key of the tool and the axis of the put on its bone. A put of both takes each axis
static int dopesheet_bone_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    const unsigned int target = (REDDO2D_SKELETON_BONE << 24u) | args->bone;
    const int axis = (args->axis == 0u) || (key->timeline == dopesheet_bone_timeline(args->tool, args->axis));
    return axis && (key->target == target) &&
           (EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = key->timeline) == args->tool);
}

// the statement of the key of the tool of the put on its bone, with the values of the bone, as one line
static int dopesheet_bone_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    double numbers[2] = {0.0, 0.0};
    dopesheet_numbers(args, numbers);
    *lines = 1u;
    return dopesheet_bone_statement(args, numbers, out);
}

int reddo2d_dopesheet_keyed(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->bone >= skeleton->count.bones) || (args->tool >= REDDO2D_TOOLS) || (args->axis > 2u) ||
        ((args->axis != 0u) && (args->tool == REDDO2D_TOOL_ROTATE)) || (skeleton->fps <= 0.0))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry = dopesheet_key_placed(args, dopesheet_bone_hit, dopesheet_bone_put,
                                                              dopesheet_bone_timeline(args->tool, args->axis));
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    double numbers[2] = {0.0, 0.0};
    dopesheet_numbers(args, numbers);
    entry->group = dopesheet_bone_group(args);
    entry->curves = ((args->tool == REDDO2D_TOOL_ROTATE) || (args->axis != 0u)) ? 1u : 2u;
    // a value of a bone lies far inside the range of a float
    entry->values[0] = (float)numbers[(args->axis == 2u) ? 1u : 0u];
    entry->values[1] = (float)numbers[1];
    return 1;
}

int reddo2d_dopesheet_adjusted(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if ((args->bone >= skeleton->count.bones) || (args->tool >= REDDO2D_TOOLS) || (args->values_read == EMBED_NULL) ||
        (args->values_before == EMBED_NULL) || (args->length > args->text_room))
    {
        return 0;
    }
    double after[2] = {0.0, 0.0};
    double before[2] = {0.0, 0.0};
    dopesheet_numbers(args, after);
    dopesheet_numbers(
        &(Reddo2dDopesheetCfg){
            .skeleton_read = skeleton, .bone = args->bone, .tool = args->tool, .values_read = args->values_before},
        before);
    // the timelines of both, of X and of Y
    const unsigned int axes = (args->tool == REDDO2D_TOOL_ROTATE) ? 1u : 3u;
    const unsigned int timeline = dopesheet_bone_timeline(args->tool, 0u);
    unsigned int groups[3] = {0u};
    for (unsigned int axis = 0u; axis < axes; axis += 1u)
    {
        groups[axis] = dopesheet_bone_group(&(Reddo2dDopesheetCfg){.skeleton_read = skeleton,
                                                                   .animation = args->animation,
                                                                   .bone = args->bone,
                                                                   .tool = args->tool,
                                                                   .axis = axis});
    }
    unsigned int length = args->length;
    unsigned int adjusted = 0u;
    int put = 1;
    for (unsigned int at = 0u; put && (at < args->entries_count); at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        // a timeline before the first one wraps past the axes
        const unsigned int axis = entry->timeline - timeline;
        const int taken =
            (entry->selected != 0u) && (axis < axes) && (entry->group == groups[(axis < axes) ? axis : 0u]);
        for (unsigned int value = 0u; put && taken && (value < entry->curves) && (value < 2u); value += 1u)
        {
            const unsigned int own = (axis == 2u) ? 1u : value;
            put = EMBED_CALL(reddo2d_dopesheet.valued, Reddo2dDopesheetCfg, .entries = args->entries,
                             .entries_count = args->entries_count, .entry = at, .value = value,
                             .number = (double)entry->values[value] + (after[own] - before[own]),
                             .text_out = args->text_out, .length = length, .text_room = args->text_room,
                             .length_out = &length);
        }
        // a selected key of the timeline adds 1, and each other key 0
        adjusted += (unsigned int)taken;
    }
    if (!put || (adjusted == 0u))
    {
        return 0;
    }
    *args->length_out = length;
    return 1;
}
