// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_picture.c: the image of one attachment alone, drawn into a raster of the caller. The place, the turn and the
// scale of the attachment change nothing here, and the middle of the image is the middle of the raster. An image larger
// than the raster gets smaller until it fits.
//
// A region paints through the same document as in a frame (bake_frame.c). A mesh gives its whole image on two
// triangles, as its own triangles can leave a part of the image out.
//
// Inline shapes have no size before their paint. They paint again at half the scale until no edge of the raster cuts
// them. The box of that paint gives their size and their middle. A small box gives them coarsely, and thus a second box
// follows at the scale that the first one gives. The last paint puts the shapes in the raster
#include "../../base/arith/arith.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"

// the paints of inline shapes at most that look for their box, and the boxes that a fit takes
#define PICTURE_PAINTS 12u
#define PICTURE_BOXES 2u

// the scale at which an image of `width` by `height` fits the raster, `most` at most
static float picture_scale(const Raster *raster, float width, float height, float most)
{
    const float wide = (width > 0.0f) ? ((float)raster->width / width) : most;
    const float tall = (height > 0.0f) ? ((float)raster->height / height) : most;
    return arith_min_f32(most, arith_min_f32(wide, tall));
}

// the region `region` painted at the scale `scale` with its point `at`, x and y, at the middle of the raster
static unsigned int picture_region_painted(const Bake *bake, const BakeRegion *region, Raster *raster, float scale,
                                           const float *at)
{
    const VectorTransform middle = {.scale_x = scale,
                                    .scale_y = scale,
                                    .move_x = (0.5f * (float)raster->width) - (scale * at[0]),
                                    .move_y = (0.5f * (float)raster->height) - (scale * at[1])};
    VectorTransform transform;
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg, .first = middle, .then = region->upright,
               .transform_out = &transform);
    unsigned int shape = 0u;
    return EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = region->document, .raster = raster,
                      .transform = transform, .first_shape = region->first_shape, .shapes = region->shapes,
                      .images = (region->document == &bake->shapes.document) ? bake->images : EMBED_NULL,
                      .owner = bake->args->owner, .shape_out = &shape, .premultiplied = 1u);
}

// the image of the mesh of the region `region` on two triangles in the middle of the raster
static unsigned int picture_mesh_drawn(const BakeRegion *region, Raster *raster, float most)
{
    static const float s_uvs[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
    static const embed_u32 s_triangles[6] = {0u, 1u, 2u, 0u, 2u, 3u};
    if ((region->image.width == 0u) || (region->image.height == 0u))
    {
        return REDDO2D_READ;
    }
    // the sides of an image are far inside the pixels that a float counts whole
    const float width = (float)region->image.width;
    const float height = (float)region->image.height;
    const float scale = 0.5f * picture_scale(raster, width, height, most);
    const float x = 0.5f * (float)raster->width;
    const float y = 0.5f * (float)raster->height;
    const float wide = scale * width;
    const float tall = scale * height;
    const float positions[8] = {x - wide, y - tall, x + wide, y - tall, x + wide, y + tall, x - wide, y + tall};
    return EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = raster, .source = &region->image,
                      .positions = positions, .uvs = s_uvs, .triangles = s_triangles, .vertices = 4u, .count = 6u,
                      .linear = 1, .premultiplied = (region->kind == BAKE_MESH_GROUP) ? 1 : 0)
               ? REDDO2D_READ
               : REDDO2D_RANGE;
}

// 1 where the box `box` comes to an edge of the raster
static int picture_edged(const Raster *raster, const unsigned int *box)
{
    return (box[0] == 0u) || (box[1] == 0u) || ((box[0] + box[2]) >= raster->width) ||
           ((box[1] + box[3]) >= raster->height);
}

// The middle of the inline shapes of the region `region` into `at`, and the scale at which they fit into `scale`, which
// starts at the most. The raster ends clear. The answer is REDDO2D_READ, or the refusal of the paint
static unsigned int picture_shapes_fitted(const Bake *bake, const BakeRegion *region, Raster *raster, float *at,
                                          float *scale)
{
    const float most = *scale;
    float own = most;
    unsigned int boxes = 0u;
    for (unsigned int paint = 0u; (paint < PICTURE_PAINTS) && (boxes < PICTURE_BOXES); paint += 1u)
    {
        unsigned int box[4] = {0u, 0u, 0u, 0u};
        const unsigned int answer = picture_region_painted(bake, region, raster, own, at);
        const int covered = (answer == REDDO2D_READ) && (bake_covered(raster, EMBED_NULL, box) != 0u);
        bake_cleared(raster, (const unsigned int[4]){0u, 0u, raster->width, raster->height});
        if (answer != REDDO2D_READ)
        {
            return answer;
        }
        if (covered && !picture_edged(raster, box))
        {
            // the sides of a raster are far inside the pixels that a float counts whole
            at[0] += ((float)box[0] + (0.5f * (float)box[2]) - (0.5f * (float)raster->width)) / own;
            at[1] += ((float)box[1] + (0.5f * (float)box[3]) - (0.5f * (float)raster->height)) / own;
            *scale = picture_scale(raster, (float)box[2] / own, (float)box[3] / own, most);
            boxes += 1u;
            own = *scale;
        }
        else
        {
            own *= 0.5f;
        }
    }
    // shapes that no paint finds draw as they are
    return REDDO2D_READ;
}

unsigned int reddo2d_bake_pictured(const Reddo2dBakeCfg *args)
{
    const Bake *const bake = (const Bake *)args->pose_bake->cell;
    Raster *const raster = args->image_out;
    unsigned int *const box = args->box_out;
    const unsigned int whole[4] = {0u, 0u, raster->width, raster->height};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = box, .val = 0u, .bytes = 4u * EMBED_SIZEOF(unsigned int));
    bake_cleared(raster, whole);
    if ((bake == EMBED_NULL) || (args->attachment >= bake->skeleton->count.attachments))
    {
        return REDDO2D_RANGE;
    }
    const BakeRegion *const region = &bake->regions[args->attachment];
    // the scale of a picture is a small whole number
    const float most = (float)((args->scale != 0u) ? args->scale : 1u);
    unsigned int answer = REDDO2D_READ;
    if (bake_mesh_is(&bake->skeleton->attachments[args->attachment]))
    {
        answer = picture_mesh_drawn(region, raster, most);
    }
    else if (region->document != EMBED_NULL)
    {
        const int sized = region->kind != BAKE_SHAPES;
        float at[2] = {0.0f, 0.0f};
        float scale = sized ? picture_scale(raster, 2.0f * region->reach[0], 2.0f * region->reach[1], most) : most;
        answer = sized ? REDDO2D_READ : picture_shapes_fitted(bake, region, raster, at, &scale);
        answer = (answer == REDDO2D_READ) ? picture_region_painted(bake, region, raster, scale, at) : answer;
    }
    if ((answer != REDDO2D_READ) || (bake_covered(raster, EMBED_NULL, box) == 0u))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = box, .val = 0u, .bytes = 4u * EMBED_SIZEOF(unsigned int));
    }
    return answer;
}
