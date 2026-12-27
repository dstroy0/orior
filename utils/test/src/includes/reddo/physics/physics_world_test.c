// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_world_test.c: the check of the motion, the sweep and the tiles. The vector motion gives the places of the
// scalar motion. Friction slows the length of a speed, and stops a slow body. Gravity points where GameMaker points
// it. The sweep finds the pairs that a test of every pair finds, and a full table gives the count. The sweep of two
// lists gives no pair of one list.
//
// A box stops at the edge of a wall and of a floor, from each side. A move with no tile on its way goes whole. The
// tiles of a grid can be wider than high, and higher than wide
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics.h"
#include "../../../ui/cli/cli_check.h"
#include "memoria_operor/memoria_operor.h"

// a count of bodies that fills four vectors and leaves five
#define CHECK_BODIES 37u
// the tables of a body: place, speed, gravity, friction, angle, spin and the two inverses
#define CHECK_TABLES 11u
#define CHECK_BOXES 200u
#define CHECK_PAIRS 4096u
// the largest room of a sweep in parts
#define CHECK_ROOM 64u
// the boxes of each of the two lists of a crossed sweep
#define CHECK_LISTED 64u
#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)

// the two worlds of the motion check, each a table for each value
static embed_i32 s_values[2][CHECK_TABLES][CHECK_BODIES];
static PhysicsBox s_boxes[CHECK_BOXES];
static PhysicsBox s_first[CHECK_BOXES];
static PhysicsBox s_scratch[CHECK_BOXES];
static PhysicsBox s_fixed[CHECK_LISTED];
static PhysicsBox s_fixed_first[CHECK_LISTED];
static PhysicsPair s_pairs[CHECK_PAIRS];
static embed_u32 s_seed = 12345u;

// the next number of a fixed sequence, the same on each run
static embed_u32 next_number(void)
{
    s_seed = (s_seed * 1664525u) + 1013904223u;
    return s_seed >> 8u;
}

// a number of the sequence from `low` up to `high`, which it does not reach
static embed_i32 number_between(embed_i32 low, embed_i32 high)
{
    // the span is far below the range of the sequence
    return low + (embed_i32)(next_number() % (embed_u32)(high - low));
}

// the bodies of the world `world` over its tables
static PhysicsBodies bodies_of(unsigned int world)
{
    return (PhysicsBodies){.x = s_values[world][0],
                           .y = s_values[world][1],
                           .hspeed = s_values[world][2],
                           .vspeed = s_values[world][3],
                           .gravity_x = s_values[world][4],
                           .gravity_y = s_values[world][5],
                           .friction = s_values[world][6],
                           .angle = s_values[world][7],
                           .spin = s_values[world][8],
                           .inverse_mass = s_values[world][9],
                           .inverse_inertia = s_values[world][10],
                           .count = CHECK_BODIES};
}

static void motion_checked(void)
{
    for (unsigned int value = 0u; value < CHECK_TABLES; value += 1u)
    {
        for (unsigned int at = 0u; at < CHECK_BODIES; at += 1u)
        {
            s_values[0][value][at] = number_between(-CHECK_PIXELS(8), CHECK_PIXELS(8));
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_values[1], .src = s_values[0], .bytes = EMBED_SIZEOF(s_values[0]));
    PhysicsBodies vector = bodies_of(0u);
    PhysicsBodies scalar = bodies_of(1u);
    for (unsigned int tick = 0u; tick < 60u; tick += 1u)
    {
        EMBED_CALL(physics_motion.moved, PhysicsCfg, .bodies = &vector);
        EMBED_CALL(physics_motion.moved_scalar, PhysicsCfg, .bodies = &scalar);
    }
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_values[0], .other = s_values[1],
                         .bytes = EMBED_SIZEOF(s_values[0])) == 0,
              "the vector motion gives the places of the scalar motion");
    embed_i32 one[CHECK_TABLES] = {
        0, 0, CHECK_PIXELS(3), CHECK_PIXELS(4), 0, 0, CHECK_PIXELS(1), PHYSICS_ONE, PHYSICS_ONE / 4, 0, 0};
    PhysicsBodies rubbed = {.x = &one[0],
                            .y = &one[1],
                            .hspeed = &one[2],
                            .vspeed = &one[3],
                            .gravity_x = &one[4],
                            .gravity_y = &one[5],
                            .friction = &one[6],
                            .angle = &one[7],
                            .spin = &one[8],
                            .inverse_mass = &one[9],
                            .inverse_inertia = &one[10],
                            .count = 1u};
    EMBED_CALL(physics_motion.moved, PhysicsCfg, .bodies = &rubbed);
    cli_check((one[2] == 157286) && (one[3] == 209715) && (one[0] == 157286) && (one[1] == 209715) &&
                  (one[7] == (PHYSICS_ONE + (PHYSICS_ONE / 4))),
              "friction takes its amount off the length of the speed, the place takes the speed, the angle the spin");
    one[2] = CHECK_PIXELS(1) / 4;
    one[3] = CHECK_PIXELS(1) / 4;
    EMBED_CALL(physics_motion.moved, PhysicsCfg, .bodies = &rubbed);
    cli_check((one[2] == 0) && (one[3] == 0), "friction stops a body slower than its amount");
    embed_i32 pull[2] = {1, 1};
    EMBED_CALL(physics_motion.pulled, PhysicsCfg, .gravity = 0.5f, .direction = 270.0f, .pull_out = pull);
    cli_check((pull[0] == 0) && (pull[1] == (PHYSICS_ONE / 2)), "a gravity toward 270 degrees pulls down");
    EMBED_CALL(physics_motion.pulled, PhysicsCfg, .gravity = 0.5f, .direction = 0.0f, .pull_out = pull);
    cli_check((pull[0] == (PHYSICS_ONE / 2)) && (pull[1] == 0), "a gravity toward 0 degrees pulls to the right");
}

// whether two boxes overlap, by the test of every pair
static int boxes_overlap(const PhysicsBox *one, const PhysicsBox *other)
{
    const int full = (one->left < one->right) && (one->top < one->bottom) && (other->left < other->right) &&
                     (other->top < other->bottom);
    return full && (one->left < other->right) && (other->left < one->right) && (one->top < other->bottom) &&
           (other->top < one->bottom);
}

// Whether the sweep `swept` gives the `found` pairs of the table again, in the same order, in rooms of 1 pair, 5 pairs
// and 64 pairs. The boxes and the fixed boxes are `count` each, in the order of their left edges
static int parts_same(unsigned int (*swept)(const PhysicsCfg *args), unsigned int count, unsigned int found)
{
    static const unsigned int s_rooms[3] = {1u, 5u, CHECK_ROOM};
    PhysicsPair part[CHECK_ROOM];
    int same = 1;
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        PhysicsSweepPlace place = {0};
        unsigned int answer = PHYSICS_FULL;
        unsigned int whole = 0u;
        while (same && (answer == PHYSICS_FULL))
        {
            unsigned int written = 0u;
            answer = EMBED_CALL(swept, PhysicsCfg, .boxes = s_boxes, .scratch = s_scratch, .count = count,
                                .fixed = s_fixed, .fixed_count = count, .pairs_out = part, .room = s_rooms[each],
                                .pairs_count_out = &written, .place = &place);
            same = (written <= s_rooms[each]) && ((whole + written) <= found) &&
                   ((written == 0u) || (EMBED_CALL(memor.cmp, MemoriaCfg, .src = part, .other = &s_pairs[whole],
                                                   .bytes = written * EMBED_SIZEOF(PhysicsPair)) == 0));
            whole += written;
        }
        same = same && (whole == found);
    }
    return same;
}

static void sweep_checked(void)
{
    for (unsigned int at = 0u; at < CHECK_BOXES; at += 1u)
    {
        const embed_i32 left = number_between(0, CHECK_PIXELS(400));
        const embed_i32 top = number_between(0, CHECK_PIXELS(400));
        s_first[at] = (PhysicsBox){.left = left,
                                   .top = top,
                                   .right = left + number_between(0, CHECK_PIXELS(40)),
                                   .bottom = top + number_between(0, CHECK_PIXELS(40)),
                                   .body = at};
    }
    unsigned int expected = 0u;
    for (unsigned int at = 0u; at < CHECK_BOXES; at += 1u)
    {
        for (unsigned int next = at + 1u; next < CHECK_BOXES; next += 1u)
        {
            expected += boxes_overlap(&s_first[at], &s_first[next]) ? 1u : 0u;
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_boxes, .src = s_first, .bytes = EMBED_SIZEOF(s_boxes));
    unsigned int found = 0u;
    const unsigned int answer =
        EMBED_CALL(physics_sweep.pairs, PhysicsCfg, .boxes = s_boxes, .scratch = s_scratch, .count = CHECK_BOXES,
                   .pairs_out = s_pairs, .room = CHECK_PAIRS, .pairs_count_out = &found);
    int each_overlaps = 1;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        const PhysicsPair *const pair = &s_pairs[at];
        each_overlaps =
            each_overlaps && (pair->one < pair->other) && boxes_overlap(&s_first[pair->one], &s_first[pair->other]);
    }
    cli_check((answer == PHYSICS_SWEPT) && (expected > 0u) && (found == expected) && each_overlaps,
              "the sweep finds the pairs that a test of every pair finds");
    cli_check(parts_same(physics_sweep.pairs, CHECK_BOXES, found),
              "a sweep in parts gives each pair one time, in the same order");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_boxes, .src = s_first, .bytes = EMBED_SIZEOF(s_boxes));
    cli_check((EMBED_CALL(physics_sweep.pairs, PhysicsCfg, .boxes = s_boxes, .scratch = s_scratch, .count = CHECK_BOXES,
                          .pairs_out = s_pairs, .room = 1u, .pairs_count_out = &found) == PHYSICS_FULL) &&
                  (found == expected),
              "a full table of pairs gives the count of the pairs");
}

// the box across from `left` to `right` and down from 0 to 10, in whole pixels, of the body `body`
static PhysicsBox flat_box(embed_i32 left, embed_i32 right, unsigned int body)
{
    return (PhysicsBox){
        .left = CHECK_PIXELS(left), .right = CHECK_PIXELS(right), .bottom = CHECK_PIXELS(10), .body = body};
}

// `count` boxes of the sequence into `boxes`, at whole pixels, so that many left edges are the same
static void grid_boxes_made(PhysicsBox *boxes, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_i32 left = number_between(0, 40);
        const embed_i32 top = number_between(0, 40);
        boxes[at] = (PhysicsBox){.left = CHECK_PIXELS(left),
                                 .top = CHECK_PIXELS(top),
                                 .right = CHECK_PIXELS(left + number_between(0, 12)),
                                 .bottom = CHECK_PIXELS(top + number_between(0, 12)),
                                 .body = at};
    }
}

static void crossed_checked(void)
{
    s_boxes[0] = flat_box(0, 10, 0u);
    s_boxes[1] = flat_box(20, 30, 1u);
    s_fixed[0] = flat_box(5, 25, 0u);
    s_fixed[1] = flat_box(100, 110, 1u);
    unsigned int found = 0u;
    unsigned int answer =
        EMBED_CALL(physics_sweep.crossed, PhysicsCfg, .boxes = s_boxes, .count = 2u, .fixed = s_fixed,
                   .fixed_count = 2u, .pairs_out = s_pairs, .room = CHECK_PAIRS, .pairs_count_out = &found);
    cli_check((answer == PHYSICS_SWEPT) && (found == 2u) && (s_pairs[0].one == 0u) && (s_pairs[0].other == 0u) &&
                  (s_pairs[1].one == 1u) && (s_pairs[1].other == 0u),
              "two boxes meet the fixed box between them, and `one` is the body of the moving list");
    answer = EMBED_CALL(physics_sweep.crossed, PhysicsCfg, .boxes = s_boxes, .count = 2u, .fixed = s_fixed,
                        .fixed_count = 2u, .pairs_out = s_pairs, .room = 1u, .pairs_count_out = &found);
    cli_check((answer == PHYSICS_FULL) && (found == 2u), "a room of 1 for two lists gives the count of 2");
    answer = EMBED_CALL(physics_sweep.crossed, PhysicsCfg, .boxes = s_boxes, .count = 2u, .fixed = s_fixed,
                        .fixed_count = 0u, .pairs_out = s_pairs, .room = CHECK_PAIRS, .pairs_count_out = &found);
    cli_check((answer == PHYSICS_SWEPT) && (found == 0u), "an empty list has no pair");
    grid_boxes_made(s_boxes, CHECK_LISTED);
    grid_boxes_made(s_fixed, CHECK_LISTED);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_first, .src = s_boxes, .bytes = CHECK_LISTED * EMBED_SIZEOF(s_boxes[0]));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_fixed_first, .src = s_fixed,
               .bytes = CHECK_LISTED * EMBED_SIZEOF(s_fixed[0]));
    unsigned int expected = 0u;
    for (unsigned int at = 0u; at < CHECK_LISTED; at += 1u)
    {
        for (unsigned int next = 0u; next < CHECK_LISTED; next += 1u)
        {
            expected += boxes_overlap(&s_first[at], &s_fixed_first[next]) ? 1u : 0u;
        }
    }
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = s_boxes, .scratch = s_scratch, .count = CHECK_LISTED);
    EMBED_CALL(physics_sweep.sorted, PhysicsCfg, .boxes = s_fixed, .scratch = s_scratch, .count = CHECK_LISTED);
    int in_order = 1;
    for (unsigned int at = 1u; at < CHECK_LISTED; at += 1u)
    {
        in_order =
            in_order && ((s_boxes[at - 1u].left < s_boxes[at].left) ||
                         ((s_boxes[at - 1u].left == s_boxes[at].left) && (s_boxes[at - 1u].body < s_boxes[at].body)));
    }
    cli_check(in_order, "the sort puts the boxes by their left edges, and equal edges keep their order");
    answer =
        EMBED_CALL(physics_sweep.crossed, PhysicsCfg, .boxes = s_boxes, .count = CHECK_LISTED, .fixed = s_fixed,
                   .fixed_count = CHECK_LISTED, .pairs_out = s_pairs, .room = CHECK_PAIRS, .pairs_count_out = &found);
    int each_once = 1;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        each_once = each_once && boxes_overlap(&s_first[s_pairs[at].one], &s_fixed_first[s_pairs[at].other]);
        for (unsigned int before = 0u; before < at; before += 1u)
        {
            each_once =
                each_once && ((s_pairs[before].one != s_pairs[at].one) || (s_pairs[before].other != s_pairs[at].other));
        }
    }
    cli_check((answer == PHYSICS_SWEPT) && (expected > 0u) && (found == expected) && each_once,
              "the sweep of two lists of 64 finds each pair of a double loop once");
    cli_check(parts_same(physics_sweep.crossed, CHECK_LISTED, found),
              "a sweep of two lists in parts gives each pair one time, in the same order");
}

// a grid of 8 by 8 tiles of 16 pixels: a wall down column 4 above the floor, and a floor along row 7
static unsigned char s_grid[64];
static unsigned char s_grid_down[64];

// the box from `left`, `top` to `right`, `bottom` in pixels
static PhysicsBox box_of(embed_i32 left, embed_i32 top, embed_i32 right, embed_i32 bottom)
{
    return (PhysicsBox){.left = CHECK_PIXELS(left),
                        .top = CHECK_PIXELS(top),
                        .right = CHECK_PIXELS(right),
                        .bottom = CHECK_PIXELS(bottom)};
}

static void tiles_checked(void)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_grid[(at * 8u) + 4u] = 1u;
        s_grid[56u + at] = 1u;
        s_grid_down[32u + at] = 1u;
        s_grid_down[(at * 8u) + 7u] = 1u;
    }
    const PhysicsTiles tiles = {.solid = s_grid,
                                .solid_down = s_grid_down,
                                .columns = 8u,
                                .rows = 8u,
                                .width = CHECK_PIXELS(16),
                                .height = CHECK_PIXELS(16)};
    PhysicsBox box = box_of(16, 16, 32, 32);
    unsigned int hit =
        EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(100));
    cli_check((hit == PHYSICS_HIT_RIGHT) && (box.right == CHECK_PIXELS(64)) && (box.left == CHECK_PIXELS(48)),
              "a box that moves right stops at the left edge of a wall");
    box = box_of(96, 16, 112, 32);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = -CHECK_PIXELS(100));
    cli_check((hit == PHYSICS_HIT_LEFT) && (box.left == CHECK_PIXELS(80)),
              "a box that moves left stops at the right edge of a wall");
    box = box_of(16, 16, 32, 32);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dy = CHECK_PIXELS(200));
    cli_check((hit == PHYSICS_HIT_BOTTOM) && (box.bottom == CHECK_PIXELS(112)), "a box that falls stops on the floor");
    box = box_of(16, 16, 32, 32);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(100),
                     .dy = CHECK_PIXELS(200));
    cli_check((hit == (PHYSICS_HIT_RIGHT | PHYSICS_HIT_BOTTOM)) && (box.right == CHECK_PIXELS(64)) &&
                  (box.bottom == CHECK_PIXELS(112)),
              "a box moves across first, then down, and stops at each side");
    box = box_of(16, 16, 32, 32);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dy = -CHECK_PIXELS(100));
    cli_check((hit == 0u) && (box.top == -CHECK_PIXELS(84)), "a move with no solid tile on its way goes whole");
    box = (PhysicsBox){.left = CHECK_PIXELS(66),
                       .top = CHECK_PIXELS(20),
                       .right = CHECK_PIXELS(66) + 1,
                       .bottom = CHECK_PIXELS(20) + 1};
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(100));
    cli_check(((hit & PHYSICS_HIT_RIGHT) != 0u) && (box.right == CHECK_PIXELS(64)),
              "a point inside a wall leaves it by its nearer side, and a move into the wall stops there");
    box = (PhysicsBox){.left = CHECK_PIXELS(78),
                       .top = CHECK_PIXELS(20),
                       .right = CHECK_PIXELS(78) + 1,
                       .bottom = CHECK_PIXELS(20) + 1};
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(10));
    cli_check(((hit & PHYSICS_HIT_LEFT) != 0u) && (box.left == CHECK_PIXELS(90)),
              "a point inside a wall near its far side leaves by that side and moves on");
    box = (PhysicsBox){.left = CHECK_PIXELS(20),
                       .top = CHECK_PIXELS(126),
                       .right = CHECK_PIXELS(20) + 1,
                       .bottom = CHECK_PIXELS(126) + 1};
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dy = CHECK_PIXELS(50));
    cli_check(((hit & PHYSICS_HIT_BOTTOM) != 0u) && (box.bottom == CHECK_PIXELS(112)),
              "a point inside the floor at the edge of the grid leaves it into the grid, not past its edge");
    box = box_of(66, 40, 82, 56);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box);
    cli_check(((hit & PHYSICS_HIT_LEFT) != 0u) && (box.left == CHECK_PIXELS(80)),
              "a box over a wall with no move leaves it by the nearer side");
    box = (PhysicsBox){.left = CHECK_PIXELS(66),
                       .top = CHECK_PIXELS(114),
                       .right = CHECK_PIXELS(66) + 1,
                       .bottom = CHECK_PIXELS(114) + 1};
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(100));
    cli_check((hit == (PHYSICS_HIT_RIGHT | PHYSICS_HIT_BOTTOM)) && (box.right == CHECK_PIXELS(64)) &&
                  (box.bottom == CHECK_PIXELS(112)),
              "a point where a wall meets the floor leaves it up and across, and does not go through the wall");
    const PhysicsTiles clamped = {.solid = s_grid,
                                  .solid_down = s_grid_down,
                                  .columns = 8u,
                                  .rows = 8u,
                                  .width = CHECK_PIXELS(16),
                                  .height = CHECK_PIXELS(16),
                                  .edges = PHYSICS_EDGES_CLAMPED};
    box = box_of(16, -40, 32, -24);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &clamped, .box = &box, .dx = CHECK_PIXELS(100));
    cli_check((hit == PHYSICS_HIT_RIGHT) && (box.right == CHECK_PIXELS(64)),
              "with clamped edges, a wall at the top of the grid goes on above it");
    box = box_of(96, 140, 112, 156);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &clamped, .box = &box, .dx = CHECK_PIXELS(10));
    cli_check(((hit & PHYSICS_HIT_BOTTOM) != 0u) && (box.bottom == CHECK_PIXELS(112)),
              "with clamped edges, a box under the floor at the edge of the grid goes back up into the grid");
    box = box_of(16, -40, 32, -24);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tiles, .box = &box, .dx = CHECK_PIXELS(100));
    cli_check((hit == 0u) && (box.left == CHECK_PIXELS(116)),
              "with open edges, a box above the grid passes over a wall");
}

// The grid of the check with tiles that are not square. The wall is the column 4, and the floor is the row 7
static void tiles_sides_checked(void)
{
    const PhysicsTiles wide = {.solid = s_grid,
                               .solid_down = s_grid_down,
                               .columns = 8u,
                               .rows = 8u,
                               .width = CHECK_PIXELS(16),
                               .height = CHECK_PIXELS(8)};
    PhysicsBox box = box_of(16, 8, 32, 16);
    unsigned int hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &wide, .box = &box, .dx = CHECK_PIXELS(100),
                                  .dy = CHECK_PIXELS(200));
    cli_check((hit == (PHYSICS_HIT_RIGHT | PHYSICS_HIT_BOTTOM)) && (box.right == CHECK_PIXELS(64)) &&
                  (box.bottom == CHECK_PIXELS(56)),
              "a box stops at a wall of columns 16 wide and on a floor of rows 8 high");
    PhysicsTiles tall = wide;
    tall.width = CHECK_PIXELS(8);
    tall.height = CHECK_PIXELS(16);
    box = box_of(8, 16, 16, 32);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &tall, .box = &box, .dx = CHECK_PIXELS(100),
                     .dy = CHECK_PIXELS(200));
    cli_check((hit == (PHYSICS_HIT_RIGHT | PHYSICS_HIT_BOTTOM)) && (box.right == CHECK_PIXELS(32)) &&
                  (box.bottom == CHECK_PIXELS(112)),
              "a box stops at a wall of columns 8 wide and on a floor of rows 16 high");
    box = box_of(66, 40, 82, 48);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &wide, .box = &box);
    cli_check((hit == PHYSICS_HIT_LEFT) && (box.left == CHECK_PIXELS(80)) && (box.top == CHECK_PIXELS(40)),
              "a box over a wall of columns 16 wide leaves it by the nearer side");
    box = box_of(8, 58, 24, 66);
    hit = EMBED_CALL(physics_tiles.moved, PhysicsCfg, .tiles = &wide, .box = &box);
    cli_check((hit == PHYSICS_HIT_BOTTOM) && (box.bottom == CHECK_PIXELS(56)) && (box.left == CHECK_PIXELS(8)),
              "a box over a floor of rows 8 high leaves it up");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    motion_checked();
    sweep_checked();
    crossed_checked();
    tiles_checked();
    tiles_sides_checked();
    return cli_on_check();
}
