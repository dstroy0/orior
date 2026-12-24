// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pose_animation.c: the keys of an animation put on a pose at one time. The keys of a timeline lie together in the
// order of their time, as the read sorts them. A binary search finds the last key at or before the time. The value
// goes from that key to the next through the curve of the key, as the timelines of Spine give it. With a bezier of its
// own, each value goes through its own curve. A bone takes its values from its setup pose: a turn, a place and a shear
// add to it, and a scale multiplies it
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "pose_internal.h"

// the keys of one timeline: the first, and the place after the last
typedef struct
{
    const Reddo2dKey *keys;
    unsigned int first;
    unsigned int end;
} PoseTimeline;

// The last key of the timeline at or before `time`, by a binary search, REDDO2D_NONE where the first comes after it
static unsigned int pose_key_found(const PoseTimeline *timeline, double time)
{
    unsigned int low = timeline->first;
    unsigned int high = timeline->end;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int after = timeline->keys[middle].time > time;
        low = after ? low : (middle + 1u);
        high = after ? middle : high;
    }
    return (low == timeline->first) ? REDDO2D_NONE : (low - 1u);
}

// The share of the way from the key `at` to the next key at `time`, through the curve of the key. A last key holds
// its own value, and the share is 0
static float pose_share(const PoseTimeline *timeline, unsigned int at, double time)
{
    if ((at + 1u) >= timeline->end)
    {
        return 0.0f;
    }
    const Reddo2dKey *const key = &timeline->keys[at];
    // the time of a step lies inside the range of a float
    const float percent = (float)((time - key->time) / (timeline->keys[at + 1u].time - key->time));
    return EMBED_CALL(reddo2d_pose.curved, Reddo2dPoseCfg, .key_read = key, .percent = percent);
}

// The part of an image that goes on its count of steps, as Spine adds it, and the steps of a sequence at most
#define POSE_SEQUENCE_ROUND 0.0001
#define POSE_SEQUENCE_STEPS 1000000000.0

// A step of a timeline at one time. It holds the timeline and its key at or before the time. Then come the share of
// the way to the next key, and the time
typedef struct
{
    const PoseTimeline *timeline;
    unsigned int at;
    float share;
    double time;
} PoseStep;

// The value at the step from `from` at its key to `to` at the next key, through the curve `curve` of the key. A
// bezier of its own goes through its handles, and each other curve goes by the share
static float pose_stepped(const PoseStep *step, unsigned int curve, float from, float to)
{
    const PoseTimeline *const timeline = step->timeline;
    const Reddo2dKey *const key = &timeline->keys[step->at];
    const int last = (step->at + 1u) >= timeline->end;
    if (!last && (key->owned != 0u) && (key->own == REDDO2D_CURVE_BEZIER))
    {
        return EMBED_CALL(reddo2d_pose.bezier, Reddo2dPoseCfg, .start = key->time,
                          .stop = timeline->keys[step->at + 1u].time, .time = step->time, .from = from, .to = to,
                          .handles_read = key->handles[curve]);
    }
    return (step->share == 0.0f) ? from : (from + ((to - from) * step->share));
}

// the value `value` of the key of the step and of the next, through the curve `curve`
static float pose_between(const PoseStep *step, unsigned int value, unsigned int curve)
{
    const PoseTimeline *const timeline = step->timeline;
    const int last = (step->at + 1u) >= timeline->end;
    const float from = (float)timeline->keys[step->at].value[value];
    const float to = last ? from : (float)timeline->keys[step->at + 1u].value[value];
    return pose_stepped(step, curve, from, to);
}

// The color of the value `value` of the key of the step and of the next, as `count` channels. The channels take the
// curves from `curve` on
static void pose_color_between(const PoseStep *step, unsigned int value, unsigned int count, unsigned int curve,
                               float *channels)
{
    const PoseTimeline *const timeline = step->timeline;
    const int last = (step->at + 1u) >= timeline->end;
    // a color is 32 bits, which the read holds, and a dark color sits in the low 24
    const unsigned int shift = (count == 3u) ? 8u : 0u;
    const unsigned int from = (unsigned int)timeline->keys[step->at].value[value] << shift;
    const unsigned int to = last ? from : ((unsigned int)timeline->keys[step->at + 1u].value[value] << shift);
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        const float one = (float)((from >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        const float other = (float)((to >> (24u - (8u * channel))) & 0xffu) / 255.0f;
        channels[channel] = pose_stepped(step, curve + channel, one, other);
    }
}

// the key of the step on a timeline of a bone put on its bone
static void pose_bone_put(Reddo2dPose *pose, const PoseStep *step)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    Reddo2dPoseValues *const bone = &pose->bones[index].local;
    const double *const setup = pose->skeleton->bones[index].value;
    const float first = pose_between(step, 0u, 0u);
    const float second = pose_between(step, 1u, 1u);
    const unsigned int line = key->timeline;
    const int both =
        (line == REDDO2D_TIMELINE_TRANSLATE) || (line == REDDO2D_TIMELINE_SCALE) || (line == REDDO2D_TIMELINE_SHEAR);
    // the second value of a pair, or the one value of a timeline of y
    const float y_value = both ? second : first;
    switch (line)
    {
    case REDDO2D_TIMELINE_ROTATE:
        bone->rotation = (float)setup[REDDO2D_BONE_ROTATION] + first;
        break;
    case REDDO2D_TIMELINE_TRANSLATE:
    case REDDO2D_TIMELINE_TRANSLATE_X:
    case REDDO2D_TIMELINE_TRANSLATE_Y:
        bone->x = (line != REDDO2D_TIMELINE_TRANSLATE_Y) ? ((float)setup[REDDO2D_BONE_X] + first) : bone->x;
        bone->y = (line != REDDO2D_TIMELINE_TRANSLATE_X) ? ((float)setup[REDDO2D_BONE_Y] + y_value) : bone->y;
        break;
    case REDDO2D_TIMELINE_SCALE:
    case REDDO2D_TIMELINE_SCALE_X:
    case REDDO2D_TIMELINE_SCALE_Y:
        bone->scale_x =
            (line != REDDO2D_TIMELINE_SCALE_Y) ? ((float)setup[REDDO2D_BONE_SCALE_X] * first) : bone->scale_x;
        bone->scale_y =
            (line != REDDO2D_TIMELINE_SCALE_X) ? ((float)setup[REDDO2D_BONE_SCALE_Y] * y_value) : bone->scale_y;
        break;
    case REDDO2D_TIMELINE_SHEAR:
    case REDDO2D_TIMELINE_SHEAR_X:
    case REDDO2D_TIMELINE_SHEAR_Y:
        bone->shear_x =
            (line != REDDO2D_TIMELINE_SHEAR_Y) ? ((float)setup[REDDO2D_BONE_SHEAR_X] + first) : bone->shear_x;
        bone->shear_y =
            (line != REDDO2D_TIMELINE_SHEAR_X) ? ((float)setup[REDDO2D_BONE_SHEAR_Y] + y_value) : bone->shear_y;
        break;
    default:
        // an inherit is a code below 5, and goes in steps
        bone->inherit = (unsigned int)key->value[0];
        break;
    }
}

// Whether the key `key` of a deform or of a sequence is one of the attachment of `slot`, as the timelines of Spine find
// it. The attachment is that of the name of the key in the skin of the key. Else it is a linked mesh that takes the
// keys of that mesh. The read holds that the type of the attachment fits the key
static int pose_key_shown(const Reddo2dPose *pose, const Reddo2dPoseSlot *slot, const Reddo2dKey *key)
{
    if (slot->attachment == REDDO2D_NONE)
    {
        return 0;
    }
    const Reddo2dAttachment *attachment = &pose->skeleton->attachments[slot->attachment];
    const int linked =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (attachment->value[REDDO2D_ATTACHMENT_TIMELINES] != 0.0);
    attachment = linked ? &pose->skeleton->attachments[attachment->parent] : attachment;
    return (attachment->skin == key->skin) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = attachment->name,
                                                         .other = key->name, .cap = REDDO2D_CHAIN_BYTES);
}

// The image that the sequence of `attachment` shows `passed` seconds after its key `key`, as SequenceTimeline of Spine
// gives it. The answer is REDDO2D_NONE for an attachment with no sequence
static unsigned int pose_image_shown(const Reddo2dAttachment *attachment, const Reddo2dKey *key, double passed)
{
    if ((attachment->given & (1u << REDDO2D_ATTACHMENT_SEQUENCE_COUNT)) == 0u)
    {
        return REDDO2D_NONE;
    }
    // the read holds the count from 1 to REDDO2D_SEQUENCE_IMAGES, the mode below 7, and the index below the images
    const unsigned int count = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT];
    const unsigned int mode = (unsigned int)key->value[REDDO2D_SEQUENCE_MODE];
    const unsigned int first = (unsigned int)key->value[REDDO2D_SEQUENCE_INDEX];
    const unsigned int last = count - 1u;
    const double delay = key->value[REDDO2D_SEQUENCE_DELAY];
    // the small part keeps the image of a time that a division leaves just before it
    const double steps = (mode != REDDO2D_SEQUENCE_HOLD) ? ((passed / delay) + POSE_SEQUENCE_ROUND) : 0.0;
    // the bound comes first, and the sum with the first image lies inside an unsigned int
    const unsigned int index = first + (unsigned int)((steps < POSE_SEQUENCE_STEPS) ? steps : POSE_SEQUENCE_STEPS);
    // the images there and back, less the two at the ends, which show one time. One image has no way back
    const unsigned int around = (last == 0u) ? 1u : (2u * last);
    const unsigned int back = (mode == REDDO2D_SEQUENCE_PINGPONG_REVERSE) ? last : 0u;
    const unsigned int swung = (index + back) % around;
    switch (mode)
    {
    case REDDO2D_SEQUENCE_LOOP:
        return index % count;
    case REDDO2D_SEQUENCE_PINGPONG:
    case REDDO2D_SEQUENCE_PINGPONG_REVERSE:
        return (swung > last) ? (around - swung) : swung;
    case REDDO2D_SEQUENCE_ONCE_REVERSE:
        return (index < last) ? (last - index) : 0u;
    case REDDO2D_SEQUENCE_LOOP_REVERSE:
        return last - (index % count);
    default:
        // a hold has no step, and a sequence that plays once stays at its last image
        return (index < last) ? index : last;
    }
}

// the key of the step on a timeline of a `slot` put on its `slot`
static void pose_slot_put(Reddo2dPose *pose, const PoseStep *step)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    Reddo2dPoseSlot *const slot = &pose->slots[index];
    switch (key->timeline)
    {
    case REDDO2D_TIMELINE_ATTACHMENT:
        slot->attachment = pose_attachment_found(pose, index, key->name);
        break;
    case REDDO2D_TIMELINE_DEFORM:
        if (pose_key_shown(pose, slot, key))
        {
            // the key lies in the table of keys, which is below REDDO2D_KEYFRAMES
            slot->deform_key = (unsigned int)(key - pose->skeleton->keys);
            slot->deform_share = pose_stepped(step, 0u, 0.0f, 1.0f);
        }
        return;
    case REDDO2D_TIMELINE_SEQUENCE:
        if (pose_key_shown(pose, slot, key))
        {
            slot->sequence =
                pose_image_shown(&pose->skeleton->attachments[slot->attachment], key, step->time - key->time);
        }
        return;
    case REDDO2D_TIMELINE_RGBA:
    case REDDO2D_TIMELINE_RGBA2:
        pose_color_between(step, 0u, 4u, 0u, slot->color);
        break;
    case REDDO2D_TIMELINE_ALPHA:
        slot->color[3] = pose_between(step, 0u, 0u);
        break;
    default:
        pose_color_between(step, 0u, 3u, 0u, slot->color);
        break;
    }
    if ((key->timeline == REDDO2D_TIMELINE_RGBA2) || (key->timeline == REDDO2D_TIMELINE_RGB2))
    {
        // the dark channels take the curves after the curves of the light color
        pose_color_between(step, 1u, 3u, (key->timeline == REDDO2D_TIMELINE_RGBA2) ? 4u : 3u, slot->dark);
        slot->has_dark = 1u;
    }
}

// the key of the step on a timeline of a constraint put on its values
static void pose_constraint_put(Reddo2dPose *pose, const PoseStep *step)
{
    const Reddo2dKey *const key = &step->timeline->keys[step->at];
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    const unsigned int kind = pose->skeleton->constraints[index].kind;
    float *const values = pose->constraint[index];
    static const unsigned int first[] = {REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE,
                                         REDDO2D_PHYSICS_MIX};
    static const unsigned int count[] = {5u, 6u, 3u, 1u};
    if (key->timeline == REDDO2D_TIMELINE_MIX)
    {
        for (unsigned int value = 0u; value < count[kind]; value += 1u)
        {
            // the bend, the compress and the stretch of an ik go in steps
            const int stepped = (kind == REDDO2D_CONSTRAINT_IK) && (value >= 2u);
            values[first[kind] + value] = stepped ? (float)key->value[value] : pose_between(step, value, value);
        }
        return;
    }
    const unsigned int place = (key->timeline == REDDO2D_TIMELINE_POSITION) ? REDDO2D_PATH_POSITION
                               : (key->timeline == REDDO2D_TIMELINE_SPACING)
                                   ? REDDO2D_PATH_SPACING
                                   : (REDDO2D_PHYSICS_INERTIA + (key->timeline - REDDO2D_TIMELINE_INERTIA));
    values[place] = (key->timeline == REDDO2D_TIMELINE_RESET) ? values[place] : pose_between(step, 0u, 0u);
}

// The draw order at the keys of one time, from `first` to `end`, as DrawOrderTimeline of Spine gives it. Each key
// moves its `slot` by its places, and the `slot` records that no key moves fill the places left, in their order
static void pose_order_put(Reddo2dPose *pose, const Reddo2dKey *keys, unsigned int first, unsigned int end)
{
    const unsigned int slots = pose->skeleton->count.slots;
    long long places[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        places[slot] = DRAW_ORDER_UNMOVED;
    }
    for (unsigned int at = first; at < end; at += 1u)
    {
        const unsigned int slot = REDDO2D_SKELETON_INDEX(keys[at].target);
        // a place in the draw order is a whole number far inside 32 bits
        places[slot] = (long long)slot + (long long)keys[at].value[0];
    }
    draw_order_made(places, slots, pose->order);
}

// The keys of the draw order from `first` to `end`, which go by time: the keys of the last time at or before `time`
// put on the pose
static void pose_orders_put(Reddo2dPose *pose, const Reddo2dKey *keys, unsigned int first, unsigned int end,
                            double time)
{
    const PoseTimeline timeline = {.keys = keys, .first = first, .end = end};
    const unsigned int last = pose_key_found(&timeline, time);
    if (last == REDDO2D_NONE)
    {
        return;
    }
    unsigned int from = last;
    while ((from > first) && (keys[from - 1u].time == keys[last].time))
    {
        from -= 1u;
    }
    pose_order_put(pose, keys, from, last + 1u);
}

void reddo2d_pose_animated(const Reddo2dPoseCfg *args)
{
    Reddo2dPose *const pose = args->pose;
    const Reddo2dSkeleton *const skeleton = pose->skeleton;
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    const Reddo2dKey *const keys = &skeleton->keys[animation->first_key];
    unsigned int at = 0u;
    while (at < animation->keys)
    {
        const unsigned int line = keys[at].timeline;
        const int whole = (line == REDDO2D_TIMELINE_DRAWORDER) || (line == REDDO2D_TIMELINE_EVENT);
        const int attached = REDDO2D_TIMELINE_ATTACHED(line);
        unsigned int end = at + 1u;
        // the deform keys and the sequence keys of one `slot` make a timeline for each attachment that they name
        while ((end < animation->keys) && (keys[end].timeline == line) &&
               (whole || ((keys[end].target == keys[at].target) &&
                          ((!attached) || ((keys[end].skin == keys[at].skin) &&
                                           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = keys[end].name,
                                                      .other = keys[at].name, .cap = REDDO2D_CHAIN_BYTES))))))
        {
            end += 1u;
        }
        const PoseTimeline timeline = {.keys = keys, .first = at, .end = end};
        const unsigned int key = whole ? REDDO2D_NONE : pose_key_found(&timeline, args->time);
        const float share = (key == REDDO2D_NONE) ? 0.0f : pose_share(&timeline, key, args->time);
        const PoseStep step = {&timeline, key, share, args->time};
        const unsigned int kind = REDDO2D_SKELETON_KIND(keys[at].target);
        if (line == REDDO2D_TIMELINE_DRAWORDER)
        {
            pose_orders_put(pose, keys, at, end, args->time);
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_BONE))
        {
            pose_bone_put(pose, &step);
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_SLOT))
        {
            pose_slot_put(pose, &step);
        }
        else if ((key != REDDO2D_NONE) && (kind == REDDO2D_SKELETON_CONSTRAINT))
        {
            pose_constraint_put(pose, &step);
        }
        at = end;
    }
}
