// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_curve.c: the curves of a key, as the JSON of Spine 4 gives them. A key has a curve for each value that
// changes from key to key. A color has a curve for each channel, from 0 to 1. A deform key has one curve, which goes
// from 0 at the key to 1 at the next key. The statement of a key can end with a curve of its own. The states of its
// handles, `automatic` and `separate`, come last
#include "memoria_operor/memoria_operor.h"
#include "skeleton_internal.h"

// The count of the curves of each timeline, in the order of their codes. A mix takes the count of its constraint
#define SKELETON_CURVE_MIX 0xFFu
static const unsigned char s_curve_counts[REDDO2D_TIMELINE_EVENT] = {
    1u, 2u, 1u, 1u, 2u, 1u, 1u, 2u, 1u, 1u, 0u, 0u, 4u, 3u, 1u, 7u, 6u, 0u, SKELETON_CURVE_MIX,
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 0u, 1u, 1u, 0u};

// The curves of the mixes of each kind of constraint. The bend, the compress and the stretch of an ik go in steps.
// Thus an ik has two curves
static const unsigned char s_curve_mixes[REDDO2D_CONSTRAINT_KINDS] = {2u, 6u, 3u, 1u, 1u};

// The place of each curve of a timeline of a bone in the values of the bone, in the order of the timelines
static const unsigned char s_curve_bone[REDDO2D_TIMELINE_INHERIT][2] = {{REDDO2D_BONE_ROTATION, REDDO2D_BONE_ROTATION},
                                                                        {REDDO2D_BONE_X, REDDO2D_BONE_Y},
                                                                        {REDDO2D_BONE_X, REDDO2D_BONE_X},
                                                                        {REDDO2D_BONE_Y, REDDO2D_BONE_Y},
                                                                        {REDDO2D_BONE_SCALE_X, REDDO2D_BONE_SCALE_Y},
                                                                        {REDDO2D_BONE_SCALE_X, REDDO2D_BONE_SCALE_X},
                                                                        {REDDO2D_BONE_SCALE_Y, REDDO2D_BONE_SCALE_Y},
                                                                        {REDDO2D_BONE_SHEAR_X, REDDO2D_BONE_SHEAR_Y},
                                                                        {REDDO2D_BONE_SHEAR_X, REDDO2D_BONE_SHEAR_X},
                                                                        {REDDO2D_BONE_SHEAR_Y, REDDO2D_BONE_SHEAR_Y}};

// the place of the first mix of each kind of constraint in its values, the mixes of a kind in sequence after it
static const unsigned char s_curve_mix_first[REDDO2D_CONSTRAINT_KINDS] = {
    REDDO2D_IK_MIX, REDDO2D_TRANSFORM_MIX_ROTATE, REDDO2D_PATH_MIX_ROTATE, REDDO2D_PHYSICS_MIX, REDDO2D_SLIDER_MIX};

// The `count` channels of the color `packed` into `values`, each from 0 to 1. A dark color sits in the low 24 bits
static void skeleton_channels(double packed, unsigned int count, float *values)
{
    // a color is 32 bits, which the read holds
    const unsigned int shift = (count == 3u) ? 8u : 0u;
    const unsigned int color = (unsigned int)packed << shift;
    for (unsigned int channel = 0u; channel < count; channel += 1u)
    {
        values[channel] = (float)((color >> (24u - (8u * channel))) & 0xffu) / 255.0f;
    }
}

_Static_assert((REDDO2D_TIMELINE_GRAVITY == (REDDO2D_TIMELINE_INERTIA + 5u)) &&
                   (REDDO2D_PHYSICS_MIX == (REDDO2D_PHYSICS_INERTIA + 6u)),
               "skeleton_curve.c: the global values go in the order of the timelines, and the mix comes last");

int reddo2d_skeleton_global(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dConstraint *const constraint = &args->skeleton_read->constraints[args->constraint];
    const int mixed = args->timeline == REDDO2D_TIMELINE_MIX;
    const int valued = (args->timeline >= REDDO2D_TIMELINE_INERTIA) && (args->timeline <= REDDO2D_TIMELINE_GRAVITY);
    if ((constraint->kind != REDDO2D_CONSTRAINT_PHYSICS) || (!mixed && !valued))
    {
        return 0;
    }
    const unsigned int value = mixed ? 6u : (args->timeline - REDDO2D_TIMELINE_INERTIA);
    return constraint->value[REDDO2D_PHYSICS_INERTIA_GLOBAL + value] != 0.0;
}

unsigned int reddo2d_skeleton_keyed_place(const Reddo2dSkeletonCfg *args)
{
    return reddo2d_skeleton_global(args) ? REDDO2D_SKELETON_GLOBAL(args->timeline)
                                         : REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_CONSTRAINT, args->constraint);
}

unsigned int skeleton_key_constraint_kind(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    return (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_EVERY)
               ? REDDO2D_CONSTRAINT_PHYSICS
               : skeleton->constraints[REDDO2D_SKELETON_INDEX(key->target)].kind;
}

unsigned int reddo2d_skeleton_curves(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dKey *const key = args->key_read;
    if (key->timeline >= REDDO2D_TIMELINE_EVENT)
    {
        return 0u;
    }
    const unsigned int line = key->timeline;
    const unsigned int kind =
        (line == REDDO2D_TIMELINE_MIX) ? skeleton_key_constraint_kind(args->skeleton_read, key) : 0u;
    const unsigned int count = (line == REDDO2D_TIMELINE_MIX) ? s_curve_mixes[kind] : s_curve_counts[line];
    float values[REDDO2D_CURVES] = {0.0f};
    // the seventh curve is a channel of a dark color, which the channels below give
    for (unsigned int at = 0u; (at < count) && (at < REDDO2D_KEY_VALUES); at += 1u)
    {
        // a value of a key that a curve goes through is far inside the range of a float
        values[at] = (float)key->value[at];
    }
    const int color = (line == REDDO2D_TIMELINE_RGBA) || (line == REDDO2D_TIMELINE_RGB) ||
                      (line == REDDO2D_TIMELINE_RGBA2) || (line == REDDO2D_TIMELINE_RGB2);
    if (color)
    {
        const unsigned int light = ((line == REDDO2D_TIMELINE_RGBA) || (line == REDDO2D_TIMELINE_RGBA2)) ? 4u : 3u;
        skeleton_channels(key->value[0], light, values);
        if (count > light)
        {
            skeleton_channels(key->value[1], 3u, values + light);
        }
    }
    // a deform key goes from 0 at its time to 1 at the time of the next key
    values[0] = (line == REDDO2D_TIMELINE_DEFORM) ? (args->end ? 1.0f : 0.0f) : values[0];
    if (args->values_out != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->values_out, .src = values, .bytes = EMBED_SIZEOF(values));
    }
    return count;
}

// The curve of its own of `key`, with `curves` curves, from the `count` words at `words`, which start with `curve`.
// The count of the words that it takes goes into `taken`. The answer is REDDO2D_READ, or a refusal
static unsigned int skeleton_own_read(const StatementWord *words, unsigned int count, unsigned int curves,
                                      unsigned int *taken, Reddo2dKey *key)
{
    unsigned int curve = REDDO2D_CURVE_LINEAR;
    if (count < 2u)
    {
        return REDDO2D_WORD_COUNT;
    }
    const unsigned int answer = statement_code(words[1], &skeleton_words()[SKELETON_WORDS_CURVE], &curve);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    const unsigned int handles = (curve == REDDO2D_CURVE_BEZIER) ? (4u * curves) : 0u;
    if (count < (2u + handles))
    {
        return REDDO2D_WORD_COUNT;
    }
    for (unsigned int at = 0u; at < handles; at += 1u)
    {
        double number = 0.0;
        if (statement_number(words[2u + at], &number) != REDDO2D_READ)
        {
            return REDDO2D_NUMBER;
        }
        // a handle is a time or a value of a key, far inside the range of a float
        key->handles[at / 4u][at % 4u] = (float)number;
    }
    key->owned = 1u;
    key->own = curve;
    *taken = 2u + handles;
    return REDDO2D_READ;
}

unsigned int skeleton_curve_read(const SkeletonRead *read, Reddo2dKey *key, const StatementWord *words,
                                 unsigned int count)
{
    const unsigned int curves =
        EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = read->skeleton, .key_read = key);
    if (curves == 0u)
    {
        return REDDO2D_WORD_COUNT;
    }
    unsigned int at = 0u;
    const unsigned int answer =
        statement_word_is(words[0], "curve") ? skeleton_own_read(words, count, curves, &at, key) : REDDO2D_READ;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    // the states of the handles of the key, as Spine names them, each once and in this order
    static const char *const s_states[2] = {"automatic", "separate"};
    unsigned int *const states[2] = {&key->automatic, &key->separate};
    for (unsigned int state = 0u; (state < 2u) && (at < count); state += 1u)
    {
        const int named = statement_word_is(words[at], s_states[state]);
        *states[state] = (unsigned int)named;
        at += (unsigned int)named;
    }
    return (at == count) ? REDDO2D_READ : ((at == 0u) ? REDDO2D_UNKNOWN : REDDO2D_WORD_COUNT);
}

// the values at rest of the curves of a timeline of the bone `bone` into `values`
static void skeleton_bone_rested(const Reddo2dBone *bone, unsigned int timeline, int setup, float *values)
{
    const int scale = (timeline >= REDDO2D_TIMELINE_SCALE) && (timeline <= REDDO2D_TIMELINE_SCALE_Y);
    for (unsigned int curve = 0u; curve < 2u; curve += 1u)
    {
        const double given = bone->value[s_curve_bone[timeline][curve]];
        const int small = (given < 1.0e-6) && (given > -1.0e-6);
        // The default of a bone is 0, and 1 for a scale. A key gives it as an offset from the setup pose, or as a
        // share of the setup pose for a scale. A value of a bone is far inside the range of a float
        const double away = scale ? (small ? 1.0 : (1.0 / given)) : -given;
        values[curve] = (float)((setup != 0) ? (scale ? 1.0 : 0.0) : away);
    }
}

// The values at rest of the curves of a timeline of a color, from the values `from` of a `slot`, into `values`. The
// channels of the light color come first, then those of the dark color
static void skeleton_color_rested(const double *from, unsigned int timeline, float *values)
{
    float light[4] = {0.0f};
    float dark[3] = {0.0f};
    skeleton_channels(from[REDDO2D_SLOT_COLOR], 4u, light);
    skeleton_channels(from[REDDO2D_SLOT_DARK], 3u, dark);
    const unsigned int count = ((timeline == REDDO2D_TIMELINE_RGBA) || (timeline == REDDO2D_TIMELINE_RGBA2)) ? 4u : 3u;
    const unsigned int first = (timeline == REDDO2D_TIMELINE_ALPHA) ? 3u : 0u;
    const unsigned int taken = (timeline == REDDO2D_TIMELINE_ALPHA) ? 1u : count;
    for (unsigned int channel = 0u; channel < taken; channel += 1u)
    {
        values[channel] = light[first + channel];
    }
    const int darkened = (timeline == REDDO2D_TIMELINE_RGBA2) || (timeline == REDDO2D_TIMELINE_RGB2);
    for (unsigned int channel = 0u; darkened && (channel < 3u); channel += 1u)
    {
        values[count + channel] = dark[channel];
    }
}

void reddo2d_skeleton_rested(const Reddo2dSkeletonCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const Reddo2dKey *const key = args->key_read;
    const unsigned int timeline = key->timeline;
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    float values[REDDO2D_CURVES] = {0.0f};
    const int color = (timeline >= REDDO2D_TIMELINE_RGBA) && (timeline <= REDDO2D_TIMELINE_RGB2);
    const int mixed = timeline == REDDO2D_TIMELINE_MIX;
    const int timed = timeline == REDDO2D_TIMELINE_TIME;
    const int held = timed || ((timeline >= REDDO2D_TIMELINE_POSITION) && (timeline <= REDDO2D_TIMELINE_GRAVITY));
    if (timeline < REDDO2D_TIMELINE_INHERIT)
    {
        skeleton_bone_rested(&skeleton->bones[index], timeline, args->setup, values);
    }
    if (color)
    {
        skeleton_color_rested((args->setup != 0) ? skeleton->slots[index].value
                                                 : skeleton_rules(SKELETON_RULES_SLOT)->defaults,
                              timeline, values);
    }
    if (mixed || held)
    {
        const unsigned int kind = skeleton_key_constraint_kind(skeleton, key);
        // a key of each global constraint has no one setup pose, and it takes the default
        const int own = REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_CONSTRAINT;
        const double *const from = ((args->setup != 0) && own) ? skeleton->constraints[index].value
                                                               : skeleton_rules(SKELETON_RULES_IK + kind)->defaults;
        // The place of the first curve. That is the first mix of the kind, or the place or the spacing of a path.
        // Else it is the time of a slider, or a value of the physics in the order of its timelines
        const unsigned int first = mixed                                     ? s_curve_mix_first[kind]
                                   : timed                                   ? REDDO2D_SLIDER_TIME
                                   : (timeline == REDDO2D_TIMELINE_POSITION) ? REDDO2D_PATH_POSITION
                                   : (timeline == REDDO2D_TIMELINE_SPACING)
                                       ? REDDO2D_PATH_SPACING
                                       : (REDDO2D_PHYSICS_INERTIA + (timeline - REDDO2D_TIMELINE_INERTIA));
        const unsigned int count = mixed ? s_curve_mixes[kind] : 1u;
        for (unsigned int curve = 0u; curve < count; curve += 1u)
        {
            // a value of a constraint is far inside the range of a float
            values[curve] = (float)from[first + curve];
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->values_out, .src = values, .bytes = EMBED_SIZEOF(values));
}
