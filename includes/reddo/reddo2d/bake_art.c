// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_art.c: the art of a bake. A region of inline shapes or of a PNG part becomes a group of one SVG document. The
// bake writes that document once and reads it (svg_file.c). A shape is an element of SVG with its fill, or with
// its round stroke. A PNG part is an `image` whose raster the caller gives.
//
// A region of the SVG art is a group of the art. The image of the group is the box of its covered pixels, which one
// paint of the group finds. Two regions of one group take its box from that one paint. The region puts the middle of
// that box at its place, as Spine puts the middle of an image. A group that is a companion goes with the middle of its
// own box at that place too. It takes the size of the image that it serves
#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "bake_internal.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// The bytes of the text of the document at most. They hold its two tags, a group of each region, and the element of
// each shape with its data. Last they hold the element of each image
#define ART_TEXT_ENDS 96ULL
#define ART_TEXT_GROUP 48ULL
#define ART_TEXT_SHAPE 360ULL
#define ART_TEXT_MISSING (3ULL * ART_TEXT_SHAPE)
#define ART_TEXT_IMAGE 320ULL

// the side of an image that no art has, where it gives no size. Then the colors of its ground, of its cross, and of
// black
#define ART_MISSING_SIDE 32u
#define ART_MISSING_GROUND 0xb01c2cffu
#define ART_MISSING_CROSS 0xffb0b8ffu
#define ART_MISSING_BLACK 0x000000ffu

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

unsigned int bake_kinds_found(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    for (unsigned int at = 0u; at < bake->records; at += 1u)
    {
        const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
        BakeRegion *const region = &bake->regions[at];
        if (attachment->type != REDDO2D_ATTACHMENT_REGION)
        {
            continue;
        }
        region->source = REDDO2D_NONE;
        region->kind = (attachment->shapes > 0u)
                           ? BAKE_SHAPES
                           : bake_image_found(args, attachment, region->image_index, "", &region->source);
        if ((region->kind == BAKE_NONE) && (args->missing == REDDO2D_MISSING_REFUSED))
        {
            *args->refused_out = attachment->line;
            return REDDO2D_NAME_UNKNOWN;
        }
        // an image that no art has is a region of shapes, and the bake gives it the shapes of its picture
        region->kind = (region->kind == BAKE_NONE) ? BAKE_SHAPES : region->kind;
    }
    return REDDO2D_READ;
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
        mmgr_line_put_n(line, bake->skeleton->strings + shape->data, shape->data_length);
        mmgr_line_ch(line, '"');
        break;
    }
    art_paint(line, shape);
}

// the width and the height of the image of the attachment: the keys that it gives, else the size of the raster
static void art_image_size(const Reddo2dAttachment *attachment, const Raster *raster, float *size)
{
    const int wide = (attachment->given & (1u << REDDO2D_ATTACHMENT_WIDTH)) != 0u;
    const int tall = (attachment->given & (1u << REDDO2D_ATTACHMENT_HEIGHT)) != 0u;
    // the keys of an attachment are far inside the range of a float
    size[0] = wide ? (float)attachment->value[REDDO2D_ATTACHMENT_WIDTH] : (float)raster->width;
    size[1] = tall ? (float)attachment->value[REDDO2D_ATTACHMENT_HEIGHT] : (float)raster->height;
}

// The picture of `attachment` put on the line at the size of its image, which is in no art. It has a red ground with a
// cross, or a black ground
static void art_missing(const Bake *bake, VerbaLinea *line, const Reddo2dAttachment *attachment)
{
    const Raster size = {.width = ART_MISSING_SIDE, .height = ART_MISSING_SIDE};
    float image[2];
    art_image_size(attachment, &size, image);
    const float half[2] = {0.5f * image[0], 0.5f * image[1]};
    const int black = bake->args->missing == REDDO2D_MISSING_BLACK;
    Reddo2dShape shape = {.kind = REDDO2D_SHAPE_RECT,
                          .color = black ? ART_MISSING_BLACK : ART_MISSING_GROUND,
                          .number = {-half[0], -half[1], image[0], image[1]}};
    art_shape(bake, line, &shape);
    for (unsigned int side = 0u; !black && (side < 2u); side += 1u)
    {
        const float up = (side == 0u) ? half[1] : -half[1];
        shape = (Reddo2dShape){.kind = REDDO2D_SHAPE_LINE,
                               .color = ART_MISSING_CROSS,
                               .stroke = 0.04f * arith_min_f32(image[0], image[1]),
                               .number = {-0.9f * half[0], -0.9f * up, 0.9f * half[0], 0.9f * up}};
        art_shape(bake, line, &shape);
    }
}

// The text of the document of the shapes and the parts put on `line`. Each region of either kind is a group whose id
// is `a` and its place. The groups go in the order of the regions, as the document keeps them
static void art_text_put(const Bake *bake, VerbaLinea *line)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    mmgr_line_put(line, "<svg xmlns=\"http://www.w3.org/2000/svg\">");
    for (unsigned int at = 0u; at < bake->records; at += 1u)
    {
        const BakeRegion *const region = &bake->regions[at];
        if ((region->kind != BAKE_SHAPES) && (region->kind != BAKE_PART))
        {
            continue;
        }
        const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
        mmgr_line_put(line, "<g id=\"a");
        mmgr_line_decimal(line, at, 1u);
        mmgr_line_put(line, "\">");
        for (unsigned int shape = 0u; (region->kind == BAKE_SHAPES) && (shape < attachment->shapes); shape += 1u)
        {
            art_shape(bake, line, &skeleton->shapes[attachment->first_shape + shape]);
        }
        if ((region->kind == BAKE_SHAPES) && (attachment->shapes == 0u))
        {
            art_missing(bake, line, attachment);
        }
        if (region->kind == BAKE_PART)
        {
            float size[2];
            art_image_size(attachment, bake->args->rasters[bake->args->parts_read[region->source].file], size);
            mmgr_line_put(line, "<image href=\"part\" preserveAspectRatio=\"none\"");
            art_number(line, "x", -0.5f * size[0]);
            art_number(line, "y", -0.5f * size[1]);
            art_number(line, "width", size[0]);
            art_number(line, "height", size[1]);
            mmgr_line_put(line, "/>");
        }
        mmgr_line_put(line, "</g>");
    }
    mmgr_line_put(line, "</svg>");
}

unsigned long long bake_art_bytes(const Reddo2dSkeleton *skeleton)
{
    unsigned long long bytes = ART_TEXT_ENDS;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        const Reddo2dAttachment *const attachment = &skeleton->attachments[at];
        // each image of a sequence has a region of its own
        bytes += (1ULL + bake_sequence_images(attachment)) * (ART_TEXT_GROUP + ART_TEXT_MISSING);
        for (unsigned int shape = 0u; shape < attachment->shapes; shape += 1u)
        {
            bytes += ART_TEXT_SHAPE + skeleton->shapes[attachment->first_shape + shape].data_length;
        }
    }
    return bytes;
}

unsigned int bake_covered(const Raster *raster, const unsigned int *within, unsigned int *box)
{
    const unsigned int whole[4] = {0u, 0u, raster->width, raster->height};
    const unsigned int *const bounds = (within != EMBED_NULL) ? within : whole;
    const embed_word row_bytes = (embed_word)bounds[2] * EMBED_SIZEOF(Color);
    unsigned int top = raster->height;
    unsigned int bottom = 0u;
    unsigned int left = raster->width;
    unsigned int right = 0u;
    for (unsigned int y = bounds[1]; y < (bounds[1] + bounds[3]); y += 1u)
    {
        const Color *const row = raster->pixels + ((embed_word)y * raster->width) + bounds[0];
        const embed_word clear = EMBED_CALL(memor.run, MemoriaCfg, .src = row, .bytes = row_bytes, .val = 0u);
        if (clear == row_bytes)
        {
            continue;
        }
        const embed_word clear_end = EMBED_CALL(memor.run_last, MemoriaCfg, .src = row, .bytes = row_bytes, .val = 0u);
        // a row holds fewer pixels than an unsigned int counts
        const unsigned int first = bounds[0] + (unsigned int)(clear / EMBED_SIZEOF(Color));
        const unsigned int last = bounds[0] + bounds[2] - (unsigned int)(clear_end / EMBED_SIZEOF(Color));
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

void bake_cleared(const Raster *raster, const unsigned int *box)
{
    for (unsigned int y = 0u; y < box[3]; y += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = raster->pixels + ((embed_word)(box[1] + y) * raster->width) + box[0],
                   .val = 0u, .bytes = (embed_word)box[2] * EMBED_SIZEOF(Color));
    }
}

// The covered box of the group `group` of the art into `box`, through one paint of the group into `raster`, which
// starts clear and ends clear. A box that `boxes` holds already comes from there, and a new box goes there. The pixels
// of a group that a mesh takes go onto the text of the images of the meshes. A mesh that takes the group as a companion
// takes them with an alpha of 255. The answer is REDDO2D_READ, or the refusal of the paint at the line of `attachment`
static unsigned int art_group_box(Bake *bake, const Reddo2dAttachment *attachment, unsigned int group, Raster *raster,
                                  unsigned int *boxes)
{
    const Reddo2dBakeCfg *const args = bake->args;
    unsigned int *const kept = &boxes[BAKE_GROUP_INTS * group];
    unsigned int *const box = &kept[1];
    if (kept[0] != 0u)
    {
        return REDDO2D_READ;
    }
    const Reddo2dSvgGroup *const record = &args->art_read->groups[group];
    unsigned int shape = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = args->art_read, .raster = raster,
                   .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = record->first_shape,
                   .shapes = record->shapes, .owner = args->owner, .shape_out = &shape, .premultiplied = 1u);
    if (answer != REDDO2D_READ)
    {
        *args->refused_out = attachment->line;
        return answer;
    }
    (void)bake_covered(raster, EMBED_NULL, box);
    unsigned int answer_kept = ((kept[BAKE_GROUP_MESH] & BAKE_KEPT_COLOR) != 0u)
                                   ? bake_mesh_kept(bake, raster, box, &kept[BAKE_GROUP_KEPT])
                                   : REDDO2D_READ;
    // the ends of the two kinds differ, and a group thus is a companion of one kind at most
    for (unsigned int kind = 0u; kind < REDDO2D_COMPANIONS; kind += 1u)
    {
        if ((answer_kept == REDDO2D_READ) && ((kept[BAKE_GROUP_MESH] & (BAKE_KEPT_WHOLE << kind)) != 0u))
        {
            unsigned int place = 0u;
            bake_companion_whole(raster, box, kind);
            answer_kept = bake_mesh_kept(bake, raster, box, &place);
            const int first = (kept[BAKE_GROUP_MESH] & BAKE_KEPT_COLOR) == 0u;
            kept[BAKE_GROUP_KEPT] = first ? place : kept[BAKE_GROUP_KEPT];
        }
    }
    bake_cleared(raster, box);
    kept[0] = 1u;
    return answer_kept;
}

void bake_image_placed(const Reddo2dAttachment *attachment, const float *size, const float *box, VectorTransform *local)
{
    const double *const value = attachment->value;
    // the keys of an attachment are far inside the range of a float
    const VectorTransform placed = bake_placed((float)value[REDDO2D_ATTACHMENT_X], (float)value[REDDO2D_ATTACHMENT_Y],
                                               (float)value[REDDO2D_ATTACHMENT_ROTATION],
                                               (float)value[REDDO2D_ATTACHMENT_SCALE_X] * size[0] / box[2],
                                               (float)value[REDDO2D_ATTACHMENT_SCALE_Y] * size[1] / box[3]);
    const VectorTransform middle = {
        .scale_x = 1.0f, .scale_y = 1.0f, .move_x = -(box[0] + (0.5f * box[2])), .move_y = -(box[1] + (0.5f * box[3]))};
    EMBED_CALL(reddo2d_svg_value.multiplied, Reddo2dSvgValueCfg, .first = placed, .then = middle,
               .transform_out = local);
}

// The box `box` of a group in floats, into `whole`. A box with no pixels takes a side of 1, as the scale of a region
// divides by it
static void art_box_whole(const unsigned int *box, float *whole)
{
    // the art is far inside the pixels that a float counts whole
    whole[0] = (float)box[0];
    whole[1] = (float)box[1];
    whole[2] = (box[2] > 0u) ? (float)box[2] : 1.0f;
    whole[3] = (box[3] > 0u) ? (float)box[3] : 1.0f;
}

// The region `at` from the box of its group. The middle of the box goes at the place of the region,
// as Spine puts the middle of an image there
static void art_group_placed(Bake *bake, unsigned int at, const unsigned int *box)
{
    const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
    BakeRegion *const region = &bake->regions[at];
    const Reddo2dSvgGroup *const group = &bake->args->art_read->groups[region->source];
    const Raster size = {.width = box[2], .height = box[3]};
    float image[2];
    float whole[4];
    art_image_size(attachment, &size, image);
    art_box_whole(box, whole);
    region->document = bake->args->art_read;
    region->first_shape = group->first_shape;
    region->shapes = group->shapes;
    bake_image_placed(attachment, image, whole, &region->local);
    const float scale[2] = {image[0] / whole[2], image[1] / whole[3]};
    region->upright = (VectorTransform){.scale_x = scale[0],
                                        .scale_y = scale[1],
                                        .move_x = -scale[0] * (whole[0] + (0.5f * whole[2])),
                                        .move_y = -scale[1] * (whole[1] + (0.5f * whole[3]))};
    region->reach[0] = 0.5f * image[0];
    region->reach[1] = 0.5f * image[1];
}

// The companions of the region `at` placed over its image, whose size the region has. A group of the art takes its
// box from its one paint into `raster`, with the boxes in `boxes`. The answer is REDDO2D_READ, or the refusal of a
// paint
static unsigned int art_companions_placed(Bake *bake, unsigned int at, Raster *raster, unsigned int *boxes)
{
    static const float s_part_box[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    const Reddo2dAttachment *const attachment = bake_attachment_of(bake, at);
    unsigned int answer = REDDO2D_READ;
    for (unsigned int kind = 0u; (answer == REDDO2D_READ) && (kind < REDDO2D_COMPANIONS); kind += 1u)
    {
        BakeCompanion *const companion = bake_companion_of(bake, kind, at);
        float box[4];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = box, .src = s_part_box, .bytes = EMBED_SIZEOF(box));
        if (companion->kind == BAKE_GROUP)
        {
            const unsigned int *const kept = &boxes[BAKE_GROUP_INTS * companion->source];
            answer = art_group_box(bake, attachment, companion->source, raster, boxes);
            art_box_whole(&kept[1], box);
            companion->image = (Raster){.width = kept[3], .height = kept[4]};
            // the pixels of the image of a mesh come before those of a companion
            const unsigned int before = ((kept[BAKE_GROUP_MESH] & BAKE_KEPT_COLOR) != 0u) ? (kept[3] * kept[4]) : 0u;
            companion->image_place = kept[BAKE_GROUP_KEPT] + before;
        }
        if ((companion->kind != BAKE_NONE) && (attachment->type == REDDO2D_ATTACHMENT_REGION))
        {
            float size[2];
            art_image_size(attachment, &bake->regions[at].image, size);
            bake_image_placed(attachment, size, box, &companion->local);
        }
    }
    return answer;
}

// The groups of the art that the region `at` takes for a mesh, marked in `boxes` before the first paint
static void art_mesh_marked(const Bake *bake, unsigned int at, unsigned int *boxes)
{
    const BakeRegion *const region = &bake->regions[at];
    if (region->kind == BAKE_MESH_GROUP)
    {
        boxes[(BAKE_GROUP_INTS * region->source) + BAKE_GROUP_MESH] |= BAKE_KEPT_COLOR;
    }
    const int mesh = bake_mesh_is(bake_attachment_of(bake, at));
    for (unsigned int kind = 0u; mesh && (kind < REDDO2D_COMPANIONS) && (bake->companions != 0u); kind += 1u)
    {
        const BakeCompanion *const companion = bake_companion_of(bake, kind, at);
        if (companion->kind == BAKE_GROUP)
        {
            boxes[(BAKE_GROUP_INTS * companion->source) + BAKE_GROUP_MESH] |= BAKE_KEPT_WHOLE << kind;
        }
    }
}

// The regions of the groups of the art placed. One cell holds a raster of the size of the art, clear once, and the box
// of each group. A mesh of a group takes the size of the box for its image. The companions of each region go after its
// image. The answer is REDDO2D_READ, REDDO2D_NO_CELL, or the refusal of a paint
static unsigned int art_groups_placed(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dSvgDocument *const art = args->art_read;
    const unsigned int records = bake->records;
    if (art == EMBED_NULL)
    {
        // each companion is a part, and a part takes no paint
        for (unsigned int at = 0u; (bake->companions != 0u) && (at < records); at += 1u)
        {
            (void)art_companions_placed(bake, at, EMBED_NULL, EMBED_NULL);
        }
        return REDDO2D_READ;
    }
    // the size of the art is far inside what an unsigned int counts, and a side of 0 takes 1
    Raster raster = {.width = (unsigned int)arith_ceil_f32(art->width),
                     .height = (unsigned int)arith_ceil_f32(art->height)};
    raster.width = (raster.width == 0u) ? 1u : raster.width;
    raster.height = (raster.height == 0u) ? 1u : raster.height;
    const embed_word pixels = (embed_word)raster.width * raster.height * EMBED_SIZEOF(Color);
    const embed_word boxes = (embed_word)art->groups_count * BAKE_GROUP_INTS * EMBED_SIZEOF(unsigned int);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(pixels + boxes + 8u, args->owner);
    if (cell == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = cell, .val = 0u, .bytes = pixels + boxes);
    raster.pixels = (Color *)(void *)cell;
    unsigned int *const box = (unsigned int *)(void *)(cell + pixels);
    for (unsigned int at = 0u; at < records; at += 1u)
    {
        art_mesh_marked(bake, at, box);
    }
    unsigned int answer = REDDO2D_READ;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < records); at += 1u)
    {
        BakeRegion *const region = &bake->regions[at];
        if ((region->kind != BAKE_GROUP) && (region->kind != BAKE_MESH_GROUP))
        {
            continue;
        }
        answer = art_group_box(bake, bake_attachment_of(bake, at), region->source, &raster, box);
        const unsigned int *const kept = &box[BAKE_GROUP_INTS * region->source];
        if ((answer == REDDO2D_READ) && (region->kind == BAKE_GROUP))
        {
            art_group_placed(bake, at, &kept[1]);
            region->image = (Raster){.width = kept[3], .height = kept[4]};
        }
        if ((answer == REDDO2D_READ) && (region->kind == BAKE_MESH_GROUP))
        {
            region->image = (Raster){.width = kept[3], .height = kept[4]};
            region->image_place = kept[BAKE_GROUP_KEPT];
        }
    }
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (bake->companions != 0u) && (at < records); at += 1u)
    {
        answer = art_companions_placed(bake, at, &raster, box);
    }
    g_platform_guard->buf_release(cell, args->owner);
    return answer;
}

// Each region of inline shapes or of a part, from its group of the document of the shapes. The groups are in the
// order of the regions. The raster of the image of a part goes at the place of its shape
static void art_shapes_placed(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const Reddo2dSvgDocument *const document = &bake->shapes.document;
    unsigned int group = 0u;
    for (unsigned int at = 0u; at < bake->records; at += 1u)
    {
        BakeRegion *const region = &bake->regions[at];
        if ((region->kind != BAKE_SHAPES) && (region->kind != BAKE_PART))
        {
            continue;
        }
        const Reddo2dSvgGroup *const record = &document->groups[group];
        group += 1u;
        const double *const value = bake_attachment_of(bake, at)->value;
        region->document = document;
        region->first_shape = record->first_shape;
        region->shapes = record->shapes;
        // the keys of an attachment are far inside the range of a float
        region->local = bake_placed((float)value[REDDO2D_ATTACHMENT_X], (float)value[REDDO2D_ATTACHMENT_Y],
                                    (float)value[REDDO2D_ATTACHMENT_ROTATION], (float)value[REDDO2D_ATTACHMENT_SCALE_X],
                                    (float)value[REDDO2D_ATTACHMENT_SCALE_Y]);
        region->upright = (VectorTransform){.scale_x = 1.0f, .scale_y = 1.0f};
        if (region->kind == BAKE_PART)
        {
            const Raster *const image = args->rasters[args->parts_read[region->source].file];
            bake->images[record->first_shape] = image;
            region->image = (Raster){.width = image->width, .height = image->height};
            art_image_size(bake_attachment_of(bake, at), image, region->reach);
            region->reach[0] *= 0.5f;
            region->reach[1] *= 0.5f;
        }
    }
}

void bake_images_put(const Bake *bake)
{
    const Reddo2dSkeleton *const skeleton = bake->skeleton;
    for (unsigned int at = 0u; at < skeleton->count.attachments; at += 1u)
    {
        Reddo2dBakeImage *const image = &bake->args->images_out[at];
        const BakeRegion *const region = &bake->regions[at];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = image->name, .src = skeleton->attachments[at].path,
                   .bytes = REDDO2D_CHAIN_BYTES);
        image->width = region->image.width;
        image->height = region->image.height;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = image->box, .val = 0u, .bytes = EMBED_SIZEOF(image->box));
        if ((region->kind == BAKE_SHAPES) && (region->document != EMBED_NULL))
        {
            // shapes with no box here have no outline, and the bake draws them as it does each other one
            (void)EMBED_CALL(reddo2d_svg_boxed, Reddo2dSvgPaintCfg, .document_read = region->document,
                             .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = region->first_shape,
                             .shapes = region->shapes, .owner = bake->args->owner, .box_out = image->box);
        }
    }
}

unsigned int bake_art_made(Bake *bake)
{
    const Reddo2dBakeCfg *const args = bake->args;
    const unsigned long long bytes = bake->measure->text;
    bake->shapes_text = bake_cell_taken(args, (embed_word)bytes);
    if (bake->shapes_text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    VerbaLinea line = mmgr_line_over(bake->shapes_text, (embed_word)bytes);
    art_text_put(bake, &line);
    // the text of the document is far shorter than an unsigned int counts
    const unsigned int length = (unsigned int)mmgr_line_finish(&line);
    unsigned int answer = EMBED_CALL(
        reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = bake->shapes_text, .length = length, .file = &bake->shapes,
        .owner = args->owner, .persistent = (args->pose_bake != EMBED_NULL) ? 1u : 0u, .line_out = args->refused_out);
    const unsigned int shapes = bake->shapes.document.shapes_count;
    bake->images = (answer == REDDO2D_READ)
                       ? bake_cell_taken(args, (embed_word)((shapes == 0u) ? 1u : shapes) * EMBED_SIZEOF(Raster *))
                       : EMBED_NULL;
    answer = ((answer == REDDO2D_READ) && (bake->images == EMBED_NULL)) ? REDDO2D_NO_CELL : answer;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = bake->images, .val = 0u,
                   .bytes = (embed_word)((shapes == 0u) ? 1u : shapes) * EMBED_SIZEOF(Raster *));
    }
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    art_shapes_placed(bake);
    return art_groups_placed(bake);
}

void bake_art_ended(Bake *bake)
{
    const CellOwner *const owner = bake->args->owner;
    if (bake->images != EMBED_NULL)
    {
        g_platform_guard->buf_release(bake->images, owner);
        bake->images = EMBED_NULL;
    }
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &bake->shapes, .owner = owner);
    if (bake->shapes_text != EMBED_NULL)
    {
        g_platform_guard->buf_release(bake->shapes_text, owner);
        bake->shapes_text = EMBED_NULL;
    }
}
