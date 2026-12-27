// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_vertex_test.c: the check of the tools of the edit mode of a mesh. Each case takes the mesh from a text,
// does one edit, and writes the text. The new text must read, and the check then takes the mesh from it again
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/edit_mesh.h"
#include "../../../ui/cli/cli_check.h"
#include "edit_tree_pieces_check.h"

// the cell of the tables of the check, at the alignment of a double, and the bytes of a text
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_TEXT 4096u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
// the mesh of the text, the mesh of the edit, and the text
static Reddo2dEditMesh s_from;
static Reddo2dEditMesh s_to;
static char s_text[CHECK_TEXT];
static unsigned int s_length;

// The image of the mesh is 8 by 4. Its hull is the four corners, and its triangles meet on the line from 0 to 2
#define CHECK_HEAD                                                                                                     \
    "skeleton t\nbone root x 5\nbone root.arm x 10 rotation 90\nslot root.arm.a attachment m\nskin default\n"          \
    "attachment root.arm.a.m mesh path face hull 4\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"
#define CHECK_KEY "end\nend\nanimation w\ntime 0\nroot.arm.a.deform(m "
static const char s_quad[] = CHECK_HEAD "vertices -4 -2 4 -2 4 2 -4 2\n" CHECK_KEY "offset 2)\nvertices 1 2\nend\n";
static const char s_weighted[] = CHECK_HEAD
    "vertices 1 root.arm -4 -2 1 1 root.arm 4 -2 1\nvertices 2 root.arm 4 2 0.5 root 8 4 0.5 1 root 8 -4 1\n" CHECK_KEY
    "offset 0)\nvertices 2 0\nend\n";

// the text of the check read, posed, and its mesh taken: 1 where each goes
static int taken(void)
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
    return EMBED_CALL(reddo2d_edit_mesh.taken, Reddo2dEditCfg, .pose_read = &s_pose, .attachment = 0u,
                      .image_width = 8.0f, .image_height = 4.0f, .mesh_out = &s_from);
}

// the terminated `text` as the text of the check, taken
static int begun(const char *text)
{
    VerbaLinea line = mmgr_line_over(s_text, EMBED_SIZEOF(s_text));
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
    // a text of the check is under CHECK_TEXT
    s_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_text, .cap = CHECK_TEXT);
    return taken();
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

// the mesh of the edit written into the text of the check, and taken again: 1 where each goes
static int written(void)
{
    static char s_change[CHECK_TEXT];
    static char s_whole[CHECK_TEXT];
    unsigned int places[2] = {0u, 0u};
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(s_change, EMBED_SIZEOF(s_change));
    if (!EMBED_CALL(reddo2d_edit_mesh.written, Reddo2dEditCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose,
                    .text = s_text, .length = s_length, .attachment = 0u, .mesh_read = &s_to, .mesh_from_read = &s_from,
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
    pieces_carried(reddo2d_edit_mesh.written,
                   &(Reddo2dEditCfg){.skeleton_read = &s_skeleton,
                                     .pose_read = &s_pose,
                                     .text = s_text,
                                     .length = s_length,
                                     .attachment = 0u,
                                     .mesh_read = &s_to,
                                     .mesh_from_read = &s_from,
                                     .owner = g_view_owner},
                   s_whole);
    return begun(s_whole) && (s_skeleton.attachments[0].line == line);
}

// 1 where the mesh of the text takes an image of `width` by `height` with the options `options`
static int resized(float width, float height, unsigned int options)
{
    return EMBED_CALL(reddo2d_edit_mesh.resized, Reddo2dEditCfg, .mesh_read = &s_from, .image_width = width,
                      .image_height = height, .options = options, .mesh_out = &s_to);
}

// 1 where the text of the check holds the terminated `part`
static int said(const char *part)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_TEXT);
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_text, .cap = s_length, .other = part,
                      .other_len = length) != EMBED_NULL;
}

// a new vertex at the place `x`, `y` on the image, inside a tenth of an edge: its place, or REDDO2D_NONE
static unsigned int vertex_made(float x, float y)
{
    unsigned int place = REDDO2D_NONE;
    return EMBED_CALL(reddo2d_edit_mesh.vertex_made, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                      .mesh_out = &s_to, .x = x, .y = y, .grip = 0.1f, .lines_out = &place)
               ? place
               : REDDO2D_NONE;
}

// the vertices of the bits `picks` moved by `x`, `y` on the image
static int moved(unsigned long long picks, float x, float y, unsigned int options)
{
    const unsigned long long words[REDDO2D_EDIT_VERTEX_WORDS] = {picks};
    return EMBED_CALL(reddo2d_edit_mesh.moved, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                      .mesh_out = &s_to, .x = x, .y = y, .vertex_picks = words, .options = options);
}

static int deleted(unsigned long long picks)
{
    const unsigned long long words[REDDO2D_EDIT_VERTEX_WORDS] = {picks};
    return EMBED_CALL(reddo2d_edit_mesh.vertices_deleted, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                      .mesh_out = &s_to, .vertex_picks = words);
}

static int edge_made(unsigned int one, unsigned int other)
{
    return EMBED_CALL(reddo2d_edit_mesh.edge_made, Reddo2dEditCfg, .mesh_read = &s_from, .mesh_out = &s_to,
                      .vertex = one, .vertex_to = other);
}

// A linked mesh with deform keys of its own stands on the vertices of its parent
static const char s_twin[] = CHECK_HEAD
    "vertices -4 -2 4 -2 4 2 -4 2\nend\nattachment root.arm.a.twin linkedmesh path face parent m timelines false\n"
    "end\nanimation w\ntime 0\nroot.arm.a.deform(m offset 2)\nvertices 1 2\n"
    "root.arm.a.deform(twin offset 4)\nvertices 2 4\nend\n";

static void twin_checked(void)
{
    cli_check(begun(s_twin) && (vertex_made(8.05f, 2.0f) == 2u) && written() &&
                  said("deform(m offset 2)\nvertices 1 2\n") && said("deform(twin offset 6)\nvertices 2 4\n"),
              "the keys of a linked mesh follow the vertices of its parent");
}

static void create_checked(void)
{
    cli_check(begun(s_quad) && (vertex_made(4.0f, 1.0f) == 4u) && written() && (s_from.set.vertices == 5u) &&
                  (s_from.hull == 4u) && (s_from.triangles == 4u) && said("uvs 0 0 1 0 1 1 0 1 0.5 0.25\n") &&
                  said("-4 2\nvertices 0 -1\n"),
              "a new vertex inside the hull goes last and keeps the shape");
    cli_check(said("deform(m offset 2)\nvertices 1 2\n"), "the deform key gives no offset to the new vertex");
    cli_check(begun(s_quad) && (vertex_made(8.05f, 2.0f) == 2u) && written() && (s_from.hull == 5u) &&
                  said("hull 5\nuvs 0 0 1 0 1 0.5 1 1 0 1\n") && said("offset 2)\nvertices 1 2\n"),
              "a new vertex on the hull goes between the ends of its edge");
    cli_check(begun(s_quad) && deleted(2u) && written() && (vertex_made(7.0f, 1.0f) == 1u) && written() &&
                  (s_from.hull == 4u) && said("uvs 0 0 0.875 0.25 1 1 0 1\n") && said("vertices -4 -2 3 -1 4 2 -4 2\n"),
              "a new vertex outside the hull goes into its nearest edge");
}

static void edges_checked(void)
{
    cli_check(begun(s_quad) && edge_made(1u, 3u) && written() && (s_from.edges == 1u) && said("\nedges 1 3\n") &&
                  said("offset 2)\nvertices 1 2\n"),
              "a manual edge turns the triangles and leaves the keys");
    cli_check(!edge_made(0u, 2u) && !edge_made(3u, 1u) && !edge_made(0u, 1u),
              "an edge across a manual edge, an edge that is there and an edge of the hull are refusals");
    cli_check((EMBED_CALL(reddo2d_edit_mesh.edge_found, Reddo2dEditCfg, .mesh_read = &s_from, .x = 4.0f, .y = 2.05f,
                          .grip = 0.1f) == 0u) &&
                  (EMBED_CALL(reddo2d_edit_mesh.edge_found, Reddo2dEditCfg, .mesh_read = &s_from, .x = 1.0f, .y = 1.0f,
                              .grip = 0.1f) == REDDO2D_NONE) &&
                  (EMBED_CALL(reddo2d_edit_mesh.vertex_found, Reddo2dEditCfg, .mesh_read = &s_from, .x = 7.95f,
                              .y = 0.0f, .grip = 0.1f) == 1u),
              "the edge and the vertex under a place are found");
    cli_check((vertex_made(4.0f, 2.05f) == 4u) && written() && said("\nedges 1 4 4 3\n"),
              "a new vertex on a manual edge splits it");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.edge_deleted, Reddo2dEditCfg, .mesh_read = &s_from, .mesh_out = &s_to,
                         .edge = 0u) &&
                  written() && said("\nedges 4 3\n") && deleted(1u << 4u) && written() && (s_from.edges == 0u) &&
                  (s_from.hull == 4u) && (s_from.set.vertices == 4u),
              "an edge goes alone, or with its vertex");
}

static void modify_checked(void)
{
    cli_check(begun(s_quad) && moved(4u, -4.0f, -1.0f, 0u) && written() && said("uvs 0 0 1 0 0.5 0.75 0 1\n") &&
                  said("vertices -4 -2 4 -2 4 2 -4 2\n") && said("offset 2)\nvertices 1 2\n"),
              "a moved vertex changes its UVs and keeps its place on the bone");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.reset, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                         .mesh_out = &s_to) &&
                  written() && !said("deform") && said("uvs 0 0 1 0 0.5 0.75 0 1\n"),
              "Reset keeps the UVs and takes the deform keys out");
    cli_check(begun(s_quad) && moved(4u, -4.0f, -1.0f, REDDO2D_MESH_DEFORMED) && written() &&
                  said("vertices -4 -2 4 -2 0 1 -4 2\n"),
              "with Deformed, a moved vertex takes its place on the bone too");
    cli_check(begun(s_quad) && moved(1u, -5.0f, -5.0f, 0u) && written() && said("uvs 0 0 1 0 1 1 0 1\n"),
              "a vertex stops at the side of the image");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.reset, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                         .mesh_out = &s_to) &&
                  written() && said("vertices -4 -2 4 -2 4 2 -4 2\n"),
              "Reset of a mesh with no deform moves no vertex");
    cli_check(begun(s_quad) && !moved(1u, 8.0f, 4.0f, 0u) && !deleted(3u), "a hull of no area is a refusal");
    cli_check(begun(s_quad) && deleted(1u) && written() && (s_from.hull == 3u) && (s_from.triangles == 1u) &&
                  said("deform(m)\nvertices 1 2\n"),
              "a deleted vertex moves the offsets of its keys");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.cornered, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                         .mesh_out = &s_to) &&
                  written() && !said("deform") && said("uvs 0 0 1 0 1 1 0 1\n") &&
                  said("vertices -4 -2 4 -2 4 2 -4 2\n"),
              "Reset of the edit mode gives the four corners again");
}

// The image resize of Spine: a wider image, with the image contents at their size and without
static void resize_checked(void)
{
    cli_check(begun(s_quad) && resized(16.0f, 4.0f, REDDO2D_MESH_CONTENTS) && written() &&
                  said("mesh path face width 16 height 4 hull 4\nuvs 0.25 0 0.75 0 0.75 1 0.25 1\n") &&
                  said("vertices -4 -2 4 -2 4 2 -4 2\n") && said("deform(m offset 2)\nvertices 1 2\n"),
              "the UVs of a wider image go to its middle, and the vertices and their keys stay");
    cli_check(resized(32.0f, 8.0f, 0u) && written() &&
                  said("mesh path face width 32 height 8 hull 4\nuvs 0.25 0 0.75 0 0.75 1 0.25 1\n"),
              "without the option the UVs stay, and the statement takes the new size in place of its size");
    cli_check(resized(16.0f, 16.0f, REDDO2D_MESH_CONTENTS) && written() &&
                  said("width 16 height 16 hull 4\nuvs 0.25 0.25 0.75 0.25 0.75 0.75 0.25 0.75\n"),
              "a side that is smaller keeps its UVs");
    cli_check(!resized(0.0f, 4.0f, 0u), "an image with no size is a refusal");
}

// Delete of a vertex of the hull that covers inner vertices, and the keys of the statement
static void hull_checked(void)
{
    cli_check(begun(s_quad) && (vertex_made(6.0f, 1.0f) == 4u) && written() && (vertex_made(7.0f, 3.0f) == 5u) &&
                  written() && deleted(2u) && written() && (s_from.hull == 4u) &&
                  said("hull 4\nuvs 0 0 0.75 0.25 1 1 0 1 0.875 0.75\n"),
              "an inner vertex that a delete leaves outside goes into the hull, and one that it covers stays inside");
    cli_check(begun(s_quad) && (vertex_made(4.0f, 1.0f) == 4u) && written() && deleted(3u) && written() &&
                  said("hull 3\nuvs 1 1 0 1 0.5 0.25\n") && !deleted(1u),
              "two vertices of the hull and an inner vertex make a hull, which keeps its way round");
    static const char s_keys[] = "attachment root.arm.a.m mesh rotation 5 path face wireframe true hull 4";
    static const float s_transforms[2][3] = {{30.0f, 2.0f, 1.0f}, {0.0f, 1.0f, 1.0f}};
    static const char *const s_wanted[2] = {
        "attachment root.arm.a.m mesh path face wireframe true hull 4 rotation 30 scaleX 2",
        "attachment root.arm.a.m mesh path face wireframe true hull 4"};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        char line[256];
        VerbaLinea out = mmgr_line_over(line, EMBED_SIZEOF(line));
        // the statement of the check is under 256 bytes
        const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_keys) - 1u);
        const int put = EMBED_CALL(reddo2d_edit_mesh.transformed, Reddo2dEditCfg, .text = s_keys, .length = length,
                                   .transform_read = s_transforms[at], .out = &out);
        (void)mmgr_line_finish(&out);
        cli_check(put && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = line, .other = s_wanted[at], .cap = 256u),
                  "the statement takes a new transform, and a default value stays out");
    }
}

static void weights_checked(void)
{
    cli_check(begun(s_weighted) && (vertex_made(4.0f, 2.0f) == 4u) && written() &&
                  said("\nvertices 2 root.arm 0 0 0.75 root 10 0 0.25\nend\n"),
              "a new vertex takes the weights of its triangle by their shares");
    cli_check(said("deform(m)\nvertices 2\n"), "the new vertex has no offset on each of its bones");
    cli_check(EMBED_CALL(reddo2d_edit_mesh.reset, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                         .mesh_out = &s_to) &&
                  written() && (s_from.set.weighted == 0u) && said("vertices -4 -2 4 -2 4 2 -4 2\nvertices 0 0\n"),
              "Reset takes the weights out");
}

static int generated(void)
{
    return EMBED_CALL(reddo2d_edit_mesh.generated, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                      .mesh_out = &s_to) &&
           written();
}

static void generate_checked(void)
{
    static const float s_places[6] = {0.0f, 0.0f, 8.0f, 0.0f, 4.0f, 4.0f};
    static const float s_line[6] = {0.0f, 0.0f, 8.0f, 0.0f, 4.0f, 0.0f};
    cli_check(begun(s_quad) &&
                  EMBED_CALL(reddo2d_edit_mesh.drawn, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                             .mesh_out = &s_to, .places_read = s_places, .count = 3u) &&
                  written() && !said("deform") && said("hull 3\nuvs 0 0 1 0 0.5 1\n") &&
                  said("vertices -4 -2 4 -2 0 2\n"),
              "New takes the hull from the pressed places");
    cli_check(!EMBED_CALL(reddo2d_edit_mesh.drawn, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                          .mesh_out = &s_to, .places_read = s_line, .count = 3u) &&
                  !EMBED_CALL(reddo2d_edit_mesh.drawn, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                              .mesh_out = &s_to, .places_read = s_places, .count = 2u),
              "places on a line and two places are refusals");
    cli_check(generated() && (s_from.set.vertices == 4u) && (s_from.hull == 3u) &&
                  said("uvs 0 0 1 0 0.5 1 0.5 0.33333\n"),
              "Generate puts a vertex in the middle of the largest triangle");
    cli_check(begun(s_weighted) && generated() && !said("deform") && (s_from.set.weighted == 0u) &&
                  (s_from.set.vertices == 6u) && said("uvs 0 0 0.5 0 1 0 1 1 0.5 1 0 1\n") && generated() &&
                  (s_from.set.vertices == 12u) && (s_from.hull == 10u) && (s_from.triangles == 12u),
              "Generate makes a grid of the four corners, and then a denser grid");
    int more = 1;
    unsigned int before = 0u;
    while (more && (s_from.set.vertices > before))
    {
        before = s_from.set.vertices;
        more = EMBED_CALL(reddo2d_edit_mesh.generated, Reddo2dEditCfg, .pose_read = &s_pose, .mesh_read = &s_from,
                          .mesh_out = &s_to);
        s_from = more ? s_to : s_from;
    }
    cli_check(!more && (s_from.set.vertices > 600u), "Generate ends at the bound of the vertices");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    create_checked();
    twin_checked();
    edges_checked();
    modify_checked();
    hull_checked();
    resize_checked();
    weights_checked();
    generate_checked();
    cli_check((s_pieces_put != 0u) && (s_pieces_left == 0u), "no change needs a read of the whole text");
    return cli_on_check();
}
