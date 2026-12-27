// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// edit_mesh.c: the Mesh of Spine for a region, on and off, and the two Resets of a mesh. A region becomes a mesh with a
// vertex in each corner of its image, and its transform goes into their places.
//
// A mesh becomes a region again. The transform of the region takes the UVs of the mesh nearest to the places of its
// vertices, by the least squares. A mesh that no edit moved gives the region that it came from. Its deform keys go, as
// a region has none.
//
// The Resets take the same nearest transform, and put each vertex where its UVs lie on that region
#include "edit_mesh_internal.h"

#include "memoria_operor/memoria_operor.h"

// the corners of a region, as UVs in the order of the hull
#define MESH_CORNERS 4u
static const float s_corners[2u * MESH_CORNERS] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};

// The place of an image on a bone: its middle, and its two sides along the width and along the height
typedef struct
{
    double middle[2];
    double side[2][2];
} MeshPlane;

int edit_mesh_image_size(const Reddo2dEditCfg *args, const Reddo2dAttachment *attachment, double *size)
{
    const int wide = (attachment->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) != 0u;
    const int tall = (attachment->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) != 0u;
    // a float widens to a double with no loss
    size[0] = wide ? attachment->value[REDDO2D_ATTACHMENT_WIDTH] : (double)args->image_width;
    size[1] = tall ? attachment->value[REDDO2D_ATTACHMENT_HEIGHT] : (double)args->image_height;
    return (size[0] > EDIT_MESH_SMALL) && (size[1] > EDIT_MESH_SMALL);
}

void edit_mesh_turned_back(const Reddo2dPoseBone *bone, const double *world, float *place)
{
    const double scale = ((double)bone->a * (double)bone->d) - ((double)bone->b * (double)bone->c);
    const double inverse = ((scale > EDIT_MESH_SMALL) || (scale < -EDIT_MESH_SMALL)) ? (1.0 / scale) : 0.0;
    // a place on a bone is far inside the range of a float
    place[0] = (float)((((double)bone->d * world[0]) - ((double)bone->b * world[1])) * inverse);
    place[1] = (float)((((double)bone->a * world[1]) - ((double)bone->c * world[0])) * inverse);
}

// the mesh of a region of the size at `context` onto `out` for the statement at the byte `at`, with a vertex in each
// corner
static void mesh_corners_block(const Reddo2dEditCfg *args, const void *context, unsigned int at)
{
    const double *const size = (const double *)context;
    const Reddo2dAttachment *const region = &args->skeleton_read->attachments[args->attachment];
    VerbaLinea *const out = args->out;
    edit_mesh_statement_put(args, at, size);
    mmgr_line_put(out, " hull 4\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\nvertices");
    const double *const value = region->value;
    const double turn = value[REDDO2D_ATTACHMENT_ROTATION] * (ARITH_PI / 180.0);
    const double cosine = arith_cos(turn);
    const double sine = arith_sin(turn);
    for (unsigned int corner = 0u; corner < MESH_CORNERS; corner += 1u)
    {
        const double u = (double)s_corners[2u * corner] - 0.5;
        const double v = (double)s_corners[(2u * corner) + 1u] - 0.5;
        const double across = u * size[0] * value[REDDO2D_ATTACHMENT_SCALE_X];
        const double down = v * size[1] * value[REDDO2D_ATTACHMENT_SCALE_Y];
        // the places of a region are far inside the range of a float
        edit_number_put(out, (float)(value[REDDO2D_ATTACHMENT_X] + (cosine * across) - (sine * down)), EDIT_PLACE);
        edit_number_put(out, (float)(value[REDDO2D_ATTACHMENT_Y] + (sine * across) + (cosine * down)), EDIT_PLACE);
    }
    mmgr_line_put(out, "\nend\n");
}

int reddo2d_edit_mesh_made(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->attachment >= skeleton->count.attachments)
    {
        return 0;
    }
    const Reddo2dAttachment *const region = &skeleton->attachments[args->attachment];
    double size[2];
    if ((region->type != REDDO2D_ATTACHMENT_REGION) || (region->shapes != 0u) ||
        !edit_mesh_image_size(args, region, size))
    {
        return 0;
    }
    const EditKeysRun run = {.block = mesh_corners_block, .context = size};
    return edit_keys_run_put(args, &run);
}

// The place of the image of the mesh on the bone of its `slot` into `plane`. The place of a vertex is near the middle,
// plus its u along the width and its v along the height. The sums of the products of the UVs and the places give the
// two sides. 1, or 0 where the UVs lie on one line
static int mesh_plane_found(const Reddo2dEditCfg *args, const Reddo2dEditMesh *mesh, MeshPlane *plane)
{
    const Reddo2dEditVertices *const set = &mesh->set;
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[set->slot].bone];
    double mean[4] = {0.0, 0.0, 0.0, 0.0};
    double product[4][4] = {{0.0}};
    // two walks of the vertices: the means of u, v, x and y, then the products of the ways from the means
    for (unsigned int walk = 0u; walk < 2u; walk += 1u)
    {
        for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
        {
            float place[2] = {set->number[2u * vertex], set->number[(2u * vertex) + 1u]};
            if (set->weighted != 0u)
            {
                const double world[2] = {(double)set->world[2u * vertex] - (double)bone->world_x,
                                         (double)set->world[(2u * vertex) + 1u] - (double)bone->world_y};
                edit_mesh_turned_back(bone, world, place);
            }
            const double row[4] = {(double)mesh->uv[2u * vertex], (double)mesh->uv[(2u * vertex) + 1u],
                                   (double)place[0], (double)place[1]};
            for (unsigned int one = 0u; one < 4u; one += 1u)
            {
                mean[one] += (walk == 0u) ? (row[one] / (double)set->vertices) : 0.0;
                for (unsigned int other = 0u; (walk == 1u) && (other < 4u); other += 1u)
                {
                    product[one][other] += (row[one] - mean[one]) * (row[other] - mean[other]);
                }
            }
        }
    }
    const double scale = (product[0][0] * product[1][1]) - (product[0][1] * product[0][1]);
    if (scale < EDIT_MESH_SMALL)
    {
        return 0;
    }
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        const double along_u = product[0][2u + axis];
        const double along_v = product[1][2u + axis];
        plane->side[0][axis] = ((along_u * product[1][1]) - (along_v * product[0][1])) / scale;
        plane->side[1][axis] = ((along_v * product[0][0]) - (along_u * product[0][1])) / scale;
        plane->middle[axis] =
            mean[2u + axis] + ((0.5 - mean[0]) * plane->side[0][axis]) + ((0.5 - mean[1]) * plane->side[1][axis]);
    }
    return 1;
}

int reddo2d_edit_mesh_unmade(const Reddo2dEditCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    Reddo2dEditMesh mesh;
    Reddo2dEditCfg take = *args;
    take.mesh_out = &mesh;
    if (!reddo2d_edit_mesh_taken(&take))
    {
        return 0;
    }
    int linked = 0;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const one = &skeleton->attachments[at];
        linked = linked || ((one->type == REDDO2D_ATTACHMENT_LINKEDMESH) && (one->parent == args->attachment));
    }
    MeshPlane plane;
    if (linked || !mesh_plane_found(args, &mesh, &plane))
    {
        return 0;
    }
    const double *const across = plane.side[0];
    const double *const down = plane.side[1];
    const double square = (across[0] * across[0]) + (across[1] * across[1]);
    if (square < EDIT_MESH_SMALL)
    {
        return 0;
    }
    const double width = arith_root(square);
    // the height across the width. A mirror of the image gives a scale below 0
    const double height = ((across[0] * down[1]) - (across[1] * down[0])) / width;
    const double value[EDIT_MESH_VALUES] = {plane.middle[0], plane.middle[1],
                                            arith_atan2(across[1], across[0]) * (180.0 / ARITH_PI),
                                            width / (double)mesh.width, height / (double)mesh.height};
    return edit_mesh_run_put(args, value);
}

// The vertices of `mesh`, which has its UVs, put with no weights at the places of their UVs on `plane`
static void mesh_plane_put(const Reddo2dEditCfg *args, Reddo2dEditMesh *mesh, const MeshPlane *plane)
{
    Reddo2dEditVertices *const set = &mesh->set;
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[pose->skeleton->slots[set->slot].bone];
    set->weighted = 0u;
    set->weights = 0u;
    set->numbers = 2u * set->vertices;
    for (unsigned int vertex = 0u; vertex < set->vertices; vertex += 1u)
    {
        const double u = (double)mesh->uv[2u * vertex] - 0.5;
        const double v = (double)mesh->uv[(2u * vertex) + 1u] - 0.5;
        const double x = plane->middle[0] + (u * plane->side[0][0]) + (v * plane->side[1][0]);
        const double y = plane->middle[1] + (u * plane->side[0][1]) + (v * plane->side[1][1]);
        // the places of a mesh are far inside the range of a float
        set->number[2u * vertex] = (float)x;
        set->number[(2u * vertex) + 1u] = (float)y;
        set->world[2u * vertex] = (float)(((double)bone->a * x) + ((double)bone->b * y) + (double)bone->world_x);
        set->world[(2u * vertex) + 1u] = (float)(((double)bone->c * x) + ((double)bone->d * y) + (double)bone->world_y);
    }
    mesh->renewed = 1u;
}

int edit_mesh_renewed(const Reddo2dEditCfg *args, Reddo2dEditMesh *mesh)
{
    MeshPlane plane;
    if (!mesh_plane_found(args, args->mesh_read, &plane))
    {
        return 0;
    }
    mesh_plane_put(args, mesh, &plane);
    return 1;
}

int reddo2d_edit_mesh_cornered(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    const float places[2u * MESH_CORNERS] = {0.0f,        0.0f,         from->width, 0.0f,
                                             from->width, from->height, 0.0f,        from->height};
    Reddo2dEditCfg corners = *args;
    corners.places_read = places;
    corners.count = MESH_CORNERS;
    return reddo2d_edit_mesh_drawn(&corners);
}

int reddo2d_edit_mesh_resized(const Reddo2dEditCfg *args)
{
    const Reddo2dEditMesh *const from = args->mesh_read;
    Reddo2dEditMesh *const to = args->mesh_out;
    const float size[2] = {args->image_width, args->image_height};
    if ((size[0] <= 0.0f) || (size[1] <= 0.0f))
    {
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = to, .src = from, .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    to->width = size[0];
    to->height = size[1];
    const int kept = (args->options & REDDO2D_MESH_CONTENTS) != 0u;
    // a side that is no larger keeps its UVs, and so no UV leaves the image
    const float share[2] = {kept ? arith_min_f32(from->width / size[0], 1.0f) : 1.0f,
                            kept ? arith_min_f32(from->height / size[1], 1.0f) : 1.0f};
    for (unsigned int number = 0u; number < (2u * from->set.vertices); number += 1u)
    {
        to->uv[number] = 0.5f + ((from->uv[number] - 0.5f) * share[number & 1u]);
    }
    return 1;
}

int reddo2d_edit_mesh_reset(const Reddo2dEditCfg *args)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->mesh_out, .src = args->mesh_read,
               .bytes = EMBED_SIZEOF(Reddo2dEditMesh));
    return edit_mesh_renewed(args, args->mesh_out);
}
