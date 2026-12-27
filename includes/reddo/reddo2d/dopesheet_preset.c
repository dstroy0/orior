// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_preset.c: the preset buttons of the Graph, as Spine gives them, on the keys of a take of the Dopesheet.
// The two handles of a key lie in two curves. The handle out of the key is in its own curve, cx1 and cy1. The handle
// into the key is in the curve of the key before it, cx2 and cy2. Thus a preset finds the key before each selected key
// in its timeline. One sort of the keys by timeline and time gives it.
//
// An automatic key takes the slope of the values of the keys before and after it. Each handle goes along that slope.
// A key at an end of its timeline takes the slope to its one neighbor. The write places the handles of each automatic
// key against the times of the write (dopesheet_write.c)
#include "dopesheet_internal.h"

// A key of a take in the order of its timeline: the group of its timeline, its time, and its place in the keys
typedef struct
{
    unsigned int group;
    unsigned int at;
    double time;
} DopesheetNeighbor;

// the order of two keys of a take: by the group of their timeline, then by time, then by place
static int dopesheet_neighbor_order(const void *left, const void *right)
{
    const DopesheetNeighbor *const one = (const DopesheetNeighbor *)left;
    const DopesheetNeighbor *const other = (const DopesheetNeighbor *)right;
    const int groups = (one->group < other->group) ? -1 : ((one->group > other->group) ? 1 : 0);
    const int times = (one->time < other->time) ? -1 : ((one->time > other->time) ? 1 : 0);
    const int places = (one->at < other->at) ? -1 : ((one->at > other->at) ? 1 : 0);
    return (groups != 0) ? groups : ((times != 0) ? times : places);
}

// Automatic and Separate set a state, and move no handle
static void dopesheet_preset_still(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous, unsigned int curve)
{
    (void)entry;
    (void)previous;
    (void)curve;
}

// Flat sets the handle out of the key and the handle into the key level with the key
static void dopesheet_preset_flat(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous, unsigned int curve)
{
    entry->handles[curve][1] = 0.0f;
    if (previous != EMBED_NULL)
    {
        previous->handles[curve][3] = 0.0f;
    }
}

// Bounce points the handle out of the key at the next key, and the handle into the key at the key before it
static void dopesheet_preset_bounce(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous, unsigned int curve)
{
    entry->handles[curve][1] = entry->handles[curve][0] * entry->rise[curve];
    if (previous != EMBED_NULL)
    {
        previous->handles[curve][3] = (previous->handles[curve][2] - 1.0f) * previous->rise[curve];
    }
}

// Ease out sets the handle out of the key level with the key
static void dopesheet_preset_ease_out(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous, unsigned int curve)
{
    (void)previous;
    entry->handles[curve][1] = 0.0f;
}

// Ease in sets the handle into the next key level with that key
static void dopesheet_preset_ease_in(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous, unsigned int curve)
{
    (void)previous;
    entry->handles[curve][3] = 0.0f;
}

// the moves of the handles of each preset, in the order of their codes
static void (*const s_presets[REDDO2D_DOPESHEET_PRESETS])(Reddo2dDopesheetEntry *entry, Reddo2dDopesheetEntry *previous,
                                                          unsigned int curve) = {
    dopesheet_preset_still,  dopesheet_preset_still,    dopesheet_preset_flat,
    dopesheet_preset_bounce, dopesheet_preset_ease_out, dopesheet_preset_ease_in};

int reddo2d_dopesheet_shaped(const Reddo2dDopesheetCfg *args)
{
    if (args->preset >= REDDO2D_DOPESHEET_PRESETS)
    {
        return 0;
    }
    if (args->entries_count == 0u)
    {
        return 1;
    }
    DopesheetNeighbor *const neighbors = (DopesheetNeighbor *)g_platform_guard->temporary_buf_alloc(
        (unsigned long long)args->entries_count * EMBED_SIZEOF(DopesheetNeighbor), args->owner);
    if (neighbors == EMBED_NULL)
    {
        return 0;
    }
    // each state stays 1 while each selected key with a curve has it
    unsigned int automatic = 1u;
    unsigned int separate = 1u;
    for (unsigned int at = 0u; at < args->entries_count; at += 1u)
    {
        const Reddo2dDopesheetEntry *const entry = &args->entries[at];
        const unsigned int shaped = (entry->selected != 0u) && (entry->curves != 0u);
        automatic &= (shaped == 0u) || (entry->automatic != 0u);
        separate &= (shaped == 0u) || (entry->separate != 0u);
        neighbors[at] = (DopesheetNeighbor){entry->group, at, entry->time};
    }
    const unsigned int sorted = statement_sorted(neighbors, args->entries_count, EMBED_SIZEOF(DopesheetNeighbor),
                                                 dopesheet_neighbor_order, args->owner);
    for (unsigned int at = 0u; (sorted != REDDO2D_NONE) && (at < args->entries_count); at += 1u)
    {
        Reddo2dDopesheetEntry *const entry = &args->entries[neighbors[at].at];
        if ((entry->selected == 0u) || (entry->curves == 0u))
        {
            continue;
        }
        const int follows = (at > 0u) && (neighbors[at - 1u].group == neighbors[at].group);
        Reddo2dDopesheetEntry *const before = follows ? &args->entries[neighbors[at - 1u].at] : EMBED_NULL;
        // the handle into the key lies in the curve before it, where that curve is a bezier
        Reddo2dDopesheetEntry *const previous =
            ((before != EMBED_NULL) && dopesheet_curve_bezier(before)) ? before : EMBED_NULL;
        dopesheet_curve_made(entry);
        if (previous != EMBED_NULL)
        {
            dopesheet_curve_made(previous);
        }
        for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
        {
            s_presets[args->preset](entry, previous, curve);
        }
        // Automatic and Separate turn their state on, or off where each selected key has it. Bounce separates, and
        // each preset but Separate ends Automatic
        entry->automatic = (args->preset == REDDO2D_DOPESHEET_AUTOMATIC)  ? (automatic ^ 1u)
                           : (args->preset == REDDO2D_DOPESHEET_SEPARATE) ? entry->automatic
                                                                          : 0u;
        entry->separate = (args->preset == REDDO2D_DOPESHEET_SEPARATE) ? (separate ^ 1u)
                          : (args->preset == REDDO2D_DOPESHEET_BOUNCE) ? 1u
                                                                       : entry->separate;
    }
    g_platform_guard->buf_release(neighbors, args->owner);
    return sorted != REDDO2D_NONE;
}

void dopesheet_automatic_placed(Reddo2dDopesheetEntry *entry, double time, Reddo2dDopesheetEntry *previous,
                                double previous_time, const Reddo2dDopesheetEntry *next, double next_time)
{
    // a deform steps from 0 to 1, and its values give no slope
    if (entry->timeline == REDDO2D_TIMELINE_DEFORM)
    {
        return;
    }
    const double span = (next != EMBED_NULL) ? (next_time - time) : entry->span;
    const double before = (previous != EMBED_NULL) ? (time - previous_time) : 0.0;
    const double reach = ((next != EMBED_NULL) ? span : 0.0) + before;
    const int out = dopesheet_curve_bezier(entry);
    Reddo2dDopesheetEntry *const into =
        ((previous != EMBED_NULL) && dopesheet_curve_bezier(previous)) ? previous : EMBED_NULL;
    if (out)
    {
        dopesheet_curve_made(entry);
    }
    if (into != EMBED_NULL)
    {
        dopesheet_curve_made(into);
    }
    for (unsigned int curve = 0u; curve < entry->curves; curve += 1u)
    {
        const double value = (double)entry->values[curve];
        const double last = (previous != EMBED_NULL) ? (double)previous->values[curve] : value;
        const double following = (next != EMBED_NULL) ? (double)next->values[curve] : value;
        const double slope = (reach > 0.0) ? ((following - last) / reach) : 0.0;
        // an offset of a value lies far inside the range of a float
        entry->handles[curve][1] =
            out ? (float)(slope * (double)entry->handles[curve][0] * span) : entry->handles[curve][1];
        if (into != EMBED_NULL)
        {
            into->handles[curve][3] = (float)(-slope * (1.0 - (double)into->handles[curve][2]) * before);
        }
    }
}
