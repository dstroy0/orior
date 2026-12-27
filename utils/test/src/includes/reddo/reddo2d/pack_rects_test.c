// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pack_rects_test.c: the check of the boxes on pages. After each pack, no two boxes are nearer than the padding.
// Each box is inside the edges of its page, and each page follows the rules of the settings.
//
// A turned box fits where an upright one does not. Boxes past one page go on the next page. A grid puts each box in a
// cell of one size. A box past the most size and a size out of its range are refusals
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/pack_rects.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_BOXES 400u

static Reddo2dPackRect s_rects[CHECK_BOXES];
static Reddo2dPackPage s_pages[CHECK_BOXES];
static unsigned int s_pages_count;
static unsigned int s_refused;

// the settings of the packer with a page of `most` pixels at most and a padding of 2
static Reddo2dPackSettings settings_of(double most)
{
    return (Reddo2dPackSettings){
        .rotation = 1u, .least = {16.0, 16.0}, .most = {most, most}, .padding = {2.0, 2.0}, .edge_padding = 1u};
}

// `count` boxes of many sizes, up to `side` pixels across and down
static void boxes_begun(unsigned int count, unsigned int side)
{
    unsigned int seed = 12345u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seed = (seed * 1103515245u) + 12345u;
        const unsigned int width = 1u + ((seed >> 16u) % side);
        seed = (seed * 1103515245u) + 12345u;
        s_rects[at] = (Reddo2dPackRect){.width = width, .height = 1u + ((seed >> 16u) % side)};
    }
}

static unsigned int packed(const Reddo2dPackSettings *settings, unsigned int count)
{
    return EMBED_CALL(reddo2d_pack_rects.put, Reddo2dPackRectsCfg, .settings_read = settings, .rects = s_rects,
                      .count = count, .pages = s_pages, .pages_out = &s_pages_count, .refused_out = &s_refused,
                      .owner = g_view_owner);
}

// the pixels of the box `rect` across and down on its page
static unsigned int across_of(const Reddo2dPackRect *rect)
{
    return (rect->turned != 0u) ? rect->height : rect->width;
}
static unsigned int down_of(const Reddo2dPackRect *rect)
{
    return (rect->turned != 0u) ? rect->width : rect->height;
}

// The boxes that are outside of the edges of their page, or nearer to another box than `padding`
static unsigned int boxes_wrong(unsigned int count, unsigned int padding, unsigned int edge)
{
    unsigned int wrong = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const Reddo2dPackRect *const one = &s_rects[at];
        const int inside = (one->page < s_pages_count) && (one->x >= edge) && (one->y >= edge) &&
                           ((one->x + across_of(one) + edge) <= s_pages[one->page].width) &&
                           ((one->y + down_of(one) + edge) <= s_pages[one->page].height);
        wrong += inside ? 0u : 1u;
        for (unsigned int next = at + 1u; next < count; next += 1u)
        {
            const Reddo2dPackRect *const other = &s_rects[next];
            const int apart = (one->page != other->page) || ((one->x + across_of(one) + padding) <= other->x) ||
                              ((other->x + across_of(other) + padding) <= one->x) ||
                              ((one->y + down_of(one) + padding) <= other->y) ||
                              ((other->y + down_of(other) + padding) <= one->y);
            wrong += apart ? 0u : 1u;
        }
    }
    return wrong;
}

static void pages_checked(void)
{
    Reddo2dPackSettings settings = settings_of(2048.0);
    boxes_begun(CHECK_BOXES, 60u);
    cli_check((packed(&settings, CHECK_BOXES) == REDDO2D_READ) && (s_pages_count == 1u) &&
                  (boxes_wrong(CHECK_BOXES, 2u, 2u) == 0u),
              "boxes go on one page with their padding");
    unsigned long long pixels = 0ULL;
    for (unsigned int at = 0u; at < CHECK_BOXES; at += 1u)
    {
        pixels += (unsigned long long)(s_rects[at].width + 2u) * (s_rects[at].height + 2u);
    }
    const unsigned long long page = (unsigned long long)s_pages[0].width * s_pages[0].height;
    cli_check((page * 9ULL) <= (pixels * 10ULL), "the boxes and their padding fill 9 of 10 pixels of the page");
    settings.fast = 1u;
    cli_check((packed(&settings, CHECK_BOXES) == REDDO2D_READ) && (boxes_wrong(CHECK_BOXES, 2u, 2u) == 0u) &&
                  (((unsigned long long)s_pages[0].width * s_pages[0].height) >= page),
              "Fast packs the boxes too, on a page that is not smaller");
    settings = settings_of(256.0);
    cli_check((packed(&settings, CHECK_BOXES) == REDDO2D_READ) && (s_pages_count > 5u) &&
                  (boxes_wrong(CHECK_BOXES, 2u, 2u) == 0u) && (s_pages[0].width <= 256u) && (s_pages[0].height <= 256u),
              "boxes past one page go on the next pages");
    cli_check((packed(&settings, 0u) == REDDO2D_READ) && (s_pages_count == 0u), "no box gives no page");
}

static void rules_checked(void)
{
    Reddo2dPackSettings settings = settings_of(1000.0);
    boxes_begun(100u, 50u);
    settings.power_of_two = 1u;
    cli_check((packed(&settings, 100u) == REDDO2D_READ) && (boxes_wrong(100u, 2u, 2u) == 0u) &&
                  ((s_pages[0].width & (s_pages[0].width - 1u)) == 0u) &&
                  ((s_pages[0].height & (s_pages[0].height - 1u)) == 0u) && (s_pages[0].width <= 512u),
              "Power of two gives each side a power of two");
    settings.power_of_two = 0u;
    settings.multiple_of_four = 1u;
    settings.edge_padding = 0u;
    cli_check((packed(&settings, 100u) == REDDO2D_READ) && (boxes_wrong(100u, 2u, 0u) == 0u) &&
                  ((s_pages[0].width % 4u) == 0u) && ((s_pages[0].height % 4u) == 0u),
              "Divisible by 4 gives sides that 4 divides, and no Edge padding puts boxes at the edges");
    settings = settings_of(1000.0);
    settings.square = 1u;
    cli_check((packed(&settings, 100u) == REDDO2D_READ) && (boxes_wrong(100u, 2u, 2u) == 0u) &&
                  (s_pages[0].width == s_pages[0].height),
              "Square gives two equal sides");
    settings = settings_of(1000.0);
    settings.least[0] = 700.0;
    s_rects[0] = (Reddo2dPackRect){.width = 10u, .height = 10u};
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (s_pages[0].width == 700u) && (s_pages[0].height == 16u) &&
                  (s_rects[0].x == 2u) && (s_rects[0].y == 2u),
              "a page has its least size");
    settings = settings_of(100.0);
    settings.duplicate_padding = 1u;
    s_rects[0] = (Reddo2dPackRect){.width = 98u, .height = 98u};
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (s_rects[0].x == 1u) && (s_pages[0].width == 100u),
              "with Duplicate padding, an edge has half of the padding");
}

static void turns_checked(void)
{
    Reddo2dPackSettings settings = settings_of(100.0);
    settings.most[0] = 200.0;
    s_rects[0] = (Reddo2dPackRect){.width = 20u, .height = 150u};
    cli_check((packed(&settings, 1u) == REDDO2D_READ) && (s_rects[0].turned == 1u) && (s_pages[0].width == 154u),
              "a box that fits turned alone turns");
    settings.rotation = 0u;
    cli_check((packed(&settings, 1u) == REDDO2D_TOO_LARGE) && (s_refused == 0u) && (s_pages_count == 0u),
              "with no Rotation, that box is a refusal");
}

static void grid_checked(void)
{
    Reddo2dPackSettings settings = settings_of(100.0);
    settings.packing = REDDO2D_PACKING_GRID;
    boxes_begun(30u, 18u);
    s_rects[4] = (Reddo2dPackRect){.width = 18u, .height = 18u};
    cli_check((packed(&settings, 30u) == REDDO2D_READ) && (s_pages_count == 2u) && (boxes_wrong(30u, 2u, 2u) == 0u),
              "a grid with no room for each cell goes on to a page more");
    unsigned int wrong = 0u;
    for (unsigned int at = 0u; at < 30u; at += 1u)
    {
        wrong += (((s_rects[at].x - 2u) % 20u) != 0u) || (((s_rects[at].y - 2u) % 20u) != 0u) ? 1u : 0u;
        wrong += s_rects[at].turned;
    }
    cli_check(wrong == 0u, "each box of a grid is at the corner of its cell");
}

static void refused_checked(void)
{
    Reddo2dPackSettings settings = settings_of(100.0);
    boxes_begun(3u, 20u);
    s_rects[2].width = 97u;
    cli_check((packed(&settings, 3u) == REDDO2D_TOO_LARGE) && (s_refused == 2u),
              "a box past the most size with its edges is a refusal at its place");
    s_rects[2].width = 0u;
    cli_check((packed(&settings, 3u) == REDDO2D_RANGE) && (s_refused == 2u), "a box with no width is a refusal");
    boxes_begun(3u, 20u);
    settings.least[1] = 101.0;
    cli_check(packed(&settings, 3u) == REDDO2D_RANGE, "a least size past the most size is a refusal");
    settings = settings_of((double)REDDO2D_PNG_SIDE + 1.0);
    cli_check(packed(&settings, 3u) == REDDO2D_RANGE, "a size past the most side of a file is a refusal");
    settings = settings_of(100.0);
    settings.least[0] = 70.0;
    settings.power_of_two = 1u;
    cli_check(packed(&settings, 3u) == REDDO2D_RANGE, "no power of two from 70 to 100 is a refusal");
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    (void)pool_made(POOL_BYTES);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    pages_checked();
    rules_checked();
    turns_checked();
    grid_checked();
    refused_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack goes back, after a refusal too");
    return cli_on_check();
}
