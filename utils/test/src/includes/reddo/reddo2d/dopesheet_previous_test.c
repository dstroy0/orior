// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_previous_test.c: the check of the keys before the named keys, each on its own timeline
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 17u)
#define CHECK_LINES 16u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

static const char s_text[] = "skeleton r\n"
                             "fps 10\n"
                             "bone root\n"
                             "bone root.arm x 5\n"
                             "slot root.a\n"
                             "slot root.b\n"
                             "slot root.c\n"
                             "event step\n"
                             "event clap\n"
                             "animation go\n"
                             "time 0\n"
                             "root.rotate(deg 0)\n"
                             "root.arm.translatex(px 1)\n"
                             "root.arm.translatey(px 1)\n"
                             "root.a.draworder(1)\n"
                             "root.c.draworder(-2)\n"
                             "event step\n"
                             "time 1\n"
                             "root.rotate(deg 5)\n"
                             "root.arm.translatey(px 2)\n"
                             "event clap\n"
                             "time 2\n"
                             "root.rotate(deg 9)\n"
                             "root.arm.translatex(px 3)\n"
                             "root.b.draworder(1)\n"
                             "event step\n"
                             "end\n";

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

// the two lines at `context` name their keys
static int line_named(const void *context, const Reddo2dSkeleton *skeleton, const Reddo2dKey *key)
{
    (void)skeleton;
    const unsigned int *const lines = (const unsigned int *)context;
    return (key->line == lines[0]) || (key->line == lines[1]);
}

// 1 where the keys of the lines `one` and `other` give the keys of the `count` lines at `wanted`, in any order
static int gives(unsigned int one, unsigned int other, const unsigned int *wanted, unsigned int count)
{
    const unsigned int named[2] = {one, other};
    unsigned int lines[CHECK_LINES];
    const unsigned int found =
        EMBED_CALL(reddo2d_dopesheet.previous, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                   .key_kept = line_named, .kept_context = named, .lines_out = lines, .keys_room = CHECK_LINES);
    unsigned int held = 0u;
    for (unsigned int at = 0u; at < found; at += 1u)
    {
        for (unsigned int line = 0u; line < count; line += 1u)
        {
            held += (unsigned int)(lines[at] == wanted[line]);
        }
    }
    return (found == count) && (held == count);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    unsigned int line = 0u;
    const int read = skeleton_read(&line);
    cli_check(read, "the skeleton of the check reads");
    if (!read)
    {
        return cli_on_check();
    }
    cli_check(gives(23u, 0u, (const unsigned int[]){19u}, 1u), "the key before is that of the same timeline");
    cli_check(gives(23u, 19u, (const unsigned int[]){19u, 12u}, 2u), "each named key gives its own key before");
    cli_check(gives(12u, 0u, EMBED_NULL, 0u), "the first key of a timeline has no key before it");
    cli_check(gives(24u, 0u, (const unsigned int[]){13u}, 1u), "a key of X takes no key of Y");
    cli_check(gives(26u, 0u, (const unsigned int[]){17u}, 1u), "a key of an event passes over another event");
    cli_check(gives(21u, 0u, EMBED_NULL, 0u), "the first key of an event takes no key of another event");
    cli_check(gives(25u, 0u, (const unsigned int[]){15u, 16u}, 2u), "the draw order gives each key of the time before");
    cli_check(gives(15u, 0u, EMBED_NULL, 0u), "the keys of one time of the draw order are not before each other");
    unsigned int one = 0u;
    cli_check((EMBED_CALL(reddo2d_dopesheet.previous, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                          .animation = 0u, .key_kept = line_named, .kept_context = (const unsigned int[]){23u, 19u},
                          .lines_out = &one, .keys_room = 1u) == 1u),
              "a full room ends the answer");
    return cli_on_check();
}
