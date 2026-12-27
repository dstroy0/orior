// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_put.c: a key for each change of a pose, in the take of the animation on show
#include "skeleton_key_put.h"

#include "skeleton_bits.h"
#include "skeleton_constraint_rule.h"
#include "skeleton_deform.h"
#include "skeleton_sorted.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the timelines of a bone up to shear
#define KEY_TIMELINES (REDDO2D_TIMELINE_SHEAR_Y + 1u)
// the bit of the color among the parts of a `slot`
#define KEY_COLOR_BIT (1u << R2D_SKELETON_SLOT_COLOR)

// the values that a key of each bone timeline up to shear holds, in the order of the timelines
static const unsigned int s_key_values[KEY_TIMELINES] = {
    [REDDO2D_TIMELINE_ROTATE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION),
    [REDDO2D_TIMELINE_TRANSLATE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
    [REDDO2D_TIMELINE_TRANSLATE_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_X),
    [REDDO2D_TIMELINE_TRANSLATE_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_Y),
    [REDDO2D_TIMELINE_SCALE] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y),
    [REDDO2D_TIMELINE_SCALE_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_X),
    [REDDO2D_TIMELINE_SCALE_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SCALE_Y),
    [REDDO2D_TIMELINE_SHEAR] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X) | REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y),
    [REDDO2D_TIMELINE_SHEAR_X] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_X),
    [REDDO2D_TIMELINE_SHEAR_Y] = REDDO2D_EDIT_BIT(REDDO2D_BONE_SHEAR_Y)};

// a key of the engine at the frame of `args`, over its take as the last key left it
static Reddo2dDopesheetCfg key_begun(const R2dSkeletonKeyPutCfg *args)
{
    R2dSkeletonTake *const take = args->take;
    *args->any = 1u;
    return (Reddo2dDopesheetCfg){.skeleton_read = args->skeleton,
                                 .animation = args->animation,
                                 .frame = args->frame,
                                 .part = args->part,
                                 .entries = take->entries,
                                 .entries_count = take->count,
                                 .entries_room = R2D_SKELETON_TAKE_KEYS,
                                 .entries_count_out = &take->count,
                                 .text_out = take->text,
                                 .length = take->length,
                                 .text_room = R2D_SKELETON_TAKE_BYTES,
                                 .length_out = &take->length};
}

// 1 where the set of the changes, in `words` words, has the record `at`
static int key_held(const R2dSkeletonKeyPutCfg *args, unsigned int words, unsigned int at)
{
    return EMBED_CALL(r2d_skeleton_bits.held, R2dSkeletonBitsCfg, .bits_read = args->bits_read, .words = words,
                      .at = at);
}

int r2d_skeleton_key_put_bones(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int bone = 0u; kept && (bone < args->skeleton->count.bones); bone += 1u)
    {
        for (unsigned int timeline = 0u; kept && (timeline < KEY_TIMELINES); timeline += 1u)
        {
            if (((args->timelines[bone] >> timeline) & 1u) == 0u)
            {
                continue;
            }
            Reddo2dDopesheetCfg key = key_begun(args);
            key.bone = bone;
            key.tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = timeline);
            key.axis = R2D_SKELETON_KEY_AXIS(timeline);
            key.values_read = &args->pose->bones[bone].local;
            kept = reddo2d_dopesheet.keyed(&key);
        }
    }
    return kept;
}

int r2d_skeleton_key_put_deforms(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < args->skeleton->count.attachments); at += 1u)
    {
        if (!key_held(args, R2D_SKELETON_DEFORM_WORDS, at))
        {
            continue;
        }
        Reddo2dDopesheetCfg key = key_begun(args);
        key.slot = args->skeleton->attachments[at].slot;
        key.attachment = at;
        key.numbers_read = args->deforms + EMBED_CALL(r2d_skeleton_deform.first, R2dSkeletonDeformCfg,
                                                      .skeleton = args->skeleton, .at = at);
        kept = reddo2d_dopesheet.deformed(&key);
    }
    return kept;
}

int r2d_skeleton_key_put_attachments(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int slot = 0u; kept && (slot < args->skeleton->count.slots); slot += 1u)
    {
        if (!key_held(args, REDDO2D_SLOTS / 64u, slot))
        {
            continue;
        }
        Reddo2dDopesheetCfg key = key_begun(args);
        key.slot = slot;
        key.attachment = args->places_read[slot];
        kept = reddo2d_dopesheet.attached(&key);
    }
    return kept;
}

int r2d_skeleton_key_put_inherits(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int bone = 0u; kept && (bone < args->skeleton->count.bones); bone += 1u)
    {
        if (!key_held(args, REDDO2D_POSE_BONE_WORDS, bone))
        {
            continue;
        }
        Reddo2dDopesheetCfg key = key_begun(args);
        key.bone = bone;
        key.inherit = args->places_read[bone];
        kept = reddo2d_dopesheet.inherited(&key);
    }
    return kept;
}

unsigned int r2d_skeleton_key_put_color_timeline(const R2dSkeletonKeyPutCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton;
    const Reddo2dAnimation *const held = &skeleton->animations[args->animation];
    int plain = 0;
    int darkened = 0;
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const key = &skeleton->keys[held->first_key + at];
        const int own = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT) &&
                        (REDDO2D_SKELETON_INDEX(key->target) == args->at);
        plain = plain || (own && ((key->timeline == REDDO2D_TIMELINE_RGBA) || (key->timeline == REDDO2D_TIMELINE_RGB)));
        darkened = darkened ||
                   (own && ((key->timeline == REDDO2D_TIMELINE_RGBA2) || (key->timeline == REDDO2D_TIMELINE_RGB2)));
    }
    const int given = (skeleton->slots[args->at].given & (1u << REDDO2D_SLOT_DARK)) != 0u;
    const int dark = darkened || (given && !plain);
    const unsigned int whole = dark ? REDDO2D_TIMELINE_RGBA2 : REDDO2D_TIMELINE_RGBA;
    const unsigned int color = dark ? REDDO2D_TIMELINE_RGB2 : REDDO2D_TIMELINE_RGB;
    const unsigned int part = (args->changed == R2D_SKELETON_SLOT_ALPHA) ? REDDO2D_TIMELINE_ALPHA : color;
    return (args->apart != 0u) ? part : whole;
}

int r2d_skeleton_key_put_colors(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int slot = 0u; kept && (slot < args->skeleton->count.slots); slot += 1u)
    {
        const Reddo2dPoseSlot *const own = &args->pose->slots[slot];
        const float numbers[R2D_SKELETON_SLOT_CHANNELS] = {own->color[0], own->color[1], own->color[2], own->color[3],
                                                           own->dark[0],  own->dark[1],  own->dark[2]};
        // with the parts in one key, one put takes both of them
        const unsigned int both = (args->keying[slot] != 0u) ? KEY_COLOR_BIT : 0u;
        const unsigned int parts = (args->faded[slot] != 0u) ? args->keying[slot] : both;
        for (unsigned int part = 0u; kept && (part < R2D_SKELETON_SLOT_PARTS); part += 1u)
        {
            if (((parts >> part) & 1u) == 0u)
            {
                continue;
            }
            Reddo2dDopesheetCfg key = key_begun(args);
            key.slot = slot;
            key.timeline =
                EMBED_CALL(r2d_skeleton_key_put_color_timeline, R2dSkeletonKeyPutCfg,
                           .skeleton = (args->whole != EMBED_NULL) ? args->whole : args->skeleton,
                           .animation = (args->whole != EMBED_NULL) ? args->whole_animation : args->animation,
                           .at = slot, .changed = part, .apart = args->faded[slot]);
            key.numbers_read = numbers;
            kept = reddo2d_dopesheet.colored(&key);
        }
    }
    return kept;
}

int r2d_skeleton_key_put_order(const R2dSkeletonKeyPutCfg *args)
{
    if (args->places_read == EMBED_NULL)
    {
        return 1;
    }
    Reddo2dDopesheetCfg key = key_begun(args);
    key.order_read = args->places_read;
    return reddo2d_dopesheet.ordered(&key);
}

int r2d_skeleton_key_put_folder(const R2dSkeletonKeyPutCfg *args)
{
    Reddo2dDopesheetCfg key = key_begun(args);
    key.order_read = args->places_read;
    key.slots = args->count;
    return reddo2d_dopesheet.foldered(&key);
}

int r2d_skeleton_key_put_events(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < args->count); at += 1u)
    {
        const R2dSkeletonEventChange *const change = &args->events[at];
        if (change->keying == 0u)
        {
            continue;
        }
        Reddo2dDopesheetCfg key = key_begun(args);
        key.event = change->event;
        key.amounts_read = change->values.amounts;
        key.string_read = change->values.string;
        // the string is shorter than R2D_SKELETON_EVENT_BYTES, far inside an unsigned int
        key.string_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = change->values.string,
                                                     .cap = R2D_SKELETON_EVENT_BYTES);
        kept = reddo2d_dopesheet.evented(&key);
    }
    return kept;
}

int r2d_skeleton_key_put_constraints(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < args->skeleton->count.constraints); at += 1u)
    {
        for (unsigned int line = 0u; kept && (line < R2D_CONSTRAINT_TIMELINES); line += 1u)
        {
            if (((args->keying[at] >> line) & 1u) == 0u)
            {
                continue;
            }
            unsigned int count = 0u;
            const unsigned int first = EMBED_CALL(r2d_skeleton_constraint_rule.first, R2dSkeletonConstraintRuleCfg,
                                                  .kind = args->skeleton->constraints[at].kind,
                                                  .timeline = REDDO2D_TIMELINE_MIX + line, .count_out = &count);
            double amounts[R2D_CONSTRAINT_AMOUNTS] = {0.0};
            for (unsigned int value = 0u; value < count; value += 1u)
            {
                amounts[value] = (double)args->values_read[at][first + value];
            }
            Reddo2dDopesheetCfg key = key_begun(args);
            key.constraint = at;
            key.timeline = REDDO2D_TIMELINE_MIX + line;
            key.amounts_read = amounts;
            kept = reddo2d_dopesheet_constraint.keyed(&key);
        }
        if (kept && ((args->keying[at] & R2D_CONSTRAINT_EVERY) != 0u))
        {
            static const double s_none[R2D_CONSTRAINT_AMOUNTS] = {0.0};
            Reddo2dDopesheetCfg key = key_begun(args);
            key.constraint = REDDO2D_NONE;
            key.timeline = REDDO2D_TIMELINE_RESET;
            key.amounts_read = s_none;
            kept = reddo2d_dopesheet_constraint.keyed(&key);
        }
    }
    return kept;
}

int r2d_skeleton_key_put_sequences(const R2dSkeletonKeyPutCfg *args)
{
    int kept = 1;
    for (unsigned int at = 0u; kept && (at < args->skeleton->count.attachments); at += 1u)
    {
        if (!key_held(args, R2D_SKELETON_DEFORM_WORDS, at))
        {
            continue;
        }
        Reddo2dDopesheetCfg key = key_begun(args);
        key.attachment = at;
        key.amounts_read = args->sequences[at];
        kept = reddo2d_dopesheet_sequence.keyed(&key);
    }
    return kept;
}

unsigned int r2d_skeleton_key_put_timelines(const R2dSkeletonKeyPutCfg *args)
{
    unsigned int timelines = 0u;
    for (unsigned int timeline = 0u; timeline < KEY_TIMELINES; timeline += 1u)
    {
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = timeline);
        const int separate = ((args->apart >> tool) & 1u) != 0u;
        const int axis = R2D_SKELETON_KEY_AXIS(timeline) != 0u;
        const int keys = (separate == axis) && ((args->changed & s_key_values[timeline]) != 0u);
        timelines |= (unsigned int)keys << timeline;
    }
    return timelines;
}

unsigned int r2d_skeleton_key_put_tools(const R2dSkeletonKeyPutCfg *args)
{
    // each test gives 1 or 0, and so each tool adds its bit or nothing
    return ((unsigned int)((args->changed & s_key_values[REDDO2D_TIMELINE_ROTATE]) != 0u) << REDDO2D_TOOL_ROTATE) |
           ((unsigned int)((args->changed & s_key_values[REDDO2D_TIMELINE_TRANSLATE]) != 0u)
            << REDDO2D_TOOL_TRANSLATE) |
           ((unsigned int)((args->changed & s_key_values[REDDO2D_TIMELINE_SCALE]) != 0u) << REDDO2D_TOOL_SCALE) |
           ((unsigned int)((args->changed & s_key_values[REDDO2D_TIMELINE_SHEAR]) != 0u) << REDDO2D_TOOL_SHEAR);
}

unsigned int r2d_skeleton_key_put_values(const R2dSkeletonKeyPutCfg *args)
{
    unsigned int values = 0u;
    for (unsigned int timeline = 0u; timeline < KEY_TIMELINES; timeline += 1u)
    {
        values |= (((args->changed >> timeline) & 1u) != 0u) ? s_key_values[timeline] : 0u;
    }
    return values;
}

void r2d_skeleton_key_put_lines(const R2dSkeletonKeyPutCfg *args)
{
    const Reddo2dAnimation *const held = &args->skeleton->animations[args->animation];
    for (unsigned int at = 0u; at < held->keys; at += 1u)
    {
        const Reddo2dKey *const each = &args->skeleton->keys[held->first_key + at];
        const unsigned int tool = EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = each->timeline);
        const unsigned int bone = REDDO2D_SKELETON_INDEX(each->target);
        const int keyed = (REDDO2D_SKELETON_KIND(each->target) == REDDO2D_SKELETON_BONE) && (tool != REDDO2D_NONE) &&
                          (bone < REDDO2D_BONES) &&
                          EMBED_CALL(r2d_skeleton_sorted.held, R2dSkeletonSortedCfg, .src = args->places_read,
                                     .count = args->count, .bytes = EMBED_SIZEOF(unsigned int), .name = each->line);
        args->timelines[keyed ? bone : 0u] |= keyed ? (1u << each->timeline) : 0u;
    }
}
