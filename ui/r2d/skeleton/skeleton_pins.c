// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_pins.c: the pinned skins of the Skins view
#include "skeleton_pins.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

int r2d_skeleton_pins_dotted(const R2dSkeletonTreeRow *row)
{
    return (row->kind == REDDO2D_TREE_SKIN) &&
           !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = "default", .cap = REDDO2D_CHAIN_BYTES);
}

unsigned int r2d_skeleton_pins_skin(const R2dSkeletonPinsCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    const int named = args->name[0] != '\0';
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; named && (found == REDDO2D_NONE) && (at < skeleton->count.skins); at += 1u)
    {
        found = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[at].name, .other = args->name,
                           .cap = REDDO2D_CHAIN_BYTES)
                    ? at
                    : found;
    }
    const int renamed = named && (found == REDDO2D_NONE) && (args->place < skeleton->count.skins) &&
                        (skeleton->count.skins == args->known);
    found = renamed ? args->place : found;
    EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = args->name,
               .src = (found != REDDO2D_NONE) ? skeleton->skins[found].name : "", .cap = REDDO2D_CHAIN_BYTES);
    return found;
}

int r2d_skeleton_pins_followed(const R2dSkeletonPinsCfg *args)
{
    R2dSkeletonPins *const pins = args->pins;
    int same = 1;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < pins->count; at += 1u)
    {
        const unsigned int place =
            EMBED_CALL(r2d_skeleton_pins_skin, R2dSkeletonPinsCfg, .skeleton_read = args->skeleton_read,
                       .known = args->known, .name = pins->names[at], .place = pins->places[at]);
        same = same && (place == pins->places[at]);
        if ((place != REDDO2D_NONE) && (kept != at))
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pins->names[kept], .src = pins->names[at],
                       .bytes = REDDO2D_CHAIN_BYTES);
        }
        pins->places[kept] = place;
        kept += (place != REDDO2D_NONE) ? 1u : 0u;
    }
    pins->count = kept;
    return same;
}

unsigned int r2d_skeleton_pins_at(const R2dSkeletonPinsCfg *args)
{
    unsigned int at = 0u;
    while ((at < args->pins_read->count) && (args->pins_read->places[at] != args->place))
    {
        at += 1u;
    }
    return at;
}

void r2d_skeleton_pins_moved(const R2dSkeletonPinsCfg *args)
{
    R2dSkeletonPins *const pins = args->pins;
    const unsigned int place = pins->places[args->from];
    char name[REDDO2D_CHAIN_BYTES];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = pins->names[args->from], .bytes = EMBED_SIZEOF(name));
    unsigned int at = args->from;
    while (at != args->to)
    {
        const unsigned int next = (args->to > at) ? (at + 1u) : (at - 1u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pins->names[at], .src = pins->names[next],
                   .bytes = EMBED_SIZEOF(name));
        pins->places[at] = pins->places[next];
        at = next;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pins->names[at], .src = name, .bytes = EMBED_SIZEOF(name));
    pins->places[at] = place;
}

// the pin of the skin `place` with the name `name` put on over the other pins, or taken off
static void pins_one_turned(R2dSkeletonPins *pins, unsigned int place, const char *name)
{
    const unsigned int pin = EMBED_CALL(r2d_skeleton_pins_at, R2dSkeletonPinsCfg, .pins_read = pins, .place = place);
    if (pin < pins->count)
    {
        EMBED_CALL(r2d_skeleton_pins_moved, R2dSkeletonPinsCfg, .pins = pins, .from = pin, .to = pins->count - 1u);
        pins->count -= 1u;
    }
    else if (pins->count < REDDO2D_SKINS)
    {
        pins->places[pin] = place;
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = pins->names[pin], .src = name, .cap = REDDO2D_CHAIN_BYTES);
        pins->count += 1u;
        EMBED_CALL(r2d_skeleton_pins_moved, R2dSkeletonPinsCfg, .pins = pins, .from = pin, .to = 0u);
    }
}

void r2d_skeleton_pins_turned(const R2dSkeletonPinsCfg *args)
{
    const R2dSkeletonTreeRow *const rows = args->rows_read;
    const int folder = rows[args->row].kind == REDDO2D_TREE_FOLDER;
    unsigned int end = args->row + 1u;
    while (folder && (end < args->rows) && (rows[end].depth > rows[args->row].depth))
    {
        end += 1u;
    }
    R2dSkeletonPinsCfg pin = {.pins_read = args->pins};
    int whole = 1;
    for (unsigned int row = args->row; row < end; row += 1u)
    {
        pin.place = args->places_read[row];
        whole = whole && ((rows[row].kind != REDDO2D_TREE_SKIN) || (r2d_skeleton_pins_at(&pin) < args->pins->count));
    }
    // each new pin goes on top, and thus the last skin goes first
    for (unsigned int row = end; row > args->row; row -= 1u)
    {
        pin.place = args->places_read[row - 1u];
        const int pinned = r2d_skeleton_pins_at(&pin) < args->pins->count;
        if ((rows[row - 1u].kind == REDDO2D_TREE_SKIN) && (pinned == whole))
        {
            pins_one_turned(args->pins, pin.place, rows[row - 1u].name);
        }
    }
}
