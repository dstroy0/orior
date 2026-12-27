// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// spine_write_animation.c: the animations of an export to Spine. The keys of reddo2d go in the order of their times.
// Spine groups them by the kind of their record, their record and their timeline. One sort puts the keys of an
// animation in that order, and a walk of the runs of it opens and closes the brackets.
//
// A key takes a curve to the next key of its timeline. A curve of its own has its handles in times and values. The
// curve of its `time` has them as parts of the step, and the write gives each its time and its value.
//
// A version before 4.0 has one curve for each key, as parts of the step. A key whose values move by one such curve
// keeps it. A key whose values have curves that differ has none in such a version
#include "cellularum_laboro/cellularum_laboro.h"
#include "draw_order.h"
#include "memoria_operor/memoria_operor.h"
#include "spine_write_internal.h"

// The groups of the keys of an animation, in the order that the write gives them
#define SPINE_GROUP_BONES 0u
#define SPINE_GROUP_SLOTS 1u
#define SPINE_GROUP_IK 2u
#define SPINE_GROUP_PHYSICS 5u
#define SPINE_GROUP_SLIDER 6u
#define SPINE_GROUP_ATTACHMENTS 7u
#define SPINE_GROUP_ORDER 8u
#define SPINE_GROUP_EVENTS 9u
#define SPINE_GROUP_FOLDERS 10u
#define SPINE_GROUPS 11u

// the type of the timelines of each group in the ruleset
static const char *const s_groups[SPINE_GROUPS] = {"bone",   "slot",       "ik",        "transform", "path",  "physics",
                                                   "slider", "attachment", "draworder", "event",     "folder"};

// the numbers of a curve, and the most that two curves of one shape differ by, in parts of the step
#define SPINE_CURVE_NUMBERS 4u
#define SPINE_CURVE_NEAR 0.001
// the count of the places of a part of a step from 0 to 1, and the greatest part that takes such a place
#define SPINE_CURVE_PLACES 100000.0
#define SPINE_CURVE_MOST 1000000.0
// the most degrees between two keys that a version before 4.0 turns by. It takes the shorter way round past them
#define SPINE_TURN 180.0

// a key of the sort: its group, its place among the keys, and the key
typedef struct
{
    unsigned int group;
    unsigned int place;
    const Reddo2dKey *key;
} SpineSorted;

// A run of the sorted keys: the first of them and their count
typedef struct
{
    const SpineSorted *keys;
    unsigned int count;
} SpineRun;

// the group of the key `key`
static unsigned int spine_group(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    if (key->timeline == REDDO2D_TIMELINE_EVENT)
    {
        return SPINE_GROUP_EVENTS;
    }
    if (key->timeline == REDDO2D_TIMELINE_FOLDER)
    {
        return SPINE_GROUP_FOLDERS;
    }
    if (REDDO2D_TIMELINE_ATTACHED(key->timeline))
    {
        return SPINE_GROUP_ATTACHMENTS;
    }
    if (key->timeline == REDDO2D_TIMELINE_DRAWORDER)
    {
        return SPINE_GROUP_ORDER;
    }
    switch (REDDO2D_SKELETON_KIND(key->target))
    {
    case REDDO2D_SKELETON_BONE:
        return SPINE_GROUP_BONES;
    case REDDO2D_SKELETON_SLOT:
        return SPINE_GROUP_SLOTS;
    case REDDO2D_SKELETON_EVERY:
        return SPINE_GROUP_IK + REDDO2D_CONSTRAINT_PHYSICS;
    default:
        // the kinds of a constraint and their groups go in one order
        return SPINE_GROUP_IK + skeleton->constraints[REDDO2D_SKELETON_INDEX(key->target)].kind;
    }
}

// the order of the numbers `one` and `other`
static int spine_order(unsigned int one, unsigned int other)
{
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The order of two keys that hold the same attachment: 0 for the same skin, `slot` and name
static int spine_attached_order(const Reddo2dKey *one, const Reddo2dKey *other)
{
    const int skins = spine_order(one->skin, other->skin);
    const int slots = spine_order(one->target, other->target);
    const embed_iword names =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    return (skins != 0) ? skins : ((slots != 0) ? slots : ((names < 0) ? -1 : ((names > 0) ? 1 : 0)));
}

// The order of two keys of an animation: by group, then by record and timeline, then by place. The keys of one time of
// the draw order go in the order of their `slot` records, as Spine reads them
static int spine_sorted_order(const void *left, const void *right)
{
    const SpineSorted *const one = (const SpineSorted *)left;
    const SpineSorted *const other = (const SpineSorted *)right;
    const int groups = spine_order(one->group, other->group);
    if (groups != 0)
    {
        return groups;
    }
    int order = 0;
    if (one->group == SPINE_GROUP_ORDER)
    {
        order = (one->key->time < other->key->time) ? -1 : ((one->key->time > other->key->time) ? 1 : 0);
        order = (order != 0) ? order : spine_order(one->key->target, other->key->target);
    }
    else if (one->group != SPINE_GROUP_EVENTS)
    {
        order = (one->group == SPINE_GROUP_ATTACHMENTS) ? spine_attached_order(one->key, other->key)
                                                        : spine_order(one->key->target, other->key->target);
        order = (order != 0) ? order : spine_order(one->key->timeline, other->key->timeline);
    }
    return (order != 0) ? order : spine_order(one->place, other->place);
}

// the rows of the record `key` of the ruleset that `source` has. A key has its time there
static void spine_key_rows_put(SpineWrite *write, const SpineSource *source)
{
    const unsigned int record = spine_write_record(write, "key", EMBED_NULL, EMBED_NULL);
    if (record != REDDO2D_NONE)
    {
        const Reddo2dRuleRecord *const rows = &write->rules->records[record];
        spine_write_rows(write, rows->first_rule, rows->rules, source);
    }
}

// the time `time` of a key, which a key at 0 leaves out
static void spine_time_put(SpineWrite *write, double time)
{
    const SpineSource source = {.extra_key = "time", .extra = time};
    spine_key_rows_put(write, &source);
}

// whether `one` and `other` are nearer than SPINE_CURVE_NEAR
static int spine_near(double one, double other)
{
    const double apart = one - other;
    return (apart <= SPINE_CURVE_NEAR) && (apart >= -SPINE_CURVE_NEAR);
}

// The part `share` of a step at the place nearest to it. A handle is a float, and its part differs in the last digits
// from the part that it came from. The place takes those digits off, and a curve is the same after each trip
static double spine_placed_share(double share)
{
    if ((share >= SPINE_CURVE_MOST) || (share <= -SPINE_CURVE_MOST))
    {
        return share;
    }
    // the product is far inside a long long, and the cast cuts its part of a place
    const long long places = (long long)((share * SPINE_CURVE_PLACES) + ((share < 0.0) ? -0.5 : 0.5));
    return (double)places / SPINE_CURVE_PLACES;
}

// The curve of `key` to `next` as parts of the step, into the four numbers of `shares`. The `curves` values of the key
// go from `from` to `to`. The answer is 1, or 0 where one such curve does not give each value. A value that does not
// move takes each curve, but its handles must not move it
static int spine_curve_shared(const Reddo2dKey *key, const Reddo2dKey *next, unsigned int curves, const float *from,
                              const float *to, double *shares)
{
    const double step = next->time - key->time;
    int shared = step > 0.0;
    int found = key->owned == 0u;
    for (unsigned int at = 0u; at < SPINE_CURVE_NUMBERS; at += 1u)
    {
        // a linear curve, where no value of the key moves
        shares[at] = found ? (double)key->bezier[at] : ((at < 2u) ? 0.0 : 1.0);
    }
    for (unsigned int channel = 0u; (key->owned != 0u) && shared && (channel < curves); channel += 1u)
    {
        const double begin = (double)from[channel];
        const double way = (double)to[channel] - begin;
        const float *const handles = key->handles[channel];
        if (spine_near(way, 0.0))
        {
            shared = spine_near((double)handles[1], begin) && spine_near((double)handles[3], begin);
            continue;
        }
        for (unsigned int at = 0u; at < SPINE_CURVE_NUMBERS; at += 1u)
        {
            const double handle = (double)handles[at];
            const double share = ((at % 2u) == 0u) ? ((handle - key->time) / step) : ((handle - begin) / way);
            shared = shared && (!found || spine_near(share, shares[at]));
            shares[at] = found ? shares[at] : spine_placed_share(share);
        }
        found = 1;
    }
    return shared;
}

// The curve `shares` as the member of the rule `rule` of the record `record`. It is a list of its four numbers. Where
// the record has a row for the second one, it is the first of them, with a member for each other one
static void spine_shares_put(SpineWrite *write, unsigned int record, unsigned int rule, const double *shares)
{
    const char *const member = write->rules->rules[rule].member;
    const int apart = EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules, .record = record,
                                 .key = "1") != REDDO2D_NONE;
    if (apart)
    {
        const SpineWriteText name = spine_write_named("", member);
        const SpineSource source = {.value = shares, .given = (1u << SPINE_CURVE_NUMBERS) - 1u};
        spine_write_member(write, name.text, name.length);
        spine_write_number(write, shares[0]);
        spine_key_rows_put(write, &source);
        return;
    }
    spine_write_opened(write, member, '[');
    for (unsigned int at = 0u; at < SPINE_CURVE_NUMBERS; at += 1u)
    {
        spine_write_member(write, EMBED_NULL, 0u);
        spine_write_number(write, shares[at]);
    }
    spine_write_closed(write, ']');
}

// The turn from `key` to `next` checked, where the ruleset has curves that are parts of the step. A version before 4.0
// turns the shorter way round
static void spine_turn_checked(SpineWrite *write, const Reddo2dKey *key, const Reddo2dKey *next)
{
    const double way =
        ((key->timeline == REDDO2D_TIMELINE_ROTATE) && (next != EMBED_NULL)) ? (next->value[0] - key->value[0]) : 0.0;
    if ((way <= SPINE_TURN) && (way >= -SPINE_TURN))
    {
        return;
    }
    const unsigned int record = spine_write_record(write, "key", EMBED_NULL, EMBED_NULL);
    const unsigned int rule = (record == REDDO2D_NONE)
                                  ? REDDO2D_NONE
                                  : EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules,
                                               .record = record, .key = "curve");
    if ((rule != REDDO2D_NONE) && (write->rules->rules[rule].kind == REDDO2D_RULE_SHARE))
    {
        spine_write_lost(write, "turn", "rotate");
    }
}

// The curve of `key` to the next key `next` of its timeline, whose rows begin at `first`, `count` of them. A last key
// has no curve, and a linear curve goes out as none
static void spine_curve_put(SpineWrite *write, const Reddo2dKey *key, const Reddo2dKey *next, unsigned int first,
                            unsigned int count)
{
    float from[REDDO2D_CURVES] = {0.0f};
    float to[REDDO2D_CURVES] = {0.0f};
    const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg,
                                           .skeleton_read = write->skeleton, .key_read = key, .values_out = from);
    const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
    if ((next == EMBED_NULL) || (curves == 0u) || (curve == REDDO2D_CURVE_LINEAR))
    {
        return;
    }
    const unsigned int record = spine_write_record(write, "key", EMBED_NULL, EMBED_NULL);
    const unsigned int rule = (record == REDDO2D_NONE)
                                  ? REDDO2D_NONE
                                  : EMBED_CALL(reddo2d_rules.found, Reddo2dRulesCfg, .rules_read = write->rules,
                                               .record = record, .key = "curve");
    if (rule == REDDO2D_NONE)
    {
        spine_write_lost(write, "key", "curve");
        return;
    }
    const char *const member = write->rules->rules[rule].member;
    if (curve == REDDO2D_CURVE_STEPPED)
    {
        const SpineWriteText name = spine_write_named("", member);
        const SpineWriteText stepped = spine_write_named("", skeleton_words()[SKELETON_WORDS_CURVE].words[curve]);
        spine_write_member(write, name.text, name.length);
        spine_write_string(write, stepped.text, stepped.length);
        return;
    }
    (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = write->skeleton, .key_read = next,
                     .values_out = to, .end = 1);
    if (write->rules->rules[rule].kind == REDDO2D_RULE_SHARE)
    {
        double shares[SPINE_CURVE_NUMBERS];
        if (spine_curve_shared(key, next, curves, from, to, shares))
        {
            spine_shares_put(write, record, rule, shares);
            return;
        }
        spine_write_lost(write, "key", "curve");
        return;
    }
    spine_write_opened(write, member, '[');
    for (unsigned int channel = 0u; channel < curves; channel += 1u)
    {
        const int flipped = spine_write_flipped(write, first, count, channel);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            const int timed = (at % 2u) == 0u;
            // a float widens to a double with no loss
            const double begin = timed ? key->time : (double)from[channel];
            const double end = timed ? next->time : (double)to[channel];
            const double handle = (key->owned != 0u) ? (double)key->handles[channel][at]
                                                     : (begin + ((double)key->bezier[at] * (end - begin)));
            spine_write_member(write, EMBED_NULL, 0u);
            spine_write_number(write, (!timed && flipped) ? -handle : handle);
        }
    }
    spine_write_closed(write, ']');
}

// The source of the values of `key` under the places of its brackets
static SpineSource spine_key_source(const SpineWrite *write, const Reddo2dKey *key)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    SpineSource source = {.value = key->value, .given = 0xffffffffu};
    switch (key->timeline)
    {
    case REDDO2D_TIMELINE_ATTACHMENT:
        source.texts[0] = spine_write_named("0", key->name);
        break;
    case REDDO2D_TIMELINE_INHERIT:
        // the read of the skeleton gives each code from its table
        source.texts[0] =
            spine_write_named("0", skeleton_words()[SKELETON_WORDS_INHERIT].words[(unsigned int)key->value[0]]);
        break;
    case REDDO2D_TIMELINE_SEQUENCE:
        source.texts[0] = spine_write_named(
            "0", skeleton_words()[SKELETON_WORDS_SEQUENCE].words[(unsigned int)key->value[REDDO2D_SEQUENCE_MODE]]);
        break;
    case REDDO2D_TIMELINE_DEFORM:
        // the read holds the places of the offsets inside the table of numbers
        source.lists[0] =
            (SpineWriteList){.key = (key->value[REDDO2D_DEFORM_COUNT] != 0.0) ? "vertices" : EMBED_NULL,
                             .numbers = &skeleton->numbers[(unsigned int)key->value[REDDO2D_DEFORM_FIRST]],
                             .count = (unsigned int)key->value[REDDO2D_DEFORM_COUNT],
                             .skipped = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET]};
        break;
    case REDDO2D_TIMELINE_EVENT:
        source.keys = skeleton_record_keys(REDDO2D_SKELETON_EVENT, 0u, &source.keys_count);
        source.given = key->given;
        source.texts[0] = spine_write_named("target", skeleton->events[REDDO2D_SKELETON_INDEX(key->target)].name);
        source.texts[1] =
            (SpineWriteText){.key = "string", .text = skeleton->strings + key->text[0], .length = key->text[1]};
        break;
    default:
        break;
    }
    return source;
}

// The keys of the run `run`, all of one timeline, as the elements of the open array. `timeline` is the rule of the
// timeline, and `count` rules follow it as its rows
static void spine_keys_put(SpineWrite *write, SpineRun run, unsigned int timeline, unsigned int count)
{
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < run.count); at += 1u)
    {
        const Reddo2dKey *const key = run.keys[at].key;
        const Reddo2dKey *const next = ((at + 1u) < run.count) ? run.keys[at + 1u].key : EMBED_NULL;
        const SpineSource source = spine_key_source(write, key);
        write->line = key->line;
        spine_write_opened(write, EMBED_NULL, '{');
        spine_time_put(write, key->time);
        spine_write_rows(write, timeline + 1u, count, &source);
        spine_curve_put(write, key, next, timeline + 1u, count);
        spine_turn_checked(write, key, next);
        spine_write_closed(write, '}');
    }
}

// The rule of the timeline of `key` in the record of its group, with the count of its rows into `count`. A ruleset with
// none leaves the timeline out as spine_write_lost gives it, and the place is then REDDO2D_NONE
static unsigned int spine_timeline_found(SpineWrite *write, unsigned int group, const Reddo2dKey *key,
                                         unsigned int *count)
{
    write->line = key->line;
    const unsigned int record = spine_write_record(write, "timelines", EMBED_NULL, s_groups[group]);
    if (record == REDDO2D_NONE)
    {
        return REDDO2D_NONE;
    }
    const char *const verb = EMBED_CALL(reddo2d_skeleton.timeline, Reddo2dSkeletonCfg, .timeline = key->timeline);
    const unsigned int timeline = EMBED_CALL(reddo2d_rules.timeline, Reddo2dRulesCfg, .rules_read = write->rules,
                                             .record = record, .key = verb, .count_out = count);
    if (timeline == REDDO2D_NONE)
    {
        spine_write_lost(write, s_groups[group], verb);
    }
    return timeline;
}

// The name in Spine of the record of the key `key` of the group `group`
static const char *spine_target_name(const SpineWrite *write, unsigned int group, const Reddo2dKey *key)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    if (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_EVERY)
    {
        // the name of all the global constraints is empty
        return "";
    }
    return (group == SPINE_GROUP_BONES)
               ? write->bones[index].name
               : ((group == SPINE_GROUP_SLOTS) ? write->slots[index].name : write->skeleton->constraints[index].name);
}

// The count of the keys at the start of `run` that share the record of its first key, and its timeline too where
// `timed` is 1. A key of an attachment has its skin, its `slot` and its name as its record
static unsigned int spine_run_shared(SpineRun run, int timed)
{
    const Reddo2dKey *const first = run.keys[0].key;
    const int attached = run.keys[0].group == SPINE_GROUP_ATTACHMENTS;
    unsigned int count = 1u;
    while (count < run.count)
    {
        const Reddo2dKey *const key = run.keys[count].key;
        // the keys of all the global constraints share the record with the empty name
        const int every = (REDDO2D_SKELETON_KIND(first->target) == REDDO2D_SKELETON_EVERY) &&
                          (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_EVERY);
        const int own = every || (first->target == key->target);
        const int same = (attached ? (spine_attached_order(first, key) == 0) : own) &&
                         (!timed || (first->timeline == key->timeline));
        if (!same)
        {
            break;
        }
        count += 1u;
    }
    return count;
}

// The timelines of the run `run`, whose keys share one record, as the member `name`. A timeline with no member of its
// own is the array of that member itself
static void spine_record_timelines(SpineWrite *write, SpineRun run, const char *name)
{
    int open = 0;
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < run.count);)
    {
        const SpineRun rest = {run.keys + at, run.count - at};
        const SpineRun timed = {rest.keys, spine_run_shared(rest, 1)};
        unsigned int rows = 0u;
        const unsigned int timeline = spine_timeline_found(write, timed.keys[0].group, timed.keys[0].key, &rows);
        at += timed.count;
        if (timeline == REDDO2D_NONE)
        {
            continue;
        }
        const char *const member = write->rules->rules[timeline].member;
        const int direct = member[0] == '\0';
        if (!direct && !open)
        {
            spine_write_opened(write, name, '{');
            open = 1;
        }
        spine_write_opened(write, direct ? name : member, '[');
        spine_keys_put(write, timed, timeline, rows);
        spine_write_closed(write, ']');
    }
    if (open)
    {
        spine_write_closed(write, '}');
    }
}

// The keys of the attachments, as an object of skins, each an object of `slot` records, each an object of attachments
static void spine_attached_put(SpineWrite *write, SpineRun run)
{
    const Reddo2dKey *before = EMBED_NULL;
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < run.count);)
    {
        const SpineRun rest = {run.keys + at, run.count - at};
        const SpineRun shared = {rest.keys, spine_run_shared(rest, 0)};
        const Reddo2dKey *const key = shared.keys[0].key;
        const int skinned = (before != EMBED_NULL) && (before->skin == key->skin);
        const int slotted = skinned && (before->target == key->target);
        if ((before != EMBED_NULL) && !slotted)
        {
            spine_write_closed(write, '}');
        }
        if ((before != EMBED_NULL) && !skinned)
        {
            spine_write_closed(write, '}');
        }
        if (!skinned)
        {
            spine_write_opened(write, write->skeleton->skins[key->skin].name, '{');
        }
        if (!slotted)
        {
            spine_write_opened(write, write->slots[REDDO2D_SKELETON_INDEX(key->target)].name, '{');
        }
        spine_record_timelines(write, shared, key->name);
        before = key;
        at += shared.count;
    }
    spine_write_closed(write, '}');
    spine_write_closed(write, '}');
}

// The keys of the draw order. The keys of one time are one key of Spine, with a place for each `slot` that has a key. A
// `slot` with a move of 0 stays where it is, and one with no key can move. A time whose moves are all 0 has the order
// of the setup pose, and Spine gives it no place
static void spine_orders_put(SpineWrite *write, SpineRun run)
{
    unsigned int rows = 0u;
    const unsigned int timeline = spine_timeline_found(write, SPINE_GROUP_ORDER, run.keys[0].key, &rows);
    if (timeline == REDDO2D_NONE)
    {
        return;
    }
    for (unsigned int at = 0u; at < run.count;)
    {
        const double time = run.keys[at].key->time;
        unsigned int end = at;
        int moved = 0;
        for (; (end < run.count) && (run.keys[end].key->time == time); end += 1u)
        {
            moved = moved || (run.keys[end].key->value[0] != 0.0);
        }
        spine_write_opened(write, EMBED_NULL, '{');
        spine_time_put(write, time);
        if (moved)
        {
            spine_write_opened(write, write->rules->rules[timeline].member, '[');
        }
        for (; at < end; at += 1u)
        {
            const Reddo2dKey *const key = run.keys[at].key;
            if (!moved)
            {
                continue;
            }
            const SpineSource source = {
                .value = key->value,
                .given = 0xffffffffu,
                .texts = {spine_write_named("target", write->slots[REDDO2D_SKELETON_INDEX(key->target)].name)}};
            spine_write_opened(write, EMBED_NULL, '{');
            spine_write_rows(write, timeline + 1u, rows, &source);
            spine_write_closed(write, '}');
        }
        if (moved)
        {
            spine_write_closed(write, ']');
        }
        spine_write_closed(write, '}');
    }
}

// The count of the keys at the start of `run` that are of the folder of its first key
static unsigned int spine_folder_shared(SpineRun run)
{
    unsigned int count = 1u;
    while ((count < run.count) && (draw_order_folder_order(run.keys[0].key, run.keys[count].key) == 0))
    {
        count += 1u;
    }
    return count;
}

// The key `key` of a folder of the draw order, with a place for each `slot` that moves among the `count` slots of the
// folder. `slots` has them in the order of the setup pose. `timeline` and `rows` are the rows of the key
static void spine_folder_key_put(SpineWrite *write, const Reddo2dKey *key, const unsigned int *slots,
                                 unsigned int count, unsigned int timeline, unsigned int rows)
{
    unsigned int order[REDDO2D_SLOTS];
    long long places[REDDO2D_SLOTS];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a `slot` of the key is one byte of its name, and the folder has each of them
        const unsigned int slot = (unsigned char)key->name[at];
        order[at] = 0u;
        for (unsigned int own = 0u; own < count; own += 1u)
        {
            order[at] = (slots[own] == slot) ? own : order[at];
        }
    }
    const unsigned int moves = draw_order_moves(order, count, places);
    spine_write_opened(write, EMBED_NULL, '{');
    spine_time_put(write, key->time);
    if (moves != 0u)
    {
        spine_write_opened(write, write->rules->rules[timeline].member, '[');
    }
    for (unsigned int own = 0u; own < count; own += 1u)
    {
        if (places[own] == DRAW_ORDER_UNMOVED)
        {
            continue;
        }
        const double offset = (double)(places[own] - (long long)own);
        const SpineSource source = {.value = &offset,
                                    .given = 0xffffffffu,
                                    .texts = {spine_write_named("target", write->slots[slots[own]].name)}};
        spine_write_opened(write, EMBED_NULL, '{');
        spine_write_rows(write, timeline + 1u, rows, &source);
        spine_write_closed(write, '}');
    }
    if (moves != 0u)
    {
        spine_write_closed(write, ']');
    }
    spine_write_closed(write, '}');
}

// The keys of the folders of the draw order. Each folder has its slots in the order of the setup pose, and its keys
static void spine_folders_put(SpineWrite *write, SpineRun run)
{
    unsigned int rows = 0u;
    const unsigned int timeline = spine_timeline_found(write, SPINE_GROUP_FOLDERS, run.keys[0].key, &rows);
    const unsigned int record = spine_write_record(write, "folder", EMBED_NULL, EMBED_NULL);
    if ((timeline == REDDO2D_NONE) || (record == REDDO2D_NONE))
    {
        return;
    }
    const Reddo2dRuleRecord *const folder = &write->rules->records[record];
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < run.count);)
    {
        const SpineRun rest = {run.keys + at, run.count - at};
        const unsigned int shared = spine_folder_shared(rest);
        const Reddo2dKey *const first = rest.keys[0].key;
        unsigned char inside[REDDO2D_SLOTS] = {0u};
        unsigned int slots[REDDO2D_SLOTS];
        unsigned int count = 0u;
        for (unsigned int slot = 0u; slot < (unsigned int)first->value[REDDO2D_FOLDER_COUNT]; slot += 1u)
        {
            inside[(unsigned char)first->name[slot]] = 1u;
        }
        spine_write_opened(write, EMBED_NULL, '{');
        // the slots are the first row of the record
        spine_write_opened(write, write->rules->rules[folder->first_rule].member, '[');
        for (unsigned int slot = 0u; slot < write->skeleton->count.slots; slot += 1u)
        {
            if (inside[slot] != 0u)
            {
                const char *const name = write->slots[slot].name;
                spine_write_member(write, EMBED_NULL, 0u);
                spine_write_string(write, name, spine_write_length(name));
                slots[count] = slot;
                count += 1u;
            }
        }
        spine_write_closed(write, ']');
        spine_write_opened(write, folder->at, '[');
        for (unsigned int key = 0u; key < shared; key += 1u)
        {
            spine_folder_key_put(write, rest.keys[key].key, slots, count, timeline, rows);
        }
        spine_write_closed(write, ']');
        spine_write_closed(write, '}');
        at += shared;
    }
}

// The keys of the run `run`, all of the group `group`, as the member of the group
static void spine_group_put(SpineWrite *write, unsigned int group, SpineRun run)
{
    const int listed = (group == SPINE_GROUP_ORDER) || (group == SPINE_GROUP_EVENTS) || (group == SPINE_GROUP_FOLDERS);
    // a loss of the whole group stands at its first key
    write->line = run.keys[0].key->line;
    const unsigned int record = spine_write_record(write, "timelines", EMBED_NULL, s_groups[group]);
    if (record == REDDO2D_NONE)
    {
        return;
    }
    spine_write_opened(write, write->rules->records[record].at, listed ? '[' : '{');
    if (group == SPINE_GROUP_ORDER)
    {
        spine_orders_put(write, run);
    }
    else if (group == SPINE_GROUP_FOLDERS)
    {
        spine_folders_put(write, run);
    }
    else if (group == SPINE_GROUP_EVENTS)
    {
        unsigned int rows = 0u;
        const unsigned int timeline = spine_timeline_found(write, group, run.keys[0].key, &rows);
        spine_keys_put(write, (timeline == REDDO2D_NONE) ? (SpineRun){run.keys, 0u} : run, timeline, rows);
    }
    else if (group == SPINE_GROUP_ATTACHMENTS)
    {
        spine_attached_put(write, run);
    }
    else
    {
        for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < run.count);)
        {
            const SpineRun rest = {run.keys + at, run.count - at};
            const SpineRun shared = {rest.keys, spine_run_shared(rest, 0)};
            spine_record_timelines(write, shared, spine_target_name(write, group, shared.keys[0].key));
            at += shared.count;
        }
    }
    spine_write_closed(write, listed ? ']' : '}');
}

void spine_write_animations(SpineWrite *write, const CellOwner *owner)
{
    const Reddo2dSkeleton *const skeleton = write->skeleton;
    const unsigned int record = (skeleton->count.animations == 0u)
                                    ? REDDO2D_NONE
                                    : spine_write_record(write, "animation", EMBED_NULL, EMBED_NULL);
    if ((record == REDDO2D_NONE) || (write->answer != REDDO2D_READ))
    {
        return;
    }
    unsigned int most = 0u;
    for (unsigned int at = 0u; at < skeleton->count.animations; at += 1u)
    {
        most = (skeleton->animations[at].keys > most) ? skeleton->animations[at].keys : most;
    }
    // each key comes from a line of a text whose bytes an unsigned int holds, and thus the bytes of the cell fit a size
    SpineSorted *const sorted = (SpineSorted *)g_platform_guard->temporary_buf_alloc(
        ((embed_word)most * EMBED_SIZEOF(SpineSorted)) + 8u, owner);
    spine_write_refused(write, sorted == EMBED_NULL, REDDO2D_NO_CELL);
    if (sorted == EMBED_NULL)
    {
        return;
    }
    spine_write_opened(write, write->rules->records[record].at, '{');
    for (unsigned int at = 0u; (write->answer == REDDO2D_READ) && (at < skeleton->count.animations); at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        for (unsigned int place = 0u; place < animation->keys; place += 1u)
        {
            const Reddo2dKey *const key = &skeleton->keys[animation->first_key + place];
            sorted[place] = (SpineSorted){.group = spine_group(skeleton, key), .place = place, .key = key};
        }
        spine_write_refused(write,
                            statement_sorted(sorted, animation->keys, EMBED_SIZEOF(SpineSorted), spine_sorted_order,
                                             owner) == REDDO2D_NONE,
                            REDDO2D_NO_CELL);
        spine_write_opened(write, animation->name, '{');
        for (unsigned int first = 0u; (write->answer == REDDO2D_READ) && (first < animation->keys);)
        {
            const unsigned int group = sorted[first].group;
            unsigned int count = 1u;
            while (((first + count) < animation->keys) && (sorted[first + count].group == group))
            {
                count += 1u;
            }
            spine_group_put(write, group, (SpineRun){&sorted[first], count});
            first += count;
        }
        spine_write_closed(write, '}');
    }
    spine_write_closed(write, '}');
    g_platform_guard->buf_release(sorted, owner);
}
