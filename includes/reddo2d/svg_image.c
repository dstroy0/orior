// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_image.c: the images of SVG. An image is a PNG. Its raster comes from the caller for the href of its shape, or
// from the bytes of a data url in base64. The pixels of the raster, each times its alpha, make a tile.
//
// The words of preserveAspectRatio map the size of the image into its viewport. A width or a height of auto takes the
// size of the image, or keeps its shape where the file gives the other. The image then fills the box where its viewport
// and its own box meet, from its tile
#include "../formats/png/png.h"
#include "../platform/platform_pool.h"
#include "svg_internal.h"

// the codes of the table of base64 that are not digits: a blank, the pad `=`, and a byte that base64 does not hold
#define IMAGE_BLANK 0xfeu
#define IMAGE_PAD 0xfdu
#define IMAGE_BAD 0xffu

// the digit of each byte of base64, or the code of a byte that is not a digit
static const unsigned char s_base64[256] = {
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xfeu, 0xfeu, 0xffu, 0xfeu, 0xfeu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xfeu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0x3eu, 0xffu, 0xffu, 0xffu, 0x3fu,
    0x34u, 0x35u, 0x36u, 0x37u, 0x38u, 0x39u, 0x3au, 0x3bu, 0x3cu, 0x3du, 0xffu, 0xffu, 0xffu, 0xfdu, 0xffu, 0xffu,
    0xffu, 0x00u, 0x01u, 0x02u, 0x03u, 0x04u, 0x05u, 0x06u, 0x07u, 0x08u, 0x09u, 0x0au, 0x0bu, 0x0cu, 0x0du, 0x0eu,
    0x0fu, 0x10u, 0x11u, 0x12u, 0x13u, 0x14u, 0x15u, 0x16u, 0x17u, 0x18u, 0x19u, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0x1au, 0x1bu, 0x1cu, 0x1du, 0x1eu, 0x1fu, 0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u, 0x28u,
    0x29u, 0x2au, 0x2bu, 0x2cu, 0x2du, 0x2eu, 0x2fu, 0x30u, 0x31u, 0x32u, 0x33u, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
    0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu, 0xffu,
};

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
                                  size_t *count)
{
    size_t digits = 0u;
    unsigned int ended = 0u;
    for (unsigned int at = 0u; at < piece.length; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        const unsigned int code = s_base64[(unsigned char)text[piece.at + at]];
        ended = (code == IMAGE_PAD) ? 1u : ended;
        if ((code == IMAGE_BAD) || ((ended == 1u) && (code < 64u)))
        {
            return REDDO2D_NUMBER;
        }
        digits += (code < 64u) ? 1u : 0u;
    }
    *bytes = g_platform_guard->temporary_buf_alloc(((digits * 3u) / 4u) + 1u, paint->owner);
    if (*bytes == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    embed_u32 bits = 0u;
    unsigned int held = 0u;
    size_t made = 0u;
    for (unsigned int at = 0u; at < piece.length; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        const unsigned int code = s_base64[(unsigned char)text[piece.at + at]];
        if (code >= 64u)
        {
            continue;
        }
        // the bits that wait for a byte are 13 at most
        bits = ((bits << 6u) | code) & 0x3fffu;
        held += 6u;
        if (held >= 8u)
        {
            held -= 8u;
            (*bytes)[made] = (unsigned char)((bits >> held) & 0xffu);
            made += 1u;
        }
    }
    *count = made;
    return REDDO2D_READ;
}

// The PNG of `count` bytes read into `raster`, at its own size, with its pixels in a cell of the temporary tier. The
// answer is REDDO2D_READ, REDDO2D_NUMBER for a PNG that does not read, REDDO2D_RANGE past REDDO2D_SVG_IMAGE_PIXELS,
// or REDDO2D_NO_CELL
static unsigned int image_png_read(const SvgPaint *paint, const unsigned char *bytes, size_t count, GuiRaster *raster)
{
    if (count < 24u)
    {
        return REDDO2D_NUMBER;
    }
    // the width and the height of the head chunk of a PNG, each four bytes with the high byte first
    const embed_u32 width = ((embed_u32)bytes[16] << 24u) | ((embed_u32)bytes[17] << 16u) |
                            ((embed_u32)bytes[18] << 8u) | (embed_u32)bytes[19];
    const embed_u32 height = ((embed_u32)bytes[20] << 24u) | ((embed_u32)bytes[21] << 16u) |
                             ((embed_u32)bytes[22] << 8u) | (embed_u32)bytes[23];
    if ((width == 0u) || (height == 0u) || (width > GUI_PNG_SIDE_MAX) || (height > GUI_PNG_SIDE_MAX))
    {
        return REDDO2D_NUMBER;
    }
    const embed_u64 pixels = (embed_u64)width * height;
    if (pixels > REDDO2D_SVG_IMAGE_PIXELS)
    {
        return REDDO2D_RANGE;
    }
    // the pixels of an image are far inside the range of a size
    *raster =
        (GuiRaster){.pixels = g_platform_guard->temporary_buf_alloc((size_t)pixels * sizeof(GuiColor), paint->owner)};
    if (raster->pixels == NULL)
    {
        return REDDO2D_NO_CELL;
    }
    const unsigned int answer =
        EMBED_CALL(gui_png_read, GuiPngCfg, .bytes = bytes, .size = count, .raster = raster, .capacity = pixels,
                   .width_max = width, .height_max = height, .owner = paint->owner);
    if (answer != GUI_PNG_READ)
    {
        g_platform_guard->buf_release(raster->pixels, paint->owner);
        raster->pixels = NULL;
    }
    return (answer == GUI_PNG_READ) ? REDDO2D_READ : ((answer == GUI_PNG_NO_CELL) ? REDDO2D_NO_CELL : REDDO2D_NUMBER);
}

// The raster of the image of the shape into `raster`: the raster of the caller, or the PNG of its data url. `taken` is
// 1 where the pixels lie in a cell that the caller gives back. The answer is REDDO2D_READ, or a refusal
static unsigned int image_raster(const SvgPaint *paint, const Reddo2dSvgShape *shape, GuiRaster *raster,
                                 unsigned int *taken)
{
    const char *const text = paint->document->xml->text;
    const unsigned int place = (unsigned int)(shape - paint->document->shapes);
    const GuiRaster *const given = (paint->images != NULL) ? paint->images[place] : NULL;
    *taken = 0u;
    if (given != NULL)
    {
        *raster = *given;
        return REDDO2D_READ;
    }
    const unsigned int head = (unsigned int)sizeof(s_png_head) - 1u;
    if (!image_begins(text, shape->data, s_png_head, head))
    {
        const unsigned int data = image_begins(text, shape->data, s_data_head, (unsigned int)sizeof(s_data_head) - 1u);
        return (data == 1u) ? REDDO2D_UNKNOWN : REDDO2D_NAME_UNKNOWN;
    }
    unsigned char *bytes = NULL;
    size_t count = 0u;
    unsigned int answer =
        image_decoded(paint, text, (Reddo2dXmlPiece){.at = shape->data.at + head, .length = shape->data.length - head},
                      &bytes, &count);
    answer = (answer == REDDO2D_READ) ? image_png_read(paint, bytes, count, raster) : answer;
    if (bytes != NULL)
    {
        g_platform_guard->buf_release(bytes, paint->owner);
    }
    *taken = (answer == REDDO2D_READ) ? 1u : 0u;
    return answer;
}

unsigned int svg_image_made(SvgPaint *paint, const Reddo2dSvgShape *shape, VectorTransform to_pixels,
                            SvgPattern *pattern, float *box)
{
    pattern->tile = NULL;
    pattern->smooth = (shape->style.image_pixelated == 1u) ? 0u : 1u;
    GuiRaster raster;
    unsigned int taken = 0u;
    const unsigned int answer = image_raster(paint, shape, &raster, &taken);
    const embed_u64 pixels = (answer == REDDO2D_READ) ? ((embed_u64)raster.width * raster.height) : 0u;
    // the pixels of an image are far inside the range of a size
    pattern->tile =
        (pixels != 0u) ? g_platform_guard->temporary_buf_alloc((size_t)pixels * sizeof(embed_u32), paint->owner) : NULL;
    for (embed_u64 at = 0u; (pattern->tile != NULL) && (at < pixels); at += 1u)
    {
        pattern->tile[at] = svg_premultiplied(raster.pixels[at]);
    }
    if (taken == 1u)
    {
        g_platform_guard->buf_release(raster.pixels, paint->owner);
    }
    if ((answer != REDDO2D_READ) || (pattern->tile == NULL))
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
        pattern->tile = NULL;
        return (mapped == REDDO2D_UNKNOWN) ? mapped : REDDO2D_READ;
    }
    return REDDO2D_READ;
}
