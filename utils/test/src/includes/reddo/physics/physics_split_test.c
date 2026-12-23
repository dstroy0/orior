// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// physics_split_test.c: the check of an outline cut into convex hulls. The hulls of an outline have its area, and each
// turns clockwise at each point. A hole has no hull, also where it touches the outline. Edges that cross, a hole
// outside its outline and a path below 3 points refuse. A sweep of outlines with holes reads places inside and outside
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/physics/physics_internal.h"
#include "../../../../../../includes/reddo/physics/physics_split.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_PIXELS(pixels_) ((embed_i32)(pixels_) * PHYSICS_ONE)
// two times the area of 1 square pixel in 16.16 by 16.16
#define CHECK_TWICE_PIXEL (2LL * PHYSICS_ONE * PHYSICS_ONE)
#define CHECK_ROOM 512u
#define CHECK_PATHS 40u
#define CHECK_ROUNDS 600u
#define CHECK_PLACES 60u

// one outline with its holes, in 16.16
typedef struct
{
    embed_i32 x[CHECK_ROOM];
    embed_i32 y[CHECK_ROOM];
    unsigned int count;
    unsigned int path_end[CHECK_PATHS];
    unsigned int paths;
} CheckOutline;

static CheckOutline s_outline;
static PhysicsHull s_hulls[CHECK_ROOM];
static unsigned int s_hulls_count;
static embed_u32 s_seed = 777u;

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

static void outline_cleared(void)
{
    s_outline.count = 0u;
    s_outline.paths = 0u;
}

// the `count` points at `places`, x then y in whole pixels, times `scale`, as the next path of the outline
static void path_added(const embed_i32 *places, unsigned int count, embed_i32 scale)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_outline.x[s_outline.count] = CHECK_PIXELS(places[2u * at] * scale);
        s_outline.y[s_outline.count] = CHECK_PIXELS(places[(2u * at) + 1u] * scale);
        s_outline.count += 1u;
    }
    s_outline.path_end[s_outline.paths] = s_outline.count;
    s_outline.paths += 1u;
}

static unsigned int outline_split(unsigned int delaunay, unsigned int room)
{
    return EMBED_CALL(physics_split.hulls, PhysicsSplitCfg, .x = s_outline.x, .y = s_outline.y,
                      .count = s_outline.count, .path_end = s_outline.path_end, .paths = s_outline.paths,
                      .radius = CHECK_PIXELS(3), .delaunay = delaunay, .hulls_out = s_hulls, .room = room,
                      .hulls_count_out = &s_hulls_count);
}

// two times the area of the points `first` up to `end` at `x`, `y`, above 0 for a clockwise path
static embed_i64 twice_area(const embed_i32 *x, const embed_i32 *y, unsigned int first, unsigned int end)
{
    embed_i64 twice = 0;
    for (unsigned int at = first; at < end; at += 1u)
    {
        const unsigned int next = ((at + 1u) < end) ? (at + 1u) : first;
        twice += (((embed_i64)x[at] - x[first]) * ((embed_i64)y[next] - y[first])) -
                 (((embed_i64)x[next] - x[first]) * ((embed_i64)y[at] - y[first]));
    }
    return twice;
}

// two times the area of the outline less its holes, each path in either order
static embed_i64 outline_twice(void)
{
    embed_i64 twice = 0;
    unsigned int first = 0u;
    for (unsigned int path = 0u; path < s_outline.paths; path += 1u)
    {
        const embed_i64 part = twice_area(s_outline.x, s_outline.y, first, s_outline.path_end[path]);
        const embed_i64 size = (part < 0) ? -part : part;
        twice += (path == 0u) ? size : -size;
        first = s_outline.path_end[path];
    }
    return twice;
}

static embed_i64 hulls_twice(void)
{
    embed_i64 twice = 0;
    for (unsigned int at = 0u; at < s_hulls_count; at += 1u)
    {
        twice += twice_area(s_hulls[at].x, s_hulls[at].y, 0u, s_hulls[at].count);
    }
    return twice;
}

// two times the area of the triangle from the point `at` of `hull` over its next point to `x`, `y`
static embed_i64 hull_side(const PhysicsHull *hull, unsigned int at, embed_i64 x, embed_i64 y)
{
    const unsigned int next = ((at + 1u) < hull->count) ? (at + 1u) : 0u;
    return (((embed_i64)hull->x[next] - hull->x[at]) * (y - hull->y[at])) -
           (((embed_i64)hull->y[next] - hull->y[at]) * (x - hull->x[at]));
}

// 1 where each hull has 3 to 8 points, the radius of the call, and only cross products above 0
static int hulls_convex(void)
{
    int convex = 1;
    for (unsigned int at = 0u; at < s_hulls_count; at += 1u)
    {
        const PhysicsHull *const hull = &s_hulls[at];
        convex =
            convex && (hull->count >= 3u) && (hull->count <= PHYSICS_HULL_POINTS) && (hull->radius == CHECK_PIXELS(3));
        for (unsigned int point = 0u; point < hull->count; point += 1u)
        {
            const unsigned int after = (point + 2u) % hull->count;
            convex = convex && (hull_side(hull, point, hull->x[after], hull->y[after]) > 0);
        }
    }
    return convex;
}

// the sum of the kilograms of the hulls at a density of 1
static embed_i64 hulls_massed(void)
{
    embed_i64 sum = 0;
    for (unsigned int at = 0u; at < s_hulls_count; at += 1u)
    {
        PhysicsHullMass mass;
        (void)EMBED_CALL(physics_hull.massed, PhysicsHullCfg, .hull = &s_hulls[at], .density = PHYSICS_ONE,
                         .mass_out = &mass);
        sum += mass.mass;
    }
    return sum;
}

// whether the sum of the masses is 0.75 kilograms, 7500 square pixels at a density of 1
static int massed_right(void)
{
    const embed_i64 apart = hulls_massed() - 3221225472LL;
    return (apart <= 1048576LL) && (apart >= -1048576LL);
}

// 1 where the outline splits, and its hulls are convex and have its area
static int split_right(unsigned int delaunay)
{
    return (outline_split(delaunay, CHECK_ROOM) == PHYSICS_SPLIT_DONE) && hulls_convex() &&
           (hulls_twice() == outline_twice());
}

static const embed_i32 s_corner[] = {0, 0, 100, 0, 100, 50, 50, 50, 50, 100, 0, 100};
static const embed_i32 s_square[] = {0, 0, 100, 0, 100, 100, 0, 100};

static void corner_checked(void)
{
    outline_cleared();
    path_added(s_corner, 6u, 1);
    cli_check(split_right(0u) && (s_hulls_count == 2u) && massed_right(), "an L gives 2 convex hulls with its area");
    cli_check(split_right(1u) && massed_right(), "an L with delaunay has the same area");
    const unsigned int answer = outline_split(0u, 1u);
    cli_check((answer == PHYSICS_SPLIT_FULL) && (s_hulls_count == 0u), "an L with room for 1 hull is full");
    outline_cleared();
    path_added(s_corner, 6u, 100);
    cli_check(split_right(0u) && (s_hulls_count == 2u), "an L of 10000 pixels gives 2 hulls");
    cli_check(split_right(1u), "an L of 10000 pixels with delaunay has the same area");
    static const embed_i32 turned[] = {0, 100, 50, 100, 50, 50, 100, 50, 100, 0, 0, 0};
    outline_cleared();
    path_added(turned, 6u, 1);
    cli_check(split_right(0u) && (s_hulls_count == 2u), "an L in the other order gives the same 2 hulls");
    static const embed_i32 flat[] = {0, 0, 50, 0, 100, 0, 100, 0, 100, 100, 0, 100, 0, 40};
    outline_cleared();
    path_added(flat, 7u, 1);
    cli_check(split_right(0u) && (s_hulls_count == 1u) && (s_hulls[0].count == 4u),
              "a point on a straight side and a point twice go, and a square is 1 hull of 4 points");
}

// the longest side of the hulls across, in 16.16
static embed_i64 hulls_longest(void)
{
    embed_i64 longest = 0;
    for (unsigned int at = 0u; at < s_hulls_count; at += 1u)
    {
        for (unsigned int point = 0u; point < s_hulls[at].count; point += 1u)
        {
            const unsigned int next = (point + 1u) % s_hulls[at].count;
            const embed_i64 across = (embed_i64)s_hulls[at].x[next] - s_hulls[at].x[point];
            const embed_i64 size = (across < 0) ? -across : across;
            longest = (size > longest) ? size : longest;
        }
    }
    return longest;
}

static void delaunay_checked(void)
{
    // A flat ring of 10 points, 2000 across and 96 down. It has more points than one hull, and thus a diagonal stays.
    // The longest side of the ring is 618 across. The diagonals that give the greater least angle go down, and each is
    // no longer across than two sides
    static const embed_i32 flat[] = {1000,  0, 809,  29,  309,  48,  -309, 48,  -809, 29,
                                     -1000, 0, -809, -29, -309, -48, 309,  -48, 809,  -29};
    outline_cleared();
    path_added(flat, 10u, 1);
    const int plain = split_right(0u);
    const embed_i64 longest = hulls_longest();
    cli_check(plain && (longest > CHECK_PIXELS(1000)), "the ears of a flat ring leave a long diagonal");
    cli_check(split_right(1u) && (hulls_longest() <= CHECK_PIXELS(691)), "delaunay leaves a short one");
}

static void near_points_checked(void)
{
    // two points 118 parts across and 57 down from each other, in two cells of the grid of 1/16 of a pixel. The line
    // between them goes another way than the line between their cells
    static const embed_i32 across[] = {71468, 1929060, 1650744, 1650626, 705666, 28778, 26912, -39696};
    static const embed_i32 down[] = {-2378218, -2629821, -1477326, -1477383, -1100061, -1460454, -1462796, -2246400};
    outline_cleared();
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        s_outline.x[at] = across[at];
        s_outline.y[at] = down[at];
    }
    s_outline.count = 8u;
    s_outline.path_end[0] = 8u;
    s_outline.paths = 1u;
    const unsigned int answer = outline_split(0u, CHECK_ROOM);
    cli_check((answer == PHYSICS_SPLIT_DONE) && hulls_convex(), "two points near each other leave each hull convex");
    // the area of the outline is 495 pixels, and a point that goes changes it by less than 1 pixel
    const embed_i64 apart = hulls_twice() - outline_twice();
    cli_check((apart < CHECK_TWICE_PIXEL) && (apart > -CHECK_TWICE_PIXEL), "the hulls keep the area of the outline");
}

static void holes_checked(void)
{
    static const embed_i32 inner[] = {25, 25, 75, 25, 75, 75, 25, 75};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(inner, 4u, 1);
    cli_check(split_right(0u) && massed_right(), "a square with a square hole has the area less the hole");
    cli_check(split_right(1u) && massed_right(), "a square with a hole and delaunay has the same area");
    static const embed_i32 diamond[] = {50, 0, 100, 50, 50, 100, 0, 50};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(diamond, 4u, 1);
    cli_check(split_right(0u) && (s_hulls_count == 4u) && split_right(1u),
              "a hole that touches each side leaves the 4 corners");
    static const embed_i32 cornered[] = {0, 0, 80, 40, 40, 80};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(cornered, 3u, 1);
    cli_check(split_right(0u) && split_right(1u), "a hole that touches a corner of its outline goes");
    static const embed_i32 sided[] = {100, 50, 60, 70, 60, 30};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(sided, 3u, 1);
    cli_check(split_right(0u) && split_right(1u), "a hole that touches the right side with a corner goes");
    static const embed_i32 first[] = {10, 40, 50, 50, 10, 60};
    static const embed_i32 second[] = {50, 50, 90, 40, 90, 60};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(first, 3u, 1);
    path_added(second, 3u, 1);
    cli_check(split_right(0u) && split_right(1u), "two holes that touch at a corner go");
}

static void refusals_checked(void)
{
    static const embed_i32 bow[] = {0, 0, 100, 100, 100, 0, 0, 100};
    outline_cleared();
    path_added(bow, 4u, 1);
    cli_check((outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED) && (s_hulls_count == 0u),
              "a bow tie has edges that cross");
    static const embed_i32 knot[] = {0, 0, 50, 50, 100, 100, 100, 0, 50, 50, 0, 100};
    outline_cleared();
    path_added(knot, 6u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "a bow tie with a point at its middle too");
    static const embed_i32 twice_round[] = {0, 0, 100, 0, 100, 100, 0, 100, 0, 0, 60, 30, 30, 60};
    outline_cleared();
    path_added(twice_round, 7u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "an outline that goes round a place twice");
    static const embed_i32 spike[] = {0, 0, 100, 0, 100, 100, 100, 150, 100, 100, 0, 100};
    outline_cleared();
    path_added(spike, 6u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "an edge that goes back on itself");
    outline_cleared();
    path_added(s_square, 2u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_FEW, "two points are too few");
    static const embed_i32 line[] = {0, 0, 50, 0, 100, 0};
    outline_cleared();
    path_added(line, 3u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_FEW, "three points on one line are too few");
    outline_cleared();
    path_added(s_square, 4u, 1);
    s_outline.path_end[0] = 5u;
    cli_check((outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_FEW) && (s_hulls_count == 0u),
              "a path that ends past the points has too few");
    static const embed_i32 outside[] = {200, 0, 250, 0, 250, 50, 200, 50};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(outside, 4u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "a hole outside its outline refuses");
    static const embed_i32 over[] = {50, 20, 150, 20, 150, 60, 50, 60};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(over, 4u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "a hole over a side of its outline refuses");
    static const embed_i32 outer[] = {10, 10, 90, 10, 90, 90, 10, 90};
    static const embed_i32 inside[] = {30, 30, 60, 30, 60, 60, 30, 60};
    outline_cleared();
    path_added(s_square, 4u, 1);
    path_added(outer, 4u, 1);
    path_added(inside, 4u, 1);
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_CROSSED, "a hole inside a hole refuses");
    outline_cleared();
    path_added(s_square, 4u, 1);
    for (unsigned int at = 1u; at < (PHYSICS_SPLIT_HOLES + 2u); at += 1u)
    {
        // the count of the holes is far below 32 bits with a sign
        const embed_i32 x = (embed_i32)(at % 10u) * 9 + 2;
        const embed_i32 y = (embed_i32)(at / 10u) * 9 + 2;
        const embed_i32 small[] = {x, y, x + 5, y, x, y + 5};
        path_added(small, 3u, 1);
    }
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_FULL, "an outline with a hole past the room is full");
    s_outline.paths -= 1u;
    s_outline.count -= 3u;
    cli_check(split_right(0u) && split_right(1u), "an outline with 32 holes splits");
    outline_cleared();
    s_outline.count = PHYSICS_SPLIT_POINTS + 1u;
    s_outline.path_end[0] = s_outline.count;
    s_outline.paths = 1u;
    cli_check(outline_split(0u, CHECK_ROOM) == PHYSICS_SPLIT_FULL, "an outline of 257 points is full");
}

// a path of `count` points round `middle_x`, `middle_y`, each at its own way from `near_way` up to `far_way` pixels
static void star_added(embed_i32 middle_x, embed_i32 middle_y, unsigned int count, embed_i32 near_way,
                       embed_i32 far_way)
{
    embed_i32 places[2u * 64u];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a turn of at most 2 pi in 16.16 fits 32 bits
        const embed_i64 angle = (2LL * PHYSICS_PI * (embed_i64)at) / (embed_i64)count;
        const embed_i64 way = number_between(near_way, far_way);
        // a way of a few hundred pixels fits 32 bits
        places[2u * at] = middle_x + (embed_i32)((physics_cosine(angle) * way) / (1LL << PHYSICS_FINE_SHIFT));
        places[(2u * at) + 1u] = middle_y + (embed_i32)((physics_sine(angle) * way) / (1LL << PHYSICS_FINE_SHIFT));
    }
    path_added(places, count, 1);
}

// 1 where an odd count of the edges of the outline lies to the right of `x`, `y`
static unsigned int outline_holds(embed_i64 x, embed_i64 y)
{
    unsigned int odd = 0u;
    unsigned int first = 0u;
    for (unsigned int path = 0u; path < s_outline.paths; path += 1u)
    {
        const unsigned int end = s_outline.path_end[path];
        for (unsigned int at = first; at < end; at += 1u)
        {
            const unsigned int next = ((at + 1u) < end) ? (at + 1u) : first;
            const embed_i64 across = (embed_i64)s_outline.x[next] - s_outline.x[at];
            const embed_i64 down = (embed_i64)s_outline.y[next] - s_outline.y[at];
            const embed_i64 side = (across * (y - s_outline.y[at])) - (down * (x - s_outline.x[at]));
            const int passes = (s_outline.y[at] > y) != (s_outline.y[next] > y);
            odd ^= (unsigned int)(passes && ((down > 0) ? (side > 0) : (side < 0)));
        }
        first = end;
    }
    return odd;
}

// 1 where `x`, `y` lies in the hulls as the outline has it: in one inside, and in none outside. A place on the line
// between two hulls lies in both
static int place_right(embed_i64 x, embed_i64 y)
{
    unsigned int within = 0u;
    unsigned int touched = 0u;
    for (unsigned int at = 0u; at < s_hulls_count; at += 1u)
    {
        unsigned int strict = 1u;
        unsigned int level = 1u;
        for (unsigned int point = 0u; point < s_hulls[at].count; point += 1u)
        {
            const embed_i64 side = hull_side(&s_hulls[at], point, x, y);
            strict &= (unsigned int)(side > 0);
            level &= (unsigned int)(side >= 0);
        }
        within += strict;
        touched += level;
    }
    return (outline_holds(x, y) != 0u) ? ((within <= 1u) && (touched >= 1u)) : (touched == 0u);
}

static void sweep_checked(void)
{
    static const embed_i32 middles[] = {-20, -20, 20, -20, 20, 20, -20, 20};
    unsigned int wrong = 0u;
    unsigned int misplaced = 0u;
    for (unsigned int round = 0u; round < CHECK_ROUNDS; round += 1u)
    {
        outline_cleared();
        star_added(0, 0, 12u + (next_number() % 40u), 60, 200);
        const unsigned int holes = next_number() % 5u;
        for (unsigned int hole = 0u; hole < holes; hole += 1u)
        {
            star_added(middles[2u * hole], middles[(2u * hole) + 1u], 3u + (next_number() % 6u), 6, 19);
        }
        wrong += split_right(round % 2u) ? 0u : 1u;
        for (unsigned int place = 0u; place < CHECK_PLACES; place += 1u)
        {
            const embed_i64 x = (embed_i64)CHECK_PIXELS(number_between(-200, 200)) + 21845;
            const embed_i64 y = (embed_i64)CHECK_PIXELS(number_between(-200, 200)) + 13107;
            misplaced += place_right(x, y) ? 0u : 1u;
        }
    }
    cli_check(wrong == 0u, "600 outlines with up to 4 holes give convex hulls with their areas");
    cli_check(misplaced == 0u, "a place inside such an outline is in one hull, and a place outside is in none");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    corner_checked();
    delaunay_checked();
    near_points_checked();
    holes_checked();
    refusals_checked();
    sweep_checked();
    return cli_on_check();
}
