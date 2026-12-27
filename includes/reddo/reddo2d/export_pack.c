// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_pack.c: the images of an export. Each attachment with an image gives a record, and each image of a sequence
// gives one too. A sort by name puts the records of one image side by side, and one image then has one record.
//
// Spine has no inline shapes. With Pack, a region of them becomes a region of an image, in the box of the shapes. Its
// name is the chain of its attachment, with its skin before it. The pose bake of the sheet paints it (bake.h).
//
// A PNG part is an image at its own size. A group of the art is the box of its covered pixels, which one paint finds.
// An image that a mesh shows holds the box of the UVs of its meshes too. The pack strips the whitespace round an image,
// and it keeps that box (export_atlas.c)
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"

#include "bake_internal.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "export_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "png_write.h"
#include "statement.h"
#include "verba_scribo/verba_linea.h"

// 1 where the attachment `attachment` is a region of inline shapes
static int export_shaped(const Reddo2dAttachment *attachment)
{
    return (attachment->shapes != 0u) && (attachment->type == REDDO2D_ATTACHMENT_REGION);
}

// 1 where the attachment `attachment` draws an image of the art
static int export_imaged(const Reddo2dAttachment *attachment)
{
    return (attachment->shapes == 0u) &&
           ((attachment->type == REDDO2D_ATTACHMENT_REGION) || (attachment->type == REDDO2D_ATTACHMENT_MESH) ||
            (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH));
}

int export_sizes_open(const Reddo2dSkeleton *skeleton)
{
    const unsigned int both = (1u << REDDO2D_ATTACHMENT_WIDTH) | (1u << REDDO2D_ATTACHMENT_HEIGHT);
    int open = 0;
    for (unsigned int at = 0u; !open && (at < skeleton->count.attachments); at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        open = (attachment->type == REDDO2D_ATTACHMENT_REGION) && export_imaged(attachment) &&
               ((attachment->given & both) != both);
    }
    return open;
}

// The images of `attachment`: one, or one for each frame of its sequence, and 0 with no image of the art. Inline shapes
// are one image with Pack
unsigned int export_images_of(const Reddo2dExportCfg *args, const Reddo2dAttachment *attachment)
{
    const unsigned int images = bake_sequence_images(attachment);
    const unsigned int shaped = ((args->pack != 0u) && export_shaped(attachment)) ? 1u : 0u;
    return export_imaged(attachment) ? ((images != 0u) ? images : 1u) : shaped;
}

// the chain `chain` put on `line` with a `/` for each dot
static void export_chain_put(VerbaLinea *line, const char *chain)
{
    const char *from = chain;
    const char *dot = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = from, .cap = REDDO2D_CHAIN_BYTES, .byte = '.');
    while (dot != EMBED_NULL)
    {
        // the dot is inside the chain, at or past the start of its link
        mmgr_line_put_n(line, from, (unsigned long long)(dot - from));
        mmgr_line_ch(line, '/');
        from = dot + 1;
        const embed_word left = REDDO2D_CHAIN_BYTES - (embed_word)(from - chain);
        dot = EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = from, .cap = left, .byte = '.');
    }
    mmgr_line_put(line, from);
}

// The name of the image of the inline shapes of `attachment` into `image`: its skin, its `slot` and its own name. No
// two attachments have the same three. 1, or 0 where it does not fit
static int export_shapes_named(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment, ExportImage *image)
{
    VerbaLinea line = mmgr_line_over(image->name, REDDO2D_CHAIN_BYTES);
    if (attachment->skin < skeleton->count.skins)
    {
        export_chain_put(&line, skeleton->skins[attachment->skin].name);
        mmgr_line_ch(&line, '/');
    }
    export_chain_put(&line, skeleton->slots[attachment->slot].name);
    mmgr_line_ch(&line, '/');
    export_chain_put(&line, attachment->name);
    return mmgr_line_finish(&line) != 0u;
}

// The name of the image `index` of `attachment` in Spine into `image`: its path with a `/` for each dot, and the number
// of a frame of a sequence. 1, or 0 where it does not fit
int export_image_named(const Reddo2dAttachment *attachment, unsigned int index, ExportImage *image)
{
    VerbaLinea line = mmgr_line_over(image->name, REDDO2D_CHAIN_BYTES);
    export_chain_put(&line, attachment->path);
    if (bake_sequence_images(attachment) != 0u)
    {
        // the start and the digits are small whole numbers, which the read holds
        const unsigned int start = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_START];
        const unsigned int digits = (unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS];
        mmgr_line_decimal(&line, (unsigned long long)start + index, (digits == 0u) ? 1u : digits);
        // the read holds the setup frame below the count of the images
        image->setup = ((unsigned int)attachment->value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP] == index) ? 1u : 0u;
    }
    return mmgr_line_finish(&line) != 0u;
}

// the order of two images: by their names, then by their attachments, then the setup image first
static int export_image_order(const void *left, const void *right)
{
    const ExportImage *const one = (const ExportImage *)left;
    const ExportImage *const other = (const ExportImage *)right;
    // each name is 0 after its end, and the difference of two bytes fits an int
    const int names =
        (int)EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = REDDO2D_CHAIN_BYTES);
    if (names != 0)
    {
        return names;
    }
    if (one->attachment != other->attachment)
    {
        return (one->attachment < other->attachment) ? -1 : 1;
    }
    return (int)other->setup - (int)one->setup;
}

const Reddo2dAttachment *export_mesh_of(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment)
{
    const Reddo2dAttachment *mesh = attachment;
    // the read refuses a ring of parents, and the count of the attachments ends the walk
    for (unsigned int step = 0u;
         (step < skeleton->count.attachments) && (mesh->type == REDDO2D_ATTACHMENT_LINKEDMESH) &&
         (mesh->parent < skeleton->count.attachments);
         step += 1u)
    {
        mesh = &skeleton->attachments[mesh->parent];
    }
    const int meshed =
        ((attachment->type == REDDO2D_ATTACHMENT_MESH) || (attachment->type == REDDO2D_ATTACHMENT_LINKEDMESH)) &&
        (mesh->uvs >= 2u);
    return meshed ? mesh : EMBED_NULL;
}

// The box of the UVs of the mesh `attachment` into `image`. A linked mesh has the UVs of its parent. A mesh with no UVs
// keeps the covered pixels of its image, as a region does
static void export_mesh_boxed(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment, ExportImage *image)
{
    const Reddo2dAttachment *const mesh = export_mesh_of(skeleton, attachment);
    if (mesh == EMBED_NULL)
    {
        image->covered = 1u;
        return;
    }
    const float *const uvs = &skeleton->numbers[mesh->first_uv];
    image->meshed = 1u;
    image->uvs[0] = uvs[0];
    image->uvs[1] = uvs[1];
    image->uvs[2] = uvs[0];
    image->uvs[3] = uvs[1];
    for (unsigned int at = 2u; (at + 1u) < mesh->uvs; at += 2u)
    {
        image->uvs[0] = arith_min_f32(image->uvs[0], uvs[at]);
        image->uvs[1] = arith_min_f32(image->uvs[1], uvs[at + 1u]);
        image->uvs[2] = arith_max_f32(image->uvs[2], uvs[at]);
        image->uvs[3] = arith_max_f32(image->uvs[3], uvs[at + 1u]);
    }
}

// What the attachments of `image` keep of it added to the record `kept` of the same name
static void export_boxes_joined(ExportImage *kept, const ExportImage *image)
{
    const int first = kept->meshed == 0u;
    kept->covered |= image->covered;
    kept->meshed |= image->meshed;
    kept->plain |= image->plain;
    kept->skins |= image->skins;
    for (unsigned int side = 0u; (image->meshed != 0u) && (side < 4u); side += 1u)
    {
        const float both = (side < 2u) ? arith_min_f32(kept->uvs[side], image->uvs[side])
                                       : arith_max_f32(kept->uvs[side], image->uvs[side]);
        kept->uvs[side] = first ? image->uvs[side] : both;
    }
}

// Each image of each attachment into the table of `found`, with its place in the art. The answer is REDDO2D_READ, or a
// refusal at the line of the attachment
static unsigned int export_images_read(const Reddo2dExportCfg *args, ExportImages *found)
{
    const Reddo2dSkeleton *const skeleton = &args->sheet->skeleton;
    const Reddo2dArt *const art = &args->sheet->art;
    const Reddo2dBakeCfg from = {.art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                                 .parts_read = art->parts,
                                 .parts_count = art->parts_count};
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        const unsigned int images = export_images_of(args, attachment);
        const int shaped = export_shaped(attachment);
        // an attachment with no skin is as one of the skin `default`
        const int skinned = (attachment->skin < skeleton->count.skins) &&
                            !EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = skeleton->skins[attachment->skin].name,
                                        .other = "default", .cap = REDDO2D_CHAIN_BYTES);
        for (unsigned int index = 0u; index < images; index += 1u)
        {
            ExportImage *const image = &found->images[found->count];
            *image = (ExportImage){.attachment = at,
                                   .setup = 1u,
                                   .plain = skinned ? 0u : 1u,
                                   .skins = skinned ? (1ULL << (attachment->skin % 64u)) : 0ULL};
            *args->line_out = attachment->line;
            if (shaped ? !export_shapes_named(skeleton, attachment, image)
                       : !export_image_named(attachment, index, image))
            {
                return REDDO2D_TEXT_LONG;
            }
            export_mesh_boxed(skeleton, attachment, image);
            image->kind = shaped ? BAKE_SHAPES : bake_image_found(&from, attachment, index, "", &image->source);
            if (image->kind == BAKE_NONE)
            {
                return REDDO2D_NAME_UNKNOWN;
            }
            found->count += 1u;
        }
    }
    *args->line_out = 0u;
    return REDDO2D_READ;
}

// the region of the inline shapes of `image` in the pose bake of the sheet
static const BakeRegion *export_region(const Reddo2dExportCfg *args, const ExportImage *image)
{
    return &((const Bake *)args->sheet->pose_bake.cell)->regions[image->attachment];
}

// The box of the inline shapes of `image` into its record, on whole pixels round the shapes. Shapes that draw nothing
// are one clear pixel. The answer is REDDO2D_READ, or the refusal of the box
static unsigned int export_shapes_boxed(const Reddo2dExportCfg *args, ExportImage *image)
{
    const BakeRegion *const region = export_region(args, image);
    float box[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    const unsigned int answer =
        (region->document != EMBED_NULL)
            ? EMBED_CALL(reddo2d_svg_boxed, Reddo2dSvgPaintCfg, .document_read = region->document,
                         .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = region->first_shape,
                         .shapes = region->shapes, .owner = args->owner, .box_out = box)
            : REDDO2D_READ;
    // a box past the side of a page has no image
    const float most = (float)REDDO2D_PNG_SIDE;
    if ((answer == REDDO2D_READ) && ((arith_max_f32(box[0], -box[0]) > most) ||
                                     (arith_max_f32(box[1], -box[1]) > most) || (box[2] > most) || (box[3] > most)))
    {
        return REDDO2D_TOO_LARGE;
    }
    // each place is inside twice the side of a page, and fits an int
    image->left = (int)arith_floor_f32(box[0]);
    image->top = (int)arith_floor_f32(box[1]);
    const int right = (int)arith_ceil_f32(box[0] + box[2]);
    const int foot = (int)arith_ceil_f32(box[1] + box[3]);
    // the right is past the left, and the foot past the top
    image->width = (right > image->left) ? (unsigned int)(right - image->left) : 1u;
    image->height = (foot > image->top) ? (unsigned int)(foot - image->top) : 1u;
    return answer;
}

unsigned int export_image_drawn(const Reddo2dExportCfg *args, const ExportImage *image, float scale, Raster *raster)
{
    const Reddo2dArt *const art = &args->sheet->art;
    const int shaped = image->kind == BAKE_SHAPES;
    if (shaped || (image->kind == BAKE_GROUP))
    {
        const BakeRegion *const region = shaped ? export_region(args, image) : EMBED_NULL;
        const Reddo2dSvgGroup *const group = shaped ? EMBED_NULL : &art->svg.document.groups[image->source];
        const Reddo2dSvgDocument *const document = shaped ? region->document : &art->svg.document;
        unsigned int shape = 0u;
        // the art is far inside the pixels that a float counts whole
        const VectorTransform place = {.scale_x = scale,
                                       .scale_y = scale,
                                       .move_x = -scale * (float)image->left,
                                       .move_y = -scale * (float)image->top};
        return (document != EMBED_NULL)
                   ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = document, .raster = raster,
                                .transform = place, .first_shape = shaped ? region->first_shape : group->first_shape,
                                .shapes = shaped ? region->shapes : group->shapes, .owner = args->owner,
                                .shape_out = &shape, .premultiplied = 1u)
                   : REDDO2D_READ;
    }
    // two triangles over the pixels of the part take each texel once, and multiply it by its alpha
    static const float s_uvs[8] = {0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f};
    static const embed_u32 s_triangles[6] = {0u, 1u, 2u, 0u, 2u, 3u};
    const float width = (float)image->width;
    const float height = (float)image->height;
    const float positions[8] = {0.0f, 0.0f, width, 0.0f, width, height, 0.0f, height};
    return EMBED_CALL(compositor_mesh.triangles, CompositorTrianglesCfg, .target = raster,
                      .source = art->raster_list[art->parts[image->source].file], .positions = positions, .uvs = s_uvs,
                      .triangles = s_triangles, .vertices = 4u, .count = 6u)
               ? REDDO2D_READ
               : REDDO2D_RANGE;
}

// The size of each image into its record, one for each name. A group paints once into a canvas of the size of the art.
// The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a paint
static unsigned int export_images_measured(const Reddo2dExportCfg *args, const ExportImages *found)
{
    const Reddo2dArt *const art = &args->sheet->art;
    Raster canvas = {0};
    if (art->kind == REDDO2D_ART_SVG)
    {
        // the size of the art is far inside what an unsigned int counts, and a side of 0 takes 1
        canvas.width = (unsigned int)arith_max_f32(arith_ceil_f32(art->svg.document.width), 1.0f);
        canvas.height = (unsigned int)arith_max_f32(arith_ceil_f32(art->svg.document.height), 1.0f);
        const embed_word bytes = (embed_word)canvas.width * canvas.height * EMBED_SIZEOF(Color);
        canvas.pixels = g_platform_guard->temporary_buf_alloc(bytes, args->owner);
        if (canvas.pixels == EMBED_NULL)
        {
            return REDDO2D_NO_CELL;
        }
        EMBED_CALL(memor.set, MemoriaCfg, .dst = canvas.pixels, .val = 0u, .bytes = bytes);
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < found->count); at += 1u)
    {
        ExportImage *const image = &found->images[at];
        const ExportImage *const before = (at != 0u) ? (image - 1) : EMBED_NULL;
        if ((before != EMBED_NULL) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = before->name, .other = image->name,
                                                 .cap = REDDO2D_CHAIN_BYTES))
        {
            image->left = before->left;
            image->top = before->top;
            image->width = before->width;
            image->height = before->height;
        }
        else if (image->kind == BAKE_PART)
        {
            const Raster *const part = art->raster_list[art->parts[image->source].file];
            image->width = part->width;
            image->height = part->height;
        }
        else if (image->kind == BAKE_SHAPES)
        {
            answer = export_shapes_boxed(args, image);
        }
        else
        {
            unsigned int box[4] = {0u, 0u, 0u, 0u};
            answer = export_image_drawn(args, image, 1.0f, &canvas);
            const int covered = (answer == REDDO2D_READ) && (bake_covered(&canvas, EMBED_NULL, box) != 0u);
            bake_cleared(&canvas, (const unsigned int[4]){0u, 0u, canvas.width, canvas.height});
            // a place on the canvas is far inside an int
            image->left = (int)box[0];
            image->top = (int)box[1];
            // a group with no covered pixel is one clear pixel
            image->width = covered ? box[2] : 1u;
            image->height = covered ? box[3] : 1u;
        }
    }
    if (canvas.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(canvas.pixels, args->owner);
    }
    return answer;
}

// The attachment of the inline shapes of `image` made a region of that image. The middle of an image is at the place of
// its region. Thus the place goes to the middle of the box of the shapes
static void export_shapes_imaged(Reddo2dAttachment *attachment, const ExportImage *image)
{
    double *const value = attachment->value;
    // the keys of an attachment are far inside the range of a float
    const VectorTransform placed =
        bake_placed((float)value[REDDO2D_ATTACHMENT_X], (float)value[REDDO2D_ATTACHMENT_Y],
                    (float)value[REDDO2D_ATTACHMENT_ROTATION], (float)value[REDDO2D_ATTACHMENT_SCALE_X],
                    (float)value[REDDO2D_ATTACHMENT_SCALE_Y]);
    const float across = (float)image->left + (0.5f * (float)image->width);
    const float down = (float)image->top + (0.5f * (float)image->height);
    value[REDDO2D_ATTACHMENT_X] = (double)((placed.scale_x * across) + (placed.skew_x * down) + placed.move_x);
    value[REDDO2D_ATTACHMENT_Y] = (double)((placed.skew_y * across) + (placed.scale_y * down) + placed.move_y);
    attachment->given |= (1u << REDDO2D_ATTACHMENT_X) | (1u << REDDO2D_ATTACHMENT_Y);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = attachment->path, .src = image->name, .bytes = REDDO2D_CHAIN_BYTES);
    attachment->shapes = 0u;
}

// The size of each setup image put on its attachment where the text leaves it out. Then one record stays for each name
static void export_sizes_put(const Reddo2dExportCfg *args, ExportImages *found)
{
    const Reddo2dSkeleton *const skeleton = &args->sheet->skeleton;
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const ExportImage *const image = &found->images[at];
        Reddo2dAttachment *const attachment = &skeleton->attachments[image->attachment];
        const int wide = (image->setup != 0u) && ((attachment->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) == 0u);
        const int tall = (image->setup != 0u) && ((attachment->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) == 0u);
        double *const value = attachment->value;
        value[REDDO2D_ATTACHMENT_WIDTH] = wide ? (double)image->width : value[REDDO2D_ATTACHMENT_WIDTH];
        value[REDDO2D_ATTACHMENT_HEIGHT] = tall ? (double)image->height : value[REDDO2D_ATTACHMENT_HEIGHT];
        attachment->given |= wide ? (1u << REDDO2D_ATTACHMENT_WIDTH) : 0u;
        attachment->given |= tall ? (1u << REDDO2D_ATTACHMENT_HEIGHT) : 0u;
        if (image->kind == BAKE_SHAPES)
        {
            export_shapes_imaged(attachment, image);
        }
        const int same = (kept != 0u) && EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = found->images[kept - 1u].name,
                                                    .other = image->name, .cap = REDDO2D_CHAIN_BYTES);
        if (!same)
        {
            found->images[kept] = *image;
            kept += 1u;
        }
        else
        {
            export_boxes_joined(&found->images[kept - 1u], image);
        }
    }
    found->count = kept;
}

unsigned int export_images_found(const Reddo2dExportCfg *args, ExportImages *found)
{
    const Reddo2dSkeleton *const skeleton = &args->sheet->skeleton;
    unsigned int images = 0u;
    int shaped = 0;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        // the attachments and the images of each are at most 1024, and their product is far inside an unsigned int
        images += export_images_of(args, &skeleton->attachments[at]);
        shaped = shaped || ((args->pack != 0u) && export_shaped(&skeleton->attachments[at]));
    }
    *found = (ExportImages){EMBED_NULL, 0u};
    if (images == 0u)
    {
        return REDDO2D_READ;
    }
    found->images = g_platform_guard->temporary_buf_alloc((embed_word)images * EMBED_SIZEOF(ExportImage), args->owner);
    if (found->images == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = export_images_read(args, found);
    if ((answer == REDDO2D_READ) && shaped)
    {
        const Reddo2dArt *const art = &args->sheet->art;
        answer = EMBED_CALL(reddo2d_bake.pose_begun, Reddo2dBakeCfg, .skeleton_read = skeleton,
                            .art_read = (art->kind == REDDO2D_ART_SVG) ? &art->svg.document : EMBED_NULL,
                            .parts_read = art->parts, .parts_count = art->parts_count, .rasters = art->raster_list,
                            .skin = REDDO2D_NONE, .owner = args->owner, .refused_out = args->line_out,
                            .pose_bake = &args->sheet->pose_bake);
    }
    if (answer == REDDO2D_READ)
    {
        // no two records are one, as each attachment has one record for each image
        answer = (statement_sorted(found->images, found->count, EMBED_SIZEOF(ExportImage), export_image_order,
                                   args->owner) != REDDO2D_NONE)
                     ? export_images_measured(args, found)
                     : REDDO2D_NO_CELL;
    }
    if (answer == REDDO2D_READ)
    {
        export_sizes_put(args, found);
    }
    return answer;
}
