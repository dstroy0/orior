// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_mesh.c: Edit Mesh of Spine in the skeleton view. While it is on, its words float at the top of the
// viewport. Modify, Create, Delete, New, Reset, Generate and Trace stand in the first row, and the options in the
// second. The tool is lit, and so are Trace while its settings show and each option that is on.
//
// The mesh draws over the frame in the colors of Spine. The hull is cyan, and the manual edges are orange. With
// Triangles on, the automatic edges are gray and dashed. A selected vertex draws in the color of a selection. A side of
// the image near a vertex of a drag is a gray line.
//
// Outside of Edit Mesh, the selected mesh and each mesh with Wireframe on draw in the same colors
#include "skeletonview_internal.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/reddo/reddo2d/edit.h"
#include "../../../includes/window/input_event.h"

// the colors of the hull, of a manual edge and of an automatic edge
#define MESH_HULL_COLOR 0xff00ffffu
#define MESH_EDGE_COLOR 0xffff8c00u
#define MESH_TRIANGLE_COLOR 0xff909090u
// the pixels of a dash and of the gap after it, and the most dashes of an edge
#define MESH_DASH 4
#define MESH_DASHES 256u

static const char *const s_mesh_words[R2D_SKELETONVIEW_MESH_TOOL_WORDS] = {
    "Modify", "Create", "Delete", "New", "Reset", "Generate", "Trace", "Triangles", "Dim", "Isolate", "Deformed"};

_Static_assert(R2D_SKELETONVIEW_MESH_TOOL_WORDS == R2D_SKELETON_MESH_WORDS,
               "skeletonview_mesh.c: each tool and each option of Edit Mesh has one word");

// the row of the word `at`: the tools stand in the row 0, and the options in the row 1
static unsigned int mesh_row(unsigned int at)
{
    return (at >= R2D_SKELETON_MESH_TOOLS) ? 1u : 0u;
}

void skeletonview_mesh_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int editing = args->shown->mesh.editing != 0u;
    int widths[R2D_SKELETONVIEW_MESH_TOOL_WORDS];
    int whole[2] = {0, 0};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_MESH_TOOL_WORDS; at += 1u)
    {
        widths[at] =
            editing ? EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_mesh_words[at]) : 0;
        whole[mesh_row(at)] += widths[at];
    }
    const int high = editing ? laid->modes[0].height : 0;
    int x[2] = {laid->viewport.x + ((laid->viewport.width - whole[0]) / 2),
                laid->viewport.x + ((laid->viewport.width - whole[1]) / 2)};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_MESH_TOOL_WORDS; at += 1u)
    {
        const unsigned int row = mesh_row(at);
        laid->mesh_tools[at] = (Rect){x[row], laid->modes[0].y + ((row != 0u) ? high : 0), widths[at], high};
        x[row] += widths[at];
    }
    skeletonview_trace_laid(args);
}

void skeletonview_mesh_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonMeshShown *const mesh = &args->shown->mesh;
    if (mesh->editing == 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_MESH_TOOL_WORDS; at += 1u)
    {
        const int option = at >= R2D_SKELETON_MESH_TOOLS;
        const int traces = (at == R2D_SKELETON_MESH_TRACE) && (mesh->tracing != 0u);
        const int lit =
            option ? (((mesh->options >> (at - R2D_SKELETON_MESH_TOOLS)) & 1u) != 0u) : ((at == mesh->tool) || traces);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->laid->mesh_tools[at],
                   .color = work->palette->surface);
        // a pick is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->laid->mesh_tools[at],
                   .text = s_mesh_words[at], .lit = (unsigned long long)lit);
    }
    skeletonview_trace_draw(args);
}

// the dashed line between the vertices `one` and `other` of the mesh. A dash and its gap keep their size in pixels
static void mesh_dashes_draw(const SkeletonviewCtx *args, const float *places, unsigned int one, unsigned int other)
{
    const float *const from = &places[2u * one];
    const float *const to = &places[2u * other];
    // the box of the frame holds the frame at the zoom of the viewport, and its sides are far inside a float
    const float zoom = (float)args->laid->box.width / (float)args->shown->head->width;
    const float across = to[0] - from[0];
    const float down = to[1] - from[1];
    const float pixels = arith_root_f32((across * across) + (down * down)) * zoom;
    const float asked = pixels / (float)(2 * MESH_DASH);
    // the count of the dashes is between 1 and MESH_DASHES, and an unsigned int holds it
    const unsigned int dashes =
        (unsigned int)arith_ceil_f32(arith_min_f32(arith_max_f32(asked, 1.0f), (float)MESH_DASHES));
    for (unsigned int at = 0u; at < dashes; at += 1u)
    {
        const float start = (float)at / (float)dashes;
        const float end = start + (0.5f / (float)dashes);
        skeletonview_frame_line(args, from[0] + (across * start), from[1] + (down * start), from[0] + (across * end),
                                from[1] + (down * end), MESH_TRIANGLE_COLOR);
    }
}

// the line between the vertices `one` and `other` of the mesh in the color `color`
static void mesh_edge_draw(const SkeletonviewCtx *args, const float *places, unsigned int one, unsigned int other,
                           Color color)
{
    const float *const from = &places[2u * one];
    const float *const to = &places[2u * other];
    skeletonview_frame_line(args, from[0], from[1], to[0], to[1], color);
}

// the edges and the vertices of `mesh` drawn over the frame
static void mesh_lines_draw(const SkeletonviewCtx *args, const R2dSkeletonMeshShown *mesh)
{
    // Two triangles share each inner edge, and it draws once, from its lower vertex. The hull and the manual edges draw
    // over the edges of the triangles
    const int triangles = (mesh->options & R2D_SKELETON_MESH_TRIANGLES) != 0u;
    for (unsigned int at = 0u; triangles && (at < (3u * mesh->triangles)); at += 1u)
    {
        const unsigned int one = mesh->triangle[at];
        const unsigned int other = mesh->triangle[((at % 3u) == 2u) ? (at - 2u) : (at + 1u)];
        if (one < other)
        {
            mesh_dashes_draw(args, mesh->places, one, other);
        }
    }
    for (unsigned int edge = 0u; edge < mesh->edges; edge += 1u)
    {
        mesh_edge_draw(args, mesh->places, mesh->edge[2u * edge], mesh->edge[(2u * edge) + 1u], MESH_EDGE_COLOR);
    }
    for (unsigned int vertex = 0u; (vertex + mesh->open) < mesh->hull; vertex += 1u)
    {
        mesh_edge_draw(args, mesh->places, vertex, ((vertex + 1u) < mesh->hull) ? (vertex + 1u) : 0u, MESH_HULL_COLOR);
    }
    const int half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 3);
    // the mesh of the selection has its picks, and the soft selection has shares for it alone
    const int selected = mesh->picks == args->shown->vertex_picks;
    // a ring round each vertex says that its change changes other meshes too, as in Spine
    const int ring = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 6);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = 5);
    for (unsigned int vertex = 0u; vertex < mesh->vertices; vertex += 1u)
    {
        const int lit = R2D_SKELETONVIEW_VERTEX_BIT(mesh->picks, vertex);
        const Color side = (vertex < mesh->hull) ? MESH_HULL_COLOR : MESH_EDGE_COLOR;
        const Color own = R2D_SKELETONVIEW_VERTEX_BIT(mesh->deforms, vertex) ? R2D_SKELETONVIEW_DEFORMED : side;
        const Color soft =
            selected ? skeletonview_soft_color(&(SkeletonviewCtx){.shown = args->shown, .at = vertex}, own) : own;
        const Color color = lit ? args->work->palette->signal : soft;
        if (mesh->shared != 0u)
        {
            skeletonview_frame_mark(args, mesh->places, vertex, ring, color);
            skeletonview_frame_mark(args, mesh->places, vertex, gap, args->work->palette->well);
        }
        skeletonview_frame_mark(args, mesh->places, vertex, half, color);
    }
}

void skeletonview_mesh_edges_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonMeshShown *const mesh = &args->shown->mesh;
    if (mesh->editing == 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < mesh->borders; at += 1u)
    {
        const float *const side = &mesh->border[4u * at];
        skeletonview_frame_line(args, side[0], side[1], side[2], side[3], MESH_TRIANGLE_COLOR);
    }
    if (mesh->line != NULL)
    {
        skeletonview_frame_line(args, mesh->line[0], mesh->line[1], mesh->line[2], mesh->line[3], MESH_EDGE_COLOR);
    }
    mesh_lines_draw(args, mesh);
}

void skeletonview_wire_draw(const SkeletonviewCtx *args, unsigned int at)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Reddo2dBakeOutline *const outline = &shown->outlines[at];
    const int selected = outline->slot == shown->shape_slot;
    const int picked = EMBED_CALL(skeletonview_slot_picked, SkeletonviewCtx, .shown = shown, .at = outline->slot);
    // Edit Mesh draws its own mesh
    const int edited = selected && (shown->mesh.editing != 0u);
    for (unsigned int wire = 0u; !edited && (wire < shown->wire_count); wire += 1u)
    {
        const R2dSkeletonWire *const own = &shown->wires[wire];
        // a bake of an older text can have another count of vertices, and the next bake draws the mesh again
        if ((own->attachment == outline->attachment) && (own->vertices == outline->count) &&
            (own->vertices <= REDDO2D_EDIT_VERTICES) && (selected || picked || (own->wireframe != 0u)))
        {
            const R2dSkeletonMeshShown mesh = {.options = R2D_SKELETON_MESH_TRIANGLES,
                                               .places = shown->outline_places + (2u * outline->first),
                                               .vertices = own->vertices,
                                               .hull = own->hull,
                                               .edge = own->edge,
                                               .edges = own->edges,
                                               .triangle = own->triangle,
                                               .triangles = own->triangles,
                                               .picks = selected ? shown->vertex_picks : NULL,
                                               .deforms = selected ? shown->vertex_deforms : NULL,
                                               .shared = own->shared};
            mesh_lines_draw(args, &mesh);
        }
    }
}

unsigned int skeletonview_mesh_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_MESH_TOOLS) ||
        (index >= (R2D_SKELETONVIEW_MESH_TOOLS + R2D_SKELETONVIEW_MESH_TOOL_WORDS)))
    {
        return skeletonview_trace_press(args);
    }
    return EMBED_CALL(r2d_skeleton_mesh.picked, R2dSkeletonEditorCfg, .key = args->shown->key,
                      .at = index - R2D_SKELETONVIEW_MESH_TOOLS)
               ? WORK_EDITED
               : WORK_TAKEN;
}

unsigned int skeletonview_mesh_viewport_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->laid->box))
    {
        return WORK_TAKEN;
    }
    const SkeletonviewPlace place = EMBED_CALL(skeletonview_place, SkeletonviewCtx, .work = work, .laid = args->laid);
    const int adds = (work->mods & MOD_CONTROL) != 0u;
    const unsigned int answer =
        EMBED_CALL(r2d_skeleton_mesh.pressed, R2dSkeletonEditorCfg, .key = args->shown->key, .x = place.x, .y = place.y,
                   .grip = place.grip, .adds = adds, .at = work->clicks,
                   .keep = ((work->mods & MOD_SHIFT) != 0u) ? REDDO2D_EDIT_ANGLE : 0u);
    if (answer == R2D_SKELETON_PATH_EDITED)
    {
        return WORK_EDITED;
    }
    if (answer == R2D_SKELETON_PATH_PASSED)
    {
        EMBED_CALL(r2d_skeleton_bones.boxed, R2dSkeletonEditorCfg, .x = place.x, .y = place.y, .adds = adds);
    }
    return WORK_TAKEN;
}
