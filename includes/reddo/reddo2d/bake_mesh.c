// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_mesh.c: the images and the triangles of the meshes of a bake. A mesh draws its image on its triangles, as Spine
// draws one. The image of a mesh is a PNG part, or a group of the SVG art. The bake paints a group once, at a scale of
// 1, and keeps the pixels of its covered box. The triangles fill of the compositor then maps that image through the
// UVs of the mesh, the same way for both kinds of art.
//
// The paint of the art puts the pixels of each group that a mesh takes onto a text of the movable tier. The frames of
// the bake grow on a text of that tier in the same way (bake_frame.c). After the paint, one cell of the temporary tier
// takes the text whole. The triangles of each mesh become places of vertices once, in one part of the cell of the bake.
// The groups that a mesh takes as its normal map and its mask go through the same text
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

int bake_mesh_is(const Reddo2dAttachment *attachment)
{
    return (attachment->type == REDDO2D_ATTACHMENT_MESH) || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH);
}

unsigned int bake_mesh_vertices(const Reddo2dSkeleton *skeleton, unsigned int *triangles_out)
{
    unsigned int vertices = 0u;
    *triangles_out = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const int mesh = attachment->type == REDDO2D_ATTACHMENT_MESH;
        const int placed = mesh || (attachment->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
                           (attachment->type == REDDO2D_ATTACHMENT_CLIPPING);
        vertices = (placed && (attachment->vertices > vertices)) ? attachment->vertices : vertices;
        *triangles_out += mesh ? attachment->triangles : 0u;
    }
    return vertices;
}

unsigned long long bake_mesh_image_bytes(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    if (args->art_read == EMBED_NULL)
    {
        return 0ULL;
    }
    unsigned long long meshes = 0ULL;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        // each image of a sequence has a region of its own
        meshes +=
            bake_mesh_is(&skeleton->attachments[at]) ? (1ULL + bake_sequence_images(&skeleton->attachments[at])) : 0ULL;
    }
    // A group of the art paints once, whatever the count of the meshes that take it. A group that is an image and a
    // companion goes two times
    const unsigned long long groups = args->art_read->groups_count;
    const unsigned long long companions = bake_companion_groups(args);
    const unsigned long long taken =
        ((meshes < groups) ? meshes : groups) + ((companions < groups) ? companions : groups);
    const unsigned long long area = (unsigned long long)arith_ceil_f32(args->art_read->width) *
                                    (unsigned long long)arith_ceil_f32(args->art_read->height);
    return 2ULL * taken * area * EMBED_SIZEOF(Color);
}

// The pictures of a mesh whose image no art has: squares of two reds, and black
#define MESH_MISSING_SIDE 4u
#define MESH_MISSING_RED 0xffb01c2cu
#define MESH_MISSING_LIGHT 0xffffb0b8u
static Color s_mesh_missing[MESH_MISSING_SIDE * MESH_MISSING_SIDE] = {
    MESH_MISSING_LIGHT, MESH_MISSING_RED,   MESH_MISSING_LIGHT, MESH_MISSING_RED,
    MESH_MISSING_RED,   MESH_MISSING_LIGHT, MESH_MISSING_RED,   MESH_MISSING_LIGHT,
    MESH_MISSING_LIGHT, MESH_MISSING_RED,   MESH_MISSING_LIGHT, MESH_MISSING_RED,
    MESH_MISSING_RED,   MESH_MISSING_LIGHT, MESH_MISSING_RED,   MESH_MISSING_LIGHT};
static Color s_mesh_black[1] = {0xff000000u};

// the picture of a mesh whose image no art has, as `missing` of the bake asks
static Raster mesh_missing(unsigned int missing)
{
    const unsigned int side = (missing == REDDO2D_MISSING_BLACK) ? 1u : MESH_MISSING_SIDE;
    return (Raster){
        .pixels = (missing == REDDO2D_MISSING_BLACK) ? s_mesh_black : s_mesh_missing, .width = side, .height = side};
}

unsigned int bake_mesh_kinds_found(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    for (unsigned int at = 0u; at < bake->records; at += 1u)
    {
        const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
        BakeRegion *const region = &bake->regions[at];
        if (!bake_mesh_is(attachment))
        {
            continue;
        }
        const unsigned int found = bake_image_found(args, attachment, region->image_index, "", &region->source);
        region->kind = (found == BAKE_GROUP) ? BAKE_MESH_GROUP : BAKE_NONE;
        if (found == BAKE_PART)
        {
            region->kind = BAKE_MESH_PART;
            region->image = *args->rasters[args->parts_read[region->source].file];
        }
        if ((region->kind == BAKE_NONE) && (args->missing == REDDO2D_MISSING_REFUSED))
        {
            *args->refused_out = attachment->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        if (region->kind == BAKE_NONE)
        {
            region->kind = BAKE_MESH_PART;
            region->image = mesh_missing(args->missing);
        }
    }
    return REDDO2D_READ;
}

unsigned int bake_mesh_kept(Bake *bake, const Raster *raster, const unsigned int *box, unsigned int *place_out)
{
    const unsigned long long before = platform_text_size(&bake->mesh_text) / EMBED_SIZEOF(Color);
    const unsigned long long after = before + ((unsigned long long)box[2] * box[3]);
    if (after > 0xffffffffULL)
    {
        return REDDO2D_NO_CELL;
    }
    // the place is below 2 to the 32, as the test above holds
    *place_out = (unsigned int)before;
    const embed_word row_bytes = (embed_word)box[2] * EMBED_SIZEOF(Color);
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const Color *const row = raster->pixels + ((embed_word)(box[1] + y) * raster->width) + box[0];
        if (mmgr_line_put_n(&bake->mesh_text.line, (const char *)(const void *)row, row_bytes) != row_bytes)
        {
            return REDDO2D_NO_CELL;
        }
    }
    return REDDO2D_READ;
}

// The triangles of each mesh as places of vertices in the triangles of the bake. A linked mesh takes the run of its
// parent
static void mesh_triangles_made(Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if (attachment->type != REDDO2D_ATTACHMENT_MESH)
        {
            continue;
        }
        bake->regions[at].first_triangle = first;
        for (unsigned int place = 0u; place < attachment->triangles; place += 1u)
        {
            // the read keeps each place of a triangle a whole number below the count of the vertices
            bake->triangles[first + place] = (embed_u32)skeleton->numbers[attachment->first_triangle + place];
        }
        first += attachment->triangles;
    }
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH)
        {
            bake->regions[at].first_triangle = bake->regions[attachment->parent].first_triangle;
        }
    }
    for (unsigned int at = skeleton->count.attachments; at < bake->records; at += 1u)
    {
        bake->regions[at].first_triangle = bake->regions[bake->regions[at].attachment].first_triangle;
    }
}

unsigned int bake_meshes_made(Bake *bake)
{
    mesh_triangles_made(bake);
    const unsigned long long bytes = platform_text_size(&bake->mesh_text);
    if (bytes == 0ULL)
    {
        return REDDO2D_READ;
    }
    bake->mesh_pixels = bake_cell_taken(bake->args, (embed_word)bytes);
    if ((bake->mesh_pixels == EMBED_NULL) ||
        (platform_text_read(&bake->mesh_text, 0ULL, bake->mesh_pixels, bytes) == 0))
    {
        return REDDO2D_NO_CELL;
    }
    for (unsigned int at = 0u; at < bake->records; at += 1u)
    {
        BakeRegion *const region = &bake->regions[at];
        region->image.pixels =
            (region->kind == BAKE_MESH_GROUP) ? (bake->mesh_pixels + region->image_place) : region->image.pixels;
    }
    bake_companion_images_laid(bake);
    return REDDO2D_READ;
}

void reddo2d_bake_image(const Reddo2dBakeCfg *args)
{
    const Bake *const bake = (const Bake *)args->pose_bake->cell;
    *args->image_out = (Raster){0};
    if ((bake != EMBED_NULL) && (args->attachment < bake->skeleton->count.attachments) &&
        bake_mesh_is(&bake->skeleton->attachments[args->attachment]))
    {
        *args->image_out = bake->regions[args->attachment].image;
    }
}

void bake_meshes_ended(Bake *bake)
{
    if (bake->mesh_pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(bake->mesh_pixels, bake->args->owner);
        bake->mesh_pixels = EMBED_NULL;
    }
    platform_text_ended(&bake->mesh_text);
}
