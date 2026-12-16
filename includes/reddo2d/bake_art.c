// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_art.c: the art of a bake. A region of inline shapes or of a PNG part becomes a group of one SVG document. The
// bake writes that document once and reads it (svg_file.c). A shape is an element of SVG with its fill, or with
// its round stroke. A PNG part is an `image` whose raster the caller gives.
//
// A region of the SVG art is a group of the art. The image of the group is the box of its covered pixels, which one
// paint of the group finds. The region puts the middle of that box at its place, as Spine puts the middle of an image
#include "../arith/arith.h"
#include "../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// The bytes of the text of the document at most. They hold its two tags, a group of each region, and the element of
// each shape with its data. Last they hold the element of each image
#define ART_TEXT_ENDS 96ULL
#define ART_TEXT_GROUP 48ULL
#define ART_TEXT_SHAPE 360ULL
#define ART_TEXT_IMAGE 224ULL

// the kinds of a region: none, inline shapes, a PNG part, and a group of the SVG art
#define ART_NONE 0u
#define ART_SHAPES 1u
#define ART_PART 2u
#define ART_GROUP 3u

// the significant digits of a number of the text
#define ART_DIGITS 7u

VectorTransform bake_placed(float x, float y, float rotation, float scale_x, float scale_y)
{
    const float radians = rotation * (float)(ARITH_PI / 180.0);
    const float cos = arith_cos_f32(radians);
    const float sin = arith_sin_f32(radians);
    return (VectorTransform){.scale_x = cos * scale_x,
                             .skew_y = sin * scale_x,
                             .skew_x = -sin * scale_y,
                             .scale_y = cos * scale_y,
                             .move_x = x,
                             .move_y = y};
}

// The kind of the region of the attachment `at`, and for a part its place among the parts into `part_out`
static unsigned int art_kind(const Bake *bake, unsigned int at, unsigned int *part_out)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dAttachment *const attachment = &bake->skeleton->attachments[at];
    *part_out = REDDO2D_NONE;
    if (attachment->type != REDDO2D_ATTACHMENT_REGION)
    {
        return ART_NONE;
    }
    if (attachment->shapes > 0u)
    {
        return ART_SHAPES;
    }
    if ((args->art_read != NULL) &&
        (EMBED_CALL(reddo2d_svg_document.group, Reddo2dSvgDocumentCfg, .document_read = args->art_read,
                    .name = attachment->path) != REDDO2D_NONE))
    {
        return ART_GROUP;
    }
    *part_out = (args->parts_read == NULL)
                    ? REDDO2D_NONE
                    : EMBED_CALL(reddo2d_png_art.found, Reddo2dPngArtCfg, .parts_read = args->parts_read,
                                 .count = args->parts_count, .name = attachment->path, .index = -1);
    return (*part_out != REDDO2D_NONE) ? ART_PART : ART_NONE;
}

// ` name="value"` put on the line, the value as the fewest digits that hold it
static void art_number(VerbaLinea *line, const char *name, float value)
{
    mmgr_line_ch(line, ' ');
    mmgr_line_put(line, name);
    mmgr_line_put(line, "=\"");
    mmgr_line_general(line, (double)value, ART_DIGITS, 0u, EMBED_FALSE);
    mmgr_line_ch(line, '"');
}

// the numbers of a run put on the line with a space before each, `count` of them
static void art_numbers(VerbaLinea *line, const float *numbers, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(line, ' ');
        mmgr_line_general(line, (double)numbers[at], ART_DIGITS, 0u, EMBED_FALSE);
    }
}

// The paint of a shape put on the line: a round stroke of its width where it has one, else a fill of its color. A dot
// fills a disc as wide as its pen
static void art_paint(VerbaLinea *line, const Reddo2dShape *shape)
{
    const int stroked = (shape->stroke > 0.0f) && (shape->kind != REDDO2D_SHAPE_DOT);
    mmgr_line_put(line, stroked ? " fill=\"none\" stroke=\"#" : " fill=\"#");
    mmgr_line_hex(line, shape->color, 8u);
    mmgr_line_ch(line, '"');
    if (stroked)
    {
        art_number(line, "stroke-width", shape->stroke);
        mmgr_line_put(line, " stroke-linecap=\"round\" stroke-linejoin=\"round\"");
    }
    mmgr_line_put(line, "/>");
}

// The element of the shape put on the line, with the data of a `path` from the text of the skeleton
static void art_shape(const Bake *bake, VerbaLinea *line, const Reddo2dShape *shape)
{
    const float *const number = shape->number;
    switch (shape->kind)
    {
    case REDDO2D_SHAPE_LINE:
        mmgr_line_put(line, "<line");
        art_number(line, "x1", number[0]);
        art_number(line, "y1", number[1]);
        art_number(line, "x2", number[2]);
        art_number(line, "y2", number[3]);
        break;
    case REDDO2D_SHAPE_QUAD:
    case REDDO2D_SHAPE_CUBIC:
        mmgr_line_put(line, "<path d=\"M");
        art_numbers(line, number, 2u);
        mmgr_line_put(line, (shape->kind == REDDO2D_SHAPE_QUAD) ? " Q" : " C");
        art_numbers(line, number + 2, (shape->kind == REDDO2D_SHAPE_QUAD) ? 4u : 6u);
        mmgr_line_ch(line, '"');
        break;
    case REDDO2D_SHAPE_DOT:
    case REDDO2D_SHAPE_CIRCLE:
        mmgr_line_put(line, "<circle");
        art_number(line, "cx", number[0]);
        art_number(line, "cy", number[1]);
        art_number(line, "r", (shape->kind == REDDO2D_SHAPE_DOT) ? (shape->stroke * 0.5f) : number[2]);
        break;
    case REDDO2D_SHAPE_RECT:
        mmgr_line_put(line, "<rect");
        art_number(line, "x", number[0]);
        art_number(line, "y", number[1]);
        art_number(line, "width", number[2]);
        art_number(line, "height", number[3]);
        break;
    case REDDO2D_SHAPE_ELLIPSE:
        mmgr_line_put(line, "<ellipse");
        art_number(line, "cx", number[0]);
        art_number(line, "cy", number[1]);
        art_number(line, "rx", number[2]);
        art_number(line, "ry", number[3]);
        break;
    default:
        mmgr_line_put(line, "<path d=\"");
        mmgr_line_put_n(line, bake->skeleton->text + shape->data, shape->data_length);
        mmgr_line_ch(line, '"');
        break;
    }
    art_paint(line, shape);
}

// the width and the height of the image of the attachment: the keys that it gives, else the size of the raster
static void art_image_size(const Reddo2dAttachment *attachment, const GuiRaster *raster, float *size)
{
    const int wide = (attachment->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) != 0u;
    const int tall = (attachment->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) != 0u;
    // the keys of an attachment are far inside the range of a float
    size[0] = wide ? (float)attachment->value[REDDO2D_ATTACHMENT_WIDTH] : (float)raster->width;
    size[1] = tall ? (float)attachment->value[REDDO2D_ATTACHMENT_HEIGHT] : (float)raster->height;
}

// The text of the document of the shapes and the parts put on `line`. Each region of either kind is a group whose id
// is `a` and the place of its attachment. The answer is the count of its groups
static unsigned int art_text_put(const Bake *bake, VerbaLinea *line)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    unsigned int groups = 0u;
    mmgr_line_put(line, "<svg xmlns=\"http://www.w3.org/2000/svg\">");
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        unsigned int part = REDDO2D_NONE;
        const unsigned int kind = art_kind(bake, at, &part);
        if ((kind != ART_SHAPES) && (kind != ART_PART))
        {
            continue;
        }
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        mmgr_line_put(line, "<g id=\"a");
        mmgr_line_decimal(line, at, 1u);
        mmgr_line_put(line, "\">");
        for (unsigned int shape = 0u; (kind == ART_SHAPES) && (shape < attachment->shapes); shape += 1u)
        {
            art_shape(bake, line, &skeleton->shapes[attachment->first_shape + shape]);
        }
        if (kind == ART_PART)
        {
            float size[2];
            art_image_size(attachment, bake->args->rasters[bake->args->parts_read[part].file], size);
            mmgr_line_put(line, "<image href=\"part\" preserveAspectRatio=\"none\"");
            art_number(line, "x", -0.5f * size[0]);
            art_number(line, "y", -0.5f * size[1]);
            art_number(line, "width", size[0]);
            art_number(line, "height", size[1]);
            mmgr_line_put(line, "/>");
        }
        mmgr_line_put(line, "</g>");
        groups += 1u;
    }
    mmgr_line_put(line, "</svg>");
    return groups;
}

unsigned long long bake_art_bytes(const Reddo2dSkeleton *skeleton)
{
    unsigned long long bytes = ART_TEXT_ENDS;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        bytes += ART_TEXT_GROUP + ART_TEXT_IMAGE;
        for (unsigned int shape = 0u; shape < attachment->shapes; shape += 1u)
        {
            bytes += ART_TEXT_SHAPE + skeleton->shapes[attachment->first_shape + shape].data_length;
        }
    }
    return bytes;
}

unsigned int bake_covered(const GuiRaster *raster, unsigned int *box)
{
    const size_t row_bytes = (size_t)raster->width * sizeof(GuiColor);
    unsigned int top = raster->height;
    unsigned int bottom = 0u;
    unsigned int left = raster->width;
    unsigned int right = 0u;
    for (unsigned int y = 0u; y < raster->height; y += 1u)
    {
        const GuiColor *const row = raster->pixels + ((size_t)y * raster->width);
        const size_t clear = EMBED_CALL(memor.run, MemoriaCfg, .src = row, .bytes = row_bytes, .val = 0u);
        if (clear == row_bytes)
        {
            continue;
        }
        const size_t clear_end = EMBED_CALL(memor.run_last, MemoriaCfg, .src = row, .bytes = row_bytes, .val = 0u);
        // a row holds fewer pixels than an unsigned int counts
        const unsigned int first = (unsigned int)(clear / sizeof(GuiColor));
        const unsigned int last = raster->width - (unsigned int)(clear_end / sizeof(GuiColor));
        top = (y < top) ? y : top;
        bottom = y + 1u;
        left = (first < left) ? first : left;
        right = (last > right) ? last : right;
    }
    box[0] = left;
    box[1] = top;
    box[2] = (right > left) ? (right - left) : 0u;
    box[3] = (bottom > top) ? (bottom - top) : 0u;
    return (box[2] > 0u) ? 1u : 0u;
}

// The region of a group of the art, from the box of its covered pixels. A paint of the group at the scale of the art
// into `raster` finds the box. The answer is REDDO2D_READ, or the refusal of the paint
static unsigned int art_group_placed(Bake *bake, unsigned int at, GuiRaster *raster)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dAttachment *const attachment = &bake->skeleton->attachments[at];
    const Reddo2dSvgDocument *const art = args->art_read;
    const Reddo2dSvgGroup *const group = &art->groups[EMBED_CALL(reddo2d_svg_document.group, Reddo2dSvgDocumentCfg,
                                                                 .document_read = art, .name = attachment->path)];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = raster->pixels, .val = 0u,
               .bytes = (size_t)raster->width * raster->height * sizeof(GuiColor));
    unsigned int shape = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = art, .raster = raster,
                   .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = group->first_shape,
                   .shapes = group->shapes, .owner = args->owner, .shape_out = &shape, .premultiplied = 1u);
    if (answer != REDDO2D_READ)
    {
        *args->refused_out = attachment->line;
        return answer;
    }
    unsigned int box[4];
    (void)bake_covered(raster, box);
    // a box with no pixels takes a side of 1, and the scale of the region divides by it
    const float width = (box[2] > 0u) ? (float)box[2] : 1.0f;
    const float height = (box[3] > 0u) ? (float)box[3] : 1.0f;
    const GuiRaster size = {.width = box[2], .height = box[3]};
    float image[2];
    art_image_size(attachment, &size, image);
    const double *const value = attachment->value;
    // the keys of an attachment are far inside the range of a float
    const VectorTransform placed = bake_placed((float)value[REDDO2D_ATTACHMENT_X], (float)value[REDDO2D_ATTACHMENT_Y],
                                               (float)value[REDDO2D_ATTACHMENT_ROTATION],
                                               (float)value[REDDO2D_ATTACHMENT_SCALE_X] * image[0] / width,
                                               (float)value[REDDO2D_ATTACHMENT_SCALE_Y] * image[1] / height);
    const VectorTransform middle = {.scale_x = 1.0f,
                                    .scale_y = 1.0f,
                                    .move_x = -((float)box[0] + (0.5f * width)),
                                    .move_y = -((float)box[1] + (0.5f * height))};
    BakeRegion *const region = &bake->regions[at];
    region->document = art;
    region->first_shape = group->first_shape;
    region->shapes = group->shapes;
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg, .first = placed, .then = middle,
               .transform_out = &region->local);
    return REDDO2D_READ;
}

// The groups of the art placed, each through one paint into a cell of the size of the art. The answer is REDDO2D_READ,
// REDDO2D_NO_CELL, or the refusal of a paint
static unsigned int art_groups_placed(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dSvgDocument *const art = args->art_read;
    if (art == NULL)
    {
        return REDDO2D_READ;
    }
    // the size of the art is far inside what an unsigned int counts, and a side of 0 takes 1
    GuiRaster raster = {.width = (unsigned int)arith_ceil_f32(art->width),
                        .height = (unsigned int)arith_ceil_f32(art->height)};
    raster.width = (raster.width == 0u) ? 1u : raster.width;
    raster.height = (raster.height == 0u) ? 1u : raster.height;
    raster.pixels =
        g_platform_guard->temporary_buf_alloc((size_t)raster.width * raster.height * sizeof(GuiColor), args->owner);
    if (raster.pixels == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < bake->skeleton->count.attachments); at += 1u)
    {
        unsigned int part = REDDO2D_NONE;
        answer = (art_kind(bake, at, &part) == ART_GROUP) ? art_group_placed(bake, at, &raster) : REDDO2D_READ;
    }
    g_platform_guard->buf_release(raster.pixels, args->owner);
    return answer;
}

// The region of each attachment of inline shapes or of a part, from the group of the document of the shapes. The
// raster of the image of a part goes at the place of its shape. The answer is REDDO2D_READ, or REDDO2D_NAME_UNKNOWN
// at the attachment in `refused_out`
static unsigned int art_shapes_placed(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        unsigned int part = REDDO2D_NONE;
        const unsigned int kind = art_kind(bake, at, &part);
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        if ((kind == ART_NONE) && (attachment->type == REDDO2D_ATTACHMENT_REGION))
        {
            *args->refused_out = attachment->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        if ((kind != ART_SHAPES) && (kind != ART_PART))
        {
            continue;
        }
        char name[REDDO2D_CHAIN_BYTES];
        VerbaLinea line = mmgr_line_over(name, sizeof(name));
        mmgr_line_ch(&line, 'a');
        mmgr_line_decimal(&line, at, 1u);
        (void)mmgr_line_finish(&line);
        const Reddo2dSvgDocument *const document = &bake->shapes.document;
        const Reddo2dSvgGroup *const group = &document->groups[EMBED_CALL(
            reddo2d_svg_document.group, Reddo2dSvgDocumentCfg, .document_read = document, .name = name)];
        const double *const value = attachment->value;
        BakeRegion *const region = &bake->regions[at];
        region->document = document;
        region->first_shape = group->first_shape;
        region->shapes = group->shapes;
        // the keys of an attachment are far inside the range of a float
        region->local = bake_placed((float)value[REDDO2D_ATTACHMENT_X], (float)value[REDDO2D_ATTACHMENT_Y],
                                    (float)value[REDDO2D_ATTACHMENT_ROTATION], (float)value[REDDO2D_ATTACHMENT_SCALE_X],
                                    (float)value[REDDO2D_ATTACHMENT_SCALE_Y]);
        if (kind == ART_PART)
        {
            bake->images[group->first_shape] = args->rasters[args->parts_read[part].file];
        }
    }
    return REDDO2D_READ;
}

unsigned int bake_art_made(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const unsigned long long bytes = bake_art_bytes(bake->skeleton);
    bake->shapes_text = g_platform_guard->temporary_buf_alloc((size_t)bytes, args->owner);
    if (bake->shapes_text == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    VerbaLinea line = mmgr_line_over(bake->shapes_text, (size_t)bytes);
    (void)art_text_put(bake, &line);
    // the text of the document is far shorter than an unsigned int counts
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    unsigned int answer =
        EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = bake->shapes_text, .length = length,
                   .file = &bake->shapes, .owner = args->owner, .persistent = 0u, .line_out = args->refused_out);
    const unsigned int shapes = bake->shapes.document.shapes_count;
    bake->images = (answer == REDDO2D_READ)
                       ? g_platform_guard->temporary_buf_alloc(
                             (size_t)((shapes == 0u) ? 1u : shapes) * sizeof(GuiRaster *), args->owner)
                       : NULL;
    answer = ((answer == REDDO2D_READ) && (bake->images == NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->images, .val = 0u,
                   .bytes = (size_t)((shapes == 0u) ? 1u : shapes) * sizeof(GuiRaster *));
    }
    answer = (answer == REDDO2D_READ) ? art_shapes_placed(bake) : answer;
    return (answer == REDDO2D_READ) ? art_groups_placed(bake) : answer;
}

void bake_art_ended(Bake *bake)
{
    const CellOwner *const owner = bake->args->owner;
    if (bake->images != NULL)
    {
        g_platform_guard->buf_release(bake->images, owner);
        bake->images = NULL;
    }
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &bake->shapes, .owner = owner);
    if (bake->shapes_text != NULL)
    {
        g_platform_guard->buf_release(bake->shapes_text, owner);
        bake->shapes_text = NULL;
    }
}
