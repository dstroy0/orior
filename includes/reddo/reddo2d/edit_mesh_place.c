// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh_place.c: a place of a mesh in the frame, and its place on the image of the mesh
#include "edit_mesh_place.h"

#include "../../base/arith/arith.h"

// the least area of a triangle that maps a place
#define PLACE_AREA 0.000001f
// the reach of a side of the image, in reaches of the press
#define PLACE_NEAR 4.0f
// The bytes that a new mesh adds to the text at most. A number takes PLACE_NUMBER of them, and a weight takes the name
// of its bone too. The statement and the words of its lists take PLACE_WORDS
#define PLACE_NUMBER 24u
#define PLACE_WORDS 4096u

// The place `x`, `y` in the triangle of the places `one`, `two` and `three`, as the shares of the three corners into
// `share`. The answer is the double of the area of the triangle, and 0 gives no shares
static float place_shared(const float *one, const float *two, const float *three, float x, float y, float *share)
{
    const float area = ((two[0] - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (two[1] - one[1]));
    if (arith_abs_f32(area) <= PLACE_AREA)
    {
        return 0.0f;
    }
    share[1] = (((x - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (y - one[1]))) / area;
    share[2] = (((two[0] - one[0]) * (y - one[1])) - ((x - one[0]) * (two[1] - one[1]))) / area;
    share[0] = 1.0f - share[1] - share[2];
    return arith_abs_f32(area);
}

float reddo2d_mesh_place_imaged(const Reddo2dMeshPlaceCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    const float *const world = mesh->set.world;
    float *const image = args->place_out;
    float least = 0.0f;
    float scale = 0.0f;
    // the triangle that holds the place has the greatest least share, and outside the mesh the nearest one goes on
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const unsigned int *const corner = &mesh->triangle[3u * at];
        float share[3];
        const float area = place_shared(&world[2u * corner[0]], &world[2u * corner[1]], &world[2u * corner[2]], args->x,
                                        args->y, share);
        const float low = arith_min_f32(share[0], arith_min_f32(share[1], share[2]));
        if ((area == 0.0f) || ((scale != 0.0f) && (low <= least)))
        {
            continue;
        }
        const float *const one = &mesh->uv[2u * corner[0]];
        const float *const two = &mesh->uv[2u * corner[1]];
        const float *const three = &mesh->uv[2u * corner[2]];
        image[0] = ((share[0] * one[0]) + (share[1] * two[0]) + (share[2] * three[0])) * mesh->width;
        image[1] = ((share[0] * one[1]) + (share[1] * two[1]) + (share[2] * three[1])) * mesh->height;
        const float side = (((two[0] - one[0]) * (three[1] - one[1])) - ((three[0] - one[0]) * (two[1] - one[1]))) *
                           mesh->width * mesh->height;
        // the root of the share of the areas is the share of the lengths
        const float grown = arith_root_f32(arith_abs_f32(side) / area);
        least = (grown > 0.0f) ? low : least;
        scale = (grown > 0.0f) ? grown : scale;
    }
    return scale;
}

void reddo2d_mesh_place_cornered(const Reddo2dMeshPlaceCfg *args)
{
    const float *const world = args->mesh_read->set.world;
    const float across = args->x / args->mesh_read->width;
    const float down = args->y / args->mesh_read->height;
    args->place_out[0] = world[0] + (across * (world[2] - world[0])) + (down * (world[6] - world[0]));
    args->place_out[1] = world[1] + (across * (world[3] - world[1])) + (down * (world[7] - world[1]));
}

// The place `image` on the image in the frame through the first triangle of `mesh` at the vertex `vertex` that has an
// area, into `place_out`. 1, or 0 where no triangle has one
static int border_placed(const Reddo2dEditMesh *mesh, unsigned int vertex, const float *image, float *place_out)
{
    for (unsigned int at = 0u; at < mesh->triangles; at += 1u)
    {
        const unsigned int *const corner = &mesh->triangle[3u * at];
        if ((corner[0] != vertex) && (corner[1] != vertex) && (corner[2] != vertex))
        {
            continue;
        }
        float place[3][2];
        for (unsigned int each = 0u; each < 3u; each += 1u)
        {
            place[each][0] = mesh->uv[2u * corner[each]] * mesh->width;
            place[each][1] = mesh->uv[(2u * corner[each]) + 1u] * mesh->height;
        }
        float share[3];
        if (place_shared(place[0], place[1], place[2], image[0], image[1], share) == 0.0f)
        {
            continue;
        }
        for (unsigned int axis = 0u; axis < 2u; axis += 1u)
        {
            place_out[axis] = (share[0] * mesh->set.world[(2u * corner[0]) + axis]) +
                              (share[1] * mesh->set.world[(2u * corner[1]) + axis]) +
                              (share[2] * mesh->set.world[(2u * corner[2]) + axis]);
        }
        return 1;
    }
    return 0;
}

unsigned int reddo2d_mesh_place_bordered(const Reddo2dMeshPlaceCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    const float wide = mesh->width;
    const float high = mesh->height;
    unsigned int count = 0u;
    // the two ends of the left, the right, the top and the bottom side on the image
    const float ends[REDDO2D_MESH_PLACE_SIDES][4] = {
        {0.0f, 0.0f, 0.0f, high}, {wide, 0.0f, wide, high}, {0.0f, 0.0f, wide, 0.0f}, {0.0f, high, wide, high}};
    for (unsigned int side = 0u; side < REDDO2D_MESH_PLACE_SIDES; side += 1u)
    {
        float nearest = args->grip * PLACE_NEAR;
        unsigned int found = REDDO2D_NONE;
        for (unsigned int vertex = 0u; vertex < mesh->set.vertices; vertex += 1u)
        {
            const int picked = ((args->vertex_picks[vertex / 64u] >> (vertex % 64u)) & 1ULL) != 0ULL;
            const float x = mesh->uv[2u * vertex] * wide;
            const float y = mesh->uv[(2u * vertex) + 1u] * high;
            const float ways[REDDO2D_MESH_PLACE_SIDES] = {x, wide - x, y, high - y};
            const int near = picked && (ways[side] <= nearest);
            found = near ? vertex : found;
            nearest = near ? ways[side] : nearest;
        }
        float *const line = &args->lines_out[4u * count];
        const int placed = (found != REDDO2D_NONE) && border_placed(mesh, found, &ends[side][0], &line[0]) &&
                           border_placed(mesh, found, &ends[side][2], &line[2]);
        count += placed ? 1u : 0u;
    }
    return count;
}

unsigned int reddo2d_mesh_place_nearest(const Reddo2dMeshPlaceCfg *args)
{
    float nearest = args->grip * args->grip;
    unsigned int found = REDDO2D_NONE;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const float across = args->places_read[2u * at] - args->x;
        const float down = args->places_read[(2u * at) + 1u] - args->y;
        const float far = (across * across) + (down * down);
        found = (far <= nearest) ? at : found;
        nearest = (far <= nearest) ? far : nearest;
    }
    return found;
}

// the count of the deform keys of `skeleton`
static size_t deform_keys(const Reddo2dSkeleton *skeleton)
{
    size_t deforms = 0u;
    for (unsigned int key = 0u; key < skeleton->count.keys; key += 1u)
    {
        deforms += (skeleton->keys[key].timeline == REDDO2D_TIMELINE_DEFORM) ? 1u : 0u;
    }
    return deforms;
}

// The bytes of a text of `length` bytes with `numbers` more numbers, and the lines of `bind` and the names of the bones
// of the weights of `set`. A text is under REDDO2D_FILE_BYTES, and the rooms inside the bounds fit a size
static size_t text_room(unsigned long long length, size_t numbers, const Reddo2dEditVertices *set)
{
    const size_t binds = (size_t)set->binds * (REDDO2D_CHAIN_BYTES + (REDDO2D_BIND_NUMBERS * PLACE_NUMBER));
    return (size_t)length + (numbers * PLACE_NUMBER) + ((size_t)set->weights * REDDO2D_CHAIN_BYTES) + binds +
           PLACE_WORDS;
}

size_t reddo2d_mesh_place_mesh_room(const Reddo2dMeshPlaceCfg *args)
{
    const Reddo2dEditMesh *const mesh = args->mesh_read;
    // the deform keys of a new mesh go
    const size_t deforms = (mesh->renewed == 0u) ? deform_keys(args->skeleton_read) : 0u;
    const size_t numbers = ((size_t)mesh->set.vertices * 2u * (deforms + 1u)) + mesh->set.numbers +
                           ((size_t)mesh->edges * 2u) + ((size_t)mesh->triangles * 3u);
    return text_room(args->length, numbers, &mesh->set);
}

size_t reddo2d_mesh_place_vertices_room(const Reddo2dMeshPlaceCfg *args)
{
    const Reddo2dEditVertices *const set = args->vertices_read;
    // each deform key can take two numbers for each weight, or for each vertex with no weights
    const size_t moved = (size_t)set->vertices + set->weights;
    // the last count is that of the lengths of a path, one at most for each vertex
    const size_t numbers = (moved * 2u * deform_keys(args->skeleton_read)) + set->numbers + set->vertices;
    return text_room(args->length, numbers, set);
}
