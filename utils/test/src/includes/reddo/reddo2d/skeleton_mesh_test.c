// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_mesh_test.c: the check of the meshes of a skeleton. A mesh reads its UVs, its triangles, its hull and its
// vertices. A mesh with weights reads the count of the bones of each vertex, and finds each bone by its chain. A linked
// mesh finds its parent in the skin `default`. A deform key reads the name of its mesh and its offset, and the lines of
// `vertices` after it give its values.
//
// Each refusal names its line. The refusals are lists of a mesh that do not agree, a triangle past the vertices, and
// a list that another list comes between. Then come a linked mesh with no parent, a deform past its mesh, and offsets
// with no deform key
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/skeleton.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;

// the skeleton of the check
static const char s_text[] = "skeleton cloth\n"
                             "bone root\n"
                             "bone root.arm x 10\n"
                             "slot root.body attachment sheet\n"
                             "skin default\n"
                             "attachment root.body.sheet mesh path cloth hull 4 width 20 height 10\n"
                             "uvs 0 0 1 0 1 1 0 1\n"
                             "triangles 0 1 2 0 2 3\n"
                             "edges 0 2\n"
                             "vertices -10 -5 10 -5\n"
                             "vertices 10 5 -10 5\n"
                             "end\n"
                             "attachment root.body.copy linkedmesh parent sheet path cloth2 timelines false\n"
                             "attachment root.body.bent mesh\n"
                             "uvs 0 0 1 0 1 1\n"
                             "triangles 0 1 2\n"
                             "vertices 1 root 0 0 1 2 root 4 0 0.5 root.arm -6 0 0.5\n"
                             "vertices 1 root.arm 0 4 1\n"
                             "end\n"
                             "end\n"
                             "animation wave\n"
                             "time 0\n"
                             "root.body.deform(sheet offset 2)\n"
                             "vertices 1 1\n"
                             "vertices 2 2\n"
                             "time 1\n"
                             "root.body.deform(sheet)\n"
                             "end\n";

// the head of a skeleton of one mesh, and a body that agrees
#define CHECK_HEAD "skeleton s\nbone a\nslot a.b\nskin default\nattachment a.b.m mesh\n"
#define CHECK_BODY "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 1 0 1 1\nend\nend\n"
// a mesh of three vertices on the bone `a`, with the lines `binds_` before them
#define CHECK_BOUND(binds_)                                                                                            \
    CHECK_HEAD "uvs 0 0 1 0 1 1\ntriangles 0 1 2\n" binds_ "vertices 1 a 0 0 1 1 a 1 0 1 1 a 1 1 1\nend\nend\n"

// the length of a terminated text of the check, a few thousand bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 16384u);
}

// the text read into the skeleton of the check: the answer, with the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    *line = 0u;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = line);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = 4096u);
}

// the attachment `name` of the first `slot` in the default skin, EMBED_NULL where none has it
static const Reddo2dAttachment *attachment_of(const char *name)
{
    const unsigned int at = EMBED_CALL(reddo2d_skeleton.attachment, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton,
                                       .skin = 0u, .slot = 0u, .name = name);
    return (at == REDDO2D_NONE) ? EMBED_NULL : &s_skeleton.attachments[at];
}

static void meshes_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(s_text, &line) == REDDO2D_READ, "a skeleton with meshes reads whole");
    const Reddo2dAttachment *const sheet = attachment_of("sheet");
    cli_check((sheet != EMBED_NULL) && (sheet->type == REDDO2D_ATTACHMENT_MESH) && (sheet->vertices == 4u) &&
                  (sheet->uvs == 8u) && (sheet->triangles == 6u) && (sheet->numbers == 8u) && (sheet->weighted == 0u) &&
                  same(sheet->path, "cloth") && (sheet->value[REDDO2D_ATTACHMENT_HULL] == 4.0),
              "a mesh reads its UVs, its triangles, its vertices over two lines, its hull and its image");
    cli_check((sheet != EMBED_NULL) && (s_skeleton.numbers[sheet->first_number + 4u] == 10.0f) &&
                  (s_skeleton.numbers[sheet->first_triangle + 5u] == 3.0f) && (sheet->edges == 2u) &&
                  (s_skeleton.numbers[sheet->first_edge + 1u] == 2.0f),
              "the lists of a mesh are runs of the table of numbers");
    const Reddo2dAttachment *const bent = attachment_of("bent");
    const unsigned int root =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "root");
    const unsigned int arm =
        EMBED_CALL(reddo2d_skeleton.found, Reddo2dSkeletonCfg, .skeleton_read = &s_skeleton, .name = "root.arm");
    cli_check((bent != EMBED_NULL) && (bent->weighted == 1u) && (bent->vertices == 3u) && (bent->links == 4u) &&
                  (bent->numbers == 15u) && (s_skeleton.links[bent->first_link] == root) &&
                  (s_skeleton.links[bent->first_link + 2u] == arm) &&
                  (s_skeleton.numbers[bent->first_number + 4u] == 2.0f),
              "a mesh with weights reads the bones of each vertex and finds each by its chain");
    const Reddo2dAttachment *const copy = attachment_of("copy");
    cli_check((copy != EMBED_NULL) && (sheet != EMBED_NULL) && (copy->type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
                  (&s_skeleton.attachments[copy->parent] == sheet) &&
                  (copy->value[REDDO2D_ATTACHMENT_TIMELINES] == 0.0) && same(copy->path, "cloth2"),
              "a linked mesh finds its parent mesh in the skin `default`");
    const Reddo2dAnimation *const wave = &s_skeleton.animations[0];
    const Reddo2dKey *const first = &s_skeleton.keys[wave->first_key];
    const Reddo2dKey *const second = &s_skeleton.keys[wave->first_key + 1u];
    // the place of the offsets is a whole number inside the table of numbers
    const unsigned int offsets = (unsigned int)first->value[REDDO2D_DEFORM_FIRST];
    cli_check((wave->keys == 2u) && (first->timeline == REDDO2D_TIMELINE_DEFORM) && same(first->name, "sheet") &&
                  (first->value[REDDO2D_DEFORM_OFFSET] == 2.0) && (first->value[REDDO2D_DEFORM_COUNT] == 4.0) &&
                  (s_skeleton.numbers[offsets + 3u] == 2.0f) && (second->value[REDDO2D_DEFORM_COUNT] == 0.0) &&
                  (second->value[REDDO2D_DEFORM_OFFSET] == 0.0),
              "a deform key reads its mesh and its offset, and the lines of `vertices` after it");
}

static int refused(const char *text, unsigned int answer, unsigned int line)
{
    unsigned int at = 0u;
    return (read_of(text, &at) == answer) && (at == line) && (s_skeleton.count.attachments == 0u);
}

static void refusals_checked(void)
{
    cli_check(
        refused(CHECK_HEAD "uvs 0 0 1 0\ntriangles 0 1 2\nvertices 0 0 1 0 1 1\nend\nend\n", REDDO2D_WORD_COUNT, 5u),
        "a mesh whose UVs and vertices do not agree is a refusal at its line");
    cli_check(
        refused(CHECK_HEAD "uvs 0 0 1 0 1 1\ntriangles 0 1 3\nvertices 0 0 1 0 1 1\nend\nend\n", REDDO2D_RANGE, 5u),
        "a triangle past the vertices is a refusal");
    cli_check(refused(CHECK_HEAD "edges 0 3\n" CHECK_BODY, REDDO2D_RANGE, 5u) &&
                  refused(CHECK_HEAD "edges 0 1 2\n" CHECK_BODY, REDDO2D_WORD_COUNT, 5u),
              "an edge past the vertices and an edge with one end are refusals");
    cli_check(refused(CHECK_HEAD "uvs 0 0 1 0\ntriangles 0 1 2\nuvs 1 1\nvertices 0 0 1 0 1 1\nend\nend\n",
                      REDDO2D_TWICE, 8u),
              "a list that another list comes between is a refusal at its second run");
    cli_check(refused(CHECK_HEAD "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 1 x 0 0 1 1 a 0 0 1 1 a 1 1 1\nend\nend\n",
                      REDDO2D_NAME_UNKNOWN, 5u),
              "a weight of a bone that the skeleton has not is a refusal");
    cli_check(refused(CHECK_HEAD "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 1 a 0 0 1 1 a 0 0 1\nvertices 1 1 1 1\n"
                                 "end\nend\n",
                      REDDO2D_UNKNOWN, 9u),
              "lines of `vertices` with weights and without in one mesh are a refusal");
    cli_check(refused(CHECK_BOUND("bind a 1 0 0 1 0\n"), REDDO2D_WORD_COUNT, 8u) &&
                  refused(CHECK_BOUND("bind a 1 2 2 4 0 0\n"), REDDO2D_RANGE, 8u) &&
                  refused(CHECK_BOUND("bind x 1 0 0 1 0 0\n"), REDDO2D_NAME_UNKNOWN, 5u) &&
                  refused(CHECK_BOUND("bind a 1 0 0 1 0 0\nbind a 1 0 0 1 2 0\n"), REDDO2D_TWICE, 5u) &&
                  refused(CHECK_HEAD "bind a 1 0 0 1 0 0\n" CHECK_BODY, REDDO2D_WORD_COUNT, 5u),
              "a bind takes one bone with a matrix that has an inverse, and vertices with weights");
    cli_check(refused("skeleton s\nbone a\nslot a.b\nskin default\nattachment a.b.l linkedmesh parent gone\nend\n",
                      REDDO2D_NAME_UNKNOWN, 5u),
              "a linked mesh whose parent is no mesh is a refusal");
    unsigned int line = 0u;
    cli_check((read_of(CHECK_HEAD CHECK_BODY "animation w\ntime 0\na.b.deform(m offset 4)\nvertices 1 2 3\nend\n",
                       &line) == REDDO2D_RANGE) &&
                  (line == 13u),
              "a deform past the values of its mesh is a refusal at its key");
    cli_check((read_of("skeleton s\nbone a\nanimation w\ntime 0\nvertices 1 2\nend\n", &line) == REDDO2D_UNKNOWN) &&
                  (line == 5u),
              "offsets with no deform key before them are a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    meshes_checked();
    refusals_checked();
    return cli_on_check();
}
