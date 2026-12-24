// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mov.c: the atoms of a QuickTime file. An atom is its size, its name and its data, and the data can be more atoms. The
// file is the kind of the file, one atom with the data of all frames, and the movie with its track. The track gives all
// frames as one run from the start of the data. Each call works in the room of its caller and takes no cell
#include "mov.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the bytes of a pixel of a raw frame
#define MOV_PIXEL 4u
// a whole number with 16 bits after the point, and the density of 72 dots to the inch in it
#define MOV_ONE 0x00010000u
#define MOV_DENSITY 0x00480000u

// the names of the encodings, and the bits of a pixel of each one
static const char s_codes[3][5] = {"raw ", "jpeg", "png "};
static const unsigned int s_pixel_bits[3] = {32u, 24u, 32u};

// where the next bytes of an atom go
typedef struct
{
    unsigned char *out;
    unsigned long long at;
} MovLine;

static void mov_word(MovLine *line, unsigned int value)
{
    line->at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value,
                           .width = MMGR_ENDIAN_32);
}

static void mov_half(MovLine *line, unsigned int value)
{
    line->at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value,
                           .width = MMGR_ENDIAN_16);
}

// the four letters of a name
static void mov_name(MovLine *line, const char *name)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = name, .bytes = 4u);
    line->at += 4ULL;
}

static void mov_zeros(MovLine *line, unsigned int bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = line->out + line->at, .val = 0, .bytes = bytes);
    line->at += bytes;
}

// the atom `name` begun. The answer is its place, for its end
static unsigned long long mov_begun(MovLine *line, const char *name)
{
    const unsigned long long place = line->at;
    mov_word(line, 0u);
    mov_name(line, name);
    return place;
}

// the atom at `place` ended, with its size put at its start
static void mov_ended(const MovLine *line, unsigned long long place)
{
    // the description of a track is far below 4 GiB
    (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line->out + place, .val = line->at - place,
                     .width = MMGR_ENDIAN_32);
}

// the matrix that leaves an image as it is, whose last number has 30 bits after the point
static void mov_matrix(MovLine *line)
{
    for (unsigned int place = 0u; place < 9u; place += 1u)
    {
        mov_word(line, (place == 8u) ? 0x40000000u : (((place % 4u) == 0u) ? MOV_ONE : 0u));
    }
}

// the handler of a kind of atoms, with an empty name
static void mov_handler(MovLine *line, const char *kind, const char *subkind)
{
    const unsigned long long place = mov_begun(line, "hdlr");
    mov_word(line, 0u);
    mov_name(line, kind);
    mov_name(line, subkind);
    mov_zeros(line, 13u);
    mov_ended(line, place);
}

unsigned int mov_head(const MovCfg *args)
{
    if (args->frames == 0u)
    {
        return MOV_RANGE;
    }
    if (args->room < MOV_HEAD_BYTES)
    {
        return MOV_LARGE;
    }
    MovLine line = {.out = args->out};
    const unsigned long long kind = mov_begun(&line, "ftyp");
    mov_name(&line, "qt  ");
    mov_word(&line, 0u);
    mov_name(&line, "qt  ");
    mov_ended(&line, kind);
    // a size of 1 says that the size follows the name in 64 bits
    unsigned long long bytes = 16ULL;
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        bytes += args->sizes[frame];
    }
    mov_word(&line, 1u);
    mov_name(&line, "mdat");
    line.at += EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = line.out + line.at, .val = bytes,
                          .width = MMGR_ENDIAN_64);
    *args->size_out = line.at;
    return MOV_WRITTEN;
}

unsigned int mov_raw(const MovCfg *args)
{
    const Raster *const raster = args->raster;
    if ((raster->width == 0u) || (raster->height == 0u) || (raster->width > MOV_SIDE_MAX) ||
        (raster->height > MOV_SIDE_MAX))
    {
        return MOV_RANGE;
    }
    const unsigned long long pixels = (unsigned long long)raster->width * raster->height;
    if (args->room < (pixels * MOV_PIXEL))
    {
        return MOV_LARGE;
    }
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // a color has its alpha in the high byte, which goes first
        (void)EMBED_CALL(magna_extremitas.wr, EndianCfg, .dst = args->out + (at * MOV_PIXEL),
                         .val = raster->pixels[at], .width = MMGR_ENDIAN_32);
    }
    *args->size_out = pixels * MOV_PIXEL;
    return MOV_WRITTEN;
}

// The table of the frames: their encoding, their time, their one run in the data, the size of each, and the place of
// the run
static void mov_table(MovLine *line, const MovCfg *args)
{
    const unsigned long long table = mov_begun(line, "stbl");
    const unsigned long long kinds = mov_begun(line, "stsd");
    mov_word(line, 0u);
    mov_word(line, 1u);
    // The image: its encoding, the file that holds it, and its version, vendor and qualities. Then its size, its
    // density, its frames in a sample, its empty name, and the bits of a pixel. It has no table of colors
    const unsigned long long image = mov_begun(line, s_codes[args->encoding]);
    mov_zeros(line, 6u);
    mov_half(line, 1u);
    mov_zeros(line, 16u);
    mov_half(line, args->width);
    mov_half(line, args->height);
    mov_word(line, MOV_DENSITY);
    mov_word(line, MOV_DENSITY);
    mov_word(line, 0u);
    mov_half(line, 1u);
    mov_zeros(line, 32u);
    mov_half(line, s_pixel_bits[args->encoding]);
    mov_half(line, 0xffffu);
    mov_ended(line, image);
    mov_ended(line, kinds);
    const unsigned long long times = mov_begun(line, "stts");
    mov_word(line, 0u);
    mov_word(line, 1u);
    mov_word(line, args->frames);
    mov_word(line, 1u);
    mov_ended(line, times);
    const unsigned long long runs = mov_begun(line, "stsc");
    mov_word(line, 0u);
    mov_word(line, 1u);
    mov_word(line, 1u);
    mov_word(line, args->frames);
    mov_word(line, 1u);
    mov_ended(line, runs);
    const unsigned long long sizes = mov_begun(line, "stsz");
    mov_word(line, 0u);
    mov_word(line, 0u);
    mov_word(line, args->frames);
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        mov_word(line, args->sizes[frame]);
    }
    mov_ended(line, sizes);
    const unsigned long long places = mov_begun(line, "stco");
    mov_word(line, 0u);
    mov_word(line, 1u);
    mov_word(line, MOV_HEAD_BYTES);
    mov_ended(line, places);
    mov_ended(line, table);
}

// The media of the track: its times, its handler, and its image with the place of its data, which is this file
static void mov_media(MovLine *line, const MovCfg *args)
{
    const unsigned long long media = mov_begun(line, "mdia");
    const unsigned long long times = mov_begun(line, "mdhd");
    mov_zeros(line, 12u);
    mov_word(line, args->rate);
    mov_word(line, args->frames);
    mov_word(line, 0u);
    mov_ended(line, times);
    mov_handler(line, "mhlr", "vide");
    const unsigned long long image = mov_begun(line, "minf");
    const unsigned long long shown = mov_begun(line, "vmhd");
    mov_word(line, 1u);
    mov_zeros(line, 8u);
    mov_ended(line, shown);
    mov_handler(line, "dhlr", "url ");
    const unsigned long long data = mov_begun(line, "dinf");
    const unsigned long long files = mov_begun(line, "dref");
    mov_word(line, 0u);
    mov_word(line, 1u);
    const unsigned long long file = mov_begun(line, "url ");
    mov_word(line, 1u);
    mov_ended(line, file);
    mov_ended(line, files);
    mov_ended(line, data);
    mov_table(line, args);
    mov_ended(line, image);
    mov_ended(line, media);
}

unsigned int mov_end(const MovCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > MOV_SIDE_MAX) || (args->height > MOV_SIDE_MAX) ||
        (args->rate == 0u) || (args->rate > MOV_RATE_MAX) || (args->encoding > MOV_PNG) || (args->frames == 0u))
    {
        return MOV_RANGE;
    }
    if (args->room < (MOV_END_BYTES + ((unsigned long long)MOV_SIZE_BYTES * args->frames)))
    {
        return MOV_LARGE;
    }
    MovLine line = {.out = args->out};
    const unsigned long long movie = mov_begun(&line, "moov");
    // The movie: its times, its rate, its sound, its matrix, and the number of its next track. A unit of time is a frame
    const unsigned long long head = mov_begun(&line, "mvhd");
    mov_zeros(&line, 12u);
    mov_word(&line, args->rate);
    mov_word(&line, args->frames);
    mov_word(&line, MOV_ONE);
    mov_half(&line, 0x0100u);
    mov_zeros(&line, 10u);
    mov_matrix(&line);
    mov_zeros(&line, 24u);
    mov_word(&line, 2u);
    mov_ended(&line, head);
    const unsigned long long track = mov_begun(&line, "trak");
    // the track: it is on and in the movie, with its number, its length, its matrix and its size
    const unsigned long long track_head = mov_begun(&line, "tkhd");
    mov_word(&line, 0x0fu);
    mov_zeros(&line, 8u);
    mov_word(&line, 1u);
    mov_word(&line, 0u);
    mov_word(&line, args->frames);
    mov_zeros(&line, 16u);
    mov_matrix(&line);
    mov_word(&line, args->width * MOV_ONE);
    mov_word(&line, args->height * MOV_ONE);
    mov_ended(&line, track_head);
    mov_media(&line, args);
    mov_ended(&line, track);
    if (args->forever)
    {
        // the loop from the start again is 0, and a zero word ends the list
        const unsigned long long user = mov_begun(&line, "udta");
        const unsigned long long loop = mov_begun(&line, "LOOP");
        mov_word(&line, 0u);
        mov_ended(&line, loop);
        mov_word(&line, 0u);
        mov_ended(&line, user);
    }
    mov_ended(&line, movie);
    *args->size_out = line.at;
    return MOV_WRITTEN;
}
