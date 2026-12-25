// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// pdf_images.c: the images of a page read into pixels, as section 8.9 of ISO 32000 gives them. Each sample goes through
// the image's decode array into its color space. A soft mask, a stencil or a range of colors gives the alpha. A JPEG
// decodes by jpeg.c
#include "pdf_internal.h"

#include "../../base/arith/arith.h"
#include "../jpeg/jpeg.h"

// the most pixels of an image's side
#define IMAGE_SIDE 65535LL
// the levels that a table of colors holds for a space of one component
#define IMAGE_LEVELS 256u

// the value of `key` in the image's dictionary, or of the short form `brief` that an image inside a content writes
static PdfValue image_key(PdfDocument *document, PdfValue dictionary, const char *key, const char *brief)
{
    const PdfValue value = pdf_key(document, dictionary, key);
    return (value.bytes != NULL) ? value : pdf_key(document, dictionary, brief);
}

// the sample at the bit `bit` of the row `row`, of `depth` bits
static unsigned int image_sample(const unsigned char *row, unsigned long long bit, unsigned int depth)
{
    const unsigned char *const at = row + (bit >> 3u);
    if (depth == 8u)
    {
        return at[0];
    }
    if (depth == 16u)
    {
        return ((unsigned int)at[0] << 8u) | at[1];
    }
    // the shift is inside a byte
    return ((unsigned int)at[0] >> (8u - depth - (unsigned int)(bit & 7ULL))) & ((1u << depth) - 1u);
}

// The size and the depth of an image read, and its room in bytes. 1, or 0 where they do not read
typedef struct
{
    unsigned int width;
    unsigned int height;
    unsigned int depth;
    unsigned int components;
    unsigned long long stride;
} ImageForm;

static int image_formed(PdfDocument *document, PdfValue dictionary, unsigned int components, int stencil,
                        ImageForm *form)
{
    const long long width = pdf_whole(image_key(document, dictionary, "Width", "W"), 0LL);
    const long long height = pdf_whole(image_key(document, dictionary, "Height", "H"), 0LL);
    const long long depth = stencil ? 1LL : pdf_whole(image_key(document, dictionary, "BitsPerComponent", "BPC"), 8LL);
    if ((width <= 0LL) || (height <= 0LL) || (width > IMAGE_SIDE) || (height > IMAGE_SIDE) ||
        ((depth != 1LL) && (depth != 2LL) && (depth != 4LL) && (depth != 8LL) && (depth != 16LL)))
    {
        return 0;
    }
    // the bounds keep each number inside an unsigned int
    *form = (ImageForm){(unsigned int)width, (unsigned int)height, (unsigned int)depth, components, 0ULL};
    form->stride = (((unsigned long long)form->width * components * form->depth) + 7ULL) / 8ULL;
    return 1;
}

// the alpha of the soft mask or the stencil `mask` put on the pixels of `image`. `soft` is 1 for a soft mask
static void image_masked(PdfDocument *document, PdfValue mask, int soft, PdfImage *image)
{
    const unsigned int cells = document->cells;
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    ImageForm form;
    const unsigned int type = pdf_stream(document, mask, &bytes, &size);
    float decode[2] = {0.0f, 1.0f};
    (void)pdf_numbers(document, pdf_key(document, mask, "Decode"), decode, 2u);
    const int turned = decode[0] > decode[1];
    if ((type != PDF_STREAM_BYTES) || !image_formed(document, mask, 1u, !soft, &form))
    {
        pdf_let(document, cells);
        return;
    }
    const unsigned int most = (1u << form.depth) - 1u;
    for (unsigned int y = 0u; y < image->height; y += 1u)
    {
        const unsigned long long from = ((unsigned long long)y * form.height) / image->height;
        if (((from + 1ULL) * form.stride) > size)
        {
            break;
        }
        const unsigned char *const row = bytes + (from * form.stride);
        for (unsigned int x = 0u; x < image->width; x += 1u)
        {
            const unsigned long long column = ((unsigned long long)x * form.width) / image->width;
            const unsigned int level = (image_sample(row, column * form.depth, form.depth) * 255u) / most;
            const unsigned int light = turned ? 255u - level : level;
            Color *const pixel = &image->pixels[((unsigned long long)y * image->width) + x];
            // a stencil paints where its sample is 0
            const unsigned int alpha = soft ? light : 255u - light;
            *pixel = (*pixel & 0x00ffffffu) | ((Color)((ALPHA_OF(*pixel) * alpha) / 255u) << 24u);
        }
    }
    pdf_let(document, cells);
}

// the pixels of a JPEG of `size` bytes of `bytes` read into `image`. 1, or 0 where it does not read
static int image_jpeg(PdfDocument *document, const unsigned char *bytes, unsigned long long size, PdfImage *image)
{
    JpegHead head = {0};
    if (EMBED_CALL(formats_jpeg.head, JpegCfg, .bytes = bytes, .size = size, .head = &head) != JPEG_READ)
    {
        return 0;
    }
    const unsigned long long pixels = (unsigned long long)head.width * head.height;
    image->pixels = pdf_taken(document, pixels * sizeof(Color));
    if (image->pixels == NULL)
    {
        return 0;
    }
    Raster raster = {.pixels = image->pixels};
    const unsigned int read = EMBED_CALL(formats_jpeg.read, JpegCfg, .bytes = bytes, .size = size, .raster = &raster,
                                         .capacity = pixels, .width_max = head.width, .height_max = head.height,
                                         .owner = document->owner);
    image->width = raster.width;
    image->height = raster.height;
    return read == JPEG_READ;
}

// the pixels of a stencil: the alpha of each sample, in black
static int image_stencil(PdfDocument *document, PdfValue dictionary, const unsigned char *bytes,
                         unsigned long long size, PdfImage *image)
{
    ImageForm form;
    float decode[2] = {0.0f, 1.0f};
    if (!image_formed(document, dictionary, 1u, 1, &form))
    {
        return 0;
    }
    (void)pdf_numbers(document, image_key(document, dictionary, "Decode", "D"), decode, 2u);
    const unsigned int paints = (decode[0] > decode[1]) ? 1u : 0u;
    image->width = form.width;
    image->height = form.height;
    image->stencil = 1;
    image->pixels = pdf_taken(document, (unsigned long long)form.width * form.height * sizeof(Color));
    if (image->pixels == NULL)
    {
        return 0;
    }
    for (unsigned int y = 0u; y < form.height; y += 1u)
    {
        const unsigned long long from = (unsigned long long)y * form.stride;
        const int there = (from + form.stride) <= size;
        for (unsigned int x = 0u; x < form.width; x += 1u)
        {
            const unsigned int sample = there ? image_sample(bytes + from, x, 1u) : (1u - paints);
            image->pixels[((unsigned long long)y * form.width) + x] = (sample == paints) ? 0xff000000u : 0u;
        }
    }
    return 1;
}

int pdf_image(PdfDocument *document, PdfValue resources, PdfValue dictionary, const unsigned char *bytes,
              unsigned long long size, unsigned int type, PdfImage *image)
{
    *image = (PdfImage){0};
    const PdfValue mask = pdf_key(document, dictionary, "SMask");
    const PdfValue stencil = pdf_key(document, dictionary, "Mask");
    if ((type != PDF_STREAM_BYTES) && (type != PDF_STREAM_JPEG))
    {
        return 0;
    }
    if (pdf_worded(image_key(document, dictionary, "ImageMask", "IM"), "true"))
    {
        return (type == PDF_STREAM_BYTES) && image_stencil(document, dictionary, bytes, size, image);
    }
    if (type == PDF_STREAM_JPEG)
    {
        if (!image_jpeg(document, bytes, size, image))
        {
            return 0;
        }
    }
    else
    {
        const PdfSpace space = pdf_space(document, resources, image_key(document, dictionary, "ColorSpace", "CS"));
        const unsigned int components = (space.components != 0u) ? space.components : 1u;
        ImageForm form;
        if (!image_formed(document, dictionary, components, 0, &form))
        {
            return 0;
        }
        image->width = form.width;
        image->height = form.height;
        image->pixels = pdf_taken(document, (unsigned long long)form.width * form.height * sizeof(Color));
        if (image->pixels == NULL)
        {
            return 0;
        }
        const float most = (float)((1u << form.depth) - 1u);
        // Each component goes from its samples to its range. An indexed space takes the sample itself
        float decode[2u * PDF_COMPONENTS];
        for (unsigned int part = 0u; part < components; part += 1u)
        {
            decode[2u * part] = 0.0f;
            decode[(2u * part) + 1u] = (space.kind == PDF_SPACE_INDEXED) ? most : 1.0f;
        }
        if (space.kind == PDF_SPACE_LAB)
        {
            decode[1] = 100.0f;
            memor.cpy(&(MemoriaCfg){.dst = decode + 2, .src = space.range, .bytes = sizeof(space.range)});
        }
        (void)pdf_numbers(document, image_key(document, dictionary, "Decode", "D"), decode, 2u * components);
        // the samples that are clear, a least and a most for each component
        float clear[2u * PDF_COMPONENTS];
        const int keyed = (pdf_kind(stencil) == PDF_TOKEN_ARRAY) &&
                          (pdf_numbers(document, stencil, clear, 2u * components) == (2u * components));
        // a space of one component has a table of its colors, one for each level
        Color level[IMAGE_LEVELS];
        const int tabled = (components == 1u) && (form.depth <= 8u);
        for (unsigned int one = 0u; tabled && (one <= (unsigned int)most); one += 1u)
        {
            const float value[PDF_COMPONENTS] = {decode[0] + (((float)one * (decode[1] - decode[0])) / most)};
            level[one] = pdf_color(document, &space, value);
        }
        const int plain = (space.kind == PDF_SPACE_RGB) && (form.depth == 8u) && (decode[0] == 0.0f) &&
                          (decode[1] == 1.0f) && (decode[2] == 0.0f) && (decode[3] == 1.0f) && (decode[4] == 0.0f) &&
                          (decode[5] == 1.0f);
        for (unsigned int y = 0u; y < form.height; y += 1u)
        {
            const unsigned long long from = (unsigned long long)y * form.stride;
            const int there = (from + form.stride) <= size;
            for (unsigned int x = 0u; x < form.width; x += 1u)
            {
                Color *const pixel = &image->pixels[((unsigned long long)y * form.width) + x];
                *pixel = 0u;
                if (!there)
                {
                    continue;
                }
                const unsigned long long bit = (unsigned long long)x * components * form.depth;
                unsigned int sample[PDF_COMPONENTS];
                int inside = keyed;
                for (unsigned int part = 0u; part < components; part += 1u)
                {
                    sample[part] =
                        image_sample(bytes + from, bit + ((unsigned long long)part * form.depth), form.depth);
                    inside = inside && ((float)sample[part] >= clear[2u * part]) &&
                             ((float)sample[part] <= clear[(2u * part) + 1u]);
                }
                if (tabled)
                {
                    *pixel = level[sample[0]];
                }
                else if (plain)
                {
                    *pixel = FORMATS_RGB(sample[0], sample[1], sample[2]);
                }
                else
                {
                    float value[PDF_COMPONENTS] = {0.0f};
                    for (unsigned int part = 0u; part < components; part += 1u)
                    {
                        value[part] = decode[2u * part] +
                                      (((float)sample[part] * (decode[(2u * part) + 1u] - decode[2u * part])) / most);
                    }
                    *pixel = pdf_color(document, &space, value);
                }
                *pixel = inside ? (*pixel & 0x00ffffffu) : *pixel;
            }
        }
    }
    if (pdf_kind(mask) == PDF_TOKEN_DICTIONARY)
    {
        image_masked(document, mask, 1, image);
    }
    else if (pdf_kind(stencil) == PDF_TOKEN_DICTIONARY)
    {
        image_masked(document, stencil, 0, image);
    }
    return 1;
}

// ---- the paint ----

// What an image paints: its pixels, and the matrix from the pixels of the raster to its own. `reach` is the half of
// the box that one pixel of the raster covers there. A stencil takes `color`
typedef struct
{
    const PdfImage *image;
    float back[6];
    float reach[2];
    Color color;
} ImageSource;

// The mean of the image under the pixel at `x` and `y`, by the share of each of its pixels
static Color source_color(const void *source, int x, int y)
{
    const ImageSource *const from = source;
    const PdfImage *const image = from->image;
    float middle[2];
    pdf_matrix_point(from->back, (float)x + 0.5f, (float)y + 0.5f, middle);
    const float side[2] = {(float)image->width, (float)image->height};
    float least[2];
    float most[2];
    for (unsigned int axis = 0u; axis < 2u; axis += 1u)
    {
        // a pixel at the edge takes the nearest part of the image
        const float at = arith_clamp_f32(middle[axis], 0.0f, side[axis] - 0.001f);
        least[axis] = arith_clamp_f32(at - from->reach[axis], 0.0f, side[axis]);
        most[axis] = arith_clamp_f32(at + from->reach[axis], 0.0f, side[axis]);
    }
    float sum[4] = {0.0f};
    float whole = 0.0f;
    // the clamps keep each place in the image
    for (unsigned int row = (unsigned int)least[1]; (row < image->height) && ((float)row < most[1]); row += 1u)
    {
        const float down = arith_min_f32(most[1], (float)row + 1.0f) - arith_max_f32(least[1], (float)row);
        for (unsigned int column = (unsigned int)least[0]; (column < image->width) && ((float)column < most[0]);
             column += 1u)
        {
            const float across =
                arith_min_f32(most[0], (float)column + 1.0f) - arith_max_f32(least[0], (float)column);
            const Color color = image->pixels[((unsigned long long)row * image->width) + column];
            const float share = across * down;
            const float alpha = share * (float)ALPHA_OF(color);
            sum[0] += alpha * (float)RED_OF(color);
            sum[1] += alpha * (float)GREEN_OF(color);
            sum[2] += alpha * (float)BLUE_OF(color);
            sum[3] += alpha;
            whole += share;
        }
    }
    if ((whole <= 0.0f) || (sum[3] <= 0.0f))
    {
        return 0u;
    }
    // each mean is at most 255
    const unsigned int alpha = (unsigned int)((sum[3] / whole) + 0.5f);
    if (image->stencil)
    {
        return (from->color & 0x00ffffffu) | ((Color)alpha << 24u);
    }
    return RGBA((unsigned int)((sum[0] / sum[3]) + 0.5f), (unsigned int)((sum[1] / sum[3]) + 0.5f),
                (unsigned int)((sum[2] / sum[3]) + 0.5f), alpha);
}

void pdf_image_drawn(PdfCanvas *canvas, const PdfImage *image, const float *matrix, const PdfClip *clip,
                     const PdfPaint *ink)
{
    ImageSource source = {.image = image, .color = ink->color};
    // the image's first row is at the top of the square
    const float place[6] = {1.0f / (float)image->width, 0.0f, 0.0f, -1.0f / (float)image->height, 0.0f, 1.0f};
    float joined[6];
    pdf_matrix_joined(place, matrix, joined);
    if (!pdf_matrix_back(joined, source.back))
    {
        return;
    }
    source.reach[0] = (arith_abs_f32(source.back[0]) + arith_abs_f32(source.back[2])) / 2.0f;
    source.reach[1] = (arith_abs_f32(source.back[1]) + arith_abs_f32(source.back[3])) / 2.0f;
    static const float s_corners[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    unsigned char step[5] = {PDF_MOVE, PDF_LINE, PDF_LINE, PDF_LINE, PDF_CLOSE};
    float point[4][2];
    for (unsigned int corner = 0u; corner < 4u; corner += 1u)
    {
        pdf_matrix_point(matrix, s_corners[corner][0], s_corners[corner][1], point[corner]);
    }
    const PdfPath path = {.step = step, .point = point, .steps = 5u, .points = 4u, .steps_max = 5u, .points_max = 4u};
    const PdfPaint paint = {.alpha = ink->alpha, .blend = ink->blend, .at = source_color, .source = &source};
    pdf_path_filled(canvas, &path, 0, clip, &paint);
}
