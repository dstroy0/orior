// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_tree.c: the parents of the instances of a world. The place, the scales, the turn and the skew of each row are
// those of the room. A row with a parent also keeps its local values, those inside its parent (transform.h). One pass
// joins the two:
// - A row that changed since the last pass changed by its own rules or its own motion. It takes its local values from
//   its new values, through the Transform that its parent had at the last pass.
// - A row whose parent changed since the last pass takes new values from its local values and its parent.
// - Each other row keeps its values. Thus a row at rest does not drift.
//
// A rule can write a local value, give a row another parent, or make a child. Such a write works through the Transform
// that the parent had at the last pass, as the next pass takes the same way back.
//
// The pass goes over each row after the row of its parent, in any order of the rows. It walks with a table of rows and
// no recursion
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

// the tables of the Transform of each row in the room, in the order of the values of a Transform
static void tree_columns(Reddo2dWorld *world, embed_i32 **columns)
{
    columns[0] = world->x;
    columns[1] = world->y;
    columns[2] = world->image_xscale;
    columns[3] = world->image_yscale;
    columns[4] = world->image_angle;
    columns[5] = world->image_shear;
}

// the Transform of the row in the room
static Reddo2dTransform tree_transform(const Reddo2dWorld *world, unsigned int row)
{
    return (Reddo2dTransform){
        .x = world->x[row],
        .y = world->y[row],
        .xscale = world->image_xscale[row],
        .yscale = world->image_yscale[row],
        .angle = world->image_angle[row],
        .shear = world->image_shear[row],
        .turn = {world->turn_cosine[row], world->turn_sine[row], world->rise_cosine[row], world->rise_sine[row]}};
}

// the Transform of the row from the table `values` of 6 values, with no cosines and no sines
static Reddo2dTransform tree_kept(const embed_i32 (*values)[REDDO2D_INSTANCES], unsigned int row)
{
    return (Reddo2dTransform){.x = values[0][row],
                              .y = values[1][row],
                              .xscale = values[2][row],
                              .yscale = values[3][row],
                              .angle = values[4][row],
                              .shear = values[5][row]};
}

// the 6 values of `transform` put into the row of the table `values`
static void tree_put(embed_i32 (*values)[REDDO2D_INSTANCES], unsigned int row, const Reddo2dTransform *transform)
{
    values[0][row] = transform->x;
    values[1][row] = transform->y;
    values[2][row] = transform->xscale;
    values[3][row] = transform->yscale;
    values[4][row] = transform->angle;
    values[5][row] = transform->shear;
}

// whether the scales, the turn and the skew of the row are those of the last pass
static int tree_level(const Reddo2dWorld *world, unsigned int row)
{
    return (world->image_xscale[row] == world->passed[2][row]) && (world->image_yscale[row] == world->passed[3][row]) &&
           (world->image_angle[row] == world->passed[4][row]) && (world->image_shear[row] == world->passed[5][row]);
}

// whether the row has the values of the last pass
static int tree_still(const Reddo2dWorld *world, unsigned int row)
{
    return (world->x[row] == world->passed[0][row]) && (world->y[row] == world->passed[1][row]) &&
           tree_level(world, row);
}

// The Transform of the row at the last pass. A row with the turn of the last pass has its cosines and its sines
static Reddo2dTransform tree_before(const Reddo2dWorld *world, unsigned int row)
{
    Reddo2dTransform before = tree_kept(world->passed, row);
    if (tree_level(world, row))
    {
        const Reddo2dTransform now = tree_transform(world, row);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = before.turn, .src = now.turn, .bytes = EMBED_SIZEOF(before.turn));
        return before;
    }
    EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &before);
    return before;
}

// The scales, the turn and the skew of `transform` put into the row, with the cosines and the sines
static void tree_leveled(Reddo2dWorld *world, unsigned int row, const Reddo2dTransform *transform)
{
    const int sized =
        (world->image_xscale[row] != transform->xscale) || (world->image_yscale[row] != transform->yscale);
    world->image_xscale[row] = transform->xscale;
    world->image_yscale[row] = transform->yscale;
    world->image_angle[row] = transform->angle;
    world->image_shear[row] = transform->shear;
    world->turn_cosine[row] = transform->turn[0];
    world->turn_sine[row] = transform->turn[1];
    world->rise_cosine[row] = transform->turn[2];
    world->rise_sine[row] = transform->turn[3];
    if (sized)
    {
        world_unweighed(world, row);
    }
}

// The Transform of the row inside its parent, that of the room for a row with no parent. A row that changed since the
// last pass takes it through the Transform of its parent at that pass
static Reddo2dTransform tree_local(const Reddo2dWorld *world, unsigned int row)
{
    const unsigned int up = world->parent[row];
    const Reddo2dTransform now = tree_transform(world, row);
    if (up == REDDO2D_NONE)
    {
        return now;
    }
    Reddo2dTransform local = tree_kept(world->local, row);
    if (!tree_still(world, row))
    {
        const Reddo2dTransform before = tree_before(world, up);
        // a parent with no area gives no way back, and the local values stay
        (void)EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &before, .world = &now, .out = &local);
    }
    return local;
}

// The Transform `local` of the row inside its parent put into the row, with its values of the room
static void tree_local_put(Reddo2dWorld *world, unsigned int row, const Reddo2dTransform *local)
{
    const unsigned int up = world->parent[row];
    Reddo2dTransform next = *local;
    if (up == REDDO2D_NONE)
    {
        EMBED_CALL(reddo2d_transform.turned, Reddo2dTransformCfg, .transform = &next);
    }
    else
    {
        const Reddo2dTransform before = tree_before(world, up);
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &before, .local = local, .out = &next);
    }
    world->x[row] = next.x;
    world->y[row] = next.y;
    tree_leveled(world, row, &next);
    tree_put(world->local, row, local);
}

// The row `row` with a parent joined with it, after the pass went over the parent. Where `jumps` is 1, a row that goes
// with its parent has no way between its two places
static void tree_row_followed(Reddo2dWorld *world, unsigned int row, unsigned int jumps)
{
    const unsigned int up = world->parent[row];
    if (!tree_still(world, row))
    {
        const Reddo2dTransform local = tree_local(world, row);
        tree_put(world->local, row, &local);
    }
    if (tree_still(world, up))
    {
        return;
    }
    const embed_i32 x = world->x[row];
    const embed_i32 y = world->y[row];
    if (tree_level(world, up))
    {
        // a parent that moves alone takes its child by the same way, with no rounding
        world->x[row] = world_kept(((embed_i64)x + world->x[up]) - world->passed[0][up]);
        world->y[row] = world_kept(((embed_i64)y + world->y[up]) - world->passed[1][up]);
    }
    else
    {
        const Reddo2dTransform parent = tree_transform(world, up);
        const Reddo2dTransform local = tree_kept(world->local, row);
        Reddo2dTransform next = {0};
        EMBED_CALL(reddo2d_transform.out, Reddo2dTransformCfg, .parent = &parent, .local = &local, .out = &next);
        world->x[row] = next.x;
        world->y[row] = next.y;
        tree_leveled(world, row, &next);
    }
    world_ragdoll_carried(world, row, (embed_i64)world->x[row] - x, (embed_i64)world->y[row] - y);
    world->xprevious[row] = (jumps != 0u) ? world->x[row] : world->xprevious[row];
    world->yprevious[row] = (jumps != 0u) ? world->y[row] : world->yprevious[row];
}

void world_tree_followed(Reddo2dWorld *world, unsigned int jumps)
{
    if (world->nested == 0u)
    {
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = world->tree_done, .val = 0, .bytes = world->count);
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        // The rows from this row up to the first that the pass went over. Each row gets its mark on the way up, and
        // thus no row comes twice
        unsigned int depth = 0u;
        for (unsigned int up = row; (up != REDDO2D_NONE) && (world->tree_done[up] == 0u); up = world->parent[up])
        {
            world->tree_rows[depth] = up;
            world->tree_done[up] = 1u;
            depth += 1u;
        }
        while (depth != 0u)
        {
            depth -= 1u;
            const unsigned int each = world->tree_rows[depth];
            if (world->parent[each] != REDDO2D_NONE)
            {
                tree_row_followed(world, each, jumps);
            }
        }
    }
    embed_i32 *columns[REDDO2D_TRANSFORM_VALUES];
    tree_columns(world, columns);
    for (unsigned int value = 0u; value < REDDO2D_TRANSFORM_VALUES; value += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->passed[value], .src = columns[value],
                   .bytes = world->count * EMBED_SIZEOF(embed_i32));
    }
}

void world_tree_made(Reddo2dWorld *world, unsigned int row)
{
    const Reddo2dTransform now = tree_transform(world, row);
    world->parent[row] = REDDO2D_NONE;
    world->children[row] = 0u;
    tree_put(world->local, row, &now);
    tree_put(world->passed, row, &now);
}

// Whether the row and each row above it have the values of the last pass, and 1 for REDDO2D_NONE. Where one of them has
// other values, the pass must come before a change of a parent
static int tree_settled(const Reddo2dWorld *world, unsigned int row)
{
    int still = 1;
    for (unsigned int above = row; above != REDDO2D_NONE; above = world->parent[above])
    {
        still = still && tree_still(world, above);
    }
    return still;
}

void world_tree_placed(Reddo2dWorld *world, unsigned int row, unsigned int up, unsigned int jumps)
{
    if (!tree_settled(world, up))
    {
        world_tree_followed(world, jumps);
    }
    const Reddo2dTransform local = tree_transform(world, row);
    world->parent[row] = up;
    world->children[up] += 1u;
    tree_local_put(world, row, &local);
    world->xprevious[row] = world->x[row];
    world->yprevious[row] = world->y[row];
    const Reddo2dTransform next = tree_transform(world, row);
    tree_put(world->passed, row, &next);
    world_active_followed(world, row);
}

void world_tree_parented(Reddo2dWorld *world, unsigned int row, unsigned int up, int local)
{
    unsigned int above = up;
    while ((above != REDDO2D_NONE) && (above != row))
    {
        above = world->parent[above];
    }
    const int alive = ((world->flags[row] & REDDO2D_ALIVE) != 0u) &&
                      ((up == REDDO2D_NONE) || ((world->flags[up] & REDDO2D_ALIVE) != 0u));
    if (!alive || (above == row) || (world->parent[row] == up))
    {
        return;
    }
    // the pass with no way between, at the end, must find each other row at rest
    if (local || !tree_settled(world, row) || !tree_settled(world, up))
    {
        world_tree_followed(world, 0u);
    }
    const Reddo2dTransform now = tree_transform(world, row);
    Reddo2dTransform kept = local ? tree_local(world, row) : now;
    const unsigned int before = world->parent[row];
    if (before != REDDO2D_NONE)
    {
        world->children[before] -= 1u;
    }
    if (up != REDDO2D_NONE)
    {
        world->children[up] += 1u;
    }
    world->parent[row] = up;
    if (local)
    {
        tree_local_put(world, row, &kept);
        world->xprevious[row] = world->x[row];
        world->yprevious[row] = world->y[row];
        world_ragdoll_carried(world, row, (embed_i64)world->x[row] - now.x, (embed_i64)world->y[row] - now.y);
        // the rows below it go with it, with no way between their places
        world_tree_followed(world, 1u);
        world_active_followed(world, row);
        return;
    }
    if (up != REDDO2D_NONE)
    {
        const Reddo2dTransform parent = tree_transform(world, up);
        // a parent with no area gives no way back, and the values of the room become the local values
        (void)EMBED_CALL(reddo2d_transform.in, Reddo2dTransformCfg, .parent = &parent, .world = &now, .out = &kept);
    }
    tree_put(world->local, row, &kept);
    world_active_followed(world, row);
}

void world_created_run(Reddo2dWorld *world, unsigned int row)
{
    if (!REDDO2D_ACTIVE(world->flags[row]))
    {
        world->flags[row] |= REDDO2D_UNCREATED;
        return;
    }
    world_kind_run(world, row, REDDO2D_EVENT_CREATE);
}

// The bit REDDO2D_INACTIVE of the row `row` from its own bit and that of each row above it. A change goes into the
// count of its object and of each parent of the object
static void tree_active_worked(Reddo2dWorld *world, unsigned int row)
{
    unsigned int own = 0u;
    for (unsigned int above = row; above != REDDO2D_NONE; above = world->parent[above])
    {
        own |= world->flags[above] & REDDO2D_INACTIVE_SELF;
    }
    const unsigned int inactive = (own != 0u) ? REDDO2D_INACTIVE : 0u;
    if ((world->flags[row] & REDDO2D_INACTIVE) == inactive)
    {
        return;
    }
    world->flags[row] = (world->flags[row] & ~REDDO2D_INACTIVE) | inactive;
    for (unsigned int object = world->object[row]; object != REDDO2D_NONE; object = world->game->objects[object].parent)
    {
        world->number[object] = (inactive != 0u) ? (world->number[object] - 1u) : (world->number[object] + 1u);
    }
}

void world_active_followed(Reddo2dWorld *world, unsigned int row)
{
    // a row with no child follows alone, and else each row of the world can be below it
    const int alone = world->children[row] == 0u;
    const unsigned int first = alone ? row : 0u;
    const unsigned int end = alone ? (row + 1u) : world->count;
    for (unsigned int at = first; at < end; at += 1u)
    {
        if ((world->flags[at] & REDDO2D_ALIVE) != 0u)
        {
            tree_active_worked(world, at);
        }
    }
    // an event can stop a row again before its own create event, and that event then goes on to wait
    for (unsigned int at = first; at < end; at += 1u)
    {
        if (REDDO2D_ACTIVE(world->flags[at]) && ((world->flags[at] & REDDO2D_UNCREATED) != 0u))
        {
            world->flags[at] &= ~REDDO2D_UNCREATED;
            world_kind_run(world, at, REDDO2D_EVENT_CREATE);
        }
    }
}

void world_active_put(Reddo2dWorld *world, unsigned int row, int active)
{
    const unsigned int own = active ? 0u : REDDO2D_INACTIVE_SELF;
    if ((world->flags[row] & REDDO2D_INACTIVE_SELF) == own)
    {
        return;
    }
    world->flags[row] = (world->flags[row] & ~REDDO2D_INACTIVE_SELF) | own;
    world_active_followed(world, row);
}

// the place of the value `value` of `transform`, in the order of its values
static embed_i32 *tree_value(Reddo2dTransform *transform, unsigned int value)
{
    embed_i32 *const values[REDDO2D_TRANSFORM_VALUES] = {&transform->x,      &transform->y,     &transform->xscale,
                                                         &transform->yscale, &transform->angle, &transform->shear};
    return values[value];
}

embed_i32 world_tree_local(const Reddo2dWorld *world, unsigned int row, unsigned int value)
{
    Reddo2dTransform local = tree_local(world, row);
    return *tree_value(&local, value);
}

void world_tree_local_put(Reddo2dWorld *world, unsigned int row, unsigned int value, embed_i32 number)
{
    Reddo2dTransform local = tree_local(world, row);
    *tree_value(&local, value) = number;
    tree_local_put(world, row, &local);
}

unsigned int world_tree_top(const Reddo2dWorld *world, unsigned int row)
{
    unsigned int top = row;
    while (world->parent[top] != REDDO2D_NONE)
    {
        top = world->parent[top];
    }
    return top;
}

// The tables of a row that the pass alone reads, each of 4 bytes a row. The parents come first
#define TREE_COLUMNS (3u + (2u * REDDO2D_TRANSFORM_VALUES))
static void tree_tables(Reddo2dWorld *world, embed_u32 **columns)
{
    // explicit casts read the rows as words, as the digest and the pass over the rows that go read them
    columns[0] = (embed_u32 *)world->parent;
    columns[1] = (embed_u32 *)world->children;
    columns[2] = (embed_u32 *)world->image_shear;
    for (unsigned int value = 0u; value < REDDO2D_TRANSFORM_VALUES; value += 1u)
    {
        columns[3u + value] = (embed_u32 *)world->local[value];
        columns[3u + REDDO2D_TRANSFORM_VALUES + value] = (embed_u32 *)world->passed[value];
    }
}

void world_tree_compacted(Reddo2dWorld *world)
{
    // explicit casts read the rows as words
    const embed_u32 *const flags = (const embed_u32 *)world->flags;
    (void)world_column_kept((embed_u32 *)world->rise_cosine, flags, world->count);
    (void)world_column_kept((embed_u32 *)world->rise_sine, flags, world->count);
    if (world->nested == 0u)
    {
        return;
    }
    // the new place of each row that stays is the count of such rows before it
    unsigned int kept = 0u;
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        world->tree_rows[row] = kept;
        kept += world->flags[row] & REDDO2D_ALIVE;
    }
    for (unsigned int row = 0u; row < world->count; row += 1u)
    {
        const unsigned int up = world->parent[row];
        world->parent[row] = (up != REDDO2D_NONE) ? world->tree_rows[up] : REDDO2D_NONE;
    }
    embed_u32 *columns[TREE_COLUMNS];
    tree_tables(world, columns);
    for (unsigned int column = 0u; column < TREE_COLUMNS; column += 1u)
    {
        (void)world_column_kept(columns[column], flags, world->count);
    }
}

void world_tree_digest(Reddo2dWorld *world, Blake3 *hash)
{
    embed_u32 *columns[TREE_COLUMNS];
    tree_tables(world, columns);
    for (unsigned int column = 0u; (world->nested != 0u) && (column < TREE_COLUMNS); column += 1u)
    {
        blake3_taken(hash, columns[column], (unsigned long long)world->count * EMBED_SIZEOF(embed_u32));
    }
}
