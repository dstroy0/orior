// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_compose_test.c: the check of the composite of shapes. Two squares give the areas of the four operations, and
// a side that they share goes. An outline goes clockwise and a hole the other way. A sweep of shapes that turn, and one
// of boxes on a grid, reads places against the operations. The outlines of the boxes go through the split too
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_compose.h"
#include "../../../../../../includes/reddo/physics/physics_internal.h"
#include "../../../../../../includes/reddo/physics/physics_split.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
// two times the area of 1 square pixel in 16.16 by 16.16
#define CHECK_TWICE_PIXEL (2LL * PHYSICS_ONE * PHYSICS_ONE)
// the bytes of the cell for each edge of the bound, in doubles
#define CHECK_CELL_DOUBLES (12u * PHYSICS_COMPOSE_EDGES * PHYSICS_COMPOSE_EDGES)
#define CHECK_POINTS 4096u
#define CHECK_PATHS 512u
#define CHECK_SHAPES 8u
#define CHECK_ROUNDS 400u
#define CHECK_PLACES 60u

static double s_cell[CHECK_CELL_DOUBLES];
static PhysicsComposeEdge s_edges[PHYSICS_COMPOSE_EDGES + 1u];
static unsigned int s_edges_count;
static unsigned int s_operation[CHECK_SHAPES];
static unsigned int s_shapes;
static embed_i32 s_x[CHECK_POINTS];
static embed_i32 s_y[CHECK_POINTS];
static unsigned int s_path_end[CHECK_PATHS];
static unsigned int s_count;
static unsigned int s_paths;
static PhysicsHull s_hulls[CHECK_POINTS];
static embed_u32 s_seed = 4242u;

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

static void shapes_cleared(void)
{
    s_edges_count = 0u;
    s_shapes = 0u;
}

// the path of the `count` points at `x`, `y` in 16.16 as edges of the last shape
static void path_added(const embed_i32 *x, const embed_i32 *y, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int next = ((at + 1u) < count) ? (at + 1u) : 0u;
        s_edges[s_edges_count] =
            (PhysicsComposeEdge){.x0 = x[at], .y0 = y[at], .x1 = x[next], .y1 = y[next], .shape = s_shapes - 1u};
        s_edges_count += 1u;
    }
}

static void shape_begun(unsigned int operation)
{
    s_operation[s_shapes] = operation;
    s_shapes += 1u;
}

// a box round `x`, `y` with the halves `wide` and `high`, all in 16.16, as a path of the last shape
static void box_added(embed_i32 x, embed_i32 y, embed_i32 wide, embed_i32 high)
{
    const embed_i32 box_x[] = {x - wide, x + wide, x + wide, x - wide};
    const embed_i32 box_y[] = {y - high, y - high, y + high, y + high};
    path_added(box_x, box_y, 4u);
}

static unsigned int outlined(embed_i32 vertex_distance, embed_i32 offset_distance, unsigned int room)
{
    return EMBED_CALL(physics_compose.outlined, PhysicsComposeCfg, .edges = s_edges, .edges_count = s_edges_count,
                      .operation = s_operation, .shapes = s_shapes, .vertex_distance = vertex_distance,
                      .offset_distance = offset_distance, .cell = s_cell, .x_out = s_x, .y_out = s_y, .room = room,
                      .path_end_out = s_path_end, .paths_room = CHECK_PATHS, .count_out = &s_count,
                      .paths_out = &s_paths);
}

// two times the area of the path `path`, above 0 for a clockwise path
static embed_i64 path_twice(unsigned int path)
{
    const unsigned int first = (path == 0u) ? 0u : s_path_end[path - 1u];
    const unsigned int end = s_path_end[path];
    embed_i64 twice = 0;
    for (unsigned int at = first; at < end; at += 1u)
    {
        const unsigned int next = ((at + 1u) < end) ? (at + 1u) : first;
        twice += (((embed_i64)s_x[at] - s_x[first]) * ((embed_i64)s_y[next] - s_y[first])) -
                 (((embed_i64)s_x[next] - s_x[first]) * ((embed_i64)s_y[at] - s_y[first]));
    }
    return twice;
}

static embed_i64 paths_twice(void)
{
    embed_i64 twice = 0;
    for (unsigned int path = 0u; path < s_paths; path += 1u)
    {
        twice += path_twice(path);
    }
    return twice;
}

// 1 where the paths have the area of `pixels` square pixels, inside 2
static int area_right(embed_i64 pixels)
{
    const embed_i64 apart = paths_twice() - (pixels * CHECK_TWICE_PIXEL);
    return (apart <= (2LL * CHECK_TWICE_PIXEL)) && (apart >= (-2LL * CHECK_TWICE_PIXEL));
}

// two squares of 100 at 0, 0 and at `x`, `y` pixels with `operation`
static void squares_made(unsigned int operation, embed_i32 x, embed_i32 y)
{
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(0, 0, CHECK_PIXELS(50), CHECK_PIXELS(50));
    shape_begun(operation);
    box_added(CHECK_PIXELS(x), CHECK_PIXELS(y), CHECK_PIXELS(50), CHECK_PIXELS(50));
}

static void squares_checked(void)
{
    cli_check(EMBED_CALL(physics_compose.bytes, PhysicsComposeCfg, .edges_count = 8u) == (4ULL * 64ULL * 24ULL),
              "the cell of 8 edges has 24 bytes for each of 256 places");
    squares_made(PHYSICS_COMPOSE_MERGE, 50, 50);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 8u) && area_right(17500),
              "merge gives one path of 8 points and 17500 square pixels");
    squares_made(PHYSICS_COMPOSE_INTERSECT, 50, 50);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 4u) && area_right(2500),
              "intersect gives one path of 4 points and 2500 square pixels");
    squares_made(PHYSICS_COMPOSE_DIFFERENCE, 50, 50);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 6u) && area_right(7500),
              "difference gives one path of 6 points and 7500 square pixels");
    squares_made(PHYSICS_COMPOSE_FLIP, 50, 50);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 2u) && (s_count == 12u) && area_right(15000) &&
                  (path_twice(0u) > 0) && (path_twice(1u) > 0),
              "flip gives two outlines that touch and 15000 square pixels");
    squares_made(PHYSICS_COMPOSE_MERGE, 100, 0);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 4u) && area_right(20000),
              "two squares that share a side give one path of 4 points");
    squares_made(PHYSICS_COMPOSE_MERGE, 100, 30);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 8u) && area_right(20000),
              "two squares that share a part of a side give one path of 8 points");
    squares_made(PHYSICS_COMPOSE_MERGE, 200, 0);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 2u) && (s_count == 8u) && area_right(20000),
              "two squares apart give 2 paths");
    squares_made(PHYSICS_COMPOSE_MERGE, 100, 100);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 2u) && (s_count == 8u) && area_right(20000),
              "two squares that touch at a corner give 2 paths");
    squares_made(PHYSICS_COMPOSE_INTERSECT, 100, 0);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 0u) && (s_count == 0u),
              "two squares that only share a side have nothing in both");
    squares_made(PHYSICS_COMPOSE_MERGE, 0, 0);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) && (s_count == 4u) && area_right(10000),
              "a square on itself is one square");
    squares_made(PHYSICS_COMPOSE_FLIP, 0, 0);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 0u), "a square flipped with itself is nothing");
}

static void holes_checked(void)
{
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(0, 0, CHECK_PIXELS(50), CHECK_PIXELS(50));
    shape_begun(PHYSICS_COMPOSE_DIFFERENCE);
    box_added(0, 0, CHECK_PIXELS(25), CHECK_PIXELS(25));
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 2u) && (path_twice(0u) > 0) && (path_twice(1u) < 0) &&
                  area_right(7500),
              "a square less a square inside it has a clockwise outline and a hole the other way");
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(0, 0, CHECK_PIXELS(50), CHECK_PIXELS(50));
    box_added(0, 0, CHECK_PIXELS(25), CHECK_PIXELS(25));
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 2u) && area_right(7500),
              "a path inside another path of one shape is a hole");
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(0, 0, CHECK_PIXELS(10), CHECK_PIXELS(10));
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 3u) && area_right(7900),
              "a shape in the hole of another one is an outline of its own");
    shape_begun(PHYSICS_COMPOSE_INTERSECT);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 0u), "a shape with no edge holds nothing");
}

static void bounds_checked(void)
{
    squares_made(PHYSICS_COMPOSE_MERGE, 50, 50);
    cli_check((outlined(0, 0, 7u) == 0u) && (s_count == 0u) && (s_paths == 0u), "8 points pass a room of 7");
    cli_check(outlined(0, 0, 8u) == 1u, "8 points fill a room of 8");
    shapes_cleared();
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 0u), "no edge gives no path");
    s_edges_count = PHYSICS_COMPOSE_EDGES + 1u;
    cli_check(outlined(0, 0, CHECK_POINTS) == 0u, "257 edges pass the bound");
}

static void distances_checked(void)
{
    static const embed_i32 near_x[] = {0, CHECK_PIXELS(100), CHECK_PIXELS(101), CHECK_PIXELS(100), 0};
    static const embed_i32 near_y[] = {0, 0, CHECK_PIXELS(1), CHECK_PIXELS(100), CHECK_PIXELS(100)};
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    path_added(near_x, near_y, 5u);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (s_count == 5u), "a vertex distance of 0 keeps each point");
    cli_check((outlined(CHECK_PIXELS(2), 0, CHECK_POINTS) == 1u) && (s_count == 4u) && area_right(10000),
              "a point nearer than the vertex distance goes");
    cli_check((outlined(CHECK_PIXELS(200), 0, CHECK_POINTS) == 1u) && (s_paths == 0u),
              "a path inside the vertex distance goes");
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(0, 0, CHECK_PIXELS(50), CHECK_PIXELS(50));
    shape_begun(PHYSICS_COMPOSE_MERGE);
    box_added(CHECK_PIXELS(101), CHECK_PIXELS(1), CHECK_PIXELS(50), CHECK_PIXELS(50));
    cli_check((outlined(0, CHECK_PIXELS(1), CHECK_POINTS) == 1u) && (s_paths == 2u),
              "two squares past the offset distance stay apart");
    cli_check((outlined(0, CHECK_PIXELS(2), CHECK_POINTS) == 1u) && (s_paths == 1u),
              "the vertices of two squares inside the offset distance join");
}

// a path of `count` points round `middle_x`, `middle_y`, each at its own way from `near_way` up to `far_way` in 16.16
static void star_added(embed_i32 middle_x, embed_i32 middle_y, unsigned int count, embed_i32 near_way,
                       embed_i32 far_way, embed_i64 turn)
{
    embed_i32 x[64];
    embed_i32 y[64];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const embed_i64 angle = turn + ((2LL * PHYSICS_PI * (embed_i64)at) / (embed_i64)count);
        const embed_i64 way = (near_way < far_way) ? number_between(near_way, far_way) : near_way;
        // a way of a few hundred pixels fits 32 bits
        x[at] = middle_x + (embed_i32)((physics_cosine(angle) * way) / (1LL << PHYSICS_FINE_SHIFT));
        y[at] = middle_y + (embed_i32)((physics_sine(angle) * way) / (1LL << PHYSICS_FINE_SHIFT));
    }
    path_added(x, y, count);
}

static unsigned int side_passed(embed_i64 x0, embed_i64 y0, embed_i64 x1, embed_i64 y1, embed_i64 x, embed_i64 y)
{
    const embed_i64 side = ((x1 - x0) * (y - y0)) - ((y1 - y0) * (x - x0));
    return (unsigned int)(((y0 > y) != (y1 > y)) && ((y1 > y0) ? (side > 0) : (side < 0)));
}

// 1 where `x`, `y` lies inside the operations of the shapes
static unsigned int shapes_hold(embed_i64 x, embed_i64 y)
{
    unsigned int result = 0u;
    for (unsigned int shape = 0u; shape < s_shapes; shape += 1u)
    {
        unsigned int inside = 0u;
        for (unsigned int at = 0u; at < s_edges_count; at += 1u)
        {
            const PhysicsComposeEdge *const edge = &s_edges[at];
            inside ^= (edge->shape == shape) ? side_passed(edge->x0, edge->y0, edge->x1, edge->y1, x, y) : 0u;
        }
        const unsigned int results[] = {result | inside, result & inside, result & (inside ^ 1u), result ^ inside};
        result = results[s_operation[shape]];
    }
    return result;
}

static unsigned int paths_hold(embed_i64 x, embed_i64 y)
{
    unsigned int inside = 0u;
    unsigned int first = 0u;
    for (unsigned int path = 0u; path < s_paths; path += 1u)
    {
        for (unsigned int at = first; at < s_path_end[path]; at += 1u)
        {
            const unsigned int next = ((at + 1u) < s_path_end[path]) ? (at + 1u) : first;
            inside ^= side_passed(s_x[at], s_y[at], s_x[next], s_y[next], x, y);
        }
        first = s_path_end[path];
    }
    return inside;
}

// 1 where `x`, `y` lies inside 4 parts of 16.16 of an edge. The round of a cut can move such a place to the other side
static int near_edge(embed_i64 x, embed_i64 y)
{
    int near = 0;
    for (unsigned int at = 0u; at < s_edges_count; at += 1u)
    {
        const PhysicsComposeEdge *const edge = &s_edges[at];
        const embed_i64 across = (embed_i64)edge->x1 - edge->x0;
        const embed_i64 down = (embed_i64)edge->y1 - edge->y0;
        const embed_i64 side = (across * (y - edge->y0)) - (down * (x - edge->x0));
        const embed_i64 sides = ((across < 0) ? -across : across) + ((down < 0) ? -down : down);
        near = near || (((side < 0) ? -side : side) <= (4 * sides));
    }
    return near;
}

// the count of the places of a round that the paths and the operations do not agree on
static unsigned int places_wrong(embed_i32 reach)
{
    unsigned int wrong = 0u;
    for (unsigned int place = 0u; place < CHECK_PLACES; place += 1u)
    {
        const embed_i64 x = number_between(-reach, reach);
        const embed_i64 y = number_between(-reach, reach);
        wrong += ((paths_hold(x, y) != shapes_hold(x, y)) && !near_edge(x, y)) ? 1u : 0u;
    }
    return wrong;
}

// 1 where the outlines and the holes of the paths split into hulls with their area. The paths of a round with more than
// one outline do not go through the split, as one call takes one outline. `reach` bounds the difference of two times
// the area
static int paths_split(unsigned int *tried, embed_i64 reach)
{
    unsigned int outlines = 0u;
    for (unsigned int path = 0u; path < s_paths; path += 1u)
    {
        outlines += (path_twice(path) > 0) ? 1u : 0u;
    }
    if ((outlines != 1u) || (path_twice(0u) < 0) || (s_count > PHYSICS_SPLIT_POINTS))
    {
        return 1;
    }
    *tried += 1u;
    unsigned int hulls = 0u;
    const unsigned int answer = EMBED_CALL(physics_split.hulls, PhysicsSplitCfg, .x = s_x, .y = s_y, .count = s_count,
                                           .path_end = s_path_end, .paths = s_paths, .delaunay = *tried % 2u,
                                           .hulls_out = s_hulls, .room = CHECK_POINTS, .hulls_count_out = &hulls);
    embed_i64 twice = 0;
    for (unsigned int at = 0u; at < hulls; at += 1u)
    {
        const PhysicsHull *const hull = &s_hulls[at];
        for (unsigned int point = 0u; point < hull->count; point += 1u)
        {
            const unsigned int next = (point + 1u) % hull->count;
            twice += (((embed_i64)hull->x[point] - hull->x[0]) * ((embed_i64)hull->y[next] - hull->y[0])) -
                     (((embed_i64)hull->x[next] - hull->x[0]) * ((embed_i64)hull->y[point] - hull->y[0]));
        }
    }
    const embed_i64 apart = twice - paths_twice();
    return (answer == PHYSICS_SPLIT_DONE) && (apart <= reach) && (apart >= -reach);
}

static void turned_checked(void)
{
    unsigned int refused = 0u;
    unsigned int wrong = 0u;
    unsigned int split = 0u;
    unsigned int tried = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        shapes_cleared();
        const unsigned int shapes = 2u + (next_number() % 4u);
        for (unsigned int shape = 0u; shape < shapes; shape += 1u)
        {
            shape_begun((shape == 0u) ? PHYSICS_COMPOSE_MERGE : (next_number() % 4u));
            star_added(number_between(CHECK_PIXELS(-60), CHECK_PIXELS(60)),
                       number_between(CHECK_PIXELS(-60), CHECK_PIXELS(60)), 3u + (next_number() % 20u),
                       CHECK_PIXELS(30), CHECK_PIXELS(120), number_between(0, PHYSICS_PI));
        }
        refused += (outlined(0, 0, CHECK_POINTS) == 1u) ? 0u : 1u;
        wrong += places_wrong(CHECK_PIXELS(190));
        split += paths_split(&tried, 200LL * CHECK_TWICE_PIXEL) ? 0u : 1u;
    }
    cli_check(refused == 0u, "the outlines of 400 composites of shapes that turn close");
    cli_check(wrong == 0u, "each place of them is inside where the operations have it inside");
    cli_check((split == 0u) && (tried > (CHECK_ROUNDS / 8u)), "each of them with one outline splits into hulls too");
}

// Small shapes of a few parts of 16.16 across. Nearly each cut rounds, and many cuts fall on one place
static void small_checked(void)
{
    unsigned int refused = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        shapes_cleared();
        for (unsigned int shape = 0u; shape < 4u; shape += 1u)
        {
            shape_begun((shape == 0u) ? PHYSICS_COMPOSE_MERGE : (next_number() % 4u));
            star_added(number_between(-20, 20), number_between(-20, 20), 3u + (next_number() % 9u), 5, 40, 0);
        }
        refused += (outlined(0, 0, CHECK_POINTS) == 1u) ? 0u : 1u;
    }
    cli_check(refused == 0u, "the outlines of shapes of a few parts of a pixel close too");
}

static void grid_checked(void)
{
    unsigned int refused = 0u;
    unsigned int wrong = 0u;
    unsigned int split = 0u;
    unsigned int tried = 0u;
    for (unsigned int round = 0u; round < (4u * CHECK_ROUNDS); round += 1u)
    {
        shapes_cleared();
        const unsigned int shapes = 2u + (next_number() % 7u);
        for (unsigned int shape = 0u; shape < shapes; shape += 1u)
        {
            const embed_i32 wide = number_between(1, 4);
            const embed_i32 high = number_between(1, 4);
            shape_begun(((shape < 3u) || ((next_number() % 2u) == 0u)) ? PHYSICS_COMPOSE_MERGE
                                                                       : (2u + (next_number() % 2u)));
            box_added(CHECK_PIXELS(10 * number_between(-4, 5)), CHECK_PIXELS(10 * number_between(-4, 5)),
                      CHECK_PIXELS(10 * wide), CHECK_PIXELS(10 * high));
        }
        refused += (outlined(0, 0, CHECK_POINTS) == 1u) ? 0u : 1u;
        wrong += places_wrong(CHECK_PIXELS(80));
        split += paths_split(&tried, 0) ? 0u : 1u;
    }
    cli_check(refused == 0u, "the outlines of 1600 composites of boxes with sides on one line close");
    cli_check(wrong == 0u, "each place of them is inside where the operations have it inside, sides on one line too");
    cli_check((split == 0u) && (tried > CHECK_ROUNDS), "each of them with one outline splits into hulls with its area");
}

static void most_checked(void)
{
    shapes_cleared();
    for (unsigned int shape = 0u; shape < CHECK_SHAPES; shape += 1u)
    {
        shape_begun(PHYSICS_COMPOSE_MERGE);
        // the place of a shape is far below 32 bits with a sign
        star_added(CHECK_PIXELS(20 * (embed_i32)shape), 0, PHYSICS_COMPOSE_ROUND, CHECK_PIXELS(50), CHECK_PIXELS(50),
                   0);
    }
    cli_check((s_edges_count == PHYSICS_COMPOSE_EDGES) && (outlined(0, 0, CHECK_POINTS) == 1u) && (s_paths == 1u) &&
                  (places_wrong(CHECK_PIXELS(190)) == 0u),
              "8 circles of 32 edges fill the bound and give one outline");
    // places at the bound: 32767 pixels between the furthest two on each axis
    const embed_i32 far_x[] = {CHECK_PIXELS(-16383), CHECK_PIXELS(16383), CHECK_PIXELS(16383), CHECK_PIXELS(-16383)};
    const embed_i32 far_y[] = {CHECK_PIXELS(-16383), CHECK_PIXELS(-16384), CHECK_PIXELS(16383), CHECK_PIXELS(16380)};
    shapes_cleared();
    shape_begun(PHYSICS_COMPOSE_MERGE);
    path_added(far_x, far_y, 4u);
    shape_begun(PHYSICS_COMPOSE_DIFFERENCE);
    path_added(far_y, far_x, 4u);
    cli_check((outlined(0, 0, CHECK_POINTS) == 1u) && (places_wrong(CHECK_PIXELS(16383)) == 0u),
              "shapes that span 32767 pixels keep each cross product");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    squares_checked();
    holes_checked();
    bounds_checked();
    distances_checked();
    turned_checked();
    small_checked();
    grid_checked();
    most_checked();
    return cli_on_check();
}
