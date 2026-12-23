// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_companion.c: the normal maps and the masks of a bake. The image `<path>_n` of the art is the normal map of the
// image `<path>`, and `<path>_m` is its mask. Each is a group of the SVG art, or a part of the folder of the art.
//
// A companion draws right after its image, through the same matrix or the same triangles. The layer then has the cover
// of the image with its clip. That cover, times the alpha of the light of the `slot`, blends the companion into a frame
// of its own. An image with no companion blends the flat normal, or white.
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

// The alpha of a normal that has its turn already, one below the 255 of a texel that the fill puts down
#define COMPANION_TURNED 0xfe000000u
// the furthest place on an image that a corner of a box takes, in widths and heights of the image
#define COMPANION_FURTHEST 4096.0f

// the turn of the normals of an image: the way to the right across it, and the way down at a right angle to that
typedef struct
{
    float across[2];
    float down[2];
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

// The texel `made` of a paint with the cover of its edge taken off, or `none` where the paint gave no cover
static Color companion_uncovered(Color made, Color none)
{
    const embed_u32 cover = made >> 24u;
    if (cover == 0u)
    {
        return none;
    }
    embed_u32 out = 0xff000000u;
    for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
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
            row[x] = companion_uncovered(row[x], s_companion_none[kind]);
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
    return (CompanionTurn){{x, y}, {-y * side, x * side}};
}

// A way from -1 to 1 as a byte, with 0 at 128. A byte 0 is a step past -1, and it stays a byte 0 with no turn
static embed_u32 companion_byte(float way)
{
    const float kept = arith_clamp_f32((way * 127.0f) + 128.0f, 0.0f, 255.0f);
    // the kept value and its half are inside a byte
    return (embed_u32)(kept + 0.5f);
}

// the normal `texel` turned by `turn`, with its blue as it is and an alpha of 0
static Color companion_turned(Color texel, const CompanionTurn *turn)
{
    // a byte of a texel is a whole number that a float holds. Green is the way up, and the page goes down
    const float right = ((float)RED_OF(texel) - 128.0f) / 127.0f;
    const float down = -((float)GREEN_OF(texel) - 128.0f) / 127.0f;
    const float x = (right * turn->across[0]) + (down * turn->down[0]);
    const float y = (right * turn->across[1]) + (down * turn->down[1]);
    return (companion_byte(x) << 16u) | (companion_byte(-y) << 8u) | BLUE_OF(texel);
}

// Each normal of the raster of the companion with an alpha of 255 in the box `box` turned by `turn`. A normal that has
// its turn takes the alpha of COMPANION_TURNED, and no later triangle of its mesh turns it again
static void companion_box_turned(const Bake *bake, const unsigned int *box, const CompanionTurn *turn)
{
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        Color *const row = bake->companion.pixels + ((size_t)(box[1] + y) * bake->width) + box[0];
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            row[x] = (ALPHA_OF(row[x]) == 255u) ? (companion_turned(row[x], turn) | COMPANION_TURNED) : row[x];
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
        return (CompanionTurn){{1.0f, 0.0f}, {0.0f, 1.0f}};
    }
    const float x[2] = {second[0] - first[0], third[0] - first[0]};
    const float y[2] = {second[1] - first[1], third[1] - first[1]};
    const VectorTransform transform = {.scale_x = ((x[0] * down[1]) - (x[1] * down[0])) / area,
                                       .skew_y = ((y[0] * down[1]) - (y[1] * down[0])) / area,
                                       .skew_x = ((x[1] * across[0]) - (x[0] * across[1])) / area,
                                       .scale_y = ((y[1] * across[0]) - (y[0] * across[1])) / area};
    return companion_turn(&transform);
}

// The box of the triangle at `corner` in the pixels of the frame, inside the box `box`, into `part`
static void companion_triangle_box(const Bake *bake, const embed_u32 *corner, const unsigned int *box,
                                   unsigned int *part)
{
    const unsigned int sides[2] = {bake->width, bake->height};
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        const float one = bake->positions[(2u * corner[0]) + side];
        const float two = bake->positions[(2u * corner[1]) + side];
        const float three = bake->positions[(2u * corner[2]) + side];
        unsigned int span[2];
        bake_span(arith_min_f32(arith_min_f32(one, two), three), arith_max_f32(arith_max_f32(one, two), three),
                  sides[side], span);
        const unsigned int first = (span[0] > box[side]) ? span[0] : box[side];
        const unsigned int end = span[0] + span[1];
        const unsigned int box_end = box[side] + box[2u + side];
        const unsigned int last = (end < box_end) ? end : box_end;
        part[side] = first;
        part[2u + side] = (last > first) ? (last - first) : 0u;
    }
}

// The companion `companion` of the mesh of the attachment `at` drawn on its triangles, at the places of its vertices in
// the pose. A mask goes in one draw. The normals go triangle after triangle, as each triangle has a turn of its own.
// The answer is 0 where the image has no pixels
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
        drawn = EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = &bake->companion,
                           .source = &companion->image, .positions = bake->positions, .uvs = uvs,
                           .triangles = &triangles[place], .vertices = mesh->vertices, .count = step, .linear = 1,
                           .texels = normals ? COMPOSITOR_TEXELS_WHOLE : COMPOSITOR_TEXELS_KEPT);
        if (drawn && normals)
        {
            const CompanionTurn turn = companion_triangle_turn(bake->positions, uvs, &triangles[place]);
            unsigned int part[4];
            companion_triangle_box(bake, &triangles[place], box, part);
            companion_box_turned(bake, part, &turn);
        }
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

// The texel `made` over the texel `under` by the cover `cover`, 0 to 255, in each of the four channels
static Color companion_over(Color under, Color made, embed_u32 cover)
{
    embed_u32 out = 0u;
    for (embed_u32 shift = 0u; shift < 32u; shift += 8u)
    {
        const embed_u32 low = (under >> shift) & 0xffu;
        const embed_u32 high = (made >> shift) & 0xffu;
        out |= (((low * (255u - cover)) + (high * cover) + 127u) / 255u) << shift;
    }
    return out;
}

// The raster of the companion blended into the frame of the kind `kind` in the box `box`. Where `drawn` is 0, the texel
// of an image with no companion takes its place. The cover is the alpha of the layer times `light`, the alpha of the
// light
static void companion_blended(const Bake *bake, unsigned int kind, const unsigned int *box, int drawn, embed_u32 light)
{
    // a normal has an alpha of 255, and the alpha of a mask is a value
    const Color whole = (kind == REDDO2D_COMPANION_NORMALS) ? 0xff000000u : 0u;
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        const size_t start = ((size_t)(box[1] + y) * bake->width) + box[0];
        const Color *const layer = bake->layer.pixels + start;
        const Color *const made = bake->companion.pixels + start;
        Color *const frame = bake->companion_frame[kind].pixels + start;
        for (unsigned int x = 0u; x < box[2]; x += 1u)
        {
            const embed_u32 cover = ((ALPHA_OF(layer[x]) * light) + 127u) / 255u;
            const Color texel = (drawn != 0) ? (made[x] | whole) : s_companion_none[kind];
            frame[x] = (cover != 0u) ? companion_over(frame[x], texel, cover) : frame[x];
        }
    }
}

unsigned int bake_companions_blended(Bake *bake, unsigned int slot, unsigned int at, const unsigned int *box,
                                     const unsigned int *within)
{
    const embed_u32 light = bake_light(&bake->pose.slots[slot], &bake->skeleton->attachments[at]) >> 24u;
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
            companion_blended(bake, kind, box, drawn, light);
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
