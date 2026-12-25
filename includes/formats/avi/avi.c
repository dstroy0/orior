// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// avi.c: the chunks of an AVI file. A file is a RIFF list of the heads, the list of the frames, and the index. The head
// here is all that comes before the first frame. It holds the RIFF head, the heads of the file and of its stream, and
// the head of the list of the frames. Each call works in the room of its caller and takes no cell
#include "avi.h"

#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// The bytes of the heads of the file, of the stream and of the image, each without its chunk. Then the bytes of a list
// before its chunks, its name among them
#define AVI_FILE_HEAD 56u
#define AVI_STREAM_HEAD 56u
#define AVI_IMAGE_HEAD 40u
#define AVI_LIST_BYTES 12u
// the bytes of the head of the sound, its channels, and the bits of a sample of one channel
#define AVI_WAVE_HEAD 16u
#define AVI_WAVE_CHANNELS 2u
#define AVI_WAVE_BITS 16u
// the bytes of a pixel of a raw frame
#define AVI_PIXEL 4u
// The flags of a file with an index, and of a file whose streams go in turn. Then the flag of a frame that needs no
// other frame
#define AVI_HAS_INDEX 0x10u
#define AVI_IN_TURN 0x100u
#define AVI_WHOLE_FRAME 0x10u
// the most bytes that a size of the format holds
#define AVI_SIZE_MAX 0xffffffffULL

// the names of the encodings in the head of the stream and in the head of the image, where 0 is pixels with no code
static const char s_stream_codes[3][5] = {"DIB ", "MJPG", "MPNG"};
static const char s_image_codes[3][5] = {"\0\0\0\0", "MJPG", "MPNG"};
// the bits of a pixel of each encoding
static const unsigned int s_pixel_bits[3] = {32u, 24u, 32u};

// where the next bytes of a head go
typedef struct
{
    unsigned char *out;
    unsigned long long at;
} AviLine;

static void avi_word(AviLine *line, unsigned int value)
{
    line->at += EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value,
                           .width = MMGR_ENDIAN_32);
}

static void avi_half(AviLine *line, unsigned int value)
{
    line->at += EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = line->out + line->at, .val = value,
                           .width = MMGR_ENDIAN_16);
}

// the four letters of a name
static void avi_name(AviLine *line, const char *name)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = line->out + line->at, .src = name, .bytes = 4u);
    line->at += 4ULL;
}

// the name and the size of a chunk
static void avi_chunk(AviLine *line, const char *name, unsigned int bytes)
{
    avi_name(line, name);
    avi_word(line, bytes);
}

// the bytes of the chunk of a frame of `bytes` bytes of data, with the zero byte after an odd count
static unsigned long long avi_chunk_bytes(unsigned int bytes)
{
    return (unsigned long long)AVI_CHUNK_BYTES + bytes + (bytes & 1u);
}

// the bytes of the chunks of all frames of `args`
static unsigned long long avi_frames_bytes(const AviCfg *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        bytes += avi_chunk_bytes(args->sizes[frame]);
        bytes += (args->sounds != NULL) ? avi_chunk_bytes(args->sounds[frame]) : 0ULL;
    }
    return bytes;
}

// the bytes of the index of all frames of `args`, with its chunk
static unsigned long long avi_index_bytes(const AviCfg *args)
{
    const unsigned long long streams = (args->sounds != NULL) ? 2ULL : 1ULL;
    return AVI_CHUNK_BYTES + (AVI_INDEX_BYTES * streams * args->frames);
}

// The stream of the sound in the head: its kind, no encoding, and its flags. Then the bytes in a second as a quotient,
// its samples, its largest chunk, and the bytes of a sample. Last is the head of the sound itself
static void avi_sound_head(AviLine *line, const AviCfg *args)
{
    unsigned int largest = 0u;
    unsigned long long bytes = 0ULL;
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        largest = (args->sounds[frame] > largest) ? args->sounds[frame] : largest;
        bytes += args->sounds[frame];
    }
    const unsigned int second = args->sound_rate * AVI_SOUND_STEP;
    avi_chunk(line, "LIST", 4u + (2u * AVI_CHUNK_BYTES) + AVI_STREAM_HEAD + AVI_WAVE_HEAD);
    avi_name(line, "strl");
    avi_chunk(line, "strh", AVI_STREAM_HEAD);
    avi_name(line, "auds");
    for (unsigned int word = 0u; word < 4u; word += 1u)
    {
        avi_word(line, 0u);
    }
    avi_word(line, AVI_SOUND_STEP);
    avi_word(line, second);
    avi_word(line, 0u);
    // the bytes of the sound are inside the 4 GiB of the file
    avi_word(line, (unsigned int)(bytes / AVI_SOUND_STEP));
    avi_word(line, largest);
    avi_word(line, 0xffffffffu);
    avi_word(line, AVI_SOUND_STEP);
    avi_word(line, 0u);
    avi_word(line, 0u);
    avi_chunk(line, "strf", AVI_WAVE_HEAD);
    avi_half(line, 1u);
    avi_half(line, AVI_WAVE_CHANNELS);
    avi_word(line, args->sound_rate);
    avi_word(line, second);
    avi_half(line, AVI_SOUND_STEP);
    avi_half(line, AVI_WAVE_BITS);
}

unsigned int avi_head(const AviCfg *args)
{
    if ((args->width == 0u) || (args->height == 0u) || (args->width > AVI_SIDE_MAX) || (args->height > AVI_SIDE_MAX) ||
        (args->rate == 0u) || (args->rate > AVI_RATE_MAX) || (args->encoding > AVI_PNG) || (args->frames == 0u))
    {
        return AVI_RANGE;
    }
    const int sounds = args->sounds != NULL;
    if (sounds && ((args->sound_rate == 0u) || (args->sound_rate > AVI_SOUND_RATE_MAX)))
    {
        return AVI_RANGE;
    }
    const unsigned int sound_head = sounds ? AVI_SOUND_HEAD_BYTES : 0u;
    const unsigned long long frames_bytes = avi_frames_bytes(args);
    const unsigned long long whole = AVI_HEAD_BYTES + sound_head + frames_bytes + avi_index_bytes(args);
    if ((args->room < (AVI_HEAD_BYTES + sound_head)) || (whole > AVI_SIZE_MAX))
    {
        return AVI_LARGE;
    }
    unsigned int largest = 0u;
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        largest = (args->sizes[frame] > largest) ? args->sizes[frame] : largest;
    }
    const unsigned long long second = (unsigned long long)largest * args->rate;
    const unsigned int stream_bytes = 4u + (2u * AVI_CHUNK_BYTES) + AVI_STREAM_HEAD + AVI_IMAGE_HEAD;
    AviLine line = {.out = args->out};
    // the size of the whole file is inside 32 bits, and so is each part of it
    avi_chunk(&line, "RIFF", (unsigned int)(whole - AVI_CHUNK_BYTES));
    avi_name(&line, "AVI ");
    avi_chunk(&line, "LIST", 4u + AVI_CHUNK_BYTES + AVI_FILE_HEAD + AVI_CHUNK_BYTES + stream_bytes + sound_head);
    avi_name(&line, "hdrl");
    // The head of the file: the microseconds of a frame, the most bytes in a second, the step of the chunks, and the
    // flags. Then the frames, the frames before the start, the streams, the largest frame, and the size
    avi_chunk(&line, "avih", AVI_FILE_HEAD);
    avi_word(&line, (1000000u + (args->rate / 2u)) / args->rate);
    avi_word(&line, (second > AVI_SIZE_MAX) ? 0xffffffffu : (unsigned int)second);
    avi_word(&line, 0u);
    avi_word(&line, sounds ? (AVI_HAS_INDEX | AVI_IN_TURN) : AVI_HAS_INDEX);
    avi_word(&line, args->frames);
    avi_word(&line, 0u);
    avi_word(&line, sounds ? 2u : 1u);
    avi_word(&line, largest);
    avi_word(&line, args->width);
    avi_word(&line, args->height);
    for (unsigned int word = 0u; word < 4u; word += 1u)
    {
        avi_word(&line, 0u);
    }
    avi_chunk(&line, "LIST", stream_bytes);
    avi_name(&line, "strl");
    // The head of the stream: its kind, its encoding, its flags, and its place among others. Then the frames in a second
    // as a quotient, its start, its frames, its largest frame, its quality, and the bytes of a sample. Last, its place
    // in the image
    avi_chunk(&line, "strh", AVI_STREAM_HEAD);
    avi_name(&line, "vids");
    avi_name(&line, s_stream_codes[args->encoding]);
    avi_word(&line, 0u);
    avi_word(&line, 0u);
    avi_word(&line, 0u);
    avi_word(&line, 1u);
    avi_word(&line, args->rate);
    avi_word(&line, 0u);
    avi_word(&line, args->frames);
    avi_word(&line, largest);
    avi_word(&line, 0xffffffffu);
    avi_word(&line, 0u);
    avi_half(&line, 0u);
    avi_half(&line, 0u);
    avi_half(&line, args->width);
    avi_half(&line, args->height);
    // The head of the image: its bytes, its size, its planes, the bits of a pixel, its encoding, and the bytes of its
    // pixels. It names no density and no palette
    avi_chunk(&line, "strf", AVI_IMAGE_HEAD);
    avi_word(&line, AVI_IMAGE_HEAD);
    avi_word(&line, args->width);
    avi_word(&line, args->height);
    avi_half(&line, 1u);
    avi_half(&line, s_pixel_bits[args->encoding]);
    avi_name(&line, s_image_codes[args->encoding]);
    avi_word(&line, AVI_PIXEL * args->width * args->height);
    for (unsigned int word = 0u; word < 4u; word += 1u)
    {
        avi_word(&line, 0u);
    }
    if (sounds)
    {
        avi_sound_head(&line, args);
    }
    // the size of the list of the frames counts its name
    avi_chunk(&line, "LIST", (unsigned int)(4ULL + frames_bytes));
    avi_name(&line, "movi");
    *args->size_out = line.at;
    return AVI_WRITTEN;
}

unsigned int avi_raw(const AviCfg *args)
{
    const Raster *const raster = args->raster;
    if ((raster->width == 0u) || (raster->height == 0u) || (raster->width > AVI_SIDE_MAX) ||
        (raster->height > AVI_SIDE_MAX))
    {
        return AVI_RANGE;
    }
    // a side is at most AVI_SIDE_MAX, and the pixels thus take 2^30 bytes at most
    const unsigned int row_bytes = AVI_PIXEL * raster->width;
    const unsigned int bytes = row_bytes * raster->height;
    if (args->room < avi_chunk_bytes(bytes))
    {
        return AVI_LARGE;
    }
    unsigned char *out = args->out + AVI_CHUNK_BYTES;
    for (unsigned int row = raster->height; row > 0u; row -= 1u)
    {
        // a pixel of a raster has the order of the format in memory
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out,
                   .src = &raster->pixels[(unsigned long long)(row - 1u) * raster->width], .bytes = row_bytes);
        out += row_bytes;
    }
    *args->size_out = bytes;
    return AVI_WRITTEN;
}

unsigned int avi_frame(const AviCfg *args)
{
    if ((args->bytes == 0u) || (args->encoding > AVI_PNG))
    {
        return AVI_RANGE;
    }
    const unsigned long long whole = avi_chunk_bytes(args->bytes);
    if (args->room < whole)
    {
        return AVI_LARGE;
    }
    AviLine line = {.out = args->out};
    avi_chunk(&line, args->sound ? "01wb" : ((args->encoding == AVI_RAW) ? "00db" : "00dc"), args->bytes);
    if ((args->bytes & 1u) != 0u)
    {
        args->out[whole - 1ULL] = 0u;
    }
    *args->size_out = whole;
    return AVI_WRITTEN;
}

unsigned int avi_end(const AviCfg *args)
{
    if ((args->frames == 0u) || (args->encoding > AVI_PNG))
    {
        return AVI_RANGE;
    }
    const unsigned long long whole = avi_index_bytes(args);
    if ((args->room < whole) || ((avi_frames_bytes(args) + whole + AVI_HEAD_BYTES) > AVI_SIZE_MAX))
    {
        return AVI_LARGE;
    }
    AviLine line = {.out = args->out};
    // the size of the whole file is inside 32 bits, and so is each part of it
    avi_chunk(&line, "idx1", (unsigned int)(whole - AVI_CHUNK_BYTES));
    // the place of a frame counts from the name of the list of the frames
    unsigned long long place = 4ULL;
    for (unsigned int frame = 0u; frame < args->frames; frame += 1u)
    {
        avi_name(&line, (args->encoding == AVI_RAW) ? "00db" : "00dc");
        avi_word(&line, AVI_WHOLE_FRAME);
        avi_word(&line, (unsigned int)place);
        avi_word(&line, args->sizes[frame]);
        place += avi_chunk_bytes(args->sizes[frame]);
        if (args->sounds != NULL)
        {
            avi_name(&line, "01wb");
            avi_word(&line, AVI_WHOLE_FRAME);
            // as above, the place is inside 32 bits
            avi_word(&line, (unsigned int)place);
            avi_word(&line, args->sounds[frame]);
            place += avi_chunk_bytes(args->sounds[frame]);
        }
    }
    *args->size_out = whole;
    return AVI_WRITTEN;
}
