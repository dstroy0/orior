// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_vertex.c: the take of a mesh, and the Modify, Create and Delete tools of its edit mode in Spine. The tools
// work on the image. The place of a vertex there is its UV times the size of the image. Each tool lists the vertices of
// the new mesh, and one build then makes the mesh from the list (edit_mesh_build.c)
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the square of the way inside which a vertex lies on a side of the hull
#define MESH_ON_SIDE 0.000001f

// The world place of each vertex of `set` in the pose of `args`
static void mesh_world_put(const Reddo2dEditCfg *args, Reddo2dEditVertices *set)
{
    const Reddo2dPose *const pose = args->pose_read;
    const unsigned int own = pose->skeleton->slots[set->slot].bone;
    unsigned int number = 0u;
    unsigned int weight = 0u;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const int weighted = set->weighted != 0u;
        const unsigned int size = edit_vertex_size(set, number);
        const unsigned int bones = weighted ? ((size - 1u) / 3u) : 1u;
        double x = 0.0;
        double y = 0.0;
        for (unsigned int each = 0u; each < bones; each += 1u)
        {
            const float *const at = &set->number[number + (weighted ? (1u + (3u * each)) : 0u)];
            const Reddo2dPoseBone *const bone = &pose->bones[weighted ? set->bone[weight + each] : own];
            const double share = weighted ? (double)at[2] : 1.0;
            const double across = (double)at[0];
            const double down = (double)at[1];
            x += (((double)bone->a * across) + ((double)bone->b * down) + (double)bone->world_x) * share;
            y += (((double)bone->c * across) + ((double)bone->d * down) + (double)bone->world_y) * share;
        }
        // a place in the world is far inside the range of a float
        set->world[2u * vertex] = (float)x;
        set->world[(2u * vertex) + 1u] = (float)y;
        number += size;
        weight += weighted ? bones : 0u;
    }
}

int reddo2d_edit_mesh_taken(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    if (args->attachment >= skeleton->count.attachments)
    {
        return 0;
    }
    const Reddo2dAttachment *const attachment = &skeleton->attachments[args->attachment];
    Reddo2dEditMesh *const mesh = args->mesh_out;
    double size[2];
    if ((attachment->type != REDDO2D_ATTACHMENT_MESH) || (attachment->vertices > REDDO2D_EDIT_VERTICES) ||
        (attachment->numbers > REDDO2D_EDIT_NUMBERS) || (attachment->links > REDDO2D_EDIT_WEIGHTS) ||
        (attachment->triangles > (3u * REDDO2D_MESH_TRIANGLES)) || !edit_mesh_image_size(args, attachment, size))
    {
        return 0;
    }
    Reddo2dEditVertices *const set = &mesh->set;
    const Reddo2dEditVertices head = {.slot = attachment->slot,
                                      .attachment = args->attachment,
                                      .type = REDDO2D_ATTACHMENT_MESH,
                                      .weighted = attachment->weighted};
    edit_vertices_emptied(set, &head);
    set->vertices = attachment->vertices;
    set->numbers = attachment->numbers;
    set->weights = attachment->links;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = set->number, .src = &skeleton->numbers[attachment->first_number],
               .bytes = attachment->numbers * sizeof(float));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = mesh->uv, .src = &skeleton->numbers[attachment->first_uv],
               .bytes = attachment->uvs * sizeof(float));
    for (unsigned int weight = 0u; weight < attachment->links; weight += 1u)
    {
        set->bone[weight] = REDDO2D_SKELETON_INDEX(skeleton->links[attachment->first_link + weight]);
    }
    mesh_world_put(args, set);
    // the size of an image is far inside the range of a float
    mesh->width = (float)size[0];
    mesh->height = (float)size[1];
    // the read keeps the hull and each place of a vertex a whole number that is not past the count of the vertices
    const unsigned int hull = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_HULL];
    mesh->hull = (hull != 0u) ? hull : attachment->vertices;
    mesh->renewed = 0u;
    mesh->edges = 0u;
    for (unsigned int at = 0u; at < attachment->edges; at += 2u)
    {
        const float *const edge = &skeleton->numbers[attachment->first_edge + at];
        edit_mesh_edge_put(mesh, (unsigned int)edge[0], (unsigned int)edge[1]);
    }
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        mesh->share[vertex] = (Reddo2dEditMeshShare){{vertex, 0u, 0u}, {1.0f, 0.0f, 0.0f}};
    }
    // the count of the places of the triangles is whole threes
    mesh->triangles = attachment->triangles / 3u;
    for (unsigned int at = 0u; at < attachment->triangles; at += 1u)
    {
        mesh->triangle[at] = (unsigned int)skeleton->numbers[attachment->first_triangle + at];
    }
    return 1;
}

unsigned int reddo2d_edit_mesh_vertex_found(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        float place[2];
        edit_mesh_place(mesh, vertex, place);
        const float across = place[0] - args->x;
        const float down = place[1] - args->y;
        const float far = (across * across) + (down * down);
        found = (far <= nearest) ? vertex : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

// The place nearest `x`, `y` on the line from `start` to `end` into `on`. The answer is the square of the way to it
static float mesh_line_near(const float *start, const float *end, float x, float y, float *on)
{
    const float across = end[0] - start[0];
    const float down = end[1] - start[1];
    const float whole = (across * across) + (down * down);
    const float along = ((x - start[0]) * across) + ((y - start[1]) * down);
    // an edge with no length has its place at its start
    const float share = (whole > 0.0f) ? arith_min_f32(arith_max_f32(along / whole, 0.0f), 1.0f) : 0.0f;
    on[0] = start[0] + (across * share);
    on[1] = start[1] + (down * share);
    return ((on[0] - x) * (on[0] - x)) + ((on[1] - y) * (on[1] - y));
}

// The place nearest the place of `args` on the edge of `mesh` from `one` to `other` into `on`. The answer is the square
// of the way to it
static float mesh_edge_near(const Reddo2dEditMesh *mesh, unsigned int one, unsigned int other,
                            const Reddo2dEditCfg *args, float *on)
{
    float start[2];
    float end[2];
    edit_mesh_place(mesh, one, start);
    edit_mesh_place(mesh, other, end);
    return mesh_line_near(start, end, args->x, args->y, on);
}

// the manual edge nearest the place of `args`, inside `grip` of it, or REDDO2D_NONE, with the place on it into `on`
static unsigned int mesh_manual_found(const Reddo2dEditCfg *args, float *on)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < mesh->edges; at += 1u)
    {
        float place[2];
        const float far = mesh_edge_near(mesh, mesh->edge[2u * at], mesh->edge[(2u * at) + 1u], args, place);
        const int near = far <= nearest;
        found = near ? at : found;
        on[0] = near ? place[0] : on[0];
        on[1] = near ? place[1] : on[1];
        nearest = near ? far : nearest;
    }
    return found;
}

unsigned int reddo2d_edit_mesh_edge_found(const Reddo2dEditCfg *args)
{
    float on[2] = {0.0f, 0.0f};
    return mesh_manual_found(args, on);
}

// the entry of the vertex `vertex` of the old mesh at its own place
static EditMeshEntry mesh_entry(const Reddo2dEditMesh *mesh, unsigned int vertex)
{
    float place[2];
    edit_mesh_place(mesh, vertex, place);
    return (EditMeshEntry){.old = vertex, .x = place[0], .y = place[1]};
}

// the bit of the vertex `vertex` in the picks of `args`
static int mesh_picked(const Reddo2dEditCfg *args, unsigned int vertex)
{
    return ((args->vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
}

int reddo2d_edit_mesh_moved(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    EditMeshList list = {.count = from->set.vertices, .hull = from->hull};
    for (unsigned int vertex = 0u; vertex < from->set.vertices; vertex += 1u)
    {
        EditMeshEntry entry = mesh_entry(from, vertex);
        if (mesh_picked(args, vertex))
        {
            entry.x = arith_min_f32(arith_max_f32(entry.x + args->x, 0.0f), from->width);
            entry.y = arith_min_f32(arith_max_f32(entry.y + args->y, 0.0f), from->height);
            entry.shares = args->options & REDDO2D_MESH_DEFORMED;
        }
        list.entry[vertex] = entry;
    }
    return edit_mesh_built(args, &list, REDDO2D_NONE);
}

int reddo2d_edit_mesh_vertex_made(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    if (from->set.vertices >= REDDO2D_EDIT_VERTICES)
    {
        return 0;
    }
    EditMeshEntry made = {.old = REDDO2D_NONE,
                          .shares = 1u,
                          .x = arith_min_f32(arith_max_f32(args->x, 0.0f), from->width),
                          .y = arith_min_f32(arith_max_f32(args->y, 0.0f), from->height)};
    float on[2] = {0.0f, 0.0f};
    float nearest = 0.0f;
    unsigned int side = 0u;
    for (unsigned int at = 0u; at < from->hull; at += 1u)
    {
        float place[2];
        const float far = mesh_edge_near(from, at, ((at + 1u) < from->hull) ? (at + 1u) : 0u, args, place);
        const int near = (at == 0u) || (far < nearest);
        side = near ? at : side;
        on[0] = near ? place[0] : on[0];
        on[1] = near ? place[1] : on[1];
        nearest = near ? far : nearest;
    }
    Reddo2dEditMeshShare share;
    const int snapped = nearest <= (args->grip * args->grip);
    const int inner = !snapped && (edit_mesh_shares(from, made.x, made.y, &share) >= 0.0);
    unsigned int edge = REDDO2D_NONE;
    if (snapped)
    {
        made.x = on[0];
        made.y = on[1];
    }
    else if (inner)
    {
        edge = mesh_manual_found(args, on);
        made.x = (edge != REDDO2D_NONE) ? on[0] : made.x;
        made.y = (edge != REDDO2D_NONE) ? on[1] : made.y;
    }
    // a vertex of the hull goes after the start of its edge, and an inner vertex goes last
    const unsigned int place = inner ? from->set.vertices : (side + 1u);
    EditMeshList list = {.count = from->set.vertices + 1u, .hull = from->hull + (inner ? 0u : 1u)};
    for (unsigned int at = 0u; at < list.count; at += 1u)
    {
        list.entry[at] = (at == place) ? made : mesh_entry(from, at - ((at > place) ? 1u : 0u));
    }
    *args->lines_out = place;
    if (!edit_mesh_built(args, &list, edge))
    {
        return 0;
    }
    if (edge != REDDO2D_NONE)
    {
        // the new vertex, the last, splits its manual edge
        edit_mesh_edge_put(args->mesh_out, from->edge[2u * edge], place);
        edit_mesh_edge_put(args->mesh_out, place, from->edge[(2u * edge) + 1u]);
        return edit_mesh_triangled(args->mesh_out);
    }
    return 1;
}

// the double of the area of the hull of `mesh`, below 0 for a hull that goes the other way round
static double mesh_hull_area(const Reddo2dEditMesh *mesh)
{
    double area = 0.0;
    for (unsigned int at = 0u; at < mesh->hull; at += 1u)
    {
        float one[2];
        float other[2];
        edit_mesh_place(mesh, at, one);
        edit_mesh_place(mesh, ((at + 1u) < mesh->hull) ? (at + 1u) : 0u, other);
        area += ((double)one[0] * (double)other[1]) - ((double)other[0] * (double)one[1]);
    }
    return area;
}

// 1 where the hull of `list` holds the place of `entry`. A line from the place to the right crosses the hull an odd
// count of times
static int mesh_hull_holds(const EditMeshList *list, const EditMeshEntry *entry)
{
    int holds = 0;
    for (unsigned int at = 0u; at < list->hull; at += 1u)
    {
        const EditMeshEntry *const one = &list->entry[at];
        const EditMeshEntry *const other = &list->entry[((at + 1u) < list->hull) ? (at + 1u) : 0u];
        if ((one->y > entry->y) != (other->y > entry->y))
        {
            const float share = (entry->y - one->y) / (other->y - one->y);
            holds ^= (entry->x < (one->x + (share * (other->x - one->x)))) ? 1 : 0;
        }
    }
    return holds;
}

// The inner vertices of `list` that the hull does not hold put into the edges that a delete opened. The vertex farthest
// from those edges goes first, and it opens the two edges at its sides. Thus the hull stays inside the hull `from`
static void mesh_hull_covered(const Reddo2dEditMesh *from, EditMeshList *list)
{
    const double area = mesh_hull_area(from);
    unsigned int found = 0u;
    while (found != REDDO2D_NONE)
    {
        found = REDDO2D_NONE;
        unsigned int side = 0u;
        float farthest = -1.0f;
        for (unsigned int inner = list->hull; inner < list->count; inner += 1u)
        {
            const EditMeshEntry *const entry = &list->entry[inner];
            unsigned int own = REDDO2D_NONE;
            float nearest = 0.0f;
            for (unsigned int at = 0u; at < list->hull; at += 1u)
            {
                const EditMeshEntry *const one = &list->entry[at];
                const EditMeshEntry *const other = &list->entry[((at + 1u) < list->hull) ? (at + 1u) : 0u];
                const float start[2] = {one->x, one->y};
                const float end[2] = {other->x, other->y};
                float on[2];
                const float far = mesh_line_near(start, end, entry->x, entry->y, on);
                const int near = (one->opened != 0u) && ((own == REDDO2D_NONE) || (far < nearest));
                own = near ? at : own;
                nearest = near ? far : nearest;
            }
            const int out = (own != REDDO2D_NONE) && ((nearest <= MESH_ON_SIDE) || !mesh_hull_holds(list, entry));
            const int farther = out && (nearest > farthest);
            found = farther ? inner : found;
            side = farther ? own : side;
            farthest = farther ? nearest : farthest;
        }
        if (found == REDDO2D_NONE)
        {
            continue;
        }
        EditMeshEntry entry = list->entry[found];
        entry.opened = 1u;
        unsigned int place = side + 1u;
        if (list->hull == 2u)
        {
            // two vertices have an edge each way, and the new vertex goes where the hull keeps its way round
            const EditMeshEntry *const one = &list->entry[0];
            const EditMeshEntry *const other = &list->entry[1];
            const double turn = (((double)other->x - (double)one->x) * ((double)entry.y - (double)one->y)) -
                                (((double)entry.x - (double)one->x) * ((double)other->y - (double)one->y));
            place = ((turn > 0.0) == (area > 0.0)) ? 2u : 1u;
        }
        for (unsigned int at = found; at > place; at -= 1u)
        {
            list->entry[at] = list->entry[at - 1u];
        }
        list->entry[place] = entry;
        list->hull += 1u;
    }
}

int reddo2d_edit_mesh_vertices_deleted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    EditMeshList list = {.count = 0u, .hull = 0u};
    for (unsigned int vertex = 0u; vertex < from->set.vertices; vertex += 1u)
    {
        if (!mesh_picked(args, vertex))
        {
            const unsigned int next = ((vertex + 1u) < from->hull) ? (vertex + 1u) : 0u;
            list.entry[list.count] = mesh_entry(from, vertex);
            list.entry[list.count].opened = ((vertex < from->hull) && mesh_picked(args, next)) ? 1u : 0u;
            list.count += 1u;
            list.hull += (vertex < from->hull) ? 1u : 0u;
        }
    }
    if (list.hull >= 2u)
    {
        mesh_hull_covered(from, &list);
    }
    return edit_mesh_built(args, &list, REDDO2D_NONE);
}

int reddo2d_edit_mesh_edge_made(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    Reddo2dEditMesh *const to = args->mesh_out;
    if ((args->vertex >= from->set.vertices) || (args->vertex_to >= from->set.vertices))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = sizeof(Reddo2dEditMesh));
    edit_mesh_edge_put(to, args->vertex, args->vertex_to);
    if ((to->edges == from->edges) || !edit_mesh_triangled(to))
    {
        return 0;
    }
    int held = 0;
    for (unsigned int at = 0u; at < (3u * to->triangles); at += 1u)
    {
        const unsigned int one = to->triangle[at];
        const unsigned int next = to->triangle[((at % 3u) == 2u) ? (at - 2u) : (at + 1u)];
        held = held || ((one == args->vertex) && (next == args->vertex_to)) ||
               ((one == args->vertex_to) && (next == args->vertex));
    }
    return held;
}

int reddo2d_edit_mesh_edge_deleted(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    Reddo2dEditMesh *const to = args->mesh_out;
    if (args->edge >= from->edges)
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = sizeof(Reddo2dEditMesh));
    // the last edge takes the place of the edge that goes
    to->edges -= 1u;
    to->edge[2u * args->edge] = to->edge[2u * to->edges];
    to->edge[(2u * args->edge) + 1u] = to->edge[(2u * to->edges) + 1u];
    return edit_mesh_triangled(to);
}
