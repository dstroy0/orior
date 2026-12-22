// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_layout_check.c: the rows of theory/noise_catalog/NoiseCatalog/Layout.lean on the C of the bands. This file writes
// bandAt of the Lean again from its text. Each band of kcr_context_bands must equal it. The bands must cover each value
// of the plane one time. The parent of each value must lie in a band before its own.
//
//     utils/test/includes/codecs/kcr/kcr_layout_check.sh
#include "../../../../../includes/codecs/kcr/kcr_strip.h"
#include "../../../../../includes/codecs/tower/tower_lifting.h"
#include "../../../../../includes/platform/platform.h"

#define CHECK_VALUES 70000u
#define CHECK_BANDS 1024u
#define CHECK_SIDE 9ULL

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x9E3779B97F4A7C15ULL;
static KcrBand s_bands[CHECK_BANDS];
static KcrStrip s_strips[CHECK_BANDS * 4u];
// the order of the band that holds each value, plus 1, and 0 for a value with no band yet
static unsigned int s_owner[CHECK_VALUES];

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

// halved of Tower.lean: the extent `value` after `floors` floors
static unsigned long long check_halved(unsigned long long value, unsigned int floors)
{
    for (unsigned int floor = 0u; floor < floors; floor += 1u)
    {
        value = (value + 1ULL) / 2ULL;
    }
    return value;
}

// Split of Layout.lean: whether the floor `floors` up splits each axis that the mask names
static int check_split(const unsigned long long extent[4], unsigned int floors, unsigned int mask)
{
    int split = (mask != 0u) && (mask < 16u);
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        split = split && ((((mask >> axis) & 1u) == 0u) || (check_halved(extent[axis], floors) >= 2ULL));
    }
    return split;
}

// origin and size of Layout.lean on each axis of the floor `floors` up
static int check_sides(const unsigned long long extent[4], unsigned int floors, unsigned int mask,
                       const unsigned long long origin[4], const unsigned long long size[4])
{
    int same = 1;
    for (unsigned int axis = 0u; axis < 4u; axis += 1u)
    {
        const unsigned long long side = check_halved(extent[axis], floors);
        const unsigned long long half = (side + 1ULL) / 2ULL;
        const int high = ((mask >> axis) & 1u) != 0u;
        same = same && (origin[axis] == (high ? half : 0ULL)) && (size[axis] == (high ? (side / 2ULL) : half));
    }
    return same;
}

// bandAt of Layout.lean: whether `band` is the band `mask` of floor `level` over `floors` floors
static int check_band(const unsigned long long extent[4], unsigned int floors, unsigned int level, unsigned int mask,
                      const KcrBand *band)
{
    int same = (band->level == level);
    if (level == (floors + 1u))
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            same = same && (band->origin[axis] == 0ULL) && (band->size[axis] == check_halved(extent[axis], floors));
        }
        return same && (band->class_at == 32u) && (band->parent_ok == 0);
    }
    const unsigned int orient =
        (((mask & 3u) != 0u) ? 4u : 0u) + (((mask & 4u) != 0u) ? 2u : 0u) + (((mask & 8u) != 0u) ? 1u : 0u);
    const unsigned int class_at = ((((level - 1u) < 4u) ? (level - 1u) : 4u) * 8u) + orient;
    const int parent = (level < floors) && check_split(extent, level, mask);
    same = same && check_sides(extent, level - 1u, mask, band->origin, band->size) && (band->class_at == class_at) &&
           ((band->parent_ok != 0) == (parent != 0));
    return same && (!parent || check_sides(extent, level, mask, band->parent_origin, band->parent_size));
}

// bands_cover, bands_apart and parent_coded on the band `band`, the one at `order` of the walk
static int check_values(const unsigned long long stride[4], const KcrBand *band, unsigned int order)
{
    int holds = 1;
    const unsigned long long rows = band->size[0] * band->size[1] * band->size[2];
    for (unsigned long long row = 0ULL; holds && (row < rows); row += 1ULL)
    {
        KcrStripRow found;
        kcr_strip_row_found(stride, band, row, &found);
        for (unsigned long long x = 0ULL; holds && (x < band->size[3]); x += 1ULL)
        {
            holds = (s_owner[found.start + x] == 0u);
            s_owner[found.start + x] = order + 1u;
            if (holds && (band->parent_ok != 0))
            {
                const unsigned int owner = s_owner[found.parent_row + kcr_parent_column(band, x)];
                holds = (owner != 0u) && (owner <= order) && (s_bands[owner - 1u].level == (band->level + 1u));
            }
        }
    }
    return holds;
}

// Tests the layout of the plane `extent` over at most `most` floors against the Lean. It tests the bands in their
// order, the values and the parents. It also tests the rounds of each floor's strips
static int check_plane(const unsigned long long extent[4], unsigned int most)
{
    TowerFloors plan;
    tower_floors(extent, &plan);
    const unsigned int floors = (most < plan.count) ? most : plan.count;
    const unsigned int count = kcr_context_bands(extent, most, s_bands, CHECK_BANDS);
    const unsigned long long values = extent[0] * extent[1] * extent[2] * extent[3];
    const unsigned long long stride[4] = {extent[1] * extent[2] * extent[3], extent[2] * extent[3], extent[3], 1ULL};
    int holds = (count <= CHECK_BANDS) && (values <= CHECK_VALUES);
    for (unsigned long long at = 0ULL; holds && (at < values); at += 1ULL)
    {
        s_owner[at] = 0u;
    }
    unsigned int order = 0u;
    for (unsigned int level = floors + 1u; holds && (level != 0u); level -= 1u)
    {
        unsigned long long rounds = 0ULL;
        for (unsigned int mask = 0u; holds && (mask < 16u); mask += 1u)
        {
            const int root = (level == (floors + 1u)) && (mask == 0u);
            if (root || ((level <= floors) && check_split(extent, level - 1u, mask)))
            {
                holds = (order < count) && check_band(extent, floors, level, mask, &s_bands[order]) &&
                        check_values(stride, &s_bands[order], order);
                const unsigned long long *const size = s_bands[order].size;
                const unsigned long long reach = (size[0] * size[1] * size[2]) + ((size[3] - 1ULL) / 64ULL);
                rounds = (reach > rounds) ? reach : rounds;
                order += 1u;
            }
        }
        unsigned long long steps = 0ULL;
        (void)kcr_strips_of_level(s_bands, count, level, s_strips, CHECK_BANDS * 4u, &steps);
        holds = holds && (steps == (rounds * 64ULL));
    }
    holds = holds && (order == count);
    for (unsigned long long at = 0ULL; holds && (at < values); at += 1ULL)
    {
        holds = (s_owner[at] != 0u);
    }
    return holds;
}

// layout_rows of Layout.lean: the seven bands of a plane of 5 by 3 over two floors
static int check_rows(void)
{
    static const unsigned long long rows[7][6] = {
        {0ULL, 0ULL, 2ULL, 1ULL, 32ULL, 0ULL}, {2ULL, 0ULL, 1ULL, 1ULL, 10ULL, 0ULL},
        {0ULL, 1ULL, 2ULL, 1ULL, 9ULL, 0ULL},  {2ULL, 1ULL, 1ULL, 1ULL, 11ULL, 0ULL},
        {3ULL, 0ULL, 2ULL, 2ULL, 2ULL, 1ULL},  {0ULL, 2ULL, 3ULL, 1ULL, 1ULL, 1ULL},
        {3ULL, 2ULL, 2ULL, 1ULL, 3ULL, 1ULL}};
    const unsigned long long extent[4] = {1ULL, 1ULL, 5ULL, 3ULL};
    int same = (kcr_context_bands(extent, 2u, s_bands, CHECK_BANDS) == 7u);
    for (unsigned int at = 0u; same && (at < 7u); at += 1u)
    {
        const KcrBand *const band = &s_bands[at];
        same = (band->origin[2] == rows[at][0]) && (band->origin[3] == rows[at][1]) && (band->size[2] == rows[at][2]) &&
               (band->size[3] == rows[at][3]) && (band->class_at == rows[at][4]) &&
               ((unsigned long long)(band->parent_ok != 0) == rows[at][5]);
    }
    return same;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    check_line("rows", "the seven bands of a plane of 5 by 3 are the Lean's", check_rows());
    int holds = 1;
    unsigned int planes = 0u;
    for (unsigned long long at = 0ULL; holds && (at < (CHECK_SIDE * CHECK_SIDE * CHECK_SIDE * CHECK_SIDE)); at += 1ULL)
    {
        const unsigned long long extent[4] = {1ULL + (at % CHECK_SIDE), 1ULL + ((at / CHECK_SIDE) % CHECK_SIDE),
                                              1ULL + ((at / (CHECK_SIDE * CHECK_SIDE)) % CHECK_SIDE),
                                              1ULL + (at / (CHECK_SIDE * CHECK_SIDE * CHECK_SIDE))};
        for (unsigned int most = 0u; holds && (most <= 4u); most += 1u)
        {
            holds = check_plane(extent, most);
            planes += 1u;
        }
    }
    check_line("small", "each plane of 1 to 9 values an axis over 0 to 4 floors has the Lean's layout",
               holds && (planes == 32805u));
    holds = 1;
    for (unsigned int round = 0u; holds && (round < 600u); round += 1u)
    {
        const unsigned long long word = check_next();
        const unsigned long long t = 1ULL + (word % 5ULL);
        const unsigned long long z = 1ULL + ((word >> 8u) % 4ULL);
        const unsigned long long y = 1ULL + ((word >> 16u) % 60ULL);
        const unsigned long long x = 1ULL + ((word >> 24u) % (CHECK_VALUES / (t * z * y)));
        const unsigned long long extent[4] = {t, z, y, x};
        holds = check_plane(extent, ((word >> 60u) == 0ULL) ? 0u : TOWER_FLOORS_MAX);
    }
    check_line("drawn", "600 planes to 70,000 values over every floor have the Lean's layout", holds);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  kcr_layout_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
