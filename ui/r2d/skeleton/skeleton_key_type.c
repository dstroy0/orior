// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_key_type.c: the type of a key, which gives the key its color in the Dopesheet and the Graph
#include "skeleton_key_type.h"

#include "../../../includes/platform/platform_pool.h"
#include "skeleton_sorted.h"

// the type of each timeline. A mix key has that of its constraint
static const unsigned int s_types[] = {
    [REDDO2D_TIMELINE_ROTATE] = R2D_SKELETON_KEY_ROTATE,
    [REDDO2D_TIMELINE_TRANSLATE] = R2D_SKELETON_KEY_TRANSLATE,
    [REDDO2D_TIMELINE_TRANSLATE_X] = R2D_SKELETON_KEY_TRANSLATE,
    [REDDO2D_TIMELINE_TRANSLATE_Y] = R2D_SKELETON_KEY_TRANSLATE,
    [REDDO2D_TIMELINE_SCALE] = R2D_SKELETON_KEY_SCALE,
    [REDDO2D_TIMELINE_SCALE_X] = R2D_SKELETON_KEY_SCALE,
    [REDDO2D_TIMELINE_SCALE_Y] = R2D_SKELETON_KEY_SCALE,
    [REDDO2D_TIMELINE_SHEAR] = R2D_SKELETON_KEY_SHEAR,
    [REDDO2D_TIMELINE_SHEAR_X] = R2D_SKELETON_KEY_SHEAR,
    [REDDO2D_TIMELINE_SHEAR_Y] = R2D_SKELETON_KEY_SHEAR,
    [REDDO2D_TIMELINE_INHERIT] = R2D_SKELETON_KEY_INHERIT,
    [REDDO2D_TIMELINE_ATTACHMENT] = R2D_SKELETON_KEY_ATTACH,
    [REDDO2D_TIMELINE_RGBA] = R2D_SKELETON_KEY_RGBA,
    [REDDO2D_TIMELINE_RGB] = R2D_SKELETON_KEY_RGB,
    [REDDO2D_TIMELINE_ALPHA] = R2D_SKELETON_KEY_ALPHA,
    [REDDO2D_TIMELINE_RGBA2] = R2D_SKELETON_KEY_RGBA,
    [REDDO2D_TIMELINE_RGB2] = R2D_SKELETON_KEY_RGB,
    [REDDO2D_TIMELINE_DRAWORDER] = R2D_SKELETON_KEY_DRAWORDER,
    [REDDO2D_TIMELINE_MIX] = R2D_SKELETON_KEY_MIXED,
    [REDDO2D_TIMELINE_POSITION] = R2D_SKELETON_KEY_PATH,
    [REDDO2D_TIMELINE_SPACING] = R2D_SKELETON_KEY_PATH,
    [REDDO2D_TIMELINE_INERTIA] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_STRENGTH] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_DAMPING] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_MASS] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_WIND] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_GRAVITY] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_RESET] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_TIMELINE_TIME] = R2D_SKELETON_KEY_SLIDER,
    [REDDO2D_TIMELINE_DEFORM] = R2D_SKELETON_KEY_DEFORM,
    [REDDO2D_TIMELINE_SEQUENCE] = R2D_SKELETON_KEY_SEQUENCE,
    [REDDO2D_TIMELINE_EVENT] = R2D_SKELETON_KEY_EVENT,
    [REDDO2D_TIMELINE_FOLDER] = R2D_SKELETON_KEY_DRAWORDER,
};
#define KEY_TYPE_TIMELINES (EMBED_SIZEOF(s_types) / EMBED_SIZEOF(s_types[0]))
_Static_assert(KEY_TYPE_TIMELINES == REDDO2D_TIMELINES,
               "skeleton_key_type.c: each timeline of the skeleton has a type");

// the type of the mix key of a constraint of each kind
static const unsigned int s_mixes[] = {
    [REDDO2D_CONSTRAINT_IK] = R2D_SKELETON_KEY_IK,         [REDDO2D_CONSTRAINT_TRANSFORM] = R2D_SKELETON_KEY_TRANSFORM,
    [REDDO2D_CONSTRAINT_PATH] = R2D_SKELETON_KEY_PATH,     [REDDO2D_CONSTRAINT_PHYSICS] = R2D_SKELETON_KEY_PHYSICS,
    [REDDO2D_CONSTRAINT_SLIDER] = R2D_SKELETON_KEY_SLIDER,
};
#define KEY_TYPE_CONSTRAINTS (EMBED_SIZEOF(s_mixes) / EMBED_SIZEOF(s_mixes[0]))

// The place of a key in the order of the rows, in one number. The row is in the high 10 bits, and the frames in parts
// are in the next 32. The place in the table of keys is in the low 22
#define KEY_PLACE_BITS 22u
#define KEY_ROW_BITS 54u
#define KEY_PLACE(row_, parts_, at_)                                                                                   \
    (((unsigned long long)(row_) << KEY_ROW_BITS) | ((unsigned long long)(parts_) << KEY_PLACE_BITS) |                 \
     (unsigned long long)(at_))
#define KEY_ROWS (1u << 10u)
#define KEY_KEYS (1u << KEY_PLACE_BITS)

unsigned int r2d_skeleton_key_type_of(const R2dSkeletonKeyTypeCfg *args)
{
    if (args->timeline >= KEY_TYPE_TIMELINES)
    {
        return R2D_SKELETON_KEY_MIXED;
    }
    const unsigned int index = REDDO2D_SKELETON_INDEX(args->target);
    if (REDDO2D_SKELETON_KIND(args->target) == REDDO2D_SKELETON_EVERY)
    {
        return R2D_SKELETON_KEY_PHYSICS;
    }
    if ((args->timeline == REDDO2D_TIMELINE_MIX) &&
        (REDDO2D_SKELETON_KIND(args->target) == REDDO2D_SKELETON_CONSTRAINT) &&
        (index < args->skeleton_read->count.constraints))
    {
        const unsigned int kind = args->skeleton_read->constraints[index].kind;
        return (kind < KEY_TYPE_CONSTRAINTS) ? s_mixes[kind] : R2D_SKELETON_KEY_MIXED;
    }
    return s_types[args->timeline];
}

unsigned int r2d_skeleton_key_type_row(const R2dSkeletonKeyTypeCfg *args)
{
    if (args->kind == REDDO2D_DOPESHEET_TIMELINE)
    {
        return r2d_skeleton_key_type_of(args);
    }
    const unsigned int kind = REDDO2D_SKELETON_KIND(args->target);
    if (kind == REDDO2D_SKELETON_EVERY)
    {
        return R2D_SKELETON_KEY_PHYSICS;
    }
    if ((args->kind == REDDO2D_DOPESHEET_OVERVIEW) || (kind < REDDO2D_SKELETON_EVENT))
    {
        return R2D_SKELETON_KEY_MIXED;
    }
    // the record of the draw order has no kind of the table of names
    return (kind == REDDO2D_SKELETON_EVENT) ? R2D_SKELETON_KEY_EVENT : R2D_SKELETON_KEY_DRAWORDER;
}

void r2d_skeleton_key_type_mixed(const R2dSkeletonKeyTypeCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int row = 0u; row < args->rows; row += 1u)
    {
        count += (args->rows_read[row].kind != REDDO2D_DOPESHEET_TIMELINE) ? args->rows_read[row].keys : 0u;
    }
    if ((count < 2u) || (args->rows > KEY_ROWS) || (args->keys > KEY_KEYS))
    {
        return;
    }
    unsigned long long *const places =
        g_platform_guard->temporary_buf_alloc((embed_word)count * EMBED_SIZEOF(unsigned long long), args->owner);
    if (places == EMBED_NULL)
    {
        return;
    }
    unsigned int put = 0u;
    for (unsigned int row = 0u; row < args->rows; row += 1u)
    {
        const R2dSkeletonSheetRow *const held = &args->rows_read[row];
        const unsigned int keys = (held->kind != REDDO2D_DOPESHEET_TIMELINE) ? held->keys : 0u;
        for (unsigned int at = held->first; at < (held->first + keys); at += 1u)
        {
            const R2dSkeletonSheetKey *const key = &args->keys_out[at];
            places[put] = KEY_PLACE(row, (key->frame * REDDO2D_DOPESHEET_PARTS) + key->part, at);
            put += 1u;
        }
    }
    // each place holds the number of its key, and thus no two of them are the same
    const unsigned int sorted = EMBED_CALL(r2d_skeleton_sorted.made, R2dSkeletonSortedCfg, .dst = places, .count = put,
                                           .bytes = EMBED_SIZEOF(unsigned long long),
                                           .order = r2d_skeleton_sorted.name_order, .owner = args->owner);
    unsigned int from = 0u;
    while (from < sorted)
    {
        const unsigned long long place = places[from] >> KEY_PLACE_BITS;
        // the low bits hold the number of the key, which fits an unsigned int
        const unsigned int first = args->keys_out[(unsigned int)(places[from] & (KEY_KEYS - 1u))].type;
        unsigned int to = from;
        int apart = 0;
        while ((to < sorted) && ((places[to] >> KEY_PLACE_BITS) == place))
        {
            // the low bits hold the number of the key, as above
            apart = apart || (args->keys_out[(unsigned int)(places[to] & (KEY_KEYS - 1u))].type != first);
            to += 1u;
        }
        for (unsigned int at = from; apart && (at < to); at += 1u)
        {
            // the low bits hold the number of the key, as above
            args->keys_out[(unsigned int)(places[at] & (KEY_KEYS - 1u))].type = R2D_SKELETON_KEY_MIXED;
        }
        from = to;
    }
    g_platform_guard->buf_release(places, args->owner);
}
