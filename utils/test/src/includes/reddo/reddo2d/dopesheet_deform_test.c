// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dopesheet_deform_test.c: the check of the deform keys of a path. A key goes in at a frame with no key. A key takes
// the place of the key at its frame with new lines of `vertices`. A key with no offset but 0 gives no `vertices`.
// The text of the keys reads whole. The take of the path in a pose of the animation holds the deform in its numbers
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/dopesheet.h"
#include "../../../../../../includes/reddo/reddo2d/edit.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static Reddo2dEditVertices s_taken;

// The skeleton of the check. The path has two knots along x on the root. The animation keys the root at the frame 0,
// and the deform of the path at the frame 2
static const char s_text[] = "skeleton p\n"
                             "fps 10\n"
                             "bone root\n"
                             "slot root.line attachment line\n"
                             "skin default\n"
                             "attachment root.line.line path\n"
                             "vertices -1 0 0 0 1 0\n"
                             "vertices 9 0 10 0 11 0\n"
                             "end\n"
                             "end\n"
                             "animation bend\n"
                             "time 0\n"
                             "root.rotate(deg 0)\n"
                             "time 0.2\n"
                             "root.line.deform(line offset 6)\n"
                             "vertices 0 1 0 1 0 1\n"
                             "end\n";

// The body that the keys must give. The second knot goes up 2 at the frame 1, and the first vertex goes 1 across at the
// frame 2. The path is at its setup pose at the frame 3
static const char s_deformed[] = "time 0\n"
                                 "root.rotate(deg 0)\n"
                                 "time 0.1\n"
                                 "root.line.deform(line offset 7)\n"
                                 "vertices 2 0 2 0 2\n"
                                 "time 0.2\n"
                                 "root.line.deform(line)\n"
                                 "vertices 1\n"
                                 "time 0.3\n"
                                 "root.line.deform(line)\n";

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

// the setup numbers of the path of the check, with `moved` added at each place of `places` up to `count`
static void numbers_made(float *numbers, const unsigned int *places, unsigned int count, float moved)
{
    const float setup[12] = {-1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 9.0f, 0.0f, 10.0f, 0.0f, 11.0f, 0.0f};
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        numbers[at] = setup[at];
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        numbers[places[at]] += moved;
    }
}

// three deform keys put into a take, and the body that the write gives
static void deform_checked(void)
{
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    int keyed = text_read(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u)) &&
                (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .text = s_text, .length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u), .body_out = &body,
                            .entries_out = entries, .entries_room = 8u, .entries_count_out = &count,
                            .owner = g_view_owner) == REDDO2D_READ);
    char text[1024];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_text + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    const unsigned int up[3] = {7u, 9u, 11u};
    const unsigned int across[1] = {0u};
    float numbers[3][12];
    numbers_made(numbers[0], up, 3u, 2.0f);
    numbers_made(numbers[1], across, 1u, 1.0f);
    numbers_made(numbers[2], across, 0u, 0.0f);
    for (unsigned int frame = 1u; frame <= 3u; frame += 1u)
    {
        keyed = keyed && EMBED_CALL(reddo2d_dopesheet.deformed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                    .animation = 0u, .slot = 0u, .attachment = 0u, .numbers_read = numbers[frame - 1u],
                                    .frame = frame, .entries = entries, .entries_count = count, .entries_room = 8u,
                                    .entries_count_out = &count, .text_out = text, .length = length,
                                    .text_room = EMBED_SIZEOF(text), .length_out = &length);
    }
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    const unsigned long long wanted = EMBED_SIZEOF(s_deformed) - 1u;
    cli_check(
        keyed && (count == 4u) && (lines == 10u) && (out.at == wanted) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_deformed, .bytes = (embed_word)wanted) == 0),
        "each deform key goes at its frame, and a key of the frame takes the place of the key there");
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_text, body.from);
    (void)mmgr_line_put(&joined, s_deformed);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 4u),
              "the text of the deform keys reads whole");
}

// The take of the path in the pose at the frame 1 of the text of the keys. Its numbers and its world places hold the
// deform of that frame
static void taken_checked(void)
{
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.1);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const int taken = EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                                 .vertices_out = &s_taken);
    cli_check(taken && (arith_abs_f32(s_taken.number[9] - 2.0f) < 0.01f) &&
                  (arith_abs_f32(s_taken.number[1]) < 0.01f) && (arith_abs_f32(s_taken.world[9] - 2.0f) < 0.01f),
              "the take of a path in a pose of the animation holds its deform");
}

// The deform key of a path of the skin red names that skin. The skin default has a path of the same name, and its key
// at the same frame stays
static void skin_checked(void)
{
    static const char s_red[] = "skeleton p\n"
                                "fps 10\n"
                                "bone root\n"
                                "slot root.line attachment line\n"
                                "skin default\n"
                                "attachment root.line.line path\n"
                                "vertices -1 0 0 0 1 0\n"
                                "vertices 9 0 10 0 11 0\n"
                                "end\n"
                                "end\n"
                                "skin red\n"
                                "attachment root.line.line path\n"
                                "vertices -1 0 0 0 1 0\n"
                                "vertices 9 0 10 0 11 0\n"
                                "end\n"
                                "end\n"
                                "animation bend\n"
                                "time 0\n"
                                "root.line.deform(line)\n"
                                "end\n";
    static const char s_keyed[] = "time 0\n"
                                  "root.line.deform(line)\n"
                                  "root.line.deform(line skin red)\n"
                                  "vertices 1\n";
    const unsigned int size = (unsigned int)(EMBED_SIZEOF(s_red) - 1u);
    Reddo2dDopesheetEntry entries[4];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    char text[256];
    int keyed = text_read(s_red, size) &&
                (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .text = s_red, .length = size, .body_out = &body, .entries_out = entries,
                            .entries_room = 4u, .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_red + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    const unsigned int across[1] = {0u};
    float numbers[12];
    numbers_made(numbers, across, 1u, 1.0f);
    // the attachments go by skin, and so the path of red comes second
    keyed =
        keyed && EMBED_CALL(reddo2d_dopesheet.deformed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                            .animation = 0u, .slot = 0u, .attachment = 1u, .numbers_read = numbers, .frame = 0u,
                            .entries = entries, .entries_count = count, .entries_room = 4u, .entries_count_out = &count,
                            .text_out = text, .length = length, .text_room = EMBED_SIZEOF(text), .length_out = &length);
    char put[256];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(
        keyed && (count == 2u) && (out.at == (EMBED_SIZEOF(s_keyed) - 1u)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_keyed, .bytes = EMBED_SIZEOF(s_keyed) - 1u) == 0),
        "the deform key of a path of another skin names that skin, and the key of default stays");
}

// A `boundingbox`, a clip and a linked mesh with keys of its own take a deform key. The linked mesh has the numbers of
// its parent, and its key names the linked mesh
static void kinds_checked(void)
{
    static const char s_kinds[] = "skeleton p\n"
                                  "fps 10\n"
                                  "bone root\n"
                                  "slot root.zone attachment zone\n"
                                  "slot root.cut attachment cut\n"
                                  "slot root.cloth attachment copy\n"
                                  "skin default\n"
                                  "attachment root.zone.zone boundingbox\n"
                                  "vertices 0 0 4 0 4 4\n"
                                  "end\n"
                                  "attachment root.cut.cut clipping\n"
                                  "vertices 0 0 4 0 4 4\n"
                                  "end\n"
                                  "attachment root.cloth.cloth mesh\n"
                                  "uvs 0 0 1 0 1 1\n"
                                  "triangles 0 1 2\n"
                                  "vertices 0 0 4 0 4 4\n"
                                  "end\n"
                                  "attachment root.cloth.copy linkedmesh parent cloth timelines false\n"
                                  "end\n"
                                  "animation bend\n"
                                  "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "end\n";
    static const char s_keyed[] = "time 0\n"
                                  "root.rotate(deg 0)\n"
                                  "root.zone.deform(zone offset 4)\n"
                                  "vertices 1 1\n"
                                  "root.cut.deform(cut offset 4)\n"
                                  "vertices 1 1\n"
                                  "root.cloth.deform(copy offset 4)\n"
                                  "vertices 1 1\n";
    const unsigned int size = (unsigned int)(EMBED_SIZEOF(s_kinds) - 1u);
    const float numbers[6] = {0.0f, 0.0f, 4.0f, 0.0f, 5.0f, 5.0f};
    // the attachment of each `slot` that takes a key, in the order of the text
    const unsigned int attachments[3] = {0u, 1u, 3u};
    Reddo2dDopesheetEntry entries[8];
    Reddo2dDopesheetBody body;
    unsigned int count = 0u;
    char text[512];
    int keyed = text_read(s_kinds, size) &&
                (EMBED_CALL(reddo2d_dopesheet.taken, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton, .animation = 0u,
                            .text = s_kinds, .length = size, .body_out = &body, .entries_out = entries,
                            .entries_room = 8u, .entries_count_out = &count, .owner = g_view_owner) == REDDO2D_READ);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = text, .src = s_kinds + body.from, .bytes = body.bytes);
    unsigned int length = body.bytes;
    for (unsigned int slot = 0u; slot < 3u; slot += 1u)
    {
        keyed = keyed && EMBED_CALL(reddo2d_dopesheet.deformed, Reddo2dDopesheetCfg, .skeleton_read = &s_skeleton,
                                    .animation = 0u, .slot = slot, .attachment = attachments[slot],
                                    .numbers_read = numbers, .frame = 0u, .entries = entries, .entries_count = count,
                                    .entries_room = 8u, .entries_count_out = &count, .text_out = text, .length = length,
                                    .text_room = EMBED_SIZEOF(text), .length_out = &length);
    }
    char put[512];
    unsigned int lines = 0u;
    VerbaLinea out = mmgr_line_over(put, EMBED_SIZEOF(put));
    keyed = keyed && EMBED_CALL(reddo2d_dopesheet.written, Reddo2dDopesheetCfg, .body = &body, .text = text,
                                .entries = entries, .entries_count = count, .write = REDDO2D_DOPESHEET_MOVED,
                                .shift = 0.0, .out = &out, .lines_out = &lines, .owner = g_view_owner);
    cli_check(
        keyed && (out.at == (EMBED_SIZEOF(s_keyed) - 1u)) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = put, .other = s_keyed, .bytes = EMBED_SIZEOF(s_keyed) - 1u) == 0),
        "a boundingbox, a clip and a linked mesh with its own keys take a deform key");
    char whole[1024];
    VerbaLinea joined = mmgr_line_over(whole, EMBED_SIZEOF(whole));
    (void)mmgr_line_put_n(&joined, s_kinds, body.from);
    (void)mmgr_line_put(&joined, s_keyed);
    (void)mmgr_line_put(&joined, "end\n");
    // the text of the check is far inside an unsigned int
    cli_check(text_read(whole, (unsigned int)joined.at) && (s_skeleton.animations[0].keys == 4u),
              "the text of those keys reads whole");
}

// The numbers that an editor holds for a `slot` take the place of the numbers and of the deform key of its attachment.
// The mark of a vertex off its setup pose is 1
static void held_checked(void)
{
    const int read = text_read(s_text, (unsigned int)(EMBED_SIZEOF(s_text) - 1u));
    float held[12];
    const unsigned int moved[1] = {4u};
    numbers_made(held, moved, 1u, 3.0f);
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.2);
    s_pose.slots[0].numbers = held;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    const int taken = EMBED_CALL(reddo2d_edit.vertices_taken, Reddo2dEditCfg, .pose_read = &s_pose, .slot = 0u,
                                 .vertices_out = &s_taken);
    cli_check(read && taken && (arith_abs_f32(s_taken.number[4] - 4.0f) < 0.01f) &&
                  (arith_abs_f32(s_taken.number[7]) < 0.01f) && (arith_abs_f32(s_taken.world[4] - 4.0f) < 0.01f) &&
                  (arith_abs_f32(s_taken.world[7]) < 0.01f),
              "the numbers that an editor holds take the place of the deform key");
    unsigned long long marks[REDDO2D_EDIT_VERTEX_WORDS];
    EMBED_CALL(reddo2d_edit_vertices.deformed, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .vertices_read = &s_taken,
               .picks_out = marks);
    cli_check((marks[0] == 4ULL) && (marks[REDDO2D_EDIT_VERTEX_WORDS - 1u] == 0ULL),
              "the vertex off its setup pose alone has a mark");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    deform_checked();
    taken_checked();
    skin_checked();
    kinds_checked();
    held_checked();
    return cli_on_check();
}
