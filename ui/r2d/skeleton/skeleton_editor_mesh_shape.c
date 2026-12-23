// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeleton_editor_mesh_shape.c: a mesh outside of Edit Mesh. The viewport draws the edges and the vertices of the
// selected mesh, and of each mesh with Wireframe on. The tools of the toolbar work on a selected mesh as they work on a
// path (skeleton_editor_vertices.c).
//
// A mesh has vertices alone, and its rotation and its scale are for the user, as in Spine. Rotate and Scale on the
// whole mesh move its vertices and change `rotation`, `scaleX` and `scaleY` of its statement. Freeze takes the three
// keys out, and the vertices stay
#include "skeleton_editor_internal.h"

#include "../../../includes/editor/view.h"
#include "../../../includes/reddo/reddo2d/edit_mesh.h"
#include "memoria_operor/memoria_operor.h"

// The most meshes whose edges the viewport draws, and the room of the places of their triangles and manual edges. The
// selected mesh comes first, and a mesh past the room draws no edges
#define MESH_WIRES 64u
#define MESH_WIRE_PLACES 65536u
// what a press changes in the statement of the mesh
#define MESH_HEAD_FREEZE 0u
#define MESH_HEAD_WIREFRAME 1u
#define MESH_HEAD_INHERITS 2u

static R2dSkeletonWire s_wires[MESH_WIRES];
static unsigned int s_wire_count;
static unsigned int s_wire_place[MESH_WIRE_PLACES];
static unsigned int s_wire_places;

// the `count` places of vertices from the number `first` of `skeleton`, kept in the room of the wires
static const unsigned int *wire_places_kept(const Reddo2dSkeleton *skeleton, unsigned int first, unsigned int count)
{
    unsigned int *const kept = &s_wire_place[s_wire_places];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // the read keeps each place of a vertex a whole number that is not past the count of the vertices
        kept[at] = (unsigned int)skeleton->numbers[first + at];
    }
    s_wire_places += count;
    return kept;
}

// 1 where the attachment `at` of `skeleton` is a linked mesh, or has a linked mesh
static unsigned int wire_shared(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    unsigned int shared = (skeleton->attachments[at].type == REDDO2D_ATTACHMENT_LINKEDMESH) ? 1u : 0u;
    for (unsigned int each = 0u; (shared == 0u) && (each < skeleton->count.attachments); each += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[each];
        shared = ((one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == at)) ? 1u : 0u;
    }
    return shared;
}

// The edges of the attachment `at` of `skeleton` kept, where it is a mesh and the room holds them. A linked mesh has
// the edges of its parent
static void wire_kept(const Reddo2dSkeleton *skeleton, unsigned int at)
{
    const Reddo2dAttachment *const own = &skeleton->attachments[at];
    const Reddo2dAttachment *const mesh =
        (own->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[own->parent] : own;
    const unsigned int room = MESH_WIRE_PLACES - s_wire_places;
    if ((mesh->type != REDDO2D_ATTACHMENT_MESH) || (s_wire_count == MESH_WIRES) || (mesh->triangles > room) ||
        (mesh->edges > (room - mesh->triangles)))
    {
        return;
    }
    // the hull is a whole number that is not past the count of the vertices
    const unsigned int hull = (unsigned int)mesh->value[REDDO2D_ATTACHMENT_HULL];
    const unsigned int *const triangle = wire_places_kept(skeleton, mesh->first_triangle, mesh->triangles);
    const unsigned int *const edge = wire_places_kept(skeleton, mesh->first_edge, mesh->edges);
    s_wires[s_wire_count] = (R2dSkeletonWire){.attachment = at,
                                              .wireframe = (own->value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0) ? 1u : 0u,
                                              .shared = wire_shared(skeleton, at),
                                              .vertices = mesh->vertices,
                                              .hull = (hull != 0u) ? hull : mesh->vertices,
                                              .edge = edge,
                                              .edges = mesh->edges / 2u,
                                              .triangle = triangle,
                                              .triangles = mesh->triangles / 3u};
    s_wire_count += 1u;
}

void skeleton_editor_wires_read(const Reddo2dSkeleton *skeleton, unsigned int selected)
{
    s_wire_count = 0u;
    s_wire_places = 0u;
    if (selected != REDDO2D_NONE)
    {
        wire_kept(skeleton, selected);
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const int picked = skeleton_editor_slot_picked(skeleton_editor_attachment_slot(at));
        if ((at != selected) && (picked || (skeleton->attachments[at].value[REDDO2D_ATTACHMENT_WIREFRAME] != 0.0)))
        {
            wire_kept(skeleton, at);
        }
    }
}

void skeleton_editor_wires_shown(R2dSkeletonEditorShown *shown)
{
    shown->wires = s_wires;
    shown->wire_count = s_wire_count;
}

unsigned int skeleton_editor_wire_shared(unsigned int attachment)
{
    unsigned int shared = 0u;
    for (unsigned int at = 0u; at < s_wire_count; at += 1u)
    {
        shared |= (s_wires[at].attachment == attachment) ? s_wires[at].shared : 0u;
    }
    return shared;
}

int skeleton_editor_mesh_shaped(void)
{
    return (g_skeleton_editor.shape != 0u) && (g_skeleton_editor.shape_type == REDDO2D_ATTACHMENT_MESH);
}

int r2d_skeleton_vertices_emptied(const R2dSkeletonEditorCfg *args)
{
    (void)args;
    unsigned long long *const picks = g_skeleton_editor.vertex_picks;
    unsigned long long picked = 0ULL;
    for (unsigned int word = 0u; word < REDDO2D_EDIT_VERTEX_WORDS; word += 1u)
    {
        picked |= picks[word];
    }
    const int empties = skeleton_editor_mesh_shaped() && (picked != 0ULL);
    if (empties)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = picks, .val = 0, .bytes = sizeof(g_skeleton_editor.vertex_picks));
    }
    return empties;
}

void skeleton_editor_mesh_shape_put(const SkeletonVertexRead *read, const Reddo2dSkeleton *skeleton,
                                    const Reddo2dEditVertices *made, unsigned int line, const float *transform)
{
    char *const block = g_platform_guard->temporary_buf_alloc(SKELETON_VERTEX_BLOCK_BYTES, g_skeleton_owner);
    if (block == NULL)
    {
        return;
    }
    VerbaLinea whole = mmgr_line_over(block, SKELETON_VERTEX_BLOCK_BYTES);
    unsigned int lines = 0u;
    if (EMBED_CALL(reddo2d_edit.vertices_written, Reddo2dEditCfg, .text = read->text, .length = read->length,
                   .line = line, .skeleton_read = skeleton, .vertices_read = made, .out = &whole, .lines_out = &lines))
    {
        const Reddo2dEditCfg head = {.transform_read = transform};
        (void)skeleton_editor_block_headed(
            read, &(SkeletonBlock){.text = block, .length = whole.at, .line = line, .lines = lines},
            reddo2d_edit_mesh.transformed, &head);
    }
    g_platform_guard->buf_release(block, g_skeleton_owner);
}

// The statement of the mesh at the line of the read written again, with no transform or with `wireframe` turned. That
// of a linked mesh takes `timelines` turned
static void mesh_head_put(const Reddo2dSkeleton *skeleton, void *context)
{
    static const float s_still[3] = {0.0f, 1.0f, 1.0f};
    SkeletonVertexRead *const read = (SkeletonVertexRead *)context;
    unsigned int at = 0u;
    while ((at < skeleton->count.attachments) && (skeleton->attachments[at].line != read->line))
    {
        at += 1u;
    }
    const char *const from = skeleton_editor_lines_jumped(read, read->text, (unsigned long long)read->line - 1ULL);
    const int inherits = read->at == MESH_HEAD_INHERITS;
    const unsigned int type = inherits ? REDDO2D_ATTACHMENT_LINKEDMESH : REDDO2D_ATTACHMENT_MESH;
    if ((at == skeleton->count.attachments) || (from == NULL) || (skeleton->attachments[at].type != type))
    {
        return;
    }
    const char *const end = read->text + read->length;
    const char *const next = EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = '\n', .bytes = (size_t)(end - from));
    const unsigned int turned = inherits ? REDDO2D_ATTACHMENT_TIMELINES : REDDO2D_ATTACHMENT_WIREFRAME;
    const int on = skeleton->attachments[at].value[turned] != 0.0;
    const int freezes = read->at == MESH_HEAD_FREEZE;
    const Reddo2dEditCfg head = {.transform_read = s_still,
                                 .key_word = inherits ? "timelines" : "wireframe",
                                 .value_word = on ? "false" : "true"};
    (void)skeleton_editor_block_headed(
        read,
        &(SkeletonBlock){
            .text = from, .length = (size_t)(((next != NULL) ? next : end) - from), .line = read->line, .lines = 1u},
        freezes ? reddo2d_edit_mesh.transformed : reddo2d_edit.attachment_keyed, &head);
}

// the change `change` of the statement of the picked mesh of the tree. 1 where the text changed
static int mesh_head_changed(const char *key, unsigned int change)
{
    const SkeletonEditor *const editor = &g_skeleton_editor;
    const unsigned int offered = (change == MESH_HEAD_INHERITS) ? R2D_SKELETON_MESH_LINKED : R2D_SKELETON_MESH_ON;
    if (skeleton_editor_mesh_offered() != offered)
    {
        return 0;
    }
    SkeletonVertexRead read = {.use = mesh_head_put, .line = editor->tree[editor->attachment_row].line, .at = change};
    skeleton_editor_vertices_write_emptied();
    skeleton_editor_vertices_each(key, &read);
    if (!skeleton_editor_vertices_replaced(key, VIEW_DRAG_NONE))
    {
        return 0;
    }
    // the row and the edges take the new statement before the next bake
    skeleton_editor_tree_read();
    return 1;
}

int r2d_skeleton_mesh_frozen(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, MESH_HEAD_FREEZE);
}

int r2d_skeleton_mesh_wired(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, MESH_HEAD_WIREFRAME);
}

int r2d_skeleton_mesh_inherited(const R2dSkeletonEditorCfg *args)
{
    return mesh_head_changed(args->key, MESH_HEAD_INHERITS);
}
