// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_companion.c: the normal maps and the masks of a bake. The image `<path>_n` of the art is the normal map of the
// image `<path>`, and `<path>_m` is its mask. Each is a group of the SVG art, or a part of the folder of the art.
//
// A companion draws right after its image, through the same matrix or the same triangles. The layer then has the cover
// of the image. A mesh can lie over itself. Thus each texel of its companion goes in by the alpha of its color, and the
// cover of the layer divides the sum.
//
// A lamp blends the normal and the mask of a page by the cover of the pixel. Thus the frame of a companion keeps each
// texel whole. A pixel of more than one image has the mean of their texels by their shares of the color. An image with
// no companion gives the flat normal, or white.
//
// A normal holds a way and not a color. Its red is the way to the right across its image, and its green is the way up.
// Thus a normal turns with its image. The way up stays at a right angle to the way across, as Unity takes the bitangent
// of a sprite. The channels of a mask are values, and the bake multiplies none of them by an alpha
#include "../../arith/arith.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// the ends of the names of the two kinds, the normal map and the mask
static const char *const s_companion_ends[REDDO2D_COMPANIONS] = {"_n", "_m"};
// the texel of an image with no companion: the flat normal, and white
static const Color s_companion_none[REDDO2D_COMPANIONS] = {0xff8080ffu, 0xffffffffu};

// the furthest place on an image that a corner of a box takes, in widths and heights of the image
#define COMPANION_FURTHEST 4096.0f

// The turn of the normals of an image: the way to the right across it, and the way down at a right angle to that. Each
// is its x and its y, as the draw of a mesh takes them (compositor.h)
typedef struct
{
    float way[4];
} CompanionTurn;

// whether the call `args` takes companions. A live skeleton paints nothing, and a pose bake gives no page
static int companion_asked(const Reddo2dBakeCfg *args)
{
    return (args->companion_put != NULL) && (args->live == NULL) && (args->pose_bake == NULL);
}

// The kind of the companion `kind` of `attachment` in the art of `args`: BAKE_GROUP, BAKE_PART, or BAKE_NONE. Its place
// goes into `source`. An attachment with no image has none, and neither has a name past the bound of a chain
static unsigned int companion_found(const Reddo2dBakeCfg *args, const Reddo2dAttachment *attachment, unsigned int kind,
                                    unsigned int *source)
{
    const int region = (attachment->type == REDDO2D_ATTACHMENT_REGION) && (attachment->shapes == 0u);
    char name[REDDO2D_CHAIN_BYTES];
    VerbaLinea line = mmgr_line_over(name, REDDO2D_CHAIN_BYTES);
    mmgr_line_put(&line, attachment->path);
    mmgr_line_put(&line, s_companion_ends[kind]);
    *source = REDDO2D_NONE;
    if ((!region && !bake_mesh_is(attachment)) || (mmgr_line_finish(&line) == 0u))
    {
        return BAKE_NONE;
    }
    *source = (args->art_read != NULL) ? EMBED_CALL(reddo2d_svg_document.group, Reddo2dSvgDocumentCfg,
                                                    .document_read = args->art_read, .name = name)
                                       : REDDO2D_NONE;
    if (*source != REDDO2D_NONE)
    {
        return BAKE_GROUP;
    }
    *source = (args->parts_read != NULL)
                  ? EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = args->parts_read,
                               .count = args->parts_count, .name = name, .index = -1)
                  : REDDO2D_NONE;
    return (*source != REDDO2D_NONE) ? BAKE_PART : BAKE_NONE;
}

unsigned int bake_companions_given(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int given = 0u;
    for (unsigned int at = 0u; companion_asked(args) && (at < skeleton->count.attachments); at += 1u)
    {
        for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
        {
            unsigned int source = REDDO2D_NONE;
            const unsigned int found = companion_found(args, &skeleton->attachments[at], kind, &source);
            given |= (found != BAKE_NONE) ? (1u << kind) : 0u;
        }
    }
    return given;
}

unsigned int bake_companion_groups(const Reddo2dBakeCfg *args)
{
    const Reddo2dSkeleton *const skeleton = args->skeleton_read;
    unsigned int groups = 0u;
    for (unsigned int at = 0u; companion_asked(args) && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        for (unsigned int kind = 0u; bake_mesh_is(attachment) && (kind < REDDO2D_COMPANIONS); kind += 1u)
        {
            unsigned int source = REDDO2D_NONE;
            groups += (companion_found(args, attachment, kind, &source) == BAKE_GROUP) ? 1u : 0u;
        }
    }
    return groups;
}

void bake_companion_filled(Raster *raster, const unsigned int *box, unsigned int kind)
{
    // the sides of a frame and of a page are far inside what an int holds
    EMBED_CALL(raster_fill, RasterRectColorCfg, .raster = raster,
               .rect = {(int)box[0], (int)box[1], (int)box[2], (int)box[3]}, .color = s_companion_none[kind]);
}

void bake_companions_begun(Bake *bake)
{
    const unsigned int companions = bake->measure->companions;
    const unsigned int whole[4] = {0u, 0u, bake->width, bake->height};
    if (companions != 0u)
    {
        bake_cleared(&bake->companion, whole);
    }
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        if (((companions >> kind) & 1u) != 0u)
        {
            bake_companion_filled(&bake->companion_frame[kind], whole, kind);
        }
    }
}

BakeCompanion *bake_companion_of(const Bake *bake, unsigned int kind, unsigned int at)
{
    return &bake->companion_art[((size_t)kind * bake->skeleton->count.attachments) + at];
}

void bake_companions_found(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    for (unsigned int at = 0u; (bake->companions != 0u) && (at < skeleton->count.attachments); at += 1u)
    {
        for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
        {
            BakeCompanion *const companion = bake_companion_of(bake, kind, at);
            companion->kind = companion_found(args, &skeleton->attachments[at], kind, &companion->source);
            if (companion->kind == BAKE_PART)
            {
                companion->image = *args->rasters[args->parts_read[companion->source].file];
            }
        }
    }
}

void bake_companion_images_laid(Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    for (unsigned int at = 0u; (bake->companions != 0u) && (at < skeleton->count.attachments); at += 1u)
    {
        for (unsigned int kind = 0u; bake_mesh_is(&skeleton->attachments[at]) && (kind < REDDO2D_COMPANIONS);
             kind += 1u)
        {
            BakeCompanion *const companion = bake_companion_of(bake, kind, at);
            companion->image.pixels = (companion->kind == BAKE_GROUP) ? (bake->mesh_pixels + companion->image_place)
                                                                      : companion->image.pixels;
        }
    }
}

// the four channels of the texel `made` divided by the cover `cover` that they have, which is above 0
static Color companion_uncovered(Color made, embed_u32 cover)
{
    embed_u32 out = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 channel = ((((made >> shift) & 0xffu) * 255u) + (cover / 2u)) / cover;
        out |= ((channel < 255u) ? channel : 255u) << shift;
    }
    return out;
}

void bake_companion_whole(const Raster *raster, const unsigned int *box, unsigned int kind)
{
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        Color *const row = raster->pixels + ((size_t)(box[1] + y) * raster->width) + box[0];
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            const embed_u32 cover = ALPHA_OF(row[x]);
            // a color has its alpha as its cover, and the divide thus gives an alpha of 255
            row[x] = (cover != 0u) ? companion_uncovered(row[x], cover) : s_companion_none[kind];
        }
    }
}

// The turn of the normals of an image through `transform`. The first column of the transform is the way of a step to
// the right on the image. A mirror turns the way down to the other side
static CompanionTurn companion_turn(const VectorTransform *transform)
{
    const float length = arith_hypot_f32(transform->scale_x, transform->skew_y);
    const float x = (length > 0.0f) ? (transform->scale_x / length) : 1.0f;
    const float y = (length > 0.0f) ? (transform->skew_y / length) : 0.0f;
    const float area = (transform->scale_x * transform->scale_y) - (transform->skew_x * transform->skew_y);
    const float side = (area < 0.0f) ? -1.0f : 1.0f;
    return (CompanionTurn){{x, y, -y * side, x * side}};
}

// each normal of the raster of the companion in the box `box` turned by `turn`
static void companion_box_turned(const Bake *bake, const unsigned int *box, const CompanionTurn *turn)
{
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        Color *const row = bake->companion.pixels + ((size_t)(box[1] + y) * bake->width) + box[0];
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            row[x] =
                EMBED_CALL(compositor_mesh.normal_turned, CompositorNormalCfg, .normal = row[x], .turn = turn->way);
        }
    }
}

// The part `companion` of a region drawn over the box `box` of the raster of the companion, through `transform`. Two
// triangles cover the box, and the inverse of the transform gives the place of each corner on the image. A place past
// an edge takes the texel at the edge, and thus the soft edge of the image has a texel at each pixel. The answer is 0
// where the transform has no inverse
static int companion_part_drawn(Bake *bake, const BakeCompanion *companion, const VectorTransform *transform,
                                embed_u32 texels, const unsigned int *box)
{
    static const embed_u32 s_corners[6] = {0u, 1u, 2u, 0u, 2u, 3u};
    const float area = (transform->scale_x * transform->scale_y) - (transform->skew_x * transform->skew_y);
    if (area == 0.0f)
    {
        return 0;
    }
    // the places of a frame are far inside the pixels that a float counts whole
    const float left = (float)box[0];
    const float top = (float)box[1];
    const float right = (float)(box[0] + box[2]);
    const float bottom = (float)(box[1] + box[3]);
    const float positions[8] = {left, top, right, top, right, bottom, left, bottom};
    float uvs[8];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        const float x = positions[2u * corner] - transform->move_x;
        const float y = positions[(2u * corner) + 1u] - transform->move_y;
        const float across = ((x * transform->scale_y) - (y * transform->skew_x)) / area;
        const float down = ((y * transform->scale_x) - (x * transform->skew_y)) / area;
        // a transform with nearly no area gives a place that no texel has
        if (!((arith_abs_f32(across) <= COMPANION_FURTHEST) && (arith_abs_f32(down) <= COMPANION_FURTHEST)))
        {
            return 0;
        }
        uvs[2u * corner] = across;
        uvs[(2u * corner) + 1u] = down;
    }
    return EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &bake->companion,
                      .source = &companion->image, .positions = positions, .uvs = uvs, .triangles = s_corners,
                      .vertices = 4u, .count = 6u, .linear = 1, .texels = texels);
}

// The turn of the triangle at `corner`, three places of vertices of the mesh with the UVs `uvs`. The way across is the
// way on the page of a step across the UVs. A triangle with no area on the image has no turn
static CompanionTurn companion_triangle_turn(const float *positions, const float *uvs, const embed_u32 *corner)
{
    const float *const first = &positions[2u * corner[0]];
    const float *const second = &positions[2u * corner[1]];
    const float *const third = &positions[2u * corner[2]];
    const float *const first_uv = &uvs[2u * corner[0]];
    const float *const second_uv = &uvs[2u * corner[1]];
    const float *const third_uv = &uvs[2u * corner[2]];
    const float across[2] = {second_uv[0] - first_uv[0], third_uv[0] - first_uv[0]};
    const float down[2] = {second_uv[1] - first_uv[1], third_uv[1] - first_uv[1]};
    const float area = (across[0] * down[1]) - (across[1] * down[0]);
    if (area == 0.0f)
    {
        return (CompanionTurn){{1.0f, 0.0f, 0.0f, 1.0f}};
    }
    const float x[2] = {second[0] - first[0], third[0] - first[0]};
    const float y[2] = {second[1] - first[1], third[1] - first[1]};
    const VectorTransform transform = {.scale_x = ((x[0] * down[1]) - (x[1] * down[0])) / area,
                                       .skew_y = ((y[0] * down[1]) - (y[1] * down[0])) / area,
                                       .skew_x = ((x[1] * across[0]) - (x[0] * across[1])) / area,
                                       .scale_y = ((y[1] * across[0]) - (y[0] * across[1])) / area};
    return companion_turn(&transform);
}

// The sum of the texels of a mesh in the box `box` divided by the cover of its color, which the layer has
static void companion_mesh_whole(const Bake *bake, const unsigned int *box)
{
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const size_t start = ((size_t)(box[1] + y) * bake->width) + box[0];
        const Color *const layer = bake->layer.pixels + start;
        Color *const row = bake->companion.pixels + start;
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            const embed_u32 cover = ALPHA_OF(layer[x]);
            row[x] = (cover != 0u) ? companion_uncovered(row[x], cover) : row[x];
        }
    }
}

// The companion `companion` of the mesh of the attachment `at` drawn on its triangles, at the places of its vertices in
// the pose. The alpha of the color of the mesh is the share of each texel. A mask goes in one draw. The normals go
// triangle after triangle, as each triangle has a turn of its own. The answer is 0 where the image has no pixels
static int companion_mesh_drawn(Bake *bake, unsigned int at, const BakeCompanion *companion, unsigned int kind,
                                const unsigned int *box)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
    const Reddo2dAttachment *const mesh =
        (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH) ? &skeleton->attachments[attachment->parent] : attachment;
    const embed_u32 *const triangles = &bake->triangles[bake->regions[at].first_triangle];
    const float *const uvs = &skeleton->numbers[mesh->first_uv];
    const int normals = kind == REDDO2D_COMPANION_NORMALS;
    const unsigned int step = normals ? 3u : mesh->triangles;
    int drawn = (companion->image.width != 0u) && (companion->image.height != 0u);
    for (unsigned int place = 0u; drawn && (place < mesh->triangles); place += step)
    {
        const CompanionTurn turn = companion_triangle_turn(bake->positions, uvs, &triangles[place]);
        drawn = EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &bake->companion,
                           .source = &companion->image, .positions = bake->positions, .uvs = uvs,
                           .triangles = &triangles[place], .vertices = mesh->vertices, .count = step, .linear = 1,
                           .texels = COMPOSITOR_TEXELS_WEIGHED, .weights = &bake->regions[at].image,
                           .turn = normals ? turn.way : NULL);
    }
    if (drawn)
    {
        companion_mesh_whole(bake, box);
    }
    return drawn;
}

// The companion `kind` of the attachment `at` of the `slot` `slot` drawn into the raster of the companion. Each pixel
// of the box `box` where the layer has cover then has its texel. `drawn` takes 0 for an attachment with no companion of
// this kind. The answer is REDDO2D_READ, or the refusal of the paint of a group
static unsigned int companion_drawn(Bake *bake, unsigned int slot, unsigned int at, unsigned int kind,
                                    const unsigned int *box, int *drawn)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const BakeCompanion *const companion = bake_companion_of(bake, kind, at);
    *drawn = 0;
    if (companion->kind == BAKE_NONE)
    {
        return REDDO2D_READ;
    }
    if (bake_mesh_is(&bake->skeleton->attachments[at]))
    {
        *drawn = companion_mesh_drawn(bake, at, companion, kind, box);
        return REDDO2D_READ;
    }
    VectorTransform transform;
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg,
               .first = bake_bone(bake, &bake->pose.bones[bake->skeleton->slots[slot].bone]), .then = companion->local,
               .transform_out = &transform);
    const int normals = kind == REDDO2D_COMPANION_NORMALS;
    *drawn = 1;
    if (companion->kind == BAKE_PART)
    {
        *drawn = companion_part_drawn(bake, companion, &transform,
                                      normals ? COMPOSITOR_TEXELS_WHOLE : COMPOSITOR_TEXELS_KEPT, box);
    }
    else
    {
        const Reddo2dSvgGroup *const group = &args->art_read->groups[companion->source];
        unsigned int shape = 0u;
        const unsigned int answer = EMBED_CALL(
            reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = args->art_read, .raster = &bake->companion,
            .transform = transform, .first_shape = group->first_shape, .shapes = group->shapes, .owner = args->owner,
            .shape_out = &shape, .premultiplied = 1u, .room = bake->room);
        if (answer != REDDO2D_READ)
        {
            *args->refused_out = bake->skeleton->attachments[at].line;
            return answer;
        }
        bake_companion_whole(&bake->companion, box, kind);
    }
    if ((*drawn != 0) && normals)
    {
        const CompanionTurn turn = companion_turn(&transform);
        companion_box_turned(bake, box, &turn);
    }
    return REDDO2D_READ;
}

// The mean of the texel `under` by the share `kept` and the texel `made` by the share `cover`, in each of the four
// channels. The two shares are 255 times 255 at most, and `cover` is above 0
static Color companion_mean(Color under, embed_u32 kept, Color made, embed_u32 cover)
{
    const embed_u32 whole = kept + cover;
    embed_u32 out = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 low = (under >> shift) & 0xffu;
        const embed_u32 high = (made >> shift) & 0xffu;
        out |= (((low * kept) + (high * cover) + (whole / 2u)) / whole) << shift;
    }
    return out;
}

// The raster of the companion blended into the frame of the kind `kind` in the box `box`. Where `drawn` is 0, the texel
// of an image with no companion takes its place. The cover of the image is the alpha of the layer times its clip, where
// `clipped` is 1, times `light`, the alpha of the light.
//
// The frame of the colors does not have the image yet. Its alpha is the share of what is there, less the part that the
// image covers. An image with the blend mode of `added` covers nothing
static void companion_blended(const Bake *bake, unsigned int kind, const unsigned int *box, int drawn, embed_u32 light,
                              unsigned int clipped, int added)
{
    // a normal has an alpha of 255, and the alpha of a mask is a value
    const Color whole = (kind == REDDO2D_COMPANION_NORMALS) ? 0xff000000u : 0u;
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const size_t start = ((size_t)(box[1] + y) * bake->width) + box[0];
        const Color *const layer = bake->layer.pixels + start;
        const Color *const made = bake->companion.pixels + start;
        const Color *const color = bake->frame.pixels + start;
        Color *const frame = bake->companion_frame[kind].pixels + start;
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            // a cover of 0 to 1 is a share of 255 once scaled and rounded
            const embed_u32 clip = (clipped != 0u) ? (embed_u32)((bake->cover[start + x] * 255.0f) + 0.5f) : 255u;
            const embed_u32 cut = ((ALPHA_OF(layer[x]) * clip) + 127u) / 255u;
            const embed_u32 cover = ((cut * light) + 127u) / 255u;
            const embed_u32 kept = ALPHA_OF(color[x]) * (added ? 255u : (255u - cover));
            const Color texel = (drawn != 0) ? (made[x] | whole) : s_companion_none[kind];
            frame[x] = (cover != 0u) ? companion_mean(frame[x], kept, texel, cover * 255u) : frame[x];
        }
    }
}

unsigned int bake_companions_blended(Bake *bake, unsigned int slot, unsigned int at, const unsigned int *box,
                                     const unsigned int *within, unsigned int clipped)
{
    const embed_u32 light = bake_light(&bake->pose.slots[slot], &bake->skeleton->attachments[at]) >> 24u;
    // the blend code of a `slot` is a whole number from 0 to 3
    const int added = (embed_u32)bake->skeleton->slots[slot].value[REDDO2D_SLOT_BLEND] == COMPOSITOR_ADDITIVE;
    unsigned int answer = REDDO2D_READ;
    for (unsigned int kind = 0u; (answer == REDDO2D_READ) && (kind < REDDO2D_COMPANIONS); kind += 1u)
    {
        if (((bake->companions >> kind) & 1u) == 0u)
        {
            continue;
        }
        int drawn = 0;
        answer = companion_drawn(bake, slot, at, kind, box, &drawn);
        if (answer == REDDO2D_READ)
        {
            companion_blended(bake, kind, box, drawn, light, clipped, added);
        }
        // a transparent edge of the image has no cover, and its companion can have texels there
        unsigned int made[4];
        if (bake_covered(&bake->companion, within, made) != 0u)
        {
            bake_cleared(&bake->companion, made);
        }
    }
    return answer;
}
