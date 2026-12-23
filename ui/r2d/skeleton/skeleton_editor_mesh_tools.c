// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_tools.c: the tools of Edit Mesh of Spine. Modify moves the selected vertices on the image.
// Create puts a new vertex at a press, and a drag from a vertex makes a manual edge. Delete deletes vertices and manual
// edges. A double press on a vertex deletes it with each tool, and a right press changes the tool.
//
// An edge follows the pointer, and the release writes it. It ends at the vertex under the pointer, or at a new vertex.
// Shift takes no vertex, and keeps the edge level or upright.
//
// New makes a hull from the places that the user presses. The mesh of the text stays until the hull closes, by a press
// on its first vertex or on New again
#include "skeleton_editor_mesh_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "memoria_operor/memoria_operor.h"

// the least vertices of a hull
#define MESH_HULL 3u

void skeleton_editor_mesh_tools_ended(void)
{
    g_skeleton_mesh.drag = SKELETON_MESH_DRAG_NONE;
    g_skeleton_mesh.moved = 0;
    g_skeleton_mesh.written = 0;
    g_skeleton_mesh.drawing = 0;
    g_skeleton_mesh.drawn_count = 0u;
}

// the selection of the vertices emptied, and the vertex `vertex` selected where it is inside the bound
static void mesh_picks_put(unsigned int vertex)
{
    unsigned long long *const picks = g_skeleton_mesh.picks;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(g_skeleton_mesh.picks));
    if (vertex < REDDO2D_EDIT_VERTICES)
    {
        picks[vertex / 64u] = 1ULL << (vertex % 64u);
    }
}

// the bit of the vertex `vertex` in the selection
static int mesh_picked(unsigned int vertex)
{
    return ((g_skeleton_mesh.picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
}

// The vertex nearest `x`, `y` inside `grip` of it, among the `count` places at `places`. REDDO2D_NONE for none
static unsigned int mesh_vertex_near(const float *places, unsigned int count, float x, float y, float grip)
{
    float nearest = grip * grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int vertex = 0u; vertex < count; vertex += 1u)
    {
        const float across = places[2u * vertex] - x;
        const float down = places[(2u * vertex) + 1u] - y;
        const float far = (across * across) + (down * down);
        found = (far <= nearest) ? vertex : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

// the places of the hull of New in the frame
static void mesh_drawn_placed(void)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    for (unsigned int vertex = 0u; vertex < edit->drawn_count; vertex += 1u)
    {
        skeleton_editor_mesh_placed(&edit->drawn[2u * vertex], &edit->drawn_places[2u * vertex]);
    }
}

// the vertex `vertex` of New put at the place `image`, inside the image
static void mesh_drawn_put(unsigned int vertex, const float *image)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    edit->drawn[2u * vertex] = arith_min_f32(arith_max_f32(image[0], 0.0f), edit->corners.width);
    edit->drawn[(2u * vertex) + 1u] = arith_min_f32(arith_max_f32(image[1], 0.0f), edit->corners.height);
    skeleton_editor_mesh_placed(&edit->drawn[2u * vertex], &edit->drawn_places[2u * vertex]);
}

// New begun or ended. The viewport shows the whole image while it is on
static void mesh_drawing_put(int drawing)
{
    skeleton_editor_mesh_tools_ended();
    g_skeleton_mesh.drawing = drawing;
    mesh_picks_put(REDDO2D_NONE);
    skeleton_editor_mesh_reviewed();
}

// The hull of New closed into the text. 1, or 0 where its places give no hull, and New then goes on
static int mesh_drawn_closed(void)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const Reddo2dEditCfg args = {.places_read = edit->drawn, .count = edit->drawn_count};
    if (!skeleton_editor_mesh_changed(reddo2d_edit_mesh.drawn, &args, VIEW_DRAG_NONE))
    {
        return 0;
    }
    mesh_drawing_put(0);
    return 1;
}

int r2d_skeleton_mesh_picked(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if ((skeleton_editor_mesh_editing() == 0u) || (args->at >= R2D_SKELETON_MESH_WORDS))
    {
        return 0;
    }
    if (args->at >= R2D_SKELETON_MESH_TOOLS)
    {
        edit->options ^= 1u << (args->at - R2D_SKELETON_MESH_TOOLS);
        skeleton_editor_mesh_reviewed();
        return 0;
    }
    const int traces = args->at == R2D_SKELETON_MESH_TRACE;
    // each other tool closes the settings of Trace
    edit->tracing = edit->tracing && traces;
    if (args->at == R2D_SKELETON_MESH_NEW)
    {
        // a press on New while it is on closes the hull, and a hull with too few vertices goes
        if (edit->drawing && (edit->drawn_count >= MESH_HULL))
        {
            return mesh_drawn_closed();
        }
        mesh_drawing_put(!edit->drawing);
        return 0;
    }
    if (edit->drawing)
    {
        mesh_drawing_put(0);
    }
    if (args->at <= R2D_SKELETON_MESH_DELETE)
    {
        edit->tool = args->at;
        return 0;
    }
    if (traces)
    {
        return skeleton_editor_mesh_trace_turned();
    }
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    const int changed = skeleton_editor_mesh_changed(
        (args->at == R2D_SKELETON_MESH_RESET) ? reddo2d_edit_mesh.cornered : reddo2d_edit_mesh.generated, &none,
        VIEW_DRAG_NONE);
    if (changed)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    return changed;
}

int r2d_skeleton_mesh_reset(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    const Reddo2dEditCfg none = {.mesh_read = NULL};
    return skeleton_editor_mesh_changed(reddo2d_edit_mesh.reset, &none, VIEW_DRAG_NONE);
}

void r2d_skeleton_mesh_switched(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    if (g_skeleton_mesh.drawing)
    {
        mesh_drawing_put(0);
        return;
    }
    g_skeleton_mesh.tool =
        (g_skeleton_mesh.tool >= R2D_SKELETON_MESH_DELETE) ? R2D_SKELETON_MESH_MODIFY : (g_skeleton_mesh.tool + 1u);
}

// The selected vertices deleted, or the vertex `vertex` alone where the selection does not hold it. 1 where the text
// changed
static int mesh_vertices_deleted(unsigned int vertex)
{
    if ((vertex != REDDO2D_NONE) && !mesh_picked(vertex))
    {
        mesh_picks_put(vertex);
    }
    const Reddo2dEditCfg args = {.vertex_picks = g_skeleton_mesh.picks};
    const int deleted = skeleton_editor_mesh_changed(reddo2d_edit_mesh.vertices_deleted, &args, VIEW_DRAG_NONE);
    if (deleted)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    return deleted;
}

int r2d_skeleton_mesh_deleted(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    return (skeleton_editor_mesh_editing() != 0u) && !g_skeleton_mesh.drawing && mesh_vertices_deleted(REDDO2D_NONE);
}

// A press of New at the place `image` on the image, with `grip` its reach in the frame
static unsigned int mesh_drawn_pressed(const R2dSkeletonEditorCfg *args, const float *image)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const unsigned int found = mesh_vertex_near(edit->drawn_places, edit->drawn_count, args->x, args->y, args->grip);
    // a double press deletes the vertex, and the first press of it on the first vertex closes the hull before
    if ((found == 0u) && (edit->drawn_count >= MESH_HULL))
    {
        return mesh_drawn_closed() ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    if ((found != REDDO2D_NONE) && (args->at >= 2u))
    {
        const size_t rest = 2u * (size_t)(edit->drawn_count - found - 1u) * sizeof(float);
        EMBED_CALL(memor.move_down, MemoriaCfg, .dst = &edit->drawn[2u * found], .src = &edit->drawn[2u * (found + 1u)],
                   .bytes = rest);
        edit->drawn_count -= 1u;
        mesh_drawn_placed();
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((found == REDDO2D_NONE) && (edit->drawn_count >= REDDO2D_EDIT_VERTICES))
    {
        return R2D_SKELETON_PATH_REFUSED;
    }
    edit->vertex = (found != REDDO2D_NONE) ? found : edit->drawn_count;
    if (found == REDDO2D_NONE)
    {
        edit->drawn_count += 1u;
        mesh_drawn_put(edit->vertex, image);
    }
    edit->drag = SKELETON_MESH_DRAG_NEW;
    return R2D_SKELETON_PATH_PICKED;
}

// A drag `drag` begun at the press of `args`, whose place on the image is `image`. `written` is 1 where the press wrote
static void mesh_drag_begun(const R2dSkeletonEditorCfg *args, const float *image, unsigned int drag, int written)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    edit->drag = drag;
    edit->moved = 0;
    edit->written = written;
    edit->press[0] = args->x;
    edit->press[1] = args->y;
    edit->pressed[0] = image[0];
    edit->pressed[1] = image[1];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &edit->begun, .src = &edit->mesh, .bytes = sizeof(Reddo2dEditMesh));
}

// The press on the vertex `vertex`: its selection, and the drag that the tool gives it
static unsigned int mesh_vertex_pressed(const R2dSkeletonEditorCfg *args, unsigned int vertex, const float *image)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (args->adds)
    {
        edit->picks[vertex / 64u] ^= 1ULL << (vertex % 64u);
        return R2D_SKELETON_PATH_PICKED;
    }
    if ((edit->tool == R2D_SKELETON_MESH_DELETE) || (args->at >= 2u))
    {
        return mesh_vertices_deleted(vertex) ? R2D_SKELETON_PATH_EDITED : R2D_SKELETON_PATH_REFUSED;
    }
    const int creates = edit->tool == R2D_SKELETON_MESH_CREATE;
    if (creates || !mesh_picked(vertex))
    {
        mesh_picks_put(vertex);
    }
    edit->vertex = vertex;
    mesh_drag_begun(args, image, creates ? SKELETON_MESH_DRAG_EDGE : SKELETON_MESH_DRAG_MOVE, 0);
    return R2D_SKELETON_PATH_PICKED;
}

// A press off each vertex. It selects the edge under it, and Shift selects its edge loop, as in Spine. Ctrl adds them
// to the selection. With no Ctrl, a drag then moves the selected vertices. A press on no edge begins a box
static unsigned int mesh_edge_pressed(const R2dSkeletonEditorCfg *args, const float *image)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    unsigned long long picks[REDDO2D_EDIT_VERTEX_WORDS] = {0ULL};
    const int found = (edit->tool == R2D_SKELETON_MESH_MODIFY) &&
                      EMBED_CALL(reddo2d_edit_mesh.edge_picked, Reddo2dEditCfg, .mesh_read = &edit->mesh, .x = image[0],
                                 .y = image[1], .grip = edit->grip, .picks_out = picks,
                                 .options = ((args->keep & REDDO2D_EDIT_ANGLE) != 0u) ? REDDO2D_MESH_LOOP : 0u);
    if (!args->adds)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        edit->picks[word] |= picks[word];
    }
    if (found && !args->adds)
    {
        mesh_drag_begun(args, image, SKELETON_MESH_DRAG_MOVE, 0);
    }
    return found ? R2D_SKELETON_PATH_PICKED : R2D_SKELETON_PATH_PASSED;
}

unsigned int r2d_skeleton_mesh_pressed(const R2dSkeletonEditorCfg *args)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (skeleton_editor_mesh_editing() == 0u)
    {
        return R2D_SKELETON_PATH_PASSED;
    }
    float image[2] = {0.0f, 0.0f};
    const float scale = skeleton_editor_mesh_image_at(&edit->mesh, args->x, args->y, image);
    edit->grip = args->grip * scale;
    if (edit->drawing)
    {
        return mesh_drawn_pressed(args, image);
    }
    const int creates = (edit->tool == R2D_SKELETON_MESH_CREATE) && !args->adds;
    // Shift of Create takes no vertex
    const int free = creates && ((args->keep & REDDO2D_EDIT_ANGLE) != 0u);
    const unsigned int vertex =
        free ? REDDO2D_NONE : mesh_vertex_near(edit->places, edit->mesh.set.vertices, args->x, args->y, args->grip);
    if (vertex != REDDO2D_NONE)
    {
        return mesh_vertex_pressed(args, vertex, image);
    }
    if (creates)
    {
        unsigned int made = REDDO2D_NONE;
        const Reddo2dEditCfg change = {.x = image[0], .y = image[1], .grip = edit->grip, .lines_out = &made};
        if (!skeleton_editor_mesh_changed(reddo2d_edit_mesh.vertex_made, &change, VIEW_DRAG_BEGUN))
        {
            return R2D_SKELETON_PATH_REFUSED;
        }
        mesh_picks_put(made);
        edit->vertex = made;
        mesh_drag_begun(args, image, SKELETON_MESH_DRAG_EDGE, 1);
        return R2D_SKELETON_PATH_EDITED;
    }
    const unsigned int edge = ((edit->tool == R2D_SKELETON_MESH_DELETE) && !args->adds)
                                  ? EMBED_CALL(reddo2d_edit_mesh.edge_found, Reddo2dEditCfg, .mesh_read = &edit->mesh,
                                               .x = image[0], .y = image[1], .grip = edit->grip)
                                  : REDDO2D_NONE;
    if (edge != REDDO2D_NONE)
    {
        const Reddo2dEditCfg change = {.edge = edge};
        return skeleton_editor_mesh_changed(reddo2d_edit_mesh.edge_deleted, &change, VIEW_DRAG_NONE)
                   ? R2D_SKELETON_PATH_EDITED
                   : R2D_SKELETON_PATH_REFUSED;
    }
    return mesh_edge_pressed(args, image);
}

int skeleton_editor_mesh_held(void)
{
    return g_skeleton_mesh.drag != SKELETON_MESH_DRAG_NONE;
}

// The end of the new edge put at the place `x`, `y` of the frame. It takes the vertex under the pointer. Shift takes
// none, and keeps the edge level or upright in the frame
static void mesh_edge_followed(float x, float y, float grip, unsigned int keep)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const float *const from = &edit->places[2u * edit->vertex];
    const int straight = (keep & REDDO2D_EDIT_ANGLE) != 0u;
    const int level = arith_abs_f32(x - from[0]) >= arith_abs_f32(y - from[1]);
    edit->target = straight ? REDDO2D_NONE : mesh_vertex_near(edit->places, edit->mesh.set.vertices, x, y, grip);
    const int joins = edit->target != REDDO2D_NONE;
    edit->end[0] = joins ? edit->places[2u * edit->target] : ((straight && !level) ? from[0] : x);
    edit->end[1] = joins ? edit->places[(2u * edit->target) + 1u] : ((straight && level) ? from[1] : y);
}

int skeleton_editor_mesh_dragged(float x, float y, float grip, unsigned int keep)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const Reddo2dEditMesh *const mesh = (edit->drag == SKELETON_MESH_DRAG_MOVE) ? &edit->begun : &edit->mesh;
    float image[2] = {0.0f, 0.0f};
    // the view gives the move of a setting of Trace as a share, and not as a place of the frame
    if ((edit->drag == SKELETON_MESH_DRAG_TRACE) || (skeleton_editor_mesh_image_at(mesh, x, y, image) == 0.0f))
    {
        return 0;
    }
    if (edit->drag == SKELETON_MESH_DRAG_NEW)
    {
        mesh_drawn_put(edit->vertex, image);
        return 1;
    }
    const float across = x - edit->press[0];
    const float down = y - edit->press[1];
    if (edit->drag == SKELETON_MESH_DRAG_EDGE)
    {
        // a hand that shakes inside the reach of the press makes no edge
        edit->moved = edit->moved || (((across * across) + (down * down)) > (grip * grip));
        mesh_edge_followed(x, y, grip, keep);
        return edit->moved;
    }
    // a move that stays at the press writes nothing until the drag writes once
    if (!edit->written && (across == 0.0f) && (down == 0.0f))
    {
        return 0;
    }
    const Reddo2dEditCfg args = {.mesh_read = &edit->begun,
                                 .vertex_picks = edit->picks,
                                 .x = image[0] - edit->pressed[0],
                                 .y = image[1] - edit->pressed[1],
                                 .options = skeleton_editor_mesh_flat() ? 0u : REDDO2D_MESH_DEFORMED};
    const int taken =
        skeleton_editor_mesh_changed(reddo2d_edit_mesh.moved, &args, edit->written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
    edit->written = edit->written || taken;
    return taken;
}

// A new vertex at the end of the edge, and the edge from the vertex of `args` to it. The shares of the vertices are
// those that the new vertex gives, as an edge changes no vertex
static int mesh_edge_drawn(const Reddo2dEditCfg *args)
{
    static Reddo2dEditMesh s_step;
    unsigned int made = 0u;
    Reddo2dEditCfg step = *args;
    step.mesh_out = &s_step;
    step.lines_out = &made;
    if (!reddo2d_edit_mesh.vertex_made(&step))
    {
        return 0;
    }
    step = *args;
    step.mesh_read = &s_step;
    // a new vertex of the hull moves each vertex after it on by one place
    step.vertex = args->vertex + ((args->vertex >= made) ? 1u : 0u);
    step.vertex_to = made;
    if (reddo2d_edit_mesh.edge_made(&step))
    {
        return 1;
    }
    // two vertices that follow each other on the hull have their edge already, and the vertex stays
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = &s_step, .bytes = sizeof(Reddo2dEditMesh));
    return 1;
}

void skeleton_editor_mesh_released(void)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    const unsigned int drag = edit->drag;
    const int moved = edit->moved;
    int written = edit->written;
    edit->drag = SKELETON_MESH_DRAG_NONE;
    edit->moved = 0;
    edit->written = 0;
    const int ends = (drag == SKELETON_MESH_DRAG_EDGE) && moved && (edit->target != edit->vertex);
    if (ends)
    {
        const int joins = edit->target != REDDO2D_NONE;
        float image[2] = {0.0f, 0.0f};
        (void)skeleton_editor_mesh_image_at(&edit->mesh, edit->end[0], edit->end[1], image);
        const Reddo2dEditCfg args = {
            .vertex = edit->vertex, .vertex_to = edit->target, .x = image[0], .y = image[1], .grip = edit->grip};
        // the vertex of the press and its edge undo as one step
        const int made = skeleton_editor_mesh_changed(joins ? reddo2d_edit_mesh.edge_made : mesh_edge_drawn, &args,
                                                      written ? VIEW_DRAG_MOVED : VIEW_DRAG_BEGUN);
        written = written || made;
        mesh_picks_put(made ? REDDO2D_NONE : edit->vertex);
    }
    if (written)
    {
        // the rows after the mesh take their new lines
        skeleton_editor_tree_read();
    }
}

int skeleton_editor_mesh_boxed(const float *box, int adds)
{
    SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    if (skeleton_editor_mesh_editing() == 0u)
    {
        return 0;
    }
    const float left = arith_min_f32(box[0], box[2]);
    const float right = arith_max_f32(box[0], box[2]);
    const float top = arith_min_f32(box[1], box[3]);
    const float bottom = arith_max_f32(box[1], box[3]);
    if (!adds)
    {
        mesh_picks_put(REDDO2D_NONE);
    }
    for (unsigned int vertex = 0u; vertex < edit->mesh.set.vertices; vertex += 1u)
    {
        const float x = edit->places[2u * vertex];
        const float y = edit->places[(2u * vertex) + 1u];
        const unsigned long long inside = ((x >= left) && (x <= right) && (y >= top) && (y <= bottom)) ? 1ULL : 0ULL;
        edit->picks[vertex / 64u] |= inside << (vertex % 64u);
    }
    return 1;
}

void skeleton_editor_mesh_shown(R2dSkeletonMeshShown *shown)
{
    static float s_line[4];
    const SkeletonMeshEdit *const edit = &g_skeleton_mesh;
    *shown = (R2dSkeletonMeshShown){.editing = skeleton_editor_mesh_editing()};
    if (shown->editing == 0u)
    {
        return;
    }
    shown->tool = edit->drawing ? R2D_SKELETON_MESH_NEW : edit->tool;
    shown->options = edit->options;
    shown->open = edit->drawing ? 1u : 0u;
    shown->places = edit->drawing ? edit->drawn_places : edit->places;
    shown->vertices = edit->drawing ? edit->drawn_count : edit->mesh.set.vertices;
    shown->hull = edit->drawing ? edit->drawn_count : edit->mesh.hull;
    shown->edge = edit->mesh.edge;
    shown->edges = edit->drawing ? 0u : edit->mesh.edges;
    shown->triangle = edit->mesh.triangle;
    shown->triangles = edit->drawing ? 0u : edit->mesh.triangles;
    shown->picks = edit->picks;
    shown->border = skeleton_editor_mesh_borders(&shown->borders);
    shown->shared = skeleton_editor_wire_shared(edit->mesh.set.attachment);
    skeleton_editor_mesh_trace_shown(shown);
    if ((edit->drag == SKELETON_MESH_DRAG_EDGE) && edit->moved)
    {
        s_line[0] = edit->places[2u * edit->vertex];
        s_line[1] = edit->places[(2u * edit->vertex) + 1u];
        s_line[2] = edit->end[0];
        s_line[3] = edit->end[1];
        shown->line = s_line;
    }
}
