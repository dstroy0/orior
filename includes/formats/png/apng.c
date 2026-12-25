// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// apng.c: the chunks of an animated PNG file. The acTL chunk of the head has the count of the frames. Each frame has an
// fcTL chunk with its size and its delay. The pixels of the first frame stay in their IDAT chunk. Those of each other
// frame go into an fdAT chunk, which has a sequence number before the same bytes.
//
// The fdAT chunk is 4 bytes longer than the IDAT chunk. Its first bytes go over the end of the IHDR chunk, which only
// the head needs. Thus no pixel moves
#include "apng.h"

#include "../../codecs/zip/zip.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// The bytes of the signature and the IHDR chunk, and the place of the size of the image in them. Then the bytes round
// the data of a chunk, and the bytes of an fcTL chunk
#define APNG_BEFORE_PIXELS 33u
#define APNG_SIZE_PLACE 16u
#define APNG_CHUNK_AROUND 12u
#define APNG_CONTROL_BYTES 38u
// the thousandths of a second, which the delay of a frame counts
#define APNG_DELAY_PARTS 1000u

_Static_assert((APNG_FRAME_BEFORE + APNG_BEFORE_PIXELS) >= (APNG_CONTROL_BYTES + 4u),
               "apng.h: the fcTL chunk and the sequence number of a frame must fit before its pixels");

static void apng_word(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_32);
}

static unsigned int apng_word_of(const unsigned char *bytes)
{
    // four bytes give 32 bits
    return (unsigned int)EMBED_CALL(magna_extremitas.rd, EndianCfg, .src = bytes, .width = MMGR_ENDIAN_32);
}

// The chunk `name` with `length` bytes of data, which are at `chunk` + 8 already: its length, its name and its CRC
static void apng_chunk(unsigned char *chunk, const char *name, unsigned int length)
{
    apng_word(chunk, length);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = chunk + 4u, .src = name, .bytes = 4u);
    // the CRC of a chunk is 32 bits, the low word of the call
    apng_word(chunk + 8u + length, (unsigned int)zip_crc32(chunk + 4u, 4ULL + length));
}

unsigned int apng_head(const ApngCfg *args)
{
    if ((args->png_bytes < APNG_BEFORE_PIXELS) || (args->frames == 0u))
    {
        return APNG_RANGE;
    }
    if (args->room < APNG_HEAD_BYTES)
    {
        return APNG_LARGE;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->out, .src = args->png, .bytes = APNG_BEFORE_PIXELS);
    unsigned char *const control = args->out + APNG_BEFORE_PIXELS;
    apng_word(control + 8u, args->frames);
    // a count of 0 plays has no end
    apng_word(control + 12u, args->forever ? 0u : 1u);
    apng_chunk(control, "acTL", 8u);
    *args->size_out = APNG_HEAD_BYTES;
    return APNG_WRITTEN;
}

unsigned int apng_frame(const ApngCfg *args)
{
    unsigned char *const png = args->out + APNG_FRAME_BEFORE;
    unsigned char *const pixels = png + APNG_BEFORE_PIXELS;
    if ((args->room < APNG_FRAME_BEFORE) || (args->png_bytes > (args->room - APNG_FRAME_BEFORE)))
    {
        return APNG_LARGE;
    }
    const int short_file = args->png_bytes < (APNG_BEFORE_PIXELS + APNG_CHUNK_AROUND);
    if (short_file || (args->delay > APNG_DELAY_MAX) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = pixels + 4u, .other = "IDAT", .bytes = 4u) != 0))
    {
        return APNG_RANGE;
    }
    const unsigned int length = apng_word_of(pixels);
    if (length > (args->png_bytes - APNG_BEFORE_PIXELS - APNG_CHUNK_AROUND))
    {
        return APNG_RANGE;
    }
    const unsigned int width = apng_word_of(png + APNG_SIZE_PLACE);
    const unsigned int height = apng_word_of(png + APNG_SIZE_PLACE + 4u);
    const int first = args->frame == 0u;
    unsigned char *const data = first ? pixels : (pixels - 4u);
    unsigned char *const control = data - APNG_CONTROL_BYTES;
    // each frame after the first has two sequence numbers, and the first has one
    const unsigned int sequence = first ? 0u : ((2u * args->frame) - 1u);
    apng_word(control + 8u, sequence);
    apng_word(control + 12u, width);
    apng_word(control + 16u, height);
    apng_word(control + 20u, 0u);
    apng_word(control + 24u, 0u);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = control + 28u, .val = args->delay, .width = MMGR_ENDIAN_16);
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = control + 30u, .val = APNG_DELAY_PARTS,
                     .width = MMGR_ENDIAN_16);
    // the frame stays until the next one, and takes the place of each pixel under it
    control[32] = 0u;
    control[33] = 0u;
    apng_chunk(control, "fcTL", 26u);
    if (!first)
    {
        apng_word(data + 8u, sequence + 1u);
        apng_chunk(data, "fdAT", length + 4u);
    }
    // both pointers are in the room of the caller, the data at or after the control
    *args->from_out = (unsigned long long)(control - args->out);
    *args->size_out = APNG_CONTROL_BYTES + (unsigned long long)length + (first ? 0ULL : 4ULL) + APNG_CHUNK_AROUND;
    return APNG_WRITTEN;
}

unsigned int apng_end(const ApngCfg *args)
{
    if (args->room < APNG_END_BYTES)
    {
        return APNG_LARGE;
    }
    apng_chunk(args->out, "IEND", 0u);
    *args->size_out = APNG_END_BYTES;
    return APNG_WRITTEN;
}
