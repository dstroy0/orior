// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_compensate_test.c: the check of the text of Compensation. A bone turns, and its child bone, its region and its
// vertices keep their places in the world. A mesh takes a turn of its own. The edit asks for the lines of those alone
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../../../../includes/reddo/reddo2d/pose.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

#define CHECK_TEXT 4096u
static double s_cell[PIECES_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_poses[2];
static Reddo2dEditVertices s_vertices;

#define CHECK_KEYS "end\nanimation sway\ntime 0\nroot.arm.rotate(deg 0)\ntime 1\nroot.arm.rotate(deg 5)\nend\n"
#define CHECK_SLOTS                                                                                                    \
    "slot root.arm.body attachment square\nslot root.arm.zone attachment zone\nslot root.face attachment face\n"       \
    "skin default\n"
#define CHECK_HEAD "skeleton rack\nfps 2\nbone root\n"
#define CHECK_SHAPE "rect -2 -2 4 4 color ff0000ff\nend\n"
#define CHECK_LISTS "uvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"

static const char s_rack[] = CHECK_HEAD "bone root.arm x 2 length 3\nbone root.arm.hand x 3 length 1\n" CHECK_SLOTS
                                        "attachment root.arm.body.square region x 1 width 4 height 4\n" CHECK_SHAPE
                                        "attachment root.arm.zone.zone boundingbox\nvertices 0 0 2 0 2 2 1 3 0 2\nend\n"
                                        "attachment root.face.face mesh width 8 height 4 hull 4\n" CHECK_LISTS
                                        "vertices -4 -2 4 -2 4 2 -4 2\nend\n" CHECK_KEYS;
static const char s_turned[] =
    CHECK_HEAD "bone root.arm x 2 length 3 rotation 90\nbone root.arm.hand x 0 length 1 y -3 rotation -90\n" CHECK_SLOTS
               "attachment root.arm.body.square region x 0 width 4 height 4 y -1 rotation -90\n" CHECK_SHAPE
               "attachment root.arm.zone.zone boundingbox\nvertices 0 0 0 -2 2 -2 3 -1\nvertices 2 0\nend\n"
               "attachment root.face.face mesh width 8 height 4 hull 4 rotation 90\n" CHECK_LISTS
               "vertices 2 -4 2 4 -2 4 -2 -4\nend\n" CHECK_KEYS;

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    static char s_put[CHECK_TEXT];
    static char s_made[CHECK_TEXT];
    const unsigned int length = (unsigned int)EMBED_SIZEOF(s_rack) - 1u;
    const int read = pieces_read(s_rack, length, &s_skeleton, s_cell);
    cli_check(read, "the text of the check reads");
    if (!read)
    {
        return cli_on_check();
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_poses[0], .skin = 0u);
    Reddo2dPoseValues values[REDDO2D_BONES];
    unsigned int changed[REDDO2D_BONES] = {0u};
    const unsigned long long picks[REDDO2D_POSE_BONE_WORDS] = {2ULL};
    values[1] = s_poses[0].bones[1].local;
    values[1].rotation = 90.0f;
    changed[1] = REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION);
    Reddo2dEditItem face = {.attachment = 2u,
                            .from = {.scale_x = 1.0f, .scale_y = 1.0f},
                            .to = {.scale_x = 1.0f, .scale_y = 1.0f, .rotation = 90.0f},
                            .changed = REDDO2D_EDIT_BIT(REDDO2D_BONE_ROTATION)};
    const unsigned int options = REDDO2D_COMPENSATE_IMAGES | REDDO2D_COMPENSATE_BONES;
    cli_check(EMBED_CALL(reddo2d_edit_compensation.posed, Reddo2dEditCfg, .poses = s_poses, .vertex_picks = picks,
                         .values_read = values, .options = options, .changed_out = changed) == options,
              "the turn of the bone acts");
    unsigned int given = 0u;
    unsigned int line = 0u;
    unsigned int places[2] = {0u, 0u};
    const PiecesLines lines = {.text = s_rack, .length = length, .given = &given};
    VerbaLinea out;
    pieces_out_begun(&out, s_put, EMBED_SIZEOF(s_put));
    VerbaLinea all = mmgr_line_over(s_made, EMBED_SIZEOF(s_made));
    PlatformArray *const pieces = pieces_begun();
    Reddo2dEditCfg edit = {.poses = s_poses,
                           .vertex_picks = picks,
                           .changed_read = changed,
                           .items_read = &face,
                           .count = 1u,
                           .options = options,
                           .vertices_out = &s_vertices,
                           .lines = pieces_line_read,
                           .context = &lines,
                           .out = &out,
                           .lines_out = &line,
                           .places_out = places,
                           .pieces_out = pieces,
                           .owner = g_view_owner};
    cli_check(reddo2d_edit_compensation.written(&edit) && pieces_applied(pieces, s_rack, length, s_put, &all) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_made, .other = s_turned, .cap = CHECK_TEXT),
              "the bone turns, and what it carries stays in its place");
    cli_check((pieces->count == 5ULL) && (line == 4u) && (given == 11u),
              "the edit asks for two bones, a statement of a region and two blocks");
    cli_check(pieces_follow(pieces, s_rack, length, s_put, s_turned, REDDO2D_PIECES_RENAME) && (s_pieces_left == 0u),
              "the pieces put into the skeleton give that of the new text");
    // with no bone and no attachment there is no change
    const unsigned long long none[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    edit.vertex_picks = none;
    edit.count = 0u;
    edit.pieces_out = pieces_begun();
    cli_check(!reddo2d_edit_compensation.written(&edit), "a change of nothing is no change");
    return cli_on_check();
}
