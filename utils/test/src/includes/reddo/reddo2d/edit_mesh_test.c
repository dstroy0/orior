// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_test.c: the check of Mesh on and off. Each case gives the whole text that the change must give. The new
// text must read, with an attachment of the new type at the line of the call
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 2048u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// the `length` bytes of `text` read into the skeleton of the check: 1 where they read whole
static int text_read(const char *text, unsigned int length)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
}

// the byte of the line `line` of `text` from 1, or its `length` for 0
static unsigned int line_byte(const char *text, unsigned int length, unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < length); passed += 1u)
    {
        const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = text + at, .val = '\n', .bytes = length - at);
        // the line end lies inside the text of the check
        at = (next != EMBED_NULL) ? (unsigned int)(next - text) + 1u : length;
    }
    return (line != 0u) ? at : length;
}

// 1 where the attachment `name` of the first `slot` in the skin `default` of `text` becomes the type `type` and gives
// the text `expected`. An `expected` of EMBED_NULL asks for a refusal
static int turned(const char *text, const char *name, unsigned int type, const char *expected)
{
    // a text of the check is under CHECK_TEXT
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_TEXT);
    char change[CHECK_TEXT];
    char whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(change, EMBED_SIZEOF(change));
    if (!text_read(text, length))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const unsigned int attachment = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg,
                                               .skeleton_read = &s_skeleton, .skin = 0u, .slot = 0u, .name = name);
    int (*const turn)(const Reddo2dEditCfg *) =
        (type == REDDO2D_ATTACHMENT_MESH) ? reddo2d_edit_mesh.made : reddo2d_edit_mesh.unmade;
    const int made = EMBED_CALL(turn, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose, .text = text,
                                .length = length, .attachment = attachment, .image_width = 8.0f, .image_height = 4.0f,
                                .out = &out, .places_out = places, .lines_out = &line, .owner = g_view_owner);
    if (!made || (expected == EMBED_NULL))
    {
        return !made && (expected == EMBED_NULL);
    }
    const unsigned int from = line_byte(text, length, places[0]);
    const unsigned int to = line_byte(text, length, places[1]);
    VerbaLinea all = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&all, text, from);
    (void)mmgr_line_put_n(&all, change, out.at);
    (void)mmgr_line_put_n(&all, text + to, (embed_word)length - to);
    (void)mmgr_line_finish(&all);
    pieces_carried(turn,
                   &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                     .pose_read = &s_pose,
                                     .text = text,
                                     .length = length,
                                     .attachment = attachment,
                                     .image_width = 8.0f,
                                     .image_height = 4.0f,
                                     .owner = g_view_owner},
                   whole);
    const embed_word bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = expected, .cap = CHECK_TEXT);
    const int same =
        (all.at == bytes) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = whole, .other = expected, .bytes = bytes) == 0);
    // the new text is under CHECK_TEXT
    if (!same || !text_read(whole, (unsigned int)all.at))
    {
        (void)mmgr_line_finish(&all);
        cli_check(0, whole);
        return 0;
    }
    int found = 0;
    for (unsigned int at = 0u; at < s_skeleton.count.attachments; at += 1u)
    {
        found = found || ((s_skeleton.attachments[at].line == line) && (s_skeleton.attachments[at].type == type));
    }
    return found;
}

#define CHECK_HEAD                                                                                                     \
    "skeleton t\nbone root x 5\nbone root.arm x 10 rotation 90\nslot root.arm.a attachment m\nskin default\n"
#define CHECK_QUAD "uvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    static const char s_plain[] = CHECK_HEAD "attachment root.arm.a.m region path face\nend\n";
    static const char s_quad[] =
        CHECK_HEAD "attachment root.arm.a.m mesh path face width 8 height 4 hull 4\n" CHECK_QUAD
                   "vertices -4 -2 4 -2 4 2 -4 2\nend\nend\n";
    cli_check(turned(s_plain, "m", REDDO2D_ATTACHMENT_MESH, s_quad),
              "a region takes a vertex in each corner of its image");
    cli_check(turned(s_quad, "m", REDDO2D_ATTACHMENT_REGION, s_plain), "a mesh of four corners gives its region back");
    static const char s_moved[] =
        CHECK_HEAD "attachment root.arm.a.m region width 10 height 20 color ff0000ff x 3 y 4 rotation 90 scaleX 2 "
                   "scaleY -0.5\nattachment root.arm.a.n region\nend";
    static const char s_moved_mesh[] =
        CHECK_HEAD "attachment root.arm.a.m mesh width 10 height 20 color ff0000ff hull 4\n" CHECK_QUAD
                   "vertices -2 -6 -2 14 8 14 8 -6\nend\nattachment root.arm.a.n region\nend";
    cli_check(turned(s_moved, "m", REDDO2D_ATTACHMENT_MESH, s_moved_mesh) &&
                  turned(s_moved_mesh, "m", REDDO2D_ATTACHMENT_REGION, s_moved),
              "a turned, scaled and mirrored region goes to a mesh and back, with its other keys");
    static const char s_open[] = CHECK_HEAD "end\nskin default2\nattachment root.arm.a.m region\nend\n";
    cli_check(turned(s_open, "m", REDDO2D_ATTACHMENT_MESH, EMBED_NULL), "an attachment past the table is a refusal");
    // the weights hold the corners of the plain region on two bones
    cli_check(turned(CHECK_HEAD "attachment root.arm.a.m mesh path face hull 4\n" CHECK_QUAD
                                "vertices 1 root.arm -4 -2 1 1 root.arm 4 -2 1\n"
                                "vertices 2 root.arm 4 2 0.5 root 8 4 0.5 1 root 8 -4 1\nend\nend\n",
                     "m", REDDO2D_ATTACHMENT_REGION, s_plain),
              "a mesh with weights gives its region through its bones");
    static const char s_keys[] = "animation w\ntime 0\nroot.arm.a.deform(m offset 2)\nvertices 1 2\nvertices 3 4\n"
                                 "root.rotate(deg 5)\ntime 1\nroot.arm.a.deform(m)\nend\n";
    static const char s_keyless[] = "animation w\ntime 0\nroot.rotate(deg 5)\ntime 1\nend\n";
    char keyed[CHECK_TEXT];
    char keyless[CHECK_TEXT];
    VerbaLinea before = mmgr_line_over(keyed, EMBED_SIZEOF(keyed));
    VerbaLinea after = mmgr_line_over(keyless, EMBED_SIZEOF(keyless));
    mmgr_line_put(&before, s_quad);
    mmgr_line_put(&before, s_keys);
    mmgr_line_put(&after, s_plain);
    mmgr_line_put(&after, s_keyless);
    (void)mmgr_line_finish(&before);
    (void)mmgr_line_finish(&after);
    cli_check(turned(keyed, "m", REDDO2D_ATTACHMENT_REGION, keyless), "the deform keys of the mesh go with it");
    cli_check(turned(CHECK_HEAD "attachment root.arm.a.m region\ncircle 0 0 5\nend\nend\n", "m",
                     REDDO2D_ATTACHMENT_MESH, EMBED_NULL) &&
                  turned(s_quad, "m", REDDO2D_ATTACHMENT_MESH, EMBED_NULL) &&
                  turned(s_plain, "m", REDDO2D_ATTACHMENT_REGION, EMBED_NULL),
              "a region of shapes, a mesh to a mesh and a region to a region are refusals");
    cli_check(turned(CHECK_HEAD "attachment root.arm.a.m mesh hull 4\n" CHECK_QUAD "vertices -4 -2 4 -2 4 2 -4 2\nend\n"
                                "attachment root.arm.a.l linkedmesh parent m\nend\n",
                     "m", REDDO2D_ATTACHMENT_REGION, EMBED_NULL) &&
                  turned(CHECK_HEAD "attachment root.arm.a.m mesh\nuvs 0 0 1 0 0.5 0\ntriangles 0 1 2\n"
                                    "vertices 0 0 4 0 4 4\nend\nend\n",
                         "m", REDDO2D_ATTACHMENT_REGION, EMBED_NULL),
              "the parent of a linked mesh and a mesh with its UVs on one line are refusals");
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no change needs a read of the whole text");
    return cli_on_check();
}
