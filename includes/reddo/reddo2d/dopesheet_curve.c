// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_curve.c: the curve of its own of a key across a write of the Dopesheet. The take keeps each handle against
// its key. A cx becomes a part of the step to the next key. A cy becomes an offset from the value at its end of the
// step. The write puts the handles back against the new times and values, as Spine moves the handles with their keys.
// Thus a move, a copy, a delete or a new value keeps the shape of each curve.
//
// A drag of a handle in the Graph gives the key a bezier of its own. Each other curve of the key keeps the shape that
// its time gave it.
//
// A curve button of the Graph gives the key that curve. A bezier, new or again, takes the handles of a line, a third
// and two thirds into the step. A key with no curve of its own takes none for the curve of its time. A key with a curve
// of its own keeps one, as the curve of a key in Spine
#include "cellularum_laboro/cellularum_laboro.h"
#include "dopesheet_internal.h"
#include "statement.h"

// the halves of the search for a time on a curve, which end below the places of a kept time
#define CURVE_HALVES 40u
// the least part of a deform that a step can have as its whole
#define CURVE_LEAST 0.000001

// the words of the curves, in the order of their codes
static const char *const s_curve_words[] = {"linear", "stepped", "bezier"};

void dopesheet_curve_taken(const Reddo2dSkeleton *skeleton, const Reddo2dKey *key, const Reddo2dKey *next,
                           Reddo2dDopesheetEntry *entry)
{
    float ends[REDDO2D_CURVES] = {0.0f};
    entry->timeline = key->timeline;
    entry->owned = key->owned;
    entry->own = key->own;
    entry->automatic = key->automatic;
    entry->separate = key->separate;
    entry->said = ((key->owned | key->automatic | key->separate) != 0u) ? 1u : 0u;
    entry->curves = EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = key,
                               .values_out = entry->values);
    if (next != EMBED_NULL)
    {
        (void)EMBED_CALL(reddo2d_skeleton.curves, Reddo2dSkeletonCfg, .skeleton_read = skeleton, .key_read = next,
                         .values_out = ends, .end = 1);
    }
    // a key with no next key keeps its handles at a step of one second and no rise
    const double span = ((next != EMBED_NULL) && (next->time > key->time)) ? (next->time - key->time) : 1.0;
    entry->span = span;
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const float *const handles = key->handles[curve];
        const float end = (next != EMBED_NULL) ? ends[curve] : entry->values[curve];
        entry->rise[curve] = end - entry->values[curve];
        // a part of a step and an offset of a value lie far inside the range of a float
        entry->handles[curve][0] = (float)(((double)handles[0] - key->time) / span);
        entry->handles[curve][1] = handles[1] - entry->values[curve];
        entry->handles[curve][2] = (float)(((double)handles[2] - key->time) / span);
        entry->handles[curve][3] = handles[3] - end;
    }
}

// the handles of a line, a third and two thirds into the step, from 0 to 1 across the time and the value of the step
static const float s_line[4] = {1.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f, 2.0f / 3.0f};

// The handles of each curve of `entry` against its key, from `shape`, from 0 to 1 across the time and the value of the
// step. The key takes a bezier of its own
static void dopesheet_curve_owned(Reddo2dDopesheetEntry *entry, const float *shape)
{
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const float rise = entry->rise[curve];
        entry->handles[curve][0] = shape[0];
        entry->handles[curve][1] = shape[1] * rise;
        entry->handles[curve][2] = shape[2];
        entry->handles[curve][3] = (shape[3] - 1.0f) * rise;
    }
    entry->owned = 1u;
    entry->own = REDDO2D_CURVE_BEZIER;
}

int dopesheet_curve_bezier(const Reddo2dDopesheetEntry *entry)
{
    return ((entry->owned != 0u) ? entry->own : entry->curve) == REDDO2D_CURVE_BEZIER;
}

void dopesheet_curve_made(Reddo2dDopesheetEntry *entry)
{
    const int own = (entry->owned != 0u) && (entry->own == REDDO2D_CURVE_BEZIER);
    if (!own)
    {
        dopesheet_curve_owned(entry, dopesheet_curve_bezier(entry) ? entry->bezier : s_line);
    }
}

void dopesheet_curve_lined(Reddo2dDopesheetEntry *entry, const Reddo2dDopesheetEntry *next)
{
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        entry->rise[curve] =
            (entry->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0f : (next->values[curve] - entry->values[curve]);
    }
    dopesheet_curve_owned(entry, s_line);
}

// the place at the share `along` from `one` to `other`
static double dopesheet_between(double one, double other, double along)
{
    return one + ((other - one) * along);
}

void dopesheet_curve_split(Reddo2dDopesheetEntry *before, Reddo2dDopesheetEntry *entry, double part)
{
    dopesheet_curve_made(before);
    for (unsigned int curve = 0u; curve < before->curves; curve += 1u)
    {
        // the points of the curve from its first key: the times as parts of the step, and the values as offsets
        float *const held = before->handles[curve];
        const double rise = (double)before->rise[curve];
        const double times[4] = {0.0, (double)held[0], (double)held[2], 1.0};
        const double values[4] = {0.0, (double)held[1], rise + (double)held[3], rise};
        // the time of the curve goes up, and each step halves the range of the place along it
        double low = 0.0;
        double high = 1.0;
        for (unsigned int step = 0u; step < CURVE_HALVES; step += 1u)
        {
            const double middle = (low + high) * 0.5;
            const double back = 1.0 - middle;
            const double time = (3.0 * back * back * middle * times[1]) + (3.0 * back * middle * middle * times[2]) +
                                (middle * middle * middle);
            low = (time < part) ? middle : low;
            high = (time < part) ? high : middle;
        }
        const double along = (low + high) * 0.5;
        // the points between the points of the curve, three times, end at the place of the new key
        const double *const axes[2] = {times, values};
        double one[2];
        double two[2];
        double three[2];
        double four[2];
        double stands[2];
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            const double middle = dopesheet_between(axes[axis][1], axes[axis][2], along);
            one[axis] = dopesheet_between(axes[axis][0], axes[axis][1], along);
            four[axis] = dopesheet_between(axes[axis][2], axes[axis][3], along);
            two[axis] = dopesheet_between(one[axis], middle, along);
            three[axis] = dopesheet_between(middle, four[axis], along);
            stands[axis] = dopesheet_between(two[axis], three[axis], along);
        }
        // the curve of a deform goes from 0 to 1 in each step
        const int deforms = entry->timeline == REDDO2D_TIMELINE_DEFORM;
        const double first = (deforms && (stands[1] > CURVE_LEAST)) ? stands[1] : 1.0;
        const double rest = (deforms && ((1.0 - stands[1]) > CURVE_LEAST)) ? (1.0 - stands[1]) : 1.0;
        // a part of a step and an offset of a value lie far inside the range of a float
        float *const own = entry->handles[curve];
        own[0] = (float)((three[0] - part) / (1.0 - part));
        own[1] = (float)((three[1] - stands[1]) / rest);
        own[2] = (float)((four[0] - part) / (1.0 - part));
        own[3] = (float)((four[1] - rise) / rest);
        held[0] = (float)(one[0] / part);
        held[1] = (float)(one[1] / first);
        held[2] = (float)(two[0] / part);
        held[3] = (float)((two[1] - stands[1]) / first);
        entry->rise[curve] = deforms ? 1.0f : (float)(rise - stands[1]);
        before->rise[curve] = deforms ? 1.0f : (float)stands[1];
    }
    entry->owned = 1u;
    entry->own = REDDO2D_CURVE_BEZIER;
}

int reddo2d_dopesheet_handled(const Reddo2dDopesheetCfg *args)
{
    Reddo2dDopesheetEntry *const entry =
        (args->entry < args->entries_count) ? &args->entries[args->entry] : (Reddo2dDopesheetEntry *)EMBED_NULL;
    if ((entry == EMBED_NULL) || (args->value >= entry->curves) || (args->handle > 1u) ||
        (entry->timeline == REDDO2D_TIMELINE_DEFORM) || !(entry->span > 0.0))
    {
        return 0;
    }
    dopesheet_curve_made(entry);
    // The handle belongs to the key of the entry, or to the next key for the handle into it. A handle that the hand
    // moves ends Automatic on its key
    Reddo2dDopesheetEntry *const partner = args->partner;
    Reddo2dDopesheetEntry *const pivot = (args->handle == 0u) ? entry : partner;
    if (pivot != EMBED_NULL)
    {
        pivot->automatic = 0u;
    }
    // a handle stays inside its step, and a part of a step lies far inside the range of a float
    const double part = (args->seconds - entry->time) / entry->span;
    const float across = (float)((part < 0.0) ? 0.0 : ((part > 1.0) ? 1.0 : part));
    const float value = entry->values[args->value];
    const float end = value + entry->rise[args->value];
    // a number of a curve lies far inside the range of a float
    const float number = (float)args->number;
    float *const handles = entry->handles[args->value];
    const float offset = number - ((args->handle == 0u) ? value : end);
    handles[2u * args->handle] = across;
    handles[(2u * args->handle) + 1u] = offset;
    // A key that is not separate keeps its two handles in one line, and the other handle turns with the slope of this
    // one. The other handle keeps its place in its step. A handle at the time of its key has no slope, and turns none
    const float reach = (args->handle == 0u) ? (across * (float)entry->span) : ((across - 1.0f) * (float)entry->span);
    const int linked = (pivot != EMBED_NULL) && (partner != EMBED_NULL) && (pivot->separate == 0u) && (reach != 0.0f) &&
                       (args->value < partner->curves) && dopesheet_curve_bezier(partner);
    if (!linked)
    {
        return 1;
    }
    dopesheet_curve_made(partner);
    const float slope = offset / reach;
    float *const turned = partner->handles[args->value];
    const float span = (float)partner->span;
    // the handle into the key goes back from it, and the handle out of the next key goes on from it
    turned[1] = (args->handle == 0u) ? turned[1] : (slope * turned[0] * span);
    turned[3] = (args->handle == 0u) ? (slope * (turned[2] - 1.0f) * span) : turned[3];
    if (args->factor > 0.0)
    {
        // the other handle takes the factor of this one round its key, inside its step
        const float factor = (float)args->factor;
        const float out = turned[0] * factor;
        const float in = 1.0f + ((turned[2] - 1.0f) * factor);
        turned[0] = (args->handle == 0u) ? turned[0] : ((out > 1.0f) ? 1.0f : out);
        turned[1] = (args->handle == 0u) ? turned[1] : (turned[1] * factor);
        turned[2] = (args->handle == 0u) ? ((in < 0.0f) ? 0.0f : in) : turned[2];
        turned[3] = (args->handle == 0u) ? (turned[3] * factor) : turned[3];
    }
    return 1;
}

int reddo2d_dopesheet_curved(const Reddo2dDopesheetCfg *args)
{
    Reddo2dDopesheetEntry *const entry =
        (args->entry < args->entries_count) ? &args->entries[args->entry] : (Reddo2dDopesheetEntry *)EMBED_NULL;
    if ((entry == EMBED_NULL) || (entry->curves == 0u) || (args->curve > REDDO2D_CURVE_BEZIER))
    {
        return 0;
    }
    if (args->curve == REDDO2D_CURVE_BEZIER)
    {
        dopesheet_curve_owned(entry, s_line);
        return 1;
    }
    // a key with no curve of its own needs none for the curve of its time
    entry->owned = ((entry->owned != 0u) || (args->curve != entry->curve)) ? 1u : 0u;
    entry->own = args->curve;
    return 1;
}

void dopesheet_curve_numbers(const Reddo2dDopesheetEntry *entry, unsigned int curve, double time,
                             const Reddo2dDopesheetEntry *next, double next_time, double *numbers)
{
    const double span = (next != EMBED_NULL) ? (next_time - time) : entry->span;
    const float *const handles = entry->handles[curve];
    const float value = entry->values[curve];
    // a deform key ends its step at 1, and a key with no next key keeps the rise of its take
    const float end = (next == EMBED_NULL)                           ? (value + entry->rise[curve])
                      : (entry->timeline == REDDO2D_TIMELINE_DEFORM) ? 1.0f
                                                                     : next->values[curve];
    numbers[0] = time + ((double)handles[0] * span);
    numbers[1] = (double)(value + handles[1]);
    numbers[2] = time + ((double)handles[2] * span);
    numbers[3] = (double)(end + handles[3]);
}

void dopesheet_curve_put(VerbaLinea *out, StatementLine statement, const Reddo2dDopesheetEntry *entry, double time,
                         const Reddo2dDopesheetEntry *next, double next_time)
{
    const char *const close =
        EMBED_CALL(cellul.chr_last, CatenaFinitaCfg, .src = statement.text, .cap = statement.length, .byte = ')');
    // the bracket, where found, lies inside the statement
    const unsigned int kept = (close != EMBED_NULL) ? (unsigned int)(close - statement.text) + 1u : statement.length;
    (void)mmgr_line_put_n(out, statement.text, kept);
    const unsigned int own = (entry->own <= REDDO2D_CURVE_BEZIER) ? entry->own : REDDO2D_CURVE_LINEAR;
    if (entry->owned != 0u)
    {
        mmgr_line_put(out, " curve ");
        mmgr_line_put(out, s_curve_words[own]);
    }
    const int bezier = (entry->owned != 0u) && (own == REDDO2D_CURVE_BEZIER);
    for (unsigned int curve = 0u; bezier && (curve < entry->curves); curve += 1u)
    {
        double numbers[4];
        dopesheet_curve_numbers(entry, curve, time, next, next_time, numbers);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_ch(out, ' ');
            dopesheet_number_put(out, numbers[at]);
        }
    }
    if (entry->automatic != 0u)
    {
        mmgr_line_put(out, " automatic");
    }
    if (entry->separate != 0u)
    {
        mmgr_line_put(out, " separate");
    }
    mmgr_line_ch(out, '\n');
}
