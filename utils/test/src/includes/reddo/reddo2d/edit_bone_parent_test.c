// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_bone_parent_test.c: the check of Set Parent of a bone. Each case gives the bone, its new parent, and the whole
// text that the move must give. The new text must read, with the bone at the line of the call. The bone must have the
// same matrix in the world before and after the move
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
// the round of a place in a text is a hundredth, and a matrix of the check differs by less than this
#define CHECK_NEAR 0.02f
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The arm has a child bone before the body, and one after it. A `slot`, a placeholder, two constraints, a weight, a
// skin and the keys name the arm or a thing under it. The `slot` root.armor only begins as the arm does
static const char s_text[] = "skeleton t\n"
                             "bone root\n"
                             "bone root.arm x 10\n"
                             "; a note between two bones\n"
                             "bone root.arm.hand x 5 color ff0000ff\n"
                             "bone root.body x 2 rotation 90\n"
                             "bone root.arm.tip x 1\n"
                             "slot root.arm.sleeve attachment sleeve\n"
                             "placeholder root.arm.sleeve.hair\n"
                             "slot root.armor attachment cut\n"
                             "ik root.grab bones root.arm.hand target root.body\n"
                             "transform root.arm.pull bones root.arm.tip target root.arm\n"
                             "skin default\n"
                             "attachment root.arm.sleeve.sleeve region width 4 height 4 path root.arm.png\n"
                             "attachment root.armor.cut clipping end root.arm.sleeve\n"
                             "vertices 0 0 4 0 0 4\n"
                             "end\n"
                             "attachment root.armor.rope path\n"
                             "vertices 1 root.arm.hand 0 0 1 2 root.body 4 0 0.5 root.arm 4 0 0.5\n"
                             "vertices 1 root 0 1 1 1 root 0 2 1 1 root 0 3 1 1 root.arm 0 4 1\n"
                             "end\n"
                             "end\n"
                             "skin girl bones root.arm root.arm.hand transform root.arm.pull\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.arm.rotate(deg 20)\n"
                             "root.arm.sleeve.attachment(sleeve)\n"
                             "root.armor.attachment()\n"
                             "root.arm.pull.mix(1 1 1 1 1 1)\n"
                             "end\n";
static const char s_moved[] = "skeleton t\n"
                              "bone root\n"
                              "; a note between two bones\n"
                              "bone root.body x 2 rotation 90\n"
                              "bone root.body.arm x 0 y -8 rotation -90\n"
                              "bone root.body.arm.hand x 5 color ff0000ff\n"
                              "bone root.body.arm.tip x 1\n"
                              "slot root.body.arm.sleeve attachment sleeve\n"
                              "placeholder root.body.arm.sleeve.hair\n"
                              "slot root.armor attachment cut\n"
                              "ik root.grab bones root.body.arm.hand target root.body\n"
                              "transform root.body.arm.pull bones root.body.arm.tip target root.body.arm\n"
                              "skin default\n"
                              "attachment root.body.arm.sleeve.sleeve region width 4 height 4 path root.arm.png\n"
                              "attachment root.armor.cut clipping end root.body.arm.sleeve\n"
                              "vertices 0 0 4 0 0 4\n"
                              "end\n"
                              "attachment root.armor.rope path\n"
                              "vertices 1 root.body.arm.hand 0 0 1 2 root.body 4 0 0.5 root.body.arm 4 0 0.5\n"
                              "vertices 1 root 0 1 1 1 root 0 2 1 1 root 0 3 1 1 root.body.arm 0 4 1\n"
                              "end\n"
                              "end\n"
                              "skin girl bones root.body.arm root.body.arm.hand transform root.body.arm.pull\n"
                              "end\n"
                              "animation bend\n"
                              "time 0\n"
                              "root.body.arm.rotate(deg 20)\n"
                              "root.body.arm.sleeve.attachment(sleeve)\n"
                              "root.armor.attachment()\n"
                              "root.body.arm.pull.mix(1 1 1 1 1 1)\n"
                              "end\n";

// A bone that stands after its new parent keeps its line. The `slot` has the name, and thus the bone takes a number.
// The last line has no line end
static const char s_named[] = "skeleton t\n"
                              "bone root scaleX 2\n"
                              "slot root.hand\n"
                              "bone root.arm x 3 y 1 rotation 30\n"
                              "  bone root.arm.hand x 5 shearY 10";
static const char s_numbered[] = "skeleton t\n"
                                 "bone root scaleX 2\n"
                                 "slot root.hand\n"
                                 "bone root.arm x 3 y 1 rotation 30\n"
                                 "  bone root.hand2 x 7.33 shearY 10 y 3.5 rotation 30\n";

// the `length` bytes of `text` read into the skeleton of the check: 1 where they read whole
static int text_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > sizeof(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the byte of the start of the line `line` from 1 of the `length` bytes at `text`, the end of the text for 0
static size_t line_byte(const char *text, size_t length, unsigned int line)
{
    size_t at = (line != 0u) ? 0u : length;
    for (unsigned int step = 1u; step < line; step += 1u)
    {
        const char *const end = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        at = (end != NULL) ? ((size_t)(end - text) + 1u) : length;
    }
    return at;
}

// the place of the record `name` in its table, or REDDO2D_NONE
static unsigned int place_of(const char *name)
{
    const unsigned int code =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = name);
    return (code != REDDO2D_NONE) ? REDDO2D_SKELETON_INDEX(code) : REDDO2D_NONE;
}

// the matrix of the bone `bone` of the skeleton of the check in its setup pose, with its place, into `matrix`
static void matrix_read(unsigned int bone, float *matrix)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const Reddo2dPoseBone *const posed = &s_pose.bones[bone];
    const float own[6] = {posed->a, posed->b, posed->c, posed->d, posed->world_x, posed->world_y};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = matrix, .src = own, .bytes = sizeof(own));
}

// The bone `bone` of `text` moved under the bone `parent`. 1 where the text changes to `whole`, which reads with the
// bone `name` at the line of the call, and the bone keeps its matrix. The new text goes to the log of a failed case
static int parented(const char *text, size_t length, const char *bone, const char *parent, const char *whole,
                    const char *name)
{
    static char s_put[CHECK_TEXT];
    static char s_new[CHECK_TEXT];
    VerbaLinea out = mmgr_line_over(s_put, sizeof(s_put));
    unsigned int places[2] = {REDDO2D_NONE, REDDO2D_NONE};
    unsigned int line = 0u;
    char named[REDDO2D_CHAIN_BYTES] = {0};
    // a text of the check is a few hundred bytes
    const unsigned int size = (unsigned int)length;
    if (!text_read(text, size))
    {
        cli_check(0, "the text of the case reads");
        return 0;
    }
    float before[6];
    float after[6];
    const unsigned int from = place_of(bone);
    matrix_read(from, before);
    if (!EMBED_CALL(reddo2d_edit_bone.parented, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .poses = &s_pose,
                    .text = text, .length = size, .bone = from, .parent = place_of(parent), .out = &out,
                    .places_out = places, .lines_out = &line, .name_out = named, .owner = g_view_owner))
    {
        return 0;
    }
    VerbaLinea joined = mmgr_line_over(s_new, sizeof(s_new));
    const size_t rest = line_byte(text, length, places[1]);
    (void)mmgr_line_put_n(&joined, text, line_byte(text, length, places[0]));
    (void)mmgr_line_put_n(&joined, s_put, out.at);
    (void)mmgr_line_put_n(&joined, text + rest, length - rest);
    const int same =
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_new, .other = whole, .cap = sizeof(s_new)) != EMBED_FALSE;
    if (!same)
    {
        cli_check(0, s_new);
    }
    const int reads = text_read(s_new, (unsigned int)joined.at);
    const unsigned int made = reads ? place_of(name) : REDDO2D_NONE;
    if (made == REDDO2D_NONE)
    {
        return 0;
    }
    matrix_read(made, after);
    int kept = 1;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        kept = kept && (arith_abs_f32(after[at] - before[at]) < CHECK_NEAR);
    }
    return same && kept && (s_skeleton.bones[made].line == line) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = named, .other = name, .cap = sizeof(named)) != EMBED_FALSE);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(parented(s_text, sizeof(s_text) - 1u, "root.arm", "root.body", s_moved, "root.body.arm"),
              "a bone goes after its new parent with its child bones, and what names them follows");
    cli_check(parented(s_named, sizeof(s_named) - 1u, "root.arm.hand", "root", s_numbered, "root.hand2"),
              "a bone after its new parent keeps its line, and a name that is taken gets a number");
    cli_check(!parented(s_text, sizeof(s_text) - 1u, "root", "root.body", s_text, "root"), "a root takes no parent");
    cli_check(!parented(s_text, sizeof(s_text) - 1u, "root.arm", "root.arm.hand", s_text, "root.arm"),
              "a bone does not go under its own child bone");
    cli_check(!parented(s_text, sizeof(s_text) - 1u, "root.arm", "root.arm", s_text, "root.arm"),
              "a bone does not go under itself");
    cli_check(!parented(s_text, sizeof(s_text) - 1u, "root.arm", "root", s_text, "root.arm"),
              "a bone under its own parent stays as it is");
    return cli_on_check();
}
