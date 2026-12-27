// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_constraint.c: a key of a constraint put among the keys of a take, as its key buttons in Spine do. An `ik`
// has one key for its mix, its softness, its bend, its compress and its stretch. A `transform` has one for its six
// mixes. A `path` has one for its mixes, one for its position and one for its spacing. A `physics` has one for each of
// its values, and a reset with no value.
//
// The key takes the place of the key that the constraint has on the timeline at the frame. That key gives its curve
#include "dopesheet_internal.h"
#include "skeleton_internal.h"

// The timelines of a constraint, from `mix` on. Their groups come after those of the events (dopesheet_event.c)
#define CONSTRAINT_TIMELINES 11u
#define CONSTRAINT_GROUPS                                                                                              \
    (REDDO2D_KEY_GROUPS + (3u * REDDO2D_BONES * REDDO2D_TOOLS) + (7u * REDDO2D_SLOTS) + REDDO2D_BONES + 1u +           \
     REDDO2D_EVENTS)
_Static_assert((REDDO2D_TIMELINE_POSITION == (REDDO2D_TIMELINE_MIX + 1u)) &&
                   (REDDO2D_TIMELINE_SPACING == (REDDO2D_TIMELINE_MIX + 2u)) &&
                   (REDDO2D_TIMELINE_INERTIA == (REDDO2D_TIMELINE_MIX + 3u)) &&
                   (REDDO2D_TIMELINE_GRAVITY == (REDDO2D_TIMELINE_MIX + 8u)) &&
                   (REDDO2D_TIMELINE_RESET == (REDDO2D_TIMELINE_MIX + 9u)) &&
                   (REDDO2D_TIMELINE_TIME == (REDDO2D_TIMELINE_MIX + 10u)),
               "dopesheet_constraint.c: the timelines of a constraint stand in one run");
_Static_assert((CONSTRAINT_GROUPS + ((REDDO2D_CONSTRAINTS + 1u) * CONSTRAINT_TIMELINES)) <=
                   (REDDO2D_KEY_GROUPS + (REDDO2D_BONES * REDDO2D_TOOLS) + 8192u),
               "dopesheet_constraint.c: the groups of the constraints stay under the groups of a paste");

// the words of a key of each timeline after the name of its constraint
static const char *const s_constraint_verbs[CONSTRAINT_TIMELINES] = {
    ".mix(",  ".position(", ".spacing(", ".inertia(", ".strength(", ".damping(",
    ".mass(", ".wind(",     ".gravity(", ".reset(",   ".time("};
// The values of a mix of each kind of constraint, and those of them with a curve. The bend, the compress and the
// stretch of an `ik` are truths, which go in steps
static const unsigned int s_mix_values[REDDO2D_CONSTRAINT_KINDS] = {5u, 6u, 3u, 1u, 1u};
static const unsigned int s_mix_curves[REDDO2D_CONSTRAINT_KINDS] = {2u, 6u, 3u, 1u, 1u};
_Static_assert((REDDO2D_CONSTRAINT_IK == 0u) && (REDDO2D_CONSTRAINT_TRANSFORM == 1u) &&
                   (REDDO2D_CONSTRAINT_PATH == 2u) && (REDDO2D_CONSTRAINT_PHYSICS == 3u) &&
                   (REDDO2D_CONSTRAINT_SLIDER == 4u),
               "dopesheet_constraint.c: the counts go by the kinds of a constraint");

// whether the constraint of the kind `kind` has the timeline `timeline`
static int constraint_timed(unsigned int kind, unsigned int timeline)
{
    const int placed = (timeline == REDDO2D_TIMELINE_POSITION) || (timeline == REDDO2D_TIMELINE_SPACING);
    const int sprung = (timeline >= REDDO2D_TIMELINE_INERTIA) && (timeline <= REDDO2D_TIMELINE_RESET);
    return (timeline == REDDO2D_TIMELINE_MIX) || (placed && (kind == REDDO2D_CONSTRAINT_PATH)) ||
           (sprung && (kind == REDDO2D_CONSTRAINT_PHYSICS)) ||
           ((timeline == REDDO2D_TIMELINE_TIME) && (kind == REDDO2D_CONSTRAINT_SLIDER));
}

// The kind of the constraint of the put. A put with no constraint is of all the physics constraints
static unsigned int constraint_kind(const Reddo2dDopesheetCfg *args)
{
    return (args->constraint == REDDO2D_NONE) ? REDDO2D_CONSTRAINT_PHYSICS
                                              : args->skeleton_read->constraints[args->constraint].kind;
}

// the count of the values of the key of the put
static unsigned int constraint_values(const Reddo2dDopesheetCfg *args)
{
    const unsigned int kind = constraint_kind(args);
    const unsigned int alone = (args->timeline == REDDO2D_TIMELINE_RESET) ? 0u : 1u;
    return (args->timeline == REDDO2D_TIMELINE_MIX) ? s_mix_values[kind] : alone;
}

// the target of the key of the put, which all the constraints with a global value share
static unsigned int constraint_target(const Reddo2dDopesheetCfg *args)
{
    if (args->constraint == REDDO2D_NONE)
    {
        return REDDO2D_SKELETON_GLOBAL(args->timeline);
    }
    return EMBED_CALL(reddo2d_skeleton.keyed_place, Reddo2dSkeletonCfg, .skeleton_read = args->skeleton_read,
                      .constraint = args->constraint, .timeline = args->timeline);
}

// whether the key `key` is a key of the constraint of the put on its timeline
static int dopesheet_constraint_hit(const Reddo2dDopesheetCfg *args, const Reddo2dKey *key)
{
    return (key->target == constraint_target(args)) && (key->timeline == args->timeline);
}

// the statement of the key of the constraint of the put
static int dopesheet_constraint_put(const Reddo2dDopesheetCfg *args, VerbaLinea *out, unsigned int *lines)
{
    const unsigned int kind = constraint_kind(args);
    const unsigned int count = constraint_values(args);
    const char *const verb = s_constraint_verbs[args->timeline - REDDO2D_TIMELINE_MIX];
    const int every = REDDO2D_SKELETON_KIND(constraint_target(args)) == REDDO2D_SKELETON_EVERY;
    if (every)
    {
        // a key of each global constraint has the kind and no name, and thus no dot
        mmgr_line_put(out, skeleton_constraint_word(REDDO2D_CONSTRAINT_PHYSICS));
        mmgr_line_ch(out, ' ');
    }
    else
    {
        skeleton_constraint_put(out, args->skeleton_read, args->constraint);
    }
    mmgr_line_put(out, every ? (verb + 1) : verb);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int truth = (kind == REDDO2D_CONSTRAINT_IK) && (at >= s_mix_curves[REDDO2D_CONSTRAINT_IK]);
        mmgr_line_put(out, (at != 0u) ? " " : "");
        if (truth)
        {
            mmgr_line_put(out, (args->amounts_read[at] != 0.0) ? "true" : "false");
        }
        else if (args->timeline == REDDO2D_TIMELINE_TIME)
        {
            // the seconds of a frame keep the digits that give the frame back
            statement_seconds_put(out, args->amounts_read[at]);
        }
        else
        {
            statement_value_put(out, args->amounts_read[at]);
        }
    }
    mmgr_line_put(out, ")\n");
    *lines = 1u;
    return mmgr_line_ok(out) ? 1 : 0;
}

int reddo2d_dopesheet_constrained(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    // a reset can go to all the physics constraints, and each other key is of one constraint
    const int resets = (args->constraint == REDDO2D_NONE) && (args->timeline == REDDO2D_TIMELINE_RESET);
    if ((!resets && (args->constraint >= skeleton->count.constraints)) || (skeleton->fps <= 0.0) ||
        !constraint_timed(constraint_kind(args), args->timeline))
    {
        return 0;
    }
    Reddo2dDopesheetEntry *const entry =
        dopesheet_key_placed(args, dopesheet_constraint_hit, dopesheet_constraint_put, args->timeline);
    if (entry == EMBED_NULL)
    {
        return 0;
    }
    // the timeline of a key is the place of its first key in the animation, or a group of its own with no key yet
    const Reddo2dAnimation *const animation = &skeleton->animations[args->animation];
    // the constraints with a global value share one group
    const int every = REDDO2D_SKELETON_KIND(constraint_target(args)) == REDDO2D_SKELETON_EVERY;
    const unsigned int own = every ? REDDO2D_CONSTRAINTS : args->constraint;
    entry->group = CONSTRAINT_GROUPS + (own * CONSTRAINT_TIMELINES) + (args->timeline - REDDO2D_TIMELINE_MIX);
    for (unsigned int key = animation->keys; key > 0u; key -= 1u)
    {
        const unsigned int place = animation->first_key + key - 1u;
        entry->group = dopesheet_constraint_hit(args, &skeleton->keys[place]) ? place : entry->group;
    }
    const unsigned int kind = constraint_kind(args);
    const int mixed = args->timeline == REDDO2D_TIMELINE_MIX;
    entry->curves = mixed ? s_mix_curves[kind] : constraint_values(args);
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        // the curves of a key are in float, as the read of the text gives them
        entry->values[curve] = (float)args->amounts_read[curve];
    }
    return 1;
}
