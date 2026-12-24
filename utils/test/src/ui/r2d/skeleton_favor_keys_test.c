// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_favor_keys_test.c: the check of the keys of the Favor slider, over a table of three curves
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/r2d/r2d.h"
#include "../../../../../ui/r2d/skeleton/skeleton_favor_keys.h"
#include "../cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

void r2d_said(const R2dCfg *args)
{
    cli_check(0, args->text);
}

int r2d_refused(const R2dCfg *args)
{
    cli_check(0, args->text);
    return 1;
}

// Three curves: two on show, and one with its dot off. The first has keys at the frames 0, 10 and 20, the second has
// one at 10, and the third has one at 5
static R2dSkeletonGraphRow s_rows[4];
static R2dSkeletonGraphKey s_keys[5];

// the curves with the keys at `picks` selected, one bit for each key
static void curves_made(unsigned int picks)
{
    static const float s_places[5][2] = {{0.0f, 1.0f}, {10.0f, 3.0f}, {20.0f, 9.0f}, {10.0f, 5.0f}, {5.0f, 50.0f}};
    static const unsigned int s_firsts[4] = {0u, 0u, 3u, 4u};
    static const unsigned int s_counts[4] = {0u, 3u, 1u, 1u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_rows[at] = (R2dSkeletonGraphRow){.kind = (at == 0u) ? REDDO2D_DOPESHEET_RECORD : REDDO2D_DOPESHEET_TIMELINE,
                                           .shown = (at != 3u) ? 1u : 0u,
                                           .timeline = REDDO2D_TIMELINE_ROTATE,
                                           .value = at,
                                           .first_key = s_firsts[at],
                                           .keys = s_counts[at],
                                           .rest = {2.0f, 7.0f}};
    }
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_keys[at] = (R2dSkeletonGraphKey){
            .line = 100u + at, .frame = s_places[at][0], .value = s_places[at][1], .selected = (picks >> at) & 1u};
    }
}

static R2dSkeletonFavorKey s_favor[R2D_SKELETON_GRAPH_KEYS];
static R2dSkeletonTake s_take;

// the selected keys of the curves put into the slider with the mode `mode`, with their count as the answer
static unsigned int keyed(unsigned int mode)
{
    return EMBED_CALL(r2d_skeleton_favor_keys.keyed, R2dSkeletonFavorKeysCfg, .rows = s_rows, .rows_count = 4u,
                      .keys = s_keys, .mode = mode, .keys_out = s_favor, .owner = g_view_owner);
}

// 1 where the key `at` of the slider goes from `left` at the left end to `right` at the right end
static int spans(unsigned int at, float left, float right)
{
    const float apart[2] = {s_favor[at].ends[0] - left, s_favor[at].ends[1] - right};
    return (apart[0] < 0.001f) && (apart[0] > -0.001f) && (apart[1] < 0.001f) && (apart[1] > -0.001f);
}

static void modes_checked(void)
{
    curves_made(2u);
    cli_check((keyed(R2D_SKELETON_FAVOR_BLEND) == 1u) && (s_favor[0].line == 101u) && spans(0u, 1.0f, 9.0f),
              "Blend goes to the keys beside the selected key");
    cli_check((keyed(R2D_SKELETON_FAVOR_LINEAR) == 1u) && spans(0u, 1.0f, 5.0f),
              "Linear goes to the line between them");
    cli_check((keyed(R2D_SKELETON_FAVOR_AVERAGE_CURVE) == 1u) && spans(0u, 1.0f, 5.0f),
              "Average (curve) goes to the middle of them");
    cli_check((keyed(R2D_SKELETON_FAVOR_DEFAULT) == 1u) && spans(0u, 4.0f, 2.0f) &&
                  (keyed(R2D_SKELETON_FAVOR_SETUP) == 1u) && spans(0u, -1.0f, 7.0f),
              "Default and Setup go to the values at rest");
    cli_check((keyed(R2D_SKELETON_FAVOR_STORE) == 1u) && spans(0u, 3.0f, 3.0f), "Store with no store moves no key");
    curves_made(1u);
    cli_check((keyed(R2D_SKELETON_FAVOR_BLEND) == 1u) && spans(0u, 1.0f, 3.0f),
              "a key with no key before it stays at the left end");
    curves_made(10u);
    cli_check((keyed(R2D_SKELETON_FAVOR_AVERAGE_FRAME) == 2u) && spans(0u, 2.0f, 4.0f) && spans(1u, 6.0f, 4.0f),
              "Average (frame) goes to the average of the keys of the frame");
    // the keys around the two curves are 1 and 9, and 5 with itself
    cli_check((keyed(R2D_SKELETON_FAVOR_AVERAGE_ALL) == 2u) && spans(0u, 1.0f, 5.0f) && spans(1u, 5.0f, 5.0f),
              "Average (all) goes to the average of the keys around the selection");
    curves_made(16u);
    cli_check(keyed(R2D_SKELETON_FAVOR_BLEND) == 0u, "a key of a curve with its dot off stays out");
}

static void places_checked(void)
{
    curves_made(2u);
    const unsigned int count = keyed(R2D_SKELETON_FAVOR_BLEND);
    R2dSkeletonFavorKeysCfg match = {
        .rows = s_rows, .rows_count = 4u, .keys = s_keys, .favor_read = s_favor, .count = count};
    cli_check(r2d_skeleton_favor_keys.matched(&match), "the keys at the middle match");
    s_keys[1].value = 6.0f;
    cli_check(!r2d_skeleton_favor_keys.matched(&match), "a moved key does not match");
    match.place = 0.5f;
    cli_check(r2d_skeleton_favor_keys.matched(&match), "a key at its place on the slider matches");
    s_keys[2].selected = 1u;
    cli_check(!r2d_skeleton_favor_keys.matched(&match), "a new selected key does not match");

    s_take.count = 0u;
    cli_check(!EMBED_CALL(r2d_skeleton_favor_keys.taken, R2dSkeletonFavorKeysCfg, .take_read = &s_take,
                          .favor = s_favor, .count = count),
              "a take with no such key gives no value");
    s_take.count = 1u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_take.text, .src = "root.arm.rotate(deg 3)\n", .bytes = 23u);
    s_take.length = 23u;
    s_take.entries[0] = (Reddo2dDopesheetEntry){.statement = 101u,
                                                .bytes = 23u,
                                                .lines = 1u,
                                                .timeline = REDDO2D_TIMELINE_ROTATE,
                                                .curves = 1u,
                                                .values = {3.0f}};
    s_favor[0].value = 0u;
    cli_check(EMBED_CALL(r2d_skeleton_favor_keys.taken, R2dSkeletonFavorKeysCfg, .take_read = &s_take, .favor = s_favor,
                         .count = count) &&
                  (s_favor[0].held.bytes == 23u),
              "a take gives the value of its key");
    cli_check(EMBED_CALL(r2d_skeleton_favor_keys.put, R2dSkeletonFavorKeysCfg, .take = &s_take, .favor_read = s_favor,
                         .count = count, .place = 1.0f) &&
                  (s_take.entries[0].values[0] == 9.0f),
              "the right end puts the key on the value after it");
    cli_check(EMBED_CALL(r2d_skeleton_favor_keys.put, R2dSkeletonFavorKeysCfg, .take = &s_take, .favor_read = s_favor,
                         .count = count, .place = -1.0f) &&
                  (s_take.entries[0].values[0] == 1.0f),
              "the left end puts the key on the value before it");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    modes_checked();
    places_checked();
    return cli_on_check();
}
