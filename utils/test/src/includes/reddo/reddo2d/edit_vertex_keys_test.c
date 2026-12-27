// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_vertex_keys_test.c: the check of the deform keys of a path, a `boundingbox` and a clip after an edit of their
// vertices. Each case takes the vertices from the text, does one edit, and writes the text. The new text must read, and
// the check then takes the vertices from it again
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
// the vertices of the text, those of the edit with the place that each had, and the text
static Reddo2dEditVertices s_from;
static Reddo2dEditVertices s_to;
static unsigned int s_sources[REDDO2D_EDIT_VERTICES];
static char s_text[CHECK_TEXT];
static unsigned int s_length;

// The arm turns 90 degrees at the root. The line is a path of two knots along it. The hit is a square of four units on
// the root, and the cut is the same square as a clip. The soft path has half its weight on the root and half on the
// hand, which lies four units along the root
#define CHECK_HEAD                                                                                                     \
    "skeleton t\nbone root x 10 y 20\nbone root.arm rotation 90\nbone root.hand x 4\n"                                 \
    "slot root.arm.line attachment line\nslot root.hit attachment hit\nslot root.cut attachment cut\n"                 \
    "slot root.soft attachment soft\n"
#define CHECK_SKIN                                                                                                     \
    "skin default\nattachment root.arm.line.line path\nvertices -1 0 0 0 1 0\nvertices 9 0 10 0 11 0\nend\n"           \
    "attachment root.hit.hit boundingbox\nvertices 0 0 4 0 4 4 0 4\nend\n"                                             \
    "attachment root.cut.cut clipping\nvertices 0 0 4 0 4 4 0 4\nend\n"                                                \
    "attachment root.soft.soft path\n"                                                                                 \
    "vertices 2 root 0 -1 0.5 root.hand -4 -1 0.5\nvertices 2 root 0 0 0.5 root.hand -4 0 0.5\n"                       \
    "vertices 2 root 0 1 0.5 root.hand -4 1 0.5\nvertices 2 root 5 -1 0.5 root.hand 1 -1 0.5\n"                        \
    "vertices 2 root 5 0 0.5 root.hand 1 0 0.5\nvertices 2 root 5 1 0.5 root.hand 1 1 0.5\nend\nend\n"
#define CHECK_ANIMATION                                                                                                \
    "animation w\ntime 0\nroot.arm.line.deform(line offset 3)\nvertices 8 0 0 0 3\nroot.hit.deform(hit offset 2)\n"    \
    "vertices 2 0 4\nroot.rotate(deg 5)\ntime 1\nroot.cut.deform(cut offset 6)\nvertices 1 1\n"                        \
    "root.soft.deform(soft offset 4)\nvertices 2 0 2 0 0 0 0 0\nvertices 0 0 0 0 5\nend\n"
static const char s_after[] = CHECK_HEAD CHECK_SKIN CHECK_ANIMATION;
// the animation before the attachments, and so the lines of the keys come before those of the vertices
static const char s_before[] = CHECK_HEAD CHECK_ANIMATION CHECK_SKIN;

#define CHECK_LINE 0u
#define CHECK_HIT 1u
#define CHECK_CUT 2u
#define CHECK_SOFT 3u

// the text of the check read, posed, and the vertices of the attachment of the `slot` `slot` taken: 1 where each goes
static int taken(unsigned int slot)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text, .length = s_length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    if (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = s_length,
                   .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    return EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = slot,
                      .vertices_out = &s_from);
}

// the terminated `text` as the text of the check, with the vertices of `slot` taken
static int begun(const char *text, unsigned int slot)
{
    VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
    // a text of the check is under CHECK_TEXT
    s_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT);
    return taken(slot);
}

// the byte of the line `line` of the text of the check from 1, or its length for 0
static unsigned int line_byte(unsigned int line)
{
    unsigned int at = 0u;
    for (unsigned int passed = 1u; (line != 0u) && (passed < line) && (at < s_length); passed += 1u)
    {
        const char *const next =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = s_text + at, .val = '\n', .bytes = s_length - at);
        // the line end lies inside the text of the check
        at = (next != EMBED_NULL) ? (unsigned int)(next - s_text) + 1u : s_length;
    }
    return (line != 0u) ? at : s_length;
}

// The vertices of the edit written into the text of the check, with `sources` EMBED_NULL where they are all new. The
// key `key` of the statement takes `true` where it is not EMBED_NULL. 1 where the text reads again
static int written(const unsigned int *sources, const char *key)
{
    static char s_change[CHECK_TEXT];
    static char s_whole[CHECK_TEXT];
    const unsigned int slot = s_from.slot;
    const unsigned int attachment = s_from.attachment;
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    if (!EMBED_CALL(reddo2d_edit_vertices.carried, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose,
                    .text = s_text, .length = s_length, .attachment = attachment, .vertices_read = &s_to,
                    .vertices_from_read = &s_from, .sources_read = sources, .key_word = key, .value_word = "true",
                    .out = &out, .places_out = places, .lines_out = &line, .owner = g_view_owner))
    {
        return 0;
    }
    const unsigned int to = line_byte(places[1]);
    VerbaLinea all = mmgr_line_over(s_whole, EMBED_SIZEOF(s_whole));
    (void)mmgr_line_put_n(&all, s_text, line_byte(places[0]));
    (void)mmgr_line_put_n(&all, s_change, out.at);
    (void)mmgr_line_put_n(&all, s_text + to, (embed_word)s_length - to);
    (void)mmgr_line_finish(&all);
    pieces_carried(reddo2d_edit_vertices.carried,
                   &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                     .pose_read = &s_pose,
                                     .text = s_text,
                                     .length = s_length,
                                     .attachment = attachment,
                                     .vertices_read = &s_to,
                                     .vertices_from_read = &s_from,
                                     .sources_read = sources,
                                     .key_word = key,
                                     .value_word = "true",
                                     .owner = g_view_owner},
                   s_whole);
    return begun(s_whole, slot) && (s_skeleton.attachments[attachment].line == line);
}

// a new knot or vertex at the place `x`, `y` of the world
static int inserted(float x, float y)
{
    return EMBED_CALL(reddo2d_edit.knot_inserted, Reddo2dEditCfg, .vertices_read = &s_from, .pose_read = &s_pose,
                      .x = x, .y = y, .grip = 1.0f, .vertices_out = &s_to, .sources_out = s_sources);
}

static int deleted(unsigned int vertex)
{
    return EMBED_CALL(reddo2d_edit.vertex_deleted, Reddo2dEditCfg, .vertices_read = &s_from, .vertex = vertex,
                      .vertices_out = &s_to, .sources_out = s_sources);
}

// 1 where the text of the check holds the terminated `part`
static int said(const char *part)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_TEXT);
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = s_length, .other = part,
                      .other_len = length) != EMBED_NULL;
}

// Create in the middle of the curve. Each vertex of the text keeps its offset, and the new knot has none, as in Spine.
// Delete of the knot before the last takes its offsets out of the key
static void knot_checked(const char *text, const char *name)
{
    cli_check(begun(text, CHECK_LINE) && inserted(10.0f, 25.0f) && written(s_sources, EMBED_NULL) &&
                  (s_from.vertices == 9u) && said("deform(line offset 3)\nvertices 8 0 0 0 0 0 0 0\nvertices 0 0 3\n"),
              name);
    cli_check(said("deform(hit offset 2)\nvertices 2 0 4\n") && said("root.rotate(deg 5)\n") &&
                  said("deform(cut offset 6)\nvertices 1 1\n"),
              "the keys of the other attachments stay");
    cli_check(deleted(3u) && written(s_sources, EMBED_NULL) && (s_from.vertices == 6u) &&
                  said("deform(line offset 3)\nvertices 8 0 0 0 3\n"),
              "Delete of a knot takes its offsets out of the key");
}

static void polygon_checked(void)
{
    cli_check(begun(s_after, CHECK_HIT) && inserted(14.0f, 22.0f) && written(s_sources, EMBED_NULL) &&
                  (s_from.vertices == 5u) && said("deform(hit offset 2)\nvertices 2 0 0 0 4\n"),
              "a new vertex on an edge has no offset, and the vertices after it keep theirs");
    cli_check(deleted(1u) && written(s_sources, EMBED_NULL) && said("deform(hit offset 4)\nvertices 4\n"),
              "Delete of a vertex moves the offsets after it down");
    cli_check(begun(s_after, CHECK_CUT) && deleted(0u) && written(s_sources, EMBED_NULL) && (s_from.vertices == 3u) &&
                  said("deform(cut offset 4)\nvertices 1 1\n"),
              "the key of a clip follows its vertices");
    cli_check(begun(s_after, CHECK_CUT) && deleted(3u) && written(s_sources, EMBED_NULL) &&
                  said("root.cut.deform(cut)\nroot.soft.deform(soft offset 4)\n"),
              "a key whose offsets all go keeps its statement");
}

static void weights_checked(void)
{
    cli_check(begun(s_after, CHECK_SOFT) && inserted(12.5f, 20.0f) && written(s_sources, EMBED_NULL) &&
                  (s_from.vertices == 9u) && (s_from.weighted != 0u) &&
                  said("deform(soft offset 4)\nvertices 2 0 2 0 0 0 0 0\nvertices 0 0 0 0 0 0 0 0\n"
                       "vertices 0 0 0 0 0 0 0 0\nvertices 5\n"),
              "the offsets of a vertex with weights stay on its bones after a new knot");
}

// New puts vertices that are all new, and the keys of the old ones go
static void renewed_checked(void)
{
    const int ready = begun(s_after, CHECK_LINE);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_to, .src = &s_from, .bytes = EMBED_SIZEOF(s_to));
    s_to.closed = 1u;
    cli_check(ready && written(EMBED_NULL, "closed") && !said("deform(line") && said("deform(hit offset 2)\n") &&
                  said("line.line path closed true\nvertices -1 0 0 0 1 0"),
              "the keys go with vertices that are all new, and the statement takes its key");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    knot_checked(s_after, "the key keeps the offsets of the old knots round a new knot");
    knot_checked(s_before, "a key before the attachment does the same, and the line of the attachment follows");
    polygon_checked();
    weights_checked();
    renewed_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no change needs a read of the whole text");
    return cli_on_check();
}
