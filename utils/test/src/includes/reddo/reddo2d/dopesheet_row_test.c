// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_row_test.c: the check of the rows of the Dopesheet that go under a bone. The keys of a `slot`, of its
// attachments and of a constraint go under their bone, each with its own row. An event and the draw order come last,
// and the caller can give the order of the bones
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet_row.h"
#include "../../../ui/cli/cli_check.h"

#include "cellularum_laboro/cellularum_laboro.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 17u)
#define CHECK_ROWS 32u
#define CHECK_KEYS 64u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dDopesheetRow s_rows[CHECK_ROWS];
static Reddo2dDopesheetKey s_keys[CHECK_KEYS];

static const char s_text[] = "skeleton r\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.arm x 5\n"
                             "bone root.goal x 9\n"
                             "slot root.face/mouth\n"
                             "skin default\n"
                             "attachment root.face/mouth.lips boundingbox\n"
                             "vertices 0 0 1 0 2 0\n"
                             "vertices 3 0 4 0 5 0\n"
                             "end\n"
                             "attachment root.face/mouth.teeth boundingbox\n"
                             "vertices 0 0 1 0 2 0\n"
                             "vertices 3 0 4 0 5 0\n"
                             "end\n"
                             "end\n"
                             "ik reach target root.goal bones root.arm\n"
                             "physics sway bone root windGlobal true\n"
                             "event step\n"
                             "animation talk\n"
                             "time 0\n"
                             "root.rotate(deg 0)\n"
                             "root.arm.translatex(px 1)\n"
                             "root.face/mouth.attachment(lips)\n"
                             "root.face/mouth.deform(teeth)\n"
                             "vertices 1\n"
                             "root.face/mouth.deform(lips)\n"
                             "vertices 1\n"
                             "reach.mix(0.5)\n"
                             "physics wind(1)\n"
                             "physics reset\n"
                             "event step\n"
                             "time 1\n"
                             "root.rotate(deg 9)\n"
                             "end\n";

// a row that the Dopesheet must give: the words, the whole name of its item, and its count of keys
typedef struct
{
    const char *name;
    const char *whole;
    unsigned int keys;
} RowRequired;

static int skeleton_read(unsigned int *line)
{
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    Reddo2dSkeletonCounts counts;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = line) == REDDO2D_READ;
}

// the rows of the animation with each bone expanded, in the order of `ranks`. The answer is their count, 0 for none
static unsigned int rows_made(const unsigned int *ranks)
{
    const unsigned int expanded[4] = {REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 0u),
                                      REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u),
                                      REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 2u), REDDO2D_DOPESHEET_EVERY};
    unsigned int rows = 0u;
    unsigned int keys = 0u;
    const unsigned int answer = EMBED_CALL(
        reddo2d_dopesheet.made, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u, .ranks_read = ranks,
        .expanded = expanded, .expansions = 4u, .rows_out = s_rows, .rows_room = CHECK_ROWS, .keys_out = s_keys,
        .keys_room = CHECK_KEYS, .rows_count_out = &rows, .keys_count_out = &keys, .owner = g_view_owner);
    return (answer == REDDO2D_READ) ? rows : 0u;
}

// 1 where the row `at` has the words, the item and the keys of `required`
static int row_matches(unsigned int at, const RowRequired *required)
{
    char name[REDDO2D_CHAIN_BYTES];
    char whole[REDDO2D_CHAIN_BYTES];
    VerbaLinea words = mmgr_line_over(name, EMBED_SIZEOF(name));
    VerbaLinea item = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    EMBED_CALL(reddo2d_dopesheet_row.named, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton, .row = &s_rows[at],
               .out = &words);
    EMBED_CALL(reddo2d_dopesheet_row.whole, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton, .row = &s_rows[at],
               .out = &item);
    (void)mmgr_line_finish(&words);
    (void)mmgr_line_finish(&item);
    return (s_rows[at].keys == required->keys) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = name, .other = required->name, .cap = REDDO2D_CHAIN_BYTES) &&
           EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = whole, .other = required->whole, .cap = REDDO2D_CHAIN_BYTES);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(1u << 26u);
    unsigned int line = 0u;
    cli_check(skeleton_read(&line) && (line == 0u), "the skeleton of the check reads");
    static const RowRequired s_required[] = {
        {"talk", "", 10u},
        {"root", "root", 4u},
        {"Rotate", "root", 2u},
        {"Attach: face/mouth", "root.face/mouth", 1u},
        {"Deform: face/mouth: lips", "root.face/mouth lips default", 1u},
        {"Deform: face/mouth: teeth", "root.face/mouth teeth default", 1u},
        {"arm", "root.arm", 2u},
        {"Translate X", "root.arm", 1u},
        {"IK: reach", "reach", 1u},
        {"step", "step", 1u},
        {"Global physics", "Global physics", 2u},
        {"Wind: Global physics", "Global physics", 1u},
        {"Reset: Global physics", "Global physics", 1u},
    };
    const unsigned int count = (unsigned int)(EMBED_SIZEOF(s_required) / EMBED_SIZEOF(s_required[0]));
    int matched = rows_made(EMBED_NULL) == count;
    for (unsigned int at = 0u; matched && (at < count); at += 1u)
    {
        matched = row_matches(at, &s_required[at]);
        cli_check(matched, s_required[at].name);
    }
    cli_check(matched, "a slot, its attachments and a constraint have their rows under their bone");
    cli_check((EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton,
                          .row = &s_rows[5]) == 12u) &&
                  (EMBED_CALL(reddo2d_dopesheet_row.line, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton,
                              .row = &s_rows[8]) == 17u),
              "the item of a row has the line of its attachment or of its constraint");
    unsigned int ranks[REDDO2D_BONES];
    for (unsigned int bone = 0u; bone < REDDO2D_BONES; bone += 1u)
    {
        // the last bone comes first
        ranks[bone] = REDDO2D_BONES - bone;
    }
    cli_check((rows_made(ranks) == count) && row_matches(1u, &s_required[6]) && row_matches(4u, &s_required[1]) &&
                  row_matches(9u, &s_required[9]),
              "the bones go in the order that the caller gives, and the event stays after them");
    cli_check((EMBED_CALL(reddo2d_dopesheet_row.found, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton,
                          .name = "Global physics") == REDDO2D_DOPESHEET_EVERY) &&
                  (EMBED_CALL(reddo2d_dopesheet_row.found, Reddo2dDopesheetRowCfg, .skeleton_read = &s_skeleton,
                              .name = "root.arm") == REDDO2D_SKELETON_PLACE(REDDO2D_SKELETON_BONE, 1u)),
              "a record is found again by its whole name");
    return cli_on_check();
}
