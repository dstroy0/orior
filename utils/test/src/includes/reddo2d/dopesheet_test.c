// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_test.c: the check of the Dopesheet of an animation. The animation keys two bones and an event at the fps of
// 10. The overview holds each key, and a row of each record follows it in the order of the tables. An expanded bone
// has a row of each of its timelines under it. Each key stands at its frame with its curve and its line. A table with
// too little room holds what fits, and says so
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo2d/dopesheet.h"
#include "../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// The skeleton of the check. The keys of hero stand at the frames 0 and 2, and the second key of its rotate has the
// stepped curve. The key of arm stands at the frame 0, and the key of the event at the frame 5
static const char s_text[] = "skeleton d\n"
                             "fps 10\n"
                             "bone hero\n"
                             "bone hero.arm\n"
                             "slot hero.body\n"
                             "event step\n"
                             "animation walk\n"
                             "time 0\n"
                             "hero.rotate(deg 0)\n"
                             "hero.arm.rotate(deg 0)\n"
                             "time 0.2 curve stepped\n"
                             "hero.rotate(deg 10)\n"
                             "hero.translate(px 1 2)\n"
                             "time 0.5\n"
                             "event step\n"
                             "end\n";

// A row that the Dopesheet must give: its kind, its name, its count of keys, and its line
typedef struct
{
    unsigned int kind;
    const char *name;
    unsigned int keys;
    unsigned int line;
} DopesheetRequired;

// the text of the check read into the skeleton of the check: 1 where it reads whole
static int skeleton_read(void)
{
    Reddo2dSkeletonCounts counts;
    const unsigned int length = (unsigned int)(sizeof(s_text) - 1u);
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_cli_view_owner, .line_out = &line) == REDDO2D_READ;
}

// each of the `count` rows of `rows` against the rows that the Dopesheet must give
static int rows_match(const Reddo2dDopesheetRow *rows, const DopesheetRequired *required, unsigned int count)
{
    int matched = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const name = EMBED_CALL(reddo2d_dopesheet.name, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                            .animation = 0u, .row = &rows[at]);
        matched &=
            (rows[at].kind == required[at].kind) && (rows[at].keys == required[at].keys) &&
            (rows[at].line == required[at].line) &&
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = required[at].name, .cap = REDDO2D_CHAIN_BYTES);
    }
    return matched;
}

// the Dopesheet of the walk with the places at `expanded`, at the room of `rows_room` rows. The answer is that of the
// call
static unsigned int made(Reddo2dDopesheetRow *rows, unsigned int rows_room, Reddo2dDopesheetKey *keys,
                         const unsigned int *expanded, unsigned int expansions, unsigned int *rows_count,
                         unsigned int *keys_count)
{
    return EMBED_CALL(reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                      .expanded = expanded, .expansions = expansions, .rows_out = rows, .rows_room = rows_room,
                      .keys_out = keys, .keys_room = 16u, .rows_count_out = rows_count, .keys_count_out = keys_count,
                      .owner = g_cli_view_owner);
}

static void dopesheet_checked(void)
{
    Reddo2dDopesheetRow rows[8];
    Reddo2dDopesheetKey keys[16];
    unsigned int rows_count = 0u;
    unsigned int keys_count = 0u;
    cli_check(skeleton_read(), "the skeleton of the check reads whole");
    static const DopesheetRequired s_collapsed[4] = {{REDDO2D_DOPESHEET_OVERVIEW, "walk", 5u, 7u},
                                                     {REDDO2D_DOPESHEET_RECORD, "hero", 3u, 3u},
                                                     {REDDO2D_DOPESHEET_RECORD, "arm", 1u, 4u},
                                                     {REDDO2D_DOPESHEET_RECORD, "step", 1u, 6u}};
    cli_check((made(rows, 8u, keys, NULL, 0u, &rows_count, &keys_count) == REDDO2D_READ) && (rows_count == 4u) &&
                  (keys_count == 10u) && rows_match(rows, s_collapsed, 4u),
              "the overview holds each key, and the row of each record follows it in the order of the tables");
    const Reddo2dDopesheetKey *const hero = &keys[rows[1].first];
    cli_check((hero[0].frame == 0u) && (hero[0].line == 9u) && (hero[0].curve == REDDO2D_CURVE_LINEAR) &&
                  (hero[1].frame == 2u) && (hero[1].line == 12u) && (hero[1].curve == REDDO2D_CURVE_STEPPED) &&
                  (hero[2].frame == 2u) && (hero[2].line == 13u) && (keys[rows[3].first].frame == 5u),
              "each key stands at its frame, with its curve and its line");
    const unsigned int expanded[1] = {(REDDO2D_SKELETON_BONE << 24u) | 0u};
    static const DopesheetRequired s_expanded[6] = {
        {REDDO2D_DOPESHEET_OVERVIEW, "walk", 5u, 7u},   {REDDO2D_DOPESHEET_RECORD, "hero", 3u, 3u},
        {REDDO2D_DOPESHEET_TIMELINE, "rotate", 2u, 9u}, {REDDO2D_DOPESHEET_TIMELINE, "translate", 1u, 13u},
        {REDDO2D_DOPESHEET_RECORD, "arm", 1u, 4u},      {REDDO2D_DOPESHEET_RECORD, "step", 1u, 6u}};
    cli_check((made(rows, 8u, keys, expanded, 1u, &rows_count, &keys_count) == REDDO2D_READ) && (rows_count == 6u) &&
                  (keys_count == 13u) && rows_match(rows, s_expanded, 6u) && (rows[1].expanded == 1u) &&
                  (rows[4].expanded == 0u),
              "an expanded bone has a row of each of its timelines under it");
    cli_check((made(rows, 2u, keys, NULL, 0u, &rows_count, &keys_count) == REDDO2D_TABLE_FULL) && (rows_count == 2u) &&
                  rows_match(rows, s_collapsed, 2u),
              "a table with too little room holds the rows that fit, and says so");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    dopesheet_checked();
    return cli_on_check();
}
