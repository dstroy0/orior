// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// world_step.c: one step of a world, its systems in the order of world.h. The motion moves every row at once through
// includes/reddo/physics, and the rows that went move with the rest. Each other system skips the rows that went. The
// collisions sort the boxes of the masks once, then sweep them once (physics_sweep.c). The ragdolls step last, after
// the blends (world_ragdoll.c)
#include "map_grid.h"
#include "memoria_operor/memoria_operor.h"
#include "world_internal.h"

// The box of the mask of the row at the place `x`, `y` in 16.16, with the scale of the row. `turn` has the cosine and
// the sine of the way across, then those of the way down. The box goes along the axes and holds each turned corner. A
// row with a scale of 0 has a box of no area
static PhysicsBox box_made(const Reddo2dWorld *world, unsigned int row, embed_i32 x, embed_i32 y,
                           const embed_i32 turn[4])
{
    const unsigned int mask = world->mask[row];
    const Reddo2dSprite *const sprite = (mask != REDDO2D_NONE) ? &world->sprites[mask] : EMBED_NULL;
    const embed_i64 xscale = world->image_xscale[row];
    const embed_i64 yscale = world->image_yscale[row];
    // A scale of 0 makes the mask a line, which has no area. The box of a turned line has an area. Thus a line keeps
    // the box of no turn
    const int line = (xscale == 0) || (yscale == 0);
    const embed_i64 cosine = line ? 65536 : turn[0];
    const embed_i64 sine = line ? 0 : turn[1];
    const embed_i64 rise_cosine = line ? 65536 : turn[2];
    const embed_i64 rise_sine = line ? 0 : turn[3];
    // two numbers of 32 bits have a product inside 64 bits
    const embed_i64 across[2] = {(sprite != EMBED_NULL) ? world_kept((sprite->left * xscale) / 65536) : 0,
                                 (sprite != EMBED_NULL) ? world_kept((sprite->right * xscale) / 65536) : 0};
    const embed_i64 down[2] = {(sprite != EMBED_NULL) ? world_kept((sprite->top * yscale) / 65536) : 0,
                               (sprite != EMBED_NULL) ? world_kept((sprite->bottom * yscale) / 65536) : 0};
    embed_i64 least[2] = {0, 0};
    embed_i64 most[2] = {0, 0};
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const embed_i64 side = across[corner & 1u];
        const embed_i64 rise = down[corner >> 1u];
        // a side of 32 bits times a cosine of 17 bits fits 49 bits
        const embed_i64 turned[2] = {((side * cosine) + (rise * rise_sine)) / 65536,
                                     ((rise * rise_cosine) - (side * sine)) / 65536};
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            least[axis] = ((corner == 0u) || (turned[axis] < least[axis])) ? turned[axis] : least[axis];
            most[axis] = ((corner == 0u) || (turned[axis] > most[axis])) ? turned[axis] : most[axis];
        }
    }
    return (PhysicsBox){.left = world_kept(x + least[0]),
                        .top = world_kept(y + least[1]),
                        .right = world_kept(x + most[0]),
                        .bottom = world_kept(y + most[1]),
                        .body = row};
}

PhysicsBox world_box(const Reddo2dWorld *world, unsigned int row, embed_i32 x, embed_i32 y)
{
    const embed_i32 turn[4] = {world->turn_cosine[row], world->turn_sine[row], world->rise_cosine[row],
                               world->rise_sine[row]};
    return box_made(world, row, x, y, turn);
}

PhysicsBox world_box_still(const Reddo2dWorld *world, unsigned int row)
{
    static const embed_i32 still[4] = {65536, 0, 65536, 0};
    return box_made(world, row, world->x[row], world->y[row], still);
}

void world_turned(const Reddo2dWorld *world, unsigned int row, embed_i32 x, embed_i32 y, embed_i32 *out)
{
    const embed_i64 cosine = world->turn_cosine[row];
    const embed_i64 sine = world->turn_sine[row];
    const embed_i64 rise_cosine = world->rise_cosine[row];
    const embed_i64 rise_sine = world->rise_sine[row];
    // a number of 32 bits times a cosine of 17 bits fits 49 bits
    out[0] = world_kept(((x * cosine) + (y * rise_sine)) / 65536);
    out[1] = world_kept(((y * rise_cosine) - (x * sine)) / 65536);
}

void world_way(const Reddo2dWorld *world, unsigned int row, embed_i32 x, embed_i32 y, embed_i32 *out)
{
    // two numbers of 32 bits have a product inside 64 bits
    world_turned(world, row, world_kept(((embed_i64)x * (embed_i64)world->image_xscale[row]) / 65536),
                 world_kept(((embed_i64)y * (embed_i64)world->image_yscale[row]) / 65536), out);
}

void reddo2d_world_boxed(const Reddo2dWorldCfg *args)
{
    *args->box_out = world_box(args->world_read, args->row, args->x, args->y);
}

// whether the row is in the world and active
static int step_active(const Reddo2dWorld *world, unsigned int row)
{
    return REDDO2D_ACTIVE(world->flags[row]);
}

// Each alarm of each active row counted down one step. An alarm that comes to 0 runs its event and stops, at -1
static void step_alarms(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int alarm = 0u; alarm < REDDO2D_ALARMS; alarm += 1u)
    {
        embed_i32 *const alarms = world->alarm[alarm];
        for (unsigned int row = 0u; row < count; row += 1u)
        {
            const embed_i32 left = alarms[row];
            const int fired = left == 1;
            const int waits = (world->flags[row] & REDDO2D_INACTIVE) != 0u;
            alarms[row] = waits ? left : (fired ? -1 : (left - (left > 0)));
            if (fired && step_active(world, row))
            {
                world_kind_run(world, row, REDDO2D_EVENT_ALARM + alarm);
            }
        }
    }
}

// the overlap of two pushboxes in 16.16 that stays, so that two rows at rest against each other do not push each step
#define STEP_PUSH_REST 2

// The pushbox of the row: its width across, centered on its place, and the top and the bottom of its mask down. A row
// with no pushbox or no mask has a box of no size
static PhysicsBox step_pushbox(const Reddo2dWorld *world, unsigned int row)
{
    const embed_i32 width = world->game->objects[world->object[row]].value[REDDO2D_OBJECT_PUSHBOX];
    const PhysicsBox mask = world_box(world, row, world->x[row], world->y[row]);
    const embed_i32 left = world->x[row] - (width / 2);
    return (PhysicsBox){.left = left, .top = mask.top, .right = left + width, .bottom = mask.bottom, .body = row};
}

// The move across of the row `row` by `move` in 16.16. The solid tiles of the room stop its mask and the points of its
// limp ragdoll. A row that is not solid takes the move that its ragdoll can make
static embed_i32 step_push_room(const Reddo2dWorld *world, unsigned int row, embed_i32 move)
{
    PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
    embed_i32 went[2] = {move, 0};
    if (world_stopped(world, row, &box) && (move != 0))
    {
        (void)EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = world->tiles, .box = &box, .dx = move,
                         .went_out = went);
    }
    return world_ragdoll_room(world, row, went[0]);
}

// Each two rows whose pushboxes overlap move apart across, each by half of the overlap past STEP_PUSH_REST. Where the
// solid tiles stop the half of one row, the other row takes that part too. Thus a row at a wall does not hold another
// row over it. The row at the left goes left, and of two at one place the first row goes left. Thus a row that walks
// into another pushes it at half its speed.
//
// A push also moves the points of a limp ragdoll, which its row follows. The pushes come last in the step, after the
// ragdolls move their limp rows. Thus no two rows stay over each other at the end of a step
static void step_pushes(Reddo2dWorld *world, unsigned int count)
{
    unsigned int boxes = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        world->boxes[boxes] = step_pushbox(world, row);
        const PhysicsBox box = world->boxes[boxes];
        boxes += (step_active(world, row) && (box.right > box.left) && (box.bottom > box.top)) ? 1u : 0u;
    }
    unsigned int pairs = 0u;
    (void)EMBED_CALL(physics_sweep.pairs, PhysicsCfg, .boxes = world->boxes, .scratch = world->boxes_spare,
                     .count = boxes, .pairs_out = world->pairs, .room = REDDO2D_PAIRS, .pairs_count_out = &pairs);
    pairs = (pairs < REDDO2D_PAIRS) ? pairs : REDDO2D_PAIRS;
    for (unsigned int at = 0u; at < pairs; at += 1u)
    {
        const unsigned int one = world->pairs[at].one;
        const unsigned int other = world->pairs[at].other;
        // two rows of one tree move as one, and no push parts them
        if ((world->nested != 0u) && (world_tree_top(world, one) == world_tree_top(world, other)))
        {
            continue;
        }
        const int first = (world->x[one] < world->x[other]) || ((world->x[one] == world->x[other]) && (one < other));
        const unsigned int left = first ? one : other;
        const unsigned int right = first ? other : one;
        const PhysicsBox left_box = step_pushbox(world, left);
        const PhysicsBox right_box = step_pushbox(world, right);
        const embed_i32 overlap = left_box.right - right_box.left;
        const embed_i32 push = (overlap > STEP_PUSH_REST) ? ((overlap - STEP_PUSH_REST) / 2) : 0;
        // the part of the push of each row that the tiles stop goes to the other row
        const embed_i32 left_short = push + step_push_room(world, left, -push);
        const embed_i32 right_short = push - step_push_room(world, right, push);
        const embed_i32 left_went = step_push_room(world, left, -(push + right_short));
        const embed_i32 right_went = step_push_room(world, right, push + left_short);
        world->x[left] += left_went;
        world->x[right] += right_went;
        world_ragdoll_moved(world, left, left_went, -push);
        world_ragdoll_moved(world, right, right_went, push);
    }
}

// Each solid row moved again from its place before the motion, against the solid tiles of the room. A side that stops
// takes the speed of its axis to 0. A row that a bottom stops has the landed bit until a step where no bottom stops it.
// A mask with no area stops at no solid tile
static void step_walls(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int row = 0u; (world->tiles != EMBED_NULL) && (row < count); row += 1u)
    {
        if (!step_active(world, row) || ((world->flags[row] & REDDO2D_SOLID) == 0u))
        {
            continue;
        }
        PhysicsBox box = world_box(world, row, world->xprevious[row], world->yprevious[row]);
        // each difference and each sum wraps through 32 bits without a fault, as the motion adds
        embed_i32 went[2] = {(embed_i32)((embed_u32)world->x[row] - (embed_u32)world->xprevious[row]),
                             (embed_i32)((embed_u32)world->y[row] - (embed_u32)world->yprevious[row])};
        const unsigned int hits = world_stopped(world, row, &box)
                                      ? EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = world->tiles, .box = &box,
                                                   .dx = went[0], .dy = went[1], .went_out = went)
                                      : 0u;
        world->x[row] = (embed_i32)((embed_u32)world->xprevious[row] + (embed_u32)went[0]);
        world->y[row] = (embed_i32)((embed_u32)world->yprevious[row] + (embed_u32)went[1]);
        world->hspeed[row] = ((hits & (PHYSICS_HIT_LEFT | PHYSICS_HIT_RIGHT)) != 0u) ? 0 : world->hspeed[row];
        world->vspeed[row] = ((hits & (PHYSICS_HIT_TOP | PHYSICS_HIT_BOTTOM)) != 0u) ? 0 : world->vspeed[row];
        world->flags[row] = ((hits & PHYSICS_HIT_BOTTOM) != 0u) ? (world->flags[row] | REDDO2D_LANDED)
                                                                : (world->flags[row] & ~REDDO2D_LANDED);
    }
}

// The root of the sprite at the frame `index` in 16.16, from one sprite of frames before its start to one past its end.
// The root goes from the root of its frame to the root of the next frame by the part of the frame. Each pass of the
// end adds the root of the whole loop, and each pass of the start takes it off
static embed_i32 step_root(const Reddo2dSprite *sprite, embed_i32 frames, embed_i32 index)
{
    const embed_i32 loops = (index >= frames) - (index < 0);
    const embed_i32 inside = index - (loops * frames);
    // a place inside the frames of the sprite is at 0 or above
    const embed_i32(*const root)[2] = &sprite->root[(unsigned int)inside >> 16u];
    const embed_i64 part = ((embed_i64)((*root)[1] - (*root)[0]) * (embed_i64)(inside & 0xffff)) / 65536;
    // a part of the move of one frame is below the move of the frame, inside 32 bits
    return (*root)[0] + (embed_i32)part + (loops * sprite->root[sprite->frames - 1u][1]);
}

// The frame of each row moved by its image speed. A frame that passes the end of the sprite, or its start, wraps and
// runs the event of the end of the animation. A row with root motion moves by the change of the root across, which
// takes the scale of the row and then its turn
static void step_frames(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const unsigned int sprite = world->sprite[row];
        if (!step_active(world, row) || (sprite == REDDO2D_NONE))
        {
            continue;
        }
        // a sprite has far fewer than 32768 frames
        const embed_i32 frames = REDDO2D_FIXED((embed_i32)world->sprites[sprite].frames);
        const embed_i64 moved = ((embed_i64)world->image_speed[row] * (embed_i64)world->sprites[sprite].speed) / 65536;
        // a move of one step is far below one sprite of frames, and the sum stays inside 32 bits
        const embed_i32 index = world->image_index[row] + (embed_i32)moved;
        const int past = (frames > 0) && ((index >= frames) || (index < 0));
        const Reddo2dSprite *const shown = &world->sprites[sprite];
        const int rooted = (frames > 0) && (shown->root != EMBED_NULL) &&
                           (world->game->objects[world->object[row]].value[REDDO2D_OBJECT_ROOT_MOTION] != 0);
        if (rooted)
        {
            const embed_i32 root = step_root(shown, frames, index) - step_root(shown, frames, world->image_index[row]);
            embed_i32 way[2] = {0, 0};
            world_way(world, row, root, 0, way);
            // each sum wraps through 32 bits without a fault, as the motion adds
            world->x[row] = (embed_i32)((embed_u32)world->x[row] + (embed_u32)way[0]);
            world->y[row] = (embed_i32)((embed_u32)world->y[row] + (embed_u32)way[1]);
        }
        world->image_index[row] = (frames > 0) ? (((index % frames) + frames) % frames) : 0;
        if (past)
        {
            world_kind_run(world, row, world_kind(REDDO2D_EVENT_ANIMATION_END, 0u));
        }
    }
}

// The pairs of rows whose masks touch, each with the events of a collision of both rows
static void step_collisions(Reddo2dWorld *world, unsigned int count)
{
    unsigned int boxes = 0u;
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        world->boxes[boxes] = world_box(world, row, world->x[row], world->y[row]);
        boxes += (step_active(world, row) && (world->mask[row] != REDDO2D_NONE)) ? 1u : 0u;
    }
    unsigned int pairs = 0u;
    (void)EMBED_CALL(physics_sweep.pairs, PhysicsCfg, .boxes = world->boxes, .scratch = world->boxes_spare,
                     .count = boxes, .pairs_out = world->pairs, .room = REDDO2D_PAIRS, .pairs_count_out = &pairs);
    pairs = (pairs < REDDO2D_PAIRS) ? pairs : REDDO2D_PAIRS;
    for (unsigned int at = 0u; at < pairs; at += 1u)
    {
        const unsigned int one = world->pairs[at].one;
        const unsigned int other = world->pairs[at].other;
        if (step_active(world, one) && step_active(world, other))
        {
            world_collision_run(world, one, other);
        }
        if (step_active(world, one) && step_active(world, other))
        {
            world_collision_run(world, other, one);
        }
    }
}

// whether the box lies all outside the rectangle from `left` and `top` across `width` and down `height`
static int step_outside(PhysicsBox box, embed_i32 left, embed_i32 top, embed_i32 width, embed_i32 height)
{
    // a view at the end of the range of 16.16 ends past it, and thus the sums take 64 bits
    return (box.right <= left) | (box.left >= ((embed_i64)left + width)) | (box.bottom <= top) |
           (box.top >= ((embed_i64)top + height));
}

// The events of each row all outside the room or all outside the view
static void step_bounds(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
        if (step_active(world, row) && step_outside(box, 0, 0, world->room_width, world->room_height))
        {
            world_kind_run(world, row, world_kind(REDDO2D_EVENT_OUTSIDE_ROOM, 0u));
        }
        if (step_active(world, row) &&
            step_outside(box, world->view_x, world->view_y, world->view_width, world->view_height))
        {
            world_kind_run(world, row, world_kind(REDDO2D_EVENT_OUTSIDE_VIEW, 0u));
        }
    }
}

// the value inside 0 and `high`, and 0 where `high` is below 0
static embed_i32 step_inside(embed_i64 value, embed_i32 high)
{
    const embed_i32 top = (high > 0) ? high : 0;
    // a value inside 0 and the top holds in 32 bits
    return (value < 0) ? 0 : ((value > top) ? top : (embed_i32)value);
}

// The bits of the tiles of `map` whose cells the box `box` lies over, for a map that is not orthogonal. The box lies
// over a part of the room
static embed_u32 step_cells(const Reddo2dMap *map, const Reddo2dGridForm *form, const PhysicsBox *box)
{
    embed_u32 touched = 0u;
    // the lines whose boxes the box reaches. The box can lie at the end of 32 bits, and thus the differences take 64
    const embed_i64 above = (embed_i64)box->top - form->cell_height;
    // the top of the box is above the end of the room, and thus an int holds its line
    const embed_i32 first = (above < 0) ? 0 : (embed_i32)((above / form->line_pitch) + 1);
    const embed_i32 last = step_inside((box->bottom - 1) / form->line_pitch, (embed_i32)form->lines - 1);
    for (embed_i32 line = first; line <= last; line += 1)
    {
        Reddo2dGridLine row;
        // a line of the grid, which the clamp keeps
        EMBED_CALL(reddo2d_grid.line, Reddo2dGridCfg, .map_read = map, .form_read = form, .line = (unsigned int)line,
                   .line_out = &row);
        const embed_i64 before = (embed_i64)box->left - form->cell_width - row.x;
        const embed_i32 from = (before < 0) ? 0 : (embed_i32)((before / form->cell_pitch) + 1);
        // a line has 65535 cells at most
        const embed_i32 count = (embed_i32)row.count;
        for (embed_i32 cell = from; (cell < count) && ((row.x + (cell * form->cell_pitch)) < box->right); cell += 1)
        {
            const int over = EMBED_CALL(reddo2d_grid.touched, Reddo2dGridCfg, .form_read = form,
                                        .x = row.x + (cell * form->cell_pitch), .y = row.y, .box = box);
            // a place inside the map, which the grid gives
            touched |= over ? map->bits[(unsigned int)((embed_i32)row.first + (cell * row.step))] : 0u;
        }
    }
    return touched;
}

// The bits of the flags of the tiles under the box of each row. Then each row runs its tile rules whose flags are
// among them. A row with no mask, a mask of no area, or a room with no map touches no tile
static void step_tiles(Reddo2dWorld *world, unsigned int count)
{
    const Reddo2dMap *const map = (world->room != REDDO2D_NONE) ? world->maps[world->room] : EMBED_NULL;
    if (map == EMBED_NULL)
    {
        return;
    }
    const embed_i32 wide = REDDO2D_FIXED(map->tile_width);
    const embed_i32 high = REDDO2D_FIXED(map->tile_height);
    // the columns and the rows of a map hold to 65535, which an int holds
    const embed_i32 columns = (embed_i32)map->width;
    const embed_i32 rows = (embed_i32)map->height;
    const int square = map->orientation == REDDO2D_MAP_ORTHOGONAL;
    Reddo2dGridForm form;
    EMBED_CALL(reddo2d_grid.formed, Reddo2dGridCfg, .map_read = map, .form_out = &form);
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const PhysicsBox box = world_box(world, row, world->x[row], world->y[row]);
        const embed_i32 left = step_inside(box.left / wide, columns - 1);
        const embed_i32 right = step_inside((box.right - 1) / wide, columns - 1);
        const embed_i32 top = step_inside(box.top / high, rows - 1);
        const embed_i32 bottom = step_inside((box.bottom - 1) / high, rows - 1);
        const int area = (box.right > box.left) && (box.bottom > box.top);
        const int over = (world->mask[row] != REDDO2D_NONE) && area && (box.right > 0) && (box.bottom > 0) &&
                         (box.left < world->room_width) && (box.top < world->room_height);
        embed_u32 touched = (over && !square) ? step_cells(map, &form, &box) : 0u;
        for (embed_i32 down = top; over && square && (down <= bottom); down += 1)
        {
            for (embed_i32 across = left; across <= right; across += 1)
            {
                // a place inside the map, which the clamps keep
                touched |= map->bits[((unsigned int)down * map->width) + (unsigned int)across];
            }
        }
        world->touched[row] = touched;
    }
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (step_active(world, row) && (world->touched[row] != 0u))
        {
            world_tile_run(world, row, world->touched[row]);
        }
    }
}

// The motion of the first `count` rows. The rows that are not active part them into runs, and each run moves at once. A
// row that the events of this step made stays at its place until the next step
static void step_motion(Reddo2dWorld *world, unsigned int count)
{
    unsigned int first = 0u;
    while (first < count)
    {
        unsigned int end = first;
        while ((end < count) && ((world->flags[end] & REDDO2D_INACTIVE) == 0u))
        {
            end += 1u;
        }
        PhysicsBodies bodies = {.x = &world->x[first],
                                .y = &world->y[first],
                                .hspeed = &world->hspeed[first],
                                .vspeed = &world->vspeed[first],
                                .gravity_x = &world->gravity_x[first],
                                .gravity_y = &world->gravity_y[first],
                                .friction = &world->friction[first],
                                .angle = &world->phy_rotation[first],
                                .spin = &world->phy_angular_velocity[first],
                                .inverse_mass = &world->inverse_mass[first],
                                .inverse_inertia = &world->inverse_inertia[first],
                                .count = end - first};
        EMBED_CALL(physics_motion.moved, PhysicsCfg, .bodies = &bodies);
        first = end + 1u;
    }
}

// The view moved to keep the first active instance that it follows in its middle, inside the room
static void step_view(Reddo2dWorld *world)
{
    // half of a view from an instance at the end of the range of 16.16 is past it, and thus the places take 64 bits
    embed_i64 view_x = world->view_x;
    embed_i64 view_y = world->view_y;
    for (unsigned int row = 0u; (world->view_follow != REDDO2D_NONE) && (row < world->count); row += 1u)
    {
        if (step_active(world, row) && world_kin(world, world->object[row], world->view_follow))
        {
            view_x = (embed_i64)world->x[row] - (world->view_width / 2);
            view_y = (embed_i64)world->y[row] - (world->view_height / 2);
            break;
        }
    }
    world->view_x = step_inside(view_x, world->room_width - world->view_width);
    world->view_y = step_inside(view_y, world->room_height - world->view_height);
}

// each layer of the room moved by its speed, as GameMaker moves a layer in each step
static void step_layers(Reddo2dWorld *world)
{
    for (unsigned int layer = 0u; layer < REDDO2D_MAP_LAYERS; layer += 1u)
    {
        // a sum wraps through 32 bits without a fault, as the motion adds
        world->layer_x[layer] = (embed_i32)((embed_u32)world->layer_x[layer] + (embed_u32)world->layer_hspeed[layer]);
        world->layer_y[layer] = (embed_i32)((embed_u32)world->layer_y[layer] + (embed_u32)world->layer_vspeed[layer]);
    }
}

// The blend of each instance whose sprite the step changed starts from its sprite and its image index before the step,
// with REDDO2D_BLEND_TICKS steps left. Each other blend of an active instance goes one step on, to 0
static void step_blends(Reddo2dWorld *world, unsigned int count)
{
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        const int changed = world->sprite[row] != world->sprite_previous[row];
        const embed_i32 left = world->blend_ticks[row];
        world->blend_sprite[row] = changed ? world->sprite_previous[row] : world->blend_sprite[row];
        world->blend_index[row] = changed ? world->image_index_previous[row] : world->blend_index[row];
        const int runs = (left > 0) && ((world->flags[row] & REDDO2D_INACTIVE) == 0u);
        world->blend_ticks[row] = changed ? REDDO2D_BLEND_TICKS : (left - (runs ? 1 : 0));
    }
}

unsigned int reddo2d_world_stepped(const Reddo2dWorldCfg *args)
{
    Reddo2dWorld *const world = args->world;
    const unsigned int count = world->count;
    world->sounds_played = 0u;
    world->view_xprevious = world->view_x;
    world->view_yprevious = world->view_y;
    world->view_wprevious = world->view_width;
    world->view_hprevious = world->view_height;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->layer_xprevious, .src = world->layer_x,
               .bytes = EMBED_SIZEOF(world->layer_x));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->layer_yprevious, .src = world->layer_y,
               .bytes = EMBED_SIZEOF(world->layer_y));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->xprevious, .src = world->x,
               .bytes = count * EMBED_SIZEOF(embed_i32));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->yprevious, .src = world->y,
               .bytes = count * EMBED_SIZEOF(embed_i32));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->sprite_previous, .src = world->sprite,
               .bytes = count * EMBED_SIZEOF(unsigned int));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = world->image_index_previous, .src = world->image_index,
               .bytes = count * EMBED_SIZEOF(embed_i32));
    step_alarms(world, count);
    world_game_run(world, REDDO2D_EVENT_KEY, args->pads);
    world_game_run(world, REDDO2D_EVENT_PAD, args->pads);
    world_game_run(world, REDDO2D_EVENT_STEP, args->pads);
    for (unsigned int row = 0u; row < count; row += 1u)
    {
        if (step_active(world, row))
        {
            world_kind_run(world, row, REDDO2D_EVENT_STEP);
        }
    }
    step_motion(world, count);
    step_layers(world);
    step_frames(world, count);
    step_walls(world, count);
    world_tree_followed(world, 0u);
    step_collisions(world, world->count);
    step_tiles(world, world->count);
    step_bounds(world, world->count);
    step_blends(world, world->count);
    world_ragdolls_stepped(world, world->count);
    step_pushes(world, count);
    world_compacted(world);
    const unsigned int room = world->room_next;
    if (room != REDDO2D_NONE)
    {
        world_room_left(world);
        world_room_entered(world, room);
    }
    world_tree_followed(world, 0u);
    step_view(world);
    // the view of a new room has no place and no size before the step, and it stays where the step puts it
    world->view_xprevious = (room != REDDO2D_NONE) ? world->view_x : world->view_xprevious;
    world->view_yprevious = (room != REDDO2D_NONE) ? world->view_y : world->view_yprevious;
    world->view_wprevious = (room != REDDO2D_NONE) ? world->view_width : world->view_wprevious;
    world->view_hprevious = (room != REDDO2D_NONE) ? world->view_height : world->view_hprevious;
    world->key_pressed = 0u;
    world->key_released = 0u;
    world->step += 1ULL;
    return world->ended;
}
