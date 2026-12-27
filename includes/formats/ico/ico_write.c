// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ico_write.c: the write of an ICO file. The head of the file comes first, then an entry for each image with its place,
// then the images. The rows of an image go from the last one up
#include "ico_write.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of the head of the file, of the entry of an image, and of the header of its bitmap
#define ICO_HEAD 6u
#define ICO_ENTRY 16u
#define ICO_BITMAP_HEADER 40u
// the bytes of a pixel
#define ICO_PIXEL 4u

// `value` at `out` as 2 bytes, then as 4 bytes, the low byte first. The answer is the place after it
static unsigned char *ico_half_put(unsigned char *out, unsigned int value)
{
    return out + EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_16);
}

static unsigned char *ico_word_put(unsigned char *out, unsigned int value)
{
    return out + EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_32);
}

// the bytes of the mask of an image, one bit for each pixel, with each row at a whole word
static unsigned int ico_mask_bytes(unsigned int size)
{
    return ((size + 31u) / 32u) * 4u * size;
}

// the bytes of an image: the header of its bitmap, its pixels, and its mask
static unsigned int ico_image_bytes(unsigned int size)
{
    return ICO_BITMAP_HEADER + (size * size * ICO_PIXEL) + ico_mask_bytes(size);
}

unsigned long long ico_write_bound(const IcoWriteCfg *args)
{
    int fits = (args->count != 0u) && (args->count <= ICO_WRITE_IMAGES);
    unsigned long long bytes = ICO_HEAD + ((unsigned long long)ICO_ENTRY * args->count);
    for (unsigned int at = 0u; fits && (at < args->count); at += 1u)
    {
        fits = (args->sizes[at] != 0u) && (args->sizes[at] <= ICO_WRITE_SIDE);
        bytes += ico_image_bytes(args->sizes[at]);
    }
    return fits ? bytes : 0ULL;
}

// the pixels `pixels` of the side `size` as one image at `out`. The answer is the place after it
static unsigned char *ico_image_put(unsigned char *out, const Color *pixels, unsigned int size)
{
    unsigned char *at = ico_word_put(out, ICO_BITMAP_HEADER);
    at = ico_word_put(at, size);
    // the height of the header counts the rows of the pixels and those of the mask
    at = ico_word_put(at, size * 2u);
    at = ico_half_put(at, 1u);
    at = ico_half_put(at, 32u);
    at = ico_word_put(at, 0u);
    at = ico_word_put(at, size * size * ICO_PIXEL);
    // the rest of the header is clear
    EMBED_CALL(memor.set, MemoriaCfg, .dst = at, .val = 0, .bytes = (embed_word)(out + ICO_BITMAP_HEADER - at));
    at = out + ICO_BITMAP_HEADER;
    for (unsigned int row = size; row > 0u; row -= 1u)
    {
        for (unsigned int column = 0u; column < size; column += 1u)
        {
            // the word of a color has its blue, green, red and alpha from the low byte up, as the format has them
            at = ico_word_put(at, pixels[((row - 1u) * size) + column]);
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = at, .val = 0, .bytes = ico_mask_bytes(size));
    return at + ico_mask_bytes(size);
}

unsigned int ico_written(const IcoWriteCfg *args)
{
    const unsigned long long bytes = ico_write_bound(args);
    if ((bytes == 0ULL) || (args->room < bytes))
    {
        return (bytes == 0ULL) ? ICO_WRITE_RANGE : ICO_WRITE_LARGE;
    }
    unsigned char *at = ico_half_put(args->out, 0u);
    at = ico_half_put(at, 1u);
    at = ico_half_put(at, args->count);
    unsigned int offset = ICO_HEAD + (ICO_ENTRY * args->count);
    for (unsigned int image = 0u; image < args->count; image += 1u)
    {
        const unsigned int size = args->sizes[image];
        // the low byte of 256 is 0, which the format reads as 256
        at[0] = (unsigned char)(size & 0xffu);
        at[1] = (unsigned char)(size & 0xffu);
        at = ico_half_put(at + 2u, 0u);
        at = ico_half_put(at, 1u);
        at = ico_half_put(at, 32u);
        at = ico_word_put(at, ico_image_bytes(size));
        at = ico_word_put(at, offset);
        offset += ico_image_bytes(size);
    }
    for (unsigned int image = 0u; image < args->count; image += 1u)
    {
        if (!args->drawn(args->sizes[image], args->pixels))
        {
            return ICO_WRITE_UNDRAWN;
        }
        at = ico_image_put(at, args->pixels, args->sizes[image]);
    }
    *args->size_out = bytes;
    return ICO_WRITTEN;
}
