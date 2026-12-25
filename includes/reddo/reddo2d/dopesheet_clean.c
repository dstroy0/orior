// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_clean.c: Clean Up of Spine, which deletes each key that changes no pose of its animation.
//
// The pose has its setup value before the first key of a timeline, and the value of the last key after it. Thus a key
// goes where the pose has its value before it, and its curve holds that value up to the next key. The key before it
// must then hold the value up to the next key too. One walk of a timeline finds its keys, each against the last key
// that stays.
//
// The first key of a timeline stays where the animation has `layered`, as it then lies over other animations. It also
// stays where another timeline of the animation moves the same value. The keys of the draw order go by time, all the
// keys of one time together. An event, a sequence and a reset of physics have no value that lasts, and they stay.
//
// The animation keeps its time. Where each of its last keys goes, one of them stays
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "draw_order.h"
#include "memoria_operor/memoria_operor.h"

// The values of a pose that each timeline moves, a bit for each. Two timelines with one bit in common can hide each
// other. A timeline with no bit is the only one of its value
#define CLEAN_X 1u
#define CLEAN_Y 2u
#define CLEAN_SCALE_X 4u
#define CLEAN_SCALE_Y 8u
#define CLEAN_SHEAR_X 16u
#define CLEAN_SHEAR_Y 32u
#define CLEAN_LIGHT 1u
#define CLEAN_ALPHA 2u
#define CLEAN_DARK 4u
static const unsigned char s_clean_values[REDDO2D_TIMELINE_DRAWORDER] = {0u,
                                                                         CLEAN_X | CLEAN_Y,
                                                                         CLEAN_X,
                                                                         CLEAN_Y,
                                                                         CLEAN_SCALE_X | CLEAN_SCALE_Y,
                                                                         CLEAN_SCALE_X,
                                                                         CLEAN_SCALE_Y,
                                                                         CLEAN_SHEAR_X | CLEAN_SHEAR_Y,
                                                                         CLEAN_SHEAR_X,
                                                                         CLEAN_SHEAR_Y,
                                                                         0u,
                                                                         0u,
                                                                         CLEAN_LIGHT | CLEAN_ALPHA,
                                                                         CLEAN_LIGHT,
                                                                         CLEAN_ALPHA,
                                                                         CLEAN_LIGHT | CLEAN_ALPHA | CLEAN_DARK,
                                                                         CLEAN_LIGHT | CLEAN_DARK};

// the targets of the timelines that can share a value: the bones, and then the slots
#define CLEAN_TARGETS (REDDO2D_BONES + REDDO2D_SLOTS)

// The Clean Up of one animation: the skeleton, the animation and its keys. Then come 1 for each key that goes, and the
// values of each target that more than one timeline moves
typedef struct
{
    const Reddo2dSkeleton *skeleton;
    const Reddo2dAnimation *animation;
    const Reddo2dKey *keys;
    unsigned char *gone;
    unsigned char shared[CLEAN_TARGETS];
} CleanWalk;

// the values that the timeline of `key` moves, and the place of the target of `key` among the targets
static unsigned int clean_values(const Reddo2dKey *key)
{
    return (key->timeline < REDDO2D_TIMELINE_DRAWORDER) ? s_clean_values[key->timeline] : 0u;
}

static unsigned int clean_target(const Reddo2dKey *key)
{
    // a place in a table of the skeleton is inside the bound of its table
    const unsigned int slots = (REDDO2D_SKELETON_KIND(key->target) == REDDO2D_SKELETON_SLOT) ? REDDO2D_BONES : 0u;
    return (slots + REDDO2D_SKELETON_INDEX(key->target)) % CLEAN_TARGETS;
}

// the values that two timelines of one target move, for each target of the walk
static void clean_shared_found(CleanWalk *walk)
{
    unsigned char once[CLEAN_TARGETS] = {0u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = walk->shared, .val = 0, .bytes = sizeof(walk->shared));
    for (unsigned int at = 0u; at < walk->animation->keys; at += 1u)
    {
        const Reddo2dKey *const key = &walk->keys[at];
        if ((at != 0u) && dopesheet_same_timeline(&walk->keys[at - 1u], key))
        {
            continue;
        }
        const unsigned int target = clean_target(key);
        const unsigned int values = clean_values(key);
        // the values are 6 bits, and they fit an unsigned char
        walk->shared[target] = (unsigned char)(walk->shared[target] | (once[target] & values));
        once[target] = (unsigned char)(once[target] | values);
    }
}

// The number at the place `place` of the offsets of the deform key `key`, 0 outside of them and for no key
static float clean_offset(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, unsigned int place)
{
    if (key == NULL)
    {
        return 0.0f;
    }
    // the read holds each of the three as a whole number inside its table
    const unsigned int first = (unsigned int)key->value[REDDO2D_DEFORM_OFFSET];
    const unsigned int count = (unsigned int)key->value[REDDO2D_DEFORM_COUNT];
    const unsigned int numbers = (unsigned int)key->value[REDDO2D_DEFORM_FIRST];
    const int inside = (place >= first) && ((place - first) < count);
    return inside ? skeleton->numbers[numbers + (place - first)] : 0.0f;
}

// 1 where the deform keys `one` and `other` move each vertex to the same place. A key of NULL moves none
static int clean_deforms_same(const Reddo2dSkeleton *skeleton, const Reddo2dKey *one, const Reddo2dKey *other)
{
    const Reddo2dKey *const pair[2] = {one, other};
    int same = 1;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        // each place of one key against the other key, and then the places of the other key
        const unsigned int first = (pair[side] != NULL) ? (unsigned int)pair[side]->value[REDDO2D_DEFORM_OFFSET] : 0u;
        const unsigned int count = (pair[side] != NULL) ? (unsigned int)pair[side]->value[REDDO2D_DEFORM_COUNT] : 0u;
        for (unsigned int at = 0u; same && (at < count); at += 1u)
        {
            same = clean_offset(skeleton, one, first + at) == clean_offset(skeleton, other, first + at);
        }
    }
    return same;
}

// 1 where two keys of one timeline have the same value
static int clean_same(const Reddo2dSkeleton *skeleton, const Reddo2dKey *one, const Reddo2dKey *other)
{
    if (one->timeline == REDDO2D_TIMELINE_ATTACHMENT)
    {
        return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one->name, .other = other->name,
                          .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
    }
    if (one->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        return clean_deforms_same(skeleton, one, other);
    }
    int same = 1;
    for (unsigned int value = 0u; value < REDDO2D_KEY_VALUES; value += 1u)
    {
        same = same && (one->value[value] == other->value[value]);
    }
    return same;
}

// 1 where `key` has the value of the setup pose
static int clean_rested(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    const unsigned int index = REDDO2D_SKELETON_INDEX(key->target);
    if (key->timeline == REDDO2D_TIMELINE_ATTACHMENT)
    {
        return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = key->name, .other = skeleton->slots[index].attachment,
                          .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
    }
    if (key->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        return clean_deforms_same(skeleton, key, NULL);
    }
    if (key->timeline == REDDO2D_TIMELINE_INHERIT)
    {
        return key->value[0] == skeleton->bones[index].value[REDDO2D_BONE_INHERIT];
    }
    float values[REDDO2D_CURVES];
    float setup[REDDO2D_CURVES];
    const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                           .key_read = key, .values_out = values);
    EMBED_CALL(reddo2d_skeleton.rested, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = key,
               .values_out = setup, .setup = 1);
    int same = curves != 0u;
    for (unsigned int curve = 0u; curve < curves; curve += 1u)
    {
        same = same && (values[curve] == setup[curve]);
    }
    // a key with a dark color gives one to a `slot` that has none
    const int dark = (key->timeline == REDDO2D_TIMELINE_RGBA2) || (key->timeline == REDDO2D_TIMELINE_RGB2);
    same = same && (!dark || ((skeleton->slots[index].given & (1u << REDDO2D_SLOT_DARK)) != 0u));
    // the bend, the compress and the stretch of an ik have no curve
    const int bends =
        (key->timeline == REDDO2D_TIMELINE_MIX) && (skeleton->constraints[index].kind == REDDO2D_CONSTRAINT_IK);
    for (unsigned int value = curves; bends && (value < 5u); value += 1u)
    {
        same = same && (key->value[value] == skeleton->constraints[index].value[REDDO2D_IK_MIX + value]);
    }
    return same;
}

// the curve of the key `key`: that of its own, or else that of its `time`
static unsigned int clean_curve(const Reddo2dKey *key)
{
    const int steps = (key->timeline == REDDO2D_TIMELINE_ATTACHMENT) || (key->timeline == REDDO2D_TIMELINE_INHERIT);
    const unsigned int curve = (key->owned != 0u) ? key->own : key->curve;
    return steps ? REDDO2D_CURVE_STEPPED : curve;
}

// 1 where the pose keeps the value of `key` up to `next`, the next key of the timeline, or NULL where none is
static int clean_holds(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, const Reddo2dKey *next)
{
    const unsigned int curve = clean_curve(key);
    if ((next == NULL) || (curve == REDDO2D_CURVE_STEPPED))
    {
        return 1;
    }
    if (!clean_same(skeleton, key, next))
    {
        return 0;
    }
    if ((key->owned == 0u) || (curve != REDDO2D_CURVE_BEZIER) || (key->timeline == REDDO2D_TIMELINE_DEFORM))
    {
        return 1;
    }
    // the handles of a bezier can bend the value away and back between two keys of one value
    float values[REDDO2D_CURVES];
    const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton,
                                           .key_read = key, .values_out = values);
    int level = 1;
    for (unsigned int at = 0u; at < curves; at += 1u)
    {
        level = level && (key->handles[at][1] == values[at]) && (key->handles[at][3] == values[at]);
    }
    return level;
}

// The keys of the timeline from `first` up to `end` that change no pose, each with 1 into the walk
static void clean_timeline(CleanWalk *walk, unsigned int first, unsigned int end)
{
    const Reddo2dSkeleton *const skeleton = walk->skeleton;
    const Reddo2dKey *kept = NULL;
    const int shared = (walk->shared[clean_target(&walk->keys[first])] & clean_values(&walk->keys[first])) != 0u;
    const int begins = !shared && (walk->animation->layered == 0u);
    for (unsigned int at = first; at < end; at += 1u)
    {
        const Reddo2dKey *const key = &walk->keys[at];
        const Reddo2dKey *const next = ((at + 1u) < end) ? &walk->keys[at + 1u] : NULL;
        // The handles of an automatic key follow the keys on each side of it. Thus its neighbors stay
        const int automatic =
            ((kept != NULL) && (kept->automatic != 0u)) || ((next != NULL) && (next->automatic != 0u));
        int gone = !automatic && clean_holds(skeleton, key, next);
        if (kept == NULL)
        {
            gone = gone && begins && clean_rested(skeleton, key);
        }
        else
        {
            gone = gone && clean_same(skeleton, kept, key) && clean_holds(skeleton, kept, key) &&
                   ((next == NULL) || clean_holds(skeleton, kept, next));
        }
        walk->gone[at] = gone ? 1u : 0u;
        kept = gone ? kept : key;
    }
}

// The keys of the draw order from `first` up to `end`, which go by time. The keys of one time go where they give the
// order of the last keys that stay, or that of the setup pose
static void clean_orders(CleanWalk *walk, unsigned int first, unsigned int end)
{
    const unsigned int slots = walk->skeleton->count.slots;
    unsigned int kept[REDDO2D_SLOTS];
    for (unsigned int slot = 0u; slot < slots; slot += 1u)
    {
        kept[slot] = slot;
    }
    int begins = walk->animation->layered == 0u;
    unsigned int at = first;
    while (at < end)
    {
        long long places[REDDO2D_SLOTS];
        unsigned int order[REDDO2D_SLOTS];
        for (unsigned int slot = 0u; slot < slots; slot += 1u)
        {
            places[slot] = DRAW_ORDER_UNMOVED;
        }
        unsigned int last = at;
        while ((last < end) && (walk->keys[last].time == walk->keys[at].time))
        {
            const unsigned int slot = REDDO2D_SKELETON_INDEX(walk->keys[last].target);
            // a place in the draw order is a whole number far inside 32 bits
            places[slot] = (long long)slot + (long long)walk->keys[last].value[0];
            last += 1u;
        }
        draw_order_made(places, slots, order);
        const size_t bytes = (size_t)slots * sizeof(unsigned int);
        const int gone =
            begins && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = order, .other = kept, .bytes = bytes) == 0);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk->gone[at], .val = gone ? 1u : 0u, .bytes = last - at);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = order, .bytes = bytes);
        // a first order stays where the animation has `layered`, and the next ones go against it
        begins = 1;
        at = last;
    }
}

// A key of the last time of the animation kept, where each of them goes. The draw order keeps all of its keys of that
// time, and it takes the place only where no other key has that time
static void clean_time_kept(CleanWalk *walk)
{
    const double last = walk->animation->duration;
    unsigned int other = REDDO2D_NONE;
    int stays = 0;
    for (unsigned int at = 0u; at < walk->animation->keys; at += 1u)
    {
        const int ends = walk->keys[at].time == last;
        stays = stays || (ends && (walk->gone[at] == 0u));
        other = (ends && (walk->keys[at].timeline != REDDO2D_TIMELINE_DRAWORDER)) ? at : other;
    }
    if (stays)
    {
        return;
    }
    if (other != REDDO2D_NONE)
    {
        walk->gone[other] = 0u;
        return;
    }
    for (unsigned int at = 0u; at < walk->animation->keys; at += 1u)
    {
        walk->gone[at] = (walk->keys[at].time == last) ? 0u : walk->gone[at];
    }
}

// Each key of the animation of the walk that changes no pose found, and the count of them given back
static unsigned int clean_found(CleanWalk *walk)
{
    const unsigned int keys = walk->animation->keys;
    clean_shared_found(walk);
    unsigned int at = 0u;
    while (at < keys)
    {
        const unsigned int line = walk->keys[at].timeline;
        const int ordered = line == REDDO2D_TIMELINE_DRAWORDER;
        unsigned int end = at + 1u;
        while ((end < keys) && (ordered ? (walk->keys[end].timeline == line)
                                        : dopesheet_same_timeline(&walk->keys[at], &walk->keys[end])))
        {
            end += 1u;
        }
        const int lasts =
            (line != REDDO2D_TIMELINE_EVENT) && (line != REDDO2D_TIMELINE_SEQUENCE) && (line != REDDO2D_TIMELINE_RESET);
        if (ordered)
        {
            clean_orders(walk, at, end);
        }
        else if (lasts)
        {
            clean_timeline(walk, at, end);
        }
        at = end;
    }
    clean_time_kept(walk);
    unsigned int gone = 0u;
    for (unsigned int key = 0u; key < keys; key += 1u)
    {
        gone += walk->gone[key];
    }
    return gone;
}

// a key that goes, by the line of its statement
static int clean_line_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// The entries of a take that stand at the `count` lines at `lines` selected. Both go by line
static void clean_entries_picked(Reddo2dDopesheetEntry *entries, unsigned int taken, const unsigned int *lines,
                                 unsigned int count)
{
    unsigned int line = 0u;
    for (unsigned int at = 0u; at < taken; at += 1u)
    {
        while ((line < count) && (lines[line] < entries[at].statement))
        {
            line += 1u;
        }
        entries[at].selected = ((line < count) && (lines[line] == entries[at].statement)) ? 1u : 0u;
    }
}

// The body of the animation `animation` onto `out` with no key of the walk that goes. The text before it goes first,
// from the byte `put`. The byte after the body goes into `put`. 1, or 0 where a cell or `out` has no room
static int clean_body_put(const Reddo2dDopesheetCfg *args, CleanWalk *walk, unsigned int animation, unsigned int gone,
                          unsigned int *put)
{
    const unsigned int keys = walk->animation->keys;
    unsigned int *const lines = (unsigned int *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)gone * sizeof(unsigned int), args->owner);
    Reddo2dDopesheetEntry *const entries =
        (lines != NULL) ? (Reddo2dDopesheetEntry *)g_platform_guard->temporary_buf_alloc(
                              (unsigned long long)keys * sizeof(Reddo2dDopesheetEntry), args->owner)
                        : NULL;
    int written = 0;
    if (entries != NULL)
    {
        unsigned int count = 0u;
        for (unsigned int key = 0u; key < keys; key += 1u)
        {
            if (walk->gone[key] != 0u)
            {
                lines[count] = walk->keys[key].line;
                count += 1u;
            }
        }
        Reddo2dDopesheetBody body;
        unsigned int taken = 0u;
        Reddo2dDopesheetCfg read = *args;
        read.animation = animation;
        read.body_out = &body;
        read.entries_out = entries;
        read.entries_room = keys;
        read.entries_count_out = &taken;
        const int whole =
            (statement_sorted(lines, gone, sizeof(unsigned int), clean_line_order, args->owner) != REDDO2D_NONE) &&
            (reddo2d_dopesheet_taken(&read) == REDDO2D_READ);
        if (whole)
        {
            const int first = *put == REDDO2D_NONE;
            args->places_out[0] = first ? body.line : args->places_out[0];
            args->places_out[1] = walk->animation->end_line;
            (void)mmgr_line_put_n(args->out, args->text + (first ? body.from : *put), first ? 0u : (body.from - *put));
            clean_entries_picked(entries, taken, lines, gone);
            unsigned int line_count = 0u;
            Reddo2dDopesheetCfg write = {.text = args->text + body.from,
                                         .body = &body,
                                         .entries = entries,
                                         .entries_count = taken,
                                         .write = REDDO2D_DOPESHEET_DELETED,
                                         .out = args->out,
                                         .lines_out = &line_count,
                                         .owner = args->owner};
            written = reddo2d_dopesheet_written(&write);
            *put = body.from + body.bytes;
        }
        g_platform_guard->buf_release(entries, args->owner);
    }
    if (lines != NULL)
    {
        g_platform_guard->buf_release(lines, args->owner);
    }
    return written;
}

int reddo2d_dopesheet_joined(const Reddo2dDopesheetCfg *args)
{
    const unsigned int curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg,
                                           .skeleton_read = args->skeleton_read, .key_read = args->from_read);
    return (curves != 0u) && !clean_same(args->skeleton_read, args->from_read, args->to_read);
}

int reddo2d_dopesheet_cleaned(const Reddo2dDopesheetCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int put = REDDO2D_NONE;
    int whole = 1;
    *args->gone_out = 0u;
    args->places_out[0] = 0u;
    args->places_out[1] = 0u;
    // the animations of the table go in the order of the text
    for (unsigned int at = 0u; whole && (at < skeleton->count.animations); at += 1u)
    {
        const Reddo2dAnimation *const animation = &skeleton->animations[at];
        const int picked = ((args->animations_read[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL;
        if (!picked || (animation->keys == 0u))
        {
            continue;
        }
        CleanWalk walk = {.skeleton = skeleton,
                          .animation = animation,
                          .keys = &skeleton->keys[animation->first_key],
                          .gone = (unsigned char *)g_platform_guard->temporary_buf_alloc(animation->keys, args->owner)};
        if (walk.gone == NULL)
        {
            return 0;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = walk.gone, .val = 0, .bytes = animation->keys);
        const unsigned int gone = clean_found(&walk);
        whole = (gone == 0u) || clean_body_put(args, &walk, at, gone, &put);
        *args->gone_out += gone;
        g_platform_guard->buf_release(walk.gone, args->owner);
    }
    return whole && (mmgr_line_ok(args->out) != EMBED_FALSE);
}
