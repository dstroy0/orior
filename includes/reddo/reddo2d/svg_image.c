// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_image.c: the images of SVG. An image is a PNG. Its raster comes from the caller for the href of its shape, or
// from the bytes of a data url in base64. The pixels of the raster, each times its alpha, make a tile.
//
// The words of preserveAspectRatio map the size of the image into its viewport. A width or a height of auto takes the
// size of the image, or keeps its shape where the file gives the other. The image then fills the box where its viewport
// and its own box meet, from its tile
#include "../../codecs/base64/base64.h"
#include "../../platform/platform_pool.h"
#include "png_art.h"
#include "svg_paint_internal.h"

// the head of a data url, and the head of a data url of a PNG in base64
static const char s_data_head[] = "data:";
static const char s_png_head[] = "data:image/png;base64,";

// whether the piece of the text begins with the terminated text `head`
static unsigned int image_begins(const char *text, Reddo2dXmlPiece piece, const char *head, unsigned int length)
{
    return (piece.length >= length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text + piece.at, .other = head, .bytes = length) == 0);
}

// The bytes of the base64 of `piece` into a cell of the temporary tier in `bytes`, with their count in `count`. The
// answer is REDDO2D_READ, REDDO2D_NUMBER for a byte that base64 does not hold, or REDDO2D_NO_CELL
static unsigned int image_decoded(const SvgPaint *paint, const char *text, Reddo2dXmlPiece piece, unsigned char **bytes,
                                  embed_word *count)
{
    const unsigned long long room = base64_decode_bound(piece.length);
    *bytes = g_platform_guard->temporary_buf_alloc(room, paint->owner);
    if (*bytes == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    // Explicit cast reads the text of the file as its bytes
    const long long made = base64_decode(&(EngineBytesRequest){
        .in = (const unsigned char *)(text + piece.at), .in_bytes = piece.length, .out = *bytes, .out_capacity = room});
    // a count that is not an error is not negative
    *count = (made == ENGINE_BYTES_ERROR) ? 0u : (embed_word)made;
    return (made == ENGINE_BYTES_ERROR) ? REDDO2D_NUMBER : REDDO2D_READ;
}

// The raster of the image of the shape into `raster`: the raster of the caller, or the PNG of its data url. `taken` is
// 1 where the pixels lie in a cell that the caller gives back. The answer is REDDO2D_READ, or a refusal
static unsigned int image_raster(const SvgPaint *paint, const Reddo2dSvgShape *shape, Raster *raster,
                                 unsigned int *taken)
{
    const char *const text = paint->document->xml->text;
    const unsigned int place = (unsigned int)(shape - paint->document->shapes);
    const Raster *const given = (paint->images != EMBED_NULL) ? paint->images[place] : EMBED_NULL;
    *taken = 0u;
    if (given != EMBED_NULL)
    {
        *raster = *given;
        return REDDO2D_READ;
    }
    const unsigned int head = (unsigned int)EMBED_SIZEOF(s_png_head) - 1u;
    if (!image_begins(text, shape->data, s_png_head, head))
    {
        const unsigned int data =
            image_begins(text, shape->data, s_data_head, (unsigned int)EMBED_SIZEOF(s_data_head) - 1u);
        return (data == 1u) ? REDDO2D_UNKNOWN : REDDO2D_NAME_UNKNOWN;
    }
    unsigned char *bytes = EMBED_NULL;
    embed_word count = 0u;
    unsigned int answer =
        image_decoded(paint, text, (Reddo2dXmlPiece){.at = shape->data.at + head, .length = shape->data.length - head},
                      &bytes, &count);
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = bytes,
                                                   .size = count, .raster_out = raster, .owner = paint->owner)
                                      : answer;
    if (bytes != EMBED_NULL)
    {
        g_platform_guard->buf_release(bytes, paint->owner);
    }
    *taken = (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int svg_image_made(const SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels,
                            SvgPattern *pattern, float *box)
{
    pattern->tile = EMBED_NULL;
    pattern->smooth = (shape->style.image_pixelated == 1u) ? 0u : 1u;
    pattern->smoothing = paint->smoothing;
    Raster raster;
    unsigned int taken = 0u;
    const unsigned int answer = image_raster(paint, shape, &raster, &taken);
    const embed_u64 pixels = (answer == REDDO2D_READ) ? ((embed_u64)raster.width * raster.height) : 0u;
    // the pixels of an image are far inside the range of a size
    pattern->tile = (pixels != 0u) ? g_platform_guard->temporary_buf_alloc((embed_word)pixels * EMBED_SIZEOF(embed_u32),
                                                                           paint->owner)
                                   : EMBED_NULL;
    for (embed_u64 at = 0u; (pattern->tile != EMBED_NULL) && (at < pixels); at += 1u)
    {
        pattern->tile[at] = svg_premultiplied(raster.pixels[at]);
    }
    if (taken == 1u)
    {
        g_platform_guard->buf_release(raster.pixels, paint->owner);
    }
    if ((answer != REDDO2D_READ) || (pattern->tile == EMBED_NULL))
    {
        return ((answer == REDDO2D_READ) && (pixels != 0u)) ? REDDO2D_NO_CELL : answer;
    }
    pattern->width = raster.width;
    pattern->height = raster.height;
    const float image_width = (float)raster.width;
    const float image_height = (float)raster.height;
    const float *const numbers = shape->numbers;
    const float given_width = (numbers[4] == 1.0f) ? numbers[2] : 0.0f;
    const float given_height = (numbers[5] == 1.0f) ? numbers[3] : 0.0f;
    // auto takes the size of the image, and one side given keeps the shape of the image
    const float width = (numbers[4] == 1.0f)   ? given_width
                        : (numbers[5] == 1.0f) ? ((given_height * image_width) / image_height)
                                               : image_width;
    const float height = (numbers[5] == 1.0f)   ? given_height
                         : (numbers[4] == 1.0f) ? ((given_width * image_height) / image_width)
                                                : image_height;
    const float image_box[4] = {0.0f, 0.0f, image_width, image_height};
    VectorTransform map = SVG_IDENTITY;
    const unsigned int mapped =
        ((width > 0.0f) && (height > 0.0f))
            ? svg_view_box_mapped(paint->document->xml->text,
                                  svg_attribute(paint->document->xml, shape->node, "preserveAspectRatio").value, width,
                                  height, image_box, &map)
            : REDDO2D_RANGE;
    VectorTransform placed = SVG_IDENTITY;
    map.move_x += numbers[0];
    map.move_y += numbers[1];
    EMBED_CALL(reddo2d_svg_multiplied, Reddo2dSvgValueCfg, .first = to_pixels, .then = map, .transform_out = &placed);
    // the box where the viewport and the box of the image meet
    const float left = arith_max_f32(numbers[0], map.move_x);
    const float top = arith_max_f32(numbers[1], map.move_y);
    const float right = arith_min_f32(numbers[0] + width, map.move_x + (image_width * map.scale_x));
    const float bottom = arith_min_f32(numbers[1] + height, map.move_y + (image_height * map.scale_y));
    box[0] = left;
    box[1] = top;
    box[2] = right - left;
    box[3] = bottom - top;
    if ((mapped != REDDO2D_READ) || (box[2] <= 0.0f) || (box[3] <= 0.0f) || !svg_inverted(&placed, &pattern->inverse))
    {
        // an image with no size, or a map that has no inverse, draws nothing
        g_platform_guard->buf_release(pattern->tile, paint->owner);
        pattern->tile = EMBED_NULL;
        return (mapped == REDDO2D_UNKNOWN) ? mapped : REDDO2D_READ;
    }
    return REDDO2D_READ;
}
