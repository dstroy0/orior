// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_build.c: a mesh made from a list of its vertices, for the tools of the edit mode (edit_mesh_vertex.c).
//
// A vertex that stays takes its numbers whole. A new vertex takes the shares of the three vertices of the triangle that
// it lies in. Thus the mesh keeps its shape on its bones. The triangles then come anew from the hull, the inner
// vertices and the manual edges (mesh.h)
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the most weights that the three sources of a new vertex have
#define MESH_WEIGHTS (3u * REDDO2D_VERTEX_BONES)
// a share far below that of each triangle
#define MESH_FAR (-1.0e30)

void edit_mesh_place(const Reddo2dEditMesh *mesh, unsigned int vertex, float *place)
{
    place[0] = mesh->uv[2u * vertex] * mesh->width;
    place[1] = mesh->uv[(2u * vertex) + 1u] * mesh->height;
}

int edit_mesh_triangled(Reddo2dEditMesh *mesh)
{
    float places[2u * REDDO2D_EDIT_VERTICES];
    for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
    {
        edit_mesh_place(mesh, vertex, &places[2u * vertex]);
    }
    mesh->triangles =
        EMBED_CALL(reddo2d_mesh.triangulated, Reddo2dMeshCfg, .places = places, .vertices = mesh->set.vertices,
                   .hull = mesh->hull, .edge_pairs = mesh->edge, .edges = mesh->edges, .triangles_out = mesh->triangle);
    return mesh->triangles != 0u;
}

// 1 where the vertices `one` and `other` are neighbors on a hull of `hull` vertices
static int mesh_hull_edge(unsigned int hull, unsigned int one, unsigned int other)
{
    const unsigned int low = (one < other) ? one : other;
    const unsigned int high = (one < other) ? other : one;
    return (high < hull) && ((high == (low + 1u)) || ((low == 0u) && ((high + 1u) == hull)));
}

void edit_mesh_edge_put(Reddo2dEditMesh *mesh, unsigned int one, unsigned int other)
{
    int out = (one == other) || mesh_hull_edge(mesh->hull, one, other) || (mesh->edges == REDDO2D_EDIT_MESH_EDGES);
    for (unsigned int at = 0u; !out && (at < mesh->edges); at += 1u)
    {
        const unsigned int *const edge = &mesh->edge[2u * at];
        out = ((edge[0] == one) && (edge[1] == other)) || ((edge[0] == other) && (edge[1] == one));
    }
    if (!out)
    {
        mesh->edge[2u * mesh->edges] = one;
        mesh->edge[(2u * mesh->edges) + 1u] = other;
        mesh->edges += 1u;
    }
}

double edit_mesh_shares(const Reddo2dEditMesh *mesh, float x, float y, Reddo2dEditMeshShare *share)
{
    double greatest = MESH_FAR;
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const unsigned int *const held = &mesh->triangle[3u * at];
        float place[3][2];
        for (unsigned int corner = 0u; corner < 3u; corner += 1u)
        {
            edit_mesh_place(mesh, held[corner], place[corner]);
        }
        const double one_x = (double)place[1][0] - (double)place[0][0];
        const double one_y = (double)place[1][1] - (double)place[0][1];
        const double two_x = (double)place[2][0] - (double)place[0][0];
        const double two_y = (double)place[2][1] - (double)place[0][1];
        const double way_x = (double)x - (double)place[0][0];
        const double way_y = (double)y - (double)place[0][1];
        const double area = (one_x * two_y) - (one_y * two_x);
        if (area == 0.0)
        {
            continue;
        }
        const double second = ((way_x * two_y) - (way_y * two_x)) / area;
        const double third = ((one_x * way_y) - (one_y * way_x)) / area;
        const double first = 1.0 - second - third;
        const double low = (second < third) ? second : third;
        const double least = (first < low) ? first : low;
        if (least > greatest)
        {
            greatest = least;
            // a share is far inside the range of a float
            *share = (Reddo2dEditMeshShare){{held[0], held[1], held[2]}, {(float)first, (float)second, (float)third}};
        }
    }
    return greatest;
}

// The numbers of a new vertex with weights after those of `to`, at its place in the world. It takes the weights of its
// three sources by their shares. The REDDO2D_VERTEX_BONES greatest stay, and they add to 1
static void mesh_weights_put(const Reddo2dEditCfg *args, Reddo2dEditVertices *to, const Reddo2dEditMeshShare *share,
                             const unsigned int *numbers, const unsigned int *weights)
{
    const Reddo2dEditVertices *const from = &args->mesh_read->set;
    unsigned int bone[MESH_WEIGHTS];
    float weight[MESH_WEIGHTS];
    unsigned int count = 0u;
    for (unsigned int each = 0u; each < 3u; each += 1u)
    {
        const unsigned int source = share->source[each];
        const unsigned int bones = (edit_vertex_size(from, numbers[source]) - 1u) / 3u;
        // a place outside the hull has a share below 0, and no weight goes below 0
        const float part = arith_max_f32(share->share[each], 0.0f);
        for (unsigned int own = 0u; own < bones; own += 1u)
        {
            unsigned int at = 0u;
            while ((at < count) && (bone[at] != from->bone[weights[source] + own]))
            {
                at += 1u;
            }
            weight[at] = ((at < count) ? weight[at] : 0.0f) + (part * from->number[numbers[source] + 3u + (3u * own)]);
            bone[at] = from->bone[weights[source] + own];
            count += (at == count) ? 1u : 0u;
        }
    }
    // the greatest weights come to the front, one for each place
    const unsigned int most = (count < REDDO2D_VERTEX_BONES) ? count : REDDO2D_VERTEX_BONES;
    unsigned int kept = 0u;
    float sum = 0.0f;
    for (unsigned int at = 0u; at < most; at += 1u)
    {
        unsigned int greatest = at;
        for (unsigned int other = at + 1u; other < count; other += 1u)
        {
            greatest = (weight[other] > weight[greatest]) ? other : greatest;
        }
        const float value = weight[greatest];
        const unsigned int place = bone[greatest];
        weight[greatest] = weight[at];
        bone[greatest] = bone[at];
        weight[at] = value;
        bone[at] = place;
        // the first weight stays, and so the vertex has a bone at least
        kept += ((at == 0u) || (value > 0.0f)) ? 1u : 0u;
        sum += value;
    }
    const float *const world = &to->world[2u * to->vertices];
    float *const number = &to->number[to->numbers];
    // a count of bones is a small whole number, and a float holds it whole
    number[0] = (float)kept;
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        const Reddo2dPoseBone *const own = &args->pose_read->bones[bone[at]];
        const double way[2] = {(double)world[0] - (double)own->world_x, (double)world[1] - (double)own->world_y};
        edit_mesh_turned_back(own, way, &number[1u + (3u * at)]);
        number[3u + (3u * at)] = (sum > 0.0f) ? (weight[at] / sum) : 1.0f;
        to->bone[to->weights + at] = bone[at];
    }
    to->numbers += 1u + (3u * kept);
    to->weights += kept;
}

// A vertex with the shares `share` of the old mesh after the vertices of `to`. 1, or 0 where `to` is at its bounds
static int mesh_shared_put(const Reddo2dEditCfg *args, Reddo2dEditVertices *to, const Reddo2dEditMeshShare *share,
                           const unsigned int *numbers, const unsigned int *weights)
{
    const Reddo2dEditVertices *const from = &args->mesh_read->set;
    if ((to->vertices == REDDO2D_EDIT_VERTICES) ||
        ((to->numbers + 1u + (3u * REDDO2D_VERTEX_BONES)) > REDDO2D_EDIT_NUMBERS) ||
        ((to->weights + REDDO2D_VERTEX_BONES) > REDDO2D_EDIT_WEIGHTS))
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        double world = 0.0;
        double local = 0.0;
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            const unsigned int source = share->source[each];
            world += (double)from->world[(2u * source) + axis] * (double)share->share[each];
            local += (double)from->number[numbers[source] + axis] * (double)share->share[each];
        }
        // the places of a mesh are far inside the range of a float
        to->world[(2u * to->vertices) + axis] = (float)world;
        to->number[to->numbers + axis] = (float)local;
    }
    if (from->weighted != 0u)
    {
        mesh_weights_put(args, to, share, numbers, weights);
    }
    else
    {
        to->numbers += 2u;
    }
    to->vertices += 1u;
    return 1;
}

int edit_mesh_built(const Reddo2dEditCfg *args, const EditMeshList *list, unsigned int skipped)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    Reddo2dEditMesh *const to = args->mesh_out;
    unsigned int numbers[REDDO2D_EDIT_VERTICES];
    unsigned int weights[REDDO2D_EDIT_VERTICES];
    unsigned int now[REDDO2D_EDIT_VERTICES];
    edit_vertices_walked(&from->set, numbers, weights);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = now, .val = 0xff, .bytes = sizeof(now));
    edit_vertices_emptied(&to->set, &from->set);
    to->width = from->width;
    to->height = from->height;
    to->hull = list->hull;
    to->renewed = 0u;
    to->edges = 0u;
    int put = list->hull >= 3u;
    for (unsigned int at = 0u; put && (at < list->count); at += 1u)
    {
        const EditMeshEntry *const entry = &list->entry[at];
        Reddo2dEditMeshShare *const share = &to->share[at];
        if (entry->shares != 0u)
        {
            put = (edit_mesh_shares(from, entry->x, entry->y, share) > MESH_FAR) &&
                  mesh_shared_put(args, &to->set, share, numbers, weights);
        }
        else
        {
            *share = (Reddo2dEditMeshShare){{entry->old, 0u, 0u}, {1.0f, 0.0f, 0.0f}};
            put = edit_vertex_put(&to->set, &from->set, entry->old, numbers[entry->old], weights[entry->old]);
        }
        to->uv[2u * at] = entry->x / from->width;
        to->uv[(2u * at) + 1u] = entry->y / from->height;
        if (entry->old != REDDO2D_NONE)
        {
            now[entry->old] = at;
        }
    }
    for (unsigned int at = 0u; put && (at < from->edges); at += 1u)
    {
        const unsigned int one = now[from->edge[2u * at]];
        const unsigned int other = now[from->edge[(2u * at) + 1u]];
        if ((at != skipped) && (one != REDDO2D_NONE) && (other != REDDO2D_NONE))
        {
            edit_mesh_edge_put(to, one, other);
        }
    }
    return put && edit_mesh_triangled(to);
}
