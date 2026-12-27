// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// mp3.c: the read of an MP3 file (mp3.h). A file is a run of frames, each with a head of 4 bytes that gives its length.
// A frame has one or two granules of 576 lines for each channel. Its main data can start in the frames before it, and
// thus the read holds the last 511 bytes of them.
//
// A granule goes through these steps:
// - The scale factors and the codes give the lines, each to the power 4/3 and at the gain of its band.
// - Joint stereo turns the two channels back into left and right.
// - The short blocks take the order of their lines, and the butterflies join the long bands.
// - The inverse transform gives 18 samples for each of the 32 bands, with one half over the granule before.
// - The synthesis gives 32 samples of sound for each sample of the bands
#include "mp3.h"

#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "mp3_tables.h"

// the bands of the synthesis, the samples of each band in a granule, and the lines of a granule
#define MP3_BANDS 32u
#define MP3_SLOTS 18u
#define MP3_LINES (MP3_BANDS * MP3_SLOTS)
#define MP3_CHANNELS 2u
#define MP3_GRANULES 2u
// the most places of the bands of a granule: 39 of the short windows, or 38 of a mixed block
#define MP3_PLACES 40u
// the bytes of a frame at most, and those that the main data of a frame can have before it
#define MP3_FRAME_BYTES 1732u
#define MP3_HELD_BYTES 511u
// the bytes at 0 after the main data, for the scale factors and the codes that go past its last bit
#define MP3_PAST_BYTES 64u
#define MP3_MAIN_BYTES (MP3_HELD_BYTES + MP3_FRAME_BYTES + MP3_PAST_BYTES)
// the powers 4/3 of a line: 15 and 13 more bits at most
#define MP3_POWERS 8207u
// the blocks of a granule: long, the start and the stop of a run of short blocks, and short
#define MP3_SHORT 2u
#define MP3_WINDOWS 4u
#define MP3_WINDOW_SHORT 6u
// a position of intensity stereo that the file marks as none
#define MP3_POSITION_NONE 255u
// the samples that a decoder adds before the first one: one granule of the transform, and the synthesis
#define MP3_DELAY 529u
#define MP3_PI 3.14159265358979323846
#define MP3_HALF_ROOT 0.70710678118654752440f

// The head of a frame. First come the version, 0 for MPEG 1, 1 for 2 and 2 for 2.5, and the row of its rate in the
// tables of the bands. Then come its samples of a second, its channels and the two bits of its joint stereo. Last are
// its bytes, and the bytes of the head with its checksum
typedef struct
{
    unsigned int version;
    unsigned int row;
    unsigned int rate;
    unsigned int channels;
    unsigned int joint;
    unsigned int bytes;
    unsigned int head;
} Mp3Head;

// The side information of a granule of one channel, as the file orders it, with the bands of its blocks
typedef struct
{
    unsigned int bits;
    unsigned int pairs;
    unsigned int gain;
    unsigned int compress;
    unsigned int block;
    unsigned int mixed;
    unsigned int table[3];
    unsigned int regions[3];
    unsigned int window_gain[3];
    unsigned int preflag;
    unsigned int scale;
    unsigned int fours;
    unsigned int shared;
    const unsigned char *bands;
    unsigned int long_bands;
    unsigned int short_bands;
} Mp3Side;

// the bits of a run of bytes: the bytes, the next bit, and the bit after the last one
typedef struct
{
    const unsigned char *text;
    unsigned int at;
    unsigned int end;
} Mp3Bits;

// The state of a read. First come the tables that the read works out once. They are the powers, the transforms of the
// long and the short blocks, and the matrix and the window of the synthesis. Then come the halves of the granule
// before, and the ring of the synthesis with its place. Last are the main data with the bytes that stay for the next
// frame, and the work of a granule
typedef struct
{
    float powers[MP3_POWERS];
    float longs[MP3_WINDOWS][MP3_SLOTS][2u * MP3_SLOTS];
    float shorts[MP3_WINDOW_SHORT][2u * MP3_WINDOW_SHORT];
    float matrix[MP3_BANDS][2u * MP3_BANDS];
    float window[16u * MP3_BANDS];
    float halves[MP3_CHANNELS][MP3_LINES];
    float ring[MP3_CHANNELS][32u * MP3_BANDS];
    unsigned int place;
    unsigned int held;
    unsigned char main[MP3_MAIN_BYTES];
    float lines[MP3_CHANNELS][MP3_LINES];
    float order[MP3_LINES];
    unsigned char factors[MP3_CHANNELS][MP3_PLACES];
    unsigned char positions[MP3_PLACES];
} Mp3State;
_Static_assert(EMBED_SIZEOF(Mp3State) <= MP3_CELL_BYTES, "mp3.c: the cell of a read holds its state");

// Where the sound of a file lies: the byte of its first frame of sound, and the head that each frame matches. Then come
// the samples that the encoder added at the start and at the end, and the count of the samples of the frames
typedef struct
{
    unsigned int first;
    Mp3Head head;
    unsigned int before;
    unsigned int after;
    unsigned long long samples;
} Mp3Walk;

// ---- the heads -----------------------------------------------------------------------------------------------------

// the head at the 4 bytes at `text` into `head`: 1, or 0 where they are no head of Layer III with a length of its own
static int mp3_head_read(const unsigned char *text, Mp3Head *head)
{
    // kilobits of a second, for MPEG 1 and for the two others
    static const unsigned short s_rates[2][16] = {
        {0u, 32u, 40u, 48u, 56u, 64u, 80u, 96u, 112u, 128u, 160u, 192u, 224u, 256u, 320u, 0u},
        {0u, 8u, 16u, 24u, 32u, 40u, 48u, 56u, 64u, 80u, 96u, 112u, 128u, 144u, 160u, 0u}};
    static const unsigned int s_samples[3] = {44100u, 48000u, 32000u};
    static const unsigned int s_rows[3][3] = {{5u, 6u, 7u}, {2u, 3u, 4u}, {0u, 0u, 1u}};
    const unsigned int version = (text[1] >> 3u) & 3u;
    const unsigned int layer = (text[1] >> 1u) & 3u;
    const unsigned int kilobits = text[2] >> 4u;
    const unsigned int rate = (text[2] >> 2u) & 3u;
    if ((text[0] != 0xffu) || ((text[1] & 0xe0u) != 0xe0u) || (version == 1u) || (layer != 1u) || (rate == 3u) ||
        (s_rates[0][kilobits] == 0u))
    {
        return 0;
    }
    head->version = (version == 3u) ? 0u : ((version == 2u) ? 1u : 2u);
    head->row = s_rows[head->version][rate];
    head->rate = s_samples[rate] >> head->version;
    const unsigned int mode = text[3] >> 6u;
    head->channels = (mode == 3u) ? 1u : 2u;
    head->joint = (mode == 1u) ? ((text[3] >> 4u) & 3u) : 0u;
    head->head = ((text[1] & 1u) != 0u) ? 4u : 6u;
    // 1152 samples of a frame of MPEG 1, and 576 of the others, at 8 bits a byte
    const unsigned int eighths = (head->version == 0u) ? 144000u : 72000u;
    head->bytes =
        ((eighths * s_rates[(head->version == 0u) ? 0u : 1u][kilobits]) / head->rate) + ((text[2] >> 1u) & 1u);
    return 1;
}

// the bytes of the side information of a frame with the head `head`
static unsigned int mp3_side_bytes(const Mp3Head *head)
{
    const unsigned int first = (head->channels == 1u) ? 17u : 32u;
    const unsigned int later = (head->channels == 1u) ? 9u : 17u;
    return (head->version == 0u) ? first : later;
}

// 1 where the two heads can stand in one file
static int mp3_head_matches(const Mp3Head *one, const Mp3Head *other)
{
    return (one->version == other->version) && (one->rate == other->rate) && (one->channels == other->channels);
}

// The byte of the first whole frame from `at` on, with its head into `head`, or the length of the file for none. A
// frame matches `like`, where it is not EMBED_NULL. A first frame has a frame that matches it after it, or the end of
// the file
static unsigned int mp3_frame_found(const Mp3Cfg *args, unsigned int at, const Mp3Head *like, Mp3Head *head)
{
    while ((at + 4u) <= args->length)
    {
        if (mp3_head_read(args->text + at, head) && (head->bytes <= (args->length - at)) &&
            (head->bytes >= (head->head + mp3_side_bytes(head))))
        {
            const unsigned int next = at + head->bytes;
            Mp3Head after;
            const int ends = (args->length - next) < 4u;
            const int followed = !ends && mp3_head_read(args->text + next, &after) && mp3_head_matches(head, &after);
            if ((like != EMBED_NULL) ? mp3_head_matches(like, head) : (ends || followed))
            {
                return at;
            }
        }
        const unsigned char *const sync = EMBED_CALL(memor.chr, MemoriaCfg, .src = args->text + at + 1u, .val = 0xff,
                                                     .bytes = args->length - at - 1u);
        // the byte lies inside the file, whose length is an unsigned int
        at = (sync != EMBED_NULL) ? (unsigned int)(sync - args->text) : args->length;
    }
    return args->length;
}

// the number of 32 bits at `text`, high byte first
static unsigned int mp3_u32(const unsigned char *text)
{
    return ((unsigned int)text[0] << 24u) | ((unsigned int)text[1] << 16u) | ((unsigned int)text[2] << 8u) | text[3];
}

// 1 where the frame at `frame` holds the notes of its encoder and no sound. The samples that the encoder added go into
// `walk`, where the notes give them
static int mp3_notes_read(const unsigned char *frame, const Mp3Head *head, Mp3Walk *walk)
{
    const unsigned int at = head->head + mp3_side_bytes(head);
    const unsigned char *const notes = frame + at;
    if ((head->bytes < (at + 8u)) ||
        ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = notes, .other = "Xing", .bytes = 4u) != 0) &&
         (EMBED_CALL(memor.cmp, MemoriaCfg, .src = notes, .other = "Info", .bytes = 4u) != 0)))
    {
        return 0;
    }
    const unsigned int flags = mp3_u32(notes + 4u);
    // the count of the frames, the bytes, the table of the places, and the quality, each where it has its flag
    const unsigned int passed = 8u + (((flags & 1u) != 0u) ? 4u : 0u) + (((flags & 2u) != 0u) ? 4u : 0u) +
                                (((flags & 4u) != 0u) ? 100u : 0u) + (((flags & 8u) != 0u) ? 4u : 0u);
    // the name of the encoder stands there, and the two counts of 12 bits are 21 bytes after it
    if ((head->bytes >= (at + passed + 24u)) && (notes[passed] != 0u))
    {
        const unsigned char *const counts = notes + passed + 21u;
        walk->before = (((unsigned int)counts[0] << 4u) | (counts[1] >> 4u)) + MP3_DELAY;
        const unsigned int after = (((unsigned int)counts[1] & 15u) << 8u) | counts[2];
        walk->after = (after > MP3_DELAY) ? (after - MP3_DELAY) : 0u;
    }
    return 1;
}

// The file walked from frame to frame into `walk`: 1, or 0 where it has no frame of Layer III
static int mp3_walked(const Mp3Cfg *args, Mp3Walk *walk)
{
    *walk = (Mp3Walk){0};
    unsigned int at = 0u;
    // a tag before the frames has its bytes in four numbers of 7 bits, after a head of 10 bytes
    if ((args->length > 10u) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = args->text, .other = "ID3", .bytes = 3u) == 0))
    {
        const unsigned int size = ((args->text[6] & 127u) << 21u) | ((args->text[7] & 127u) << 14u) |
                                  ((args->text[8] & 127u) << 7u) | (args->text[9] & 127u);
        at = (size < (args->length - 10u)) ? (size + 10u) : 0u;
    }
    at = mp3_frame_found(args, at, EMBED_NULL, &walk->head);
    if (at >= args->length)
    {
        return 0;
    }
    at += mp3_notes_read(args->text + at, &walk->head, walk) ? walk->head.bytes : 0u;
    walk->first = at;
    const unsigned int each = (walk->head.version == 0u) ? (2u * MP3_LINES) : MP3_LINES;
    Mp3Head head;
    for (at = mp3_frame_found(args, at, &walk->head, &head); at < args->length;
         at = mp3_frame_found(args, at + head.bytes, &walk->head, &head))
    {
        walk->samples += each;
    }
    return 1;
}

// the samples of each channel of `walk` without those that the encoder added
static unsigned long long mp3_samples_kept(const Mp3Walk *walk)
{
    const unsigned long long added = (unsigned long long)walk->before + walk->after;
    return (walk->samples > added) ? (walk->samples - added) : 0ULL;
}

unsigned int mp3_counted(const Mp3Cfg *args)
{
    Mp3Walk walk;
    if (!mp3_walked(args, &walk))
    {
        return MP3_NOT;
    }
    const unsigned long long count = mp3_samples_kept(&walk);
    if (count > 0xffffffffULL)
    {
        return MP3_LARGE;
    }
    // the count is under 2^32, as checked
    *args->sound_out = (Mp3Sound){.rate = walk.head.rate, .channels = walk.head.channels, .count = (unsigned int)count};
    return MP3_READ;
}

// ---- the bits ------------------------------------------------------------------------------------------------------

// The next 32 bits of `bits`, high bit first. The bytes have room for the read past their last one
static unsigned int mp3_peek(const Mp3Bits *bits)
{
    const unsigned char *const text = bits->text + (bits->at >> 3u);
    const unsigned int shift = bits->at & 7u;
    // the fifth byte gives the bits that the shift takes from the first
    return (mp3_u32(text) << shift) | (((unsigned int)text[4] << shift) >> 8u);
}

// the next `count` bits of `bits`, 25 at most
static unsigned int mp3_taken(Mp3Bits *bits, unsigned int count)
{
    const unsigned int value = (count != 0u) ? (mp3_peek(bits) >> (32u - count)) : 0u;
    bits->at += count;
    return value;
}

// ---- the side information ------------------------------------------------------------------------------------------

// the blocks of a granule whose side information has the flag of a window: 1, or 0 for a block that the format has not
static int mp3_blocks_read(Mp3Bits *bits, const Mp3Head *head, Mp3Side *side)
{
    side->block = mp3_taken(bits, 2u);
    side->mixed = mp3_taken(bits, 1u);
    side->table[0] = mp3_taken(bits, 5u);
    side->table[1] = mp3_taken(bits, 5u);
    side->table[2] = 0u;
    for (unsigned int window = 0u; window < 3u; window += 1u)
    {
        side->window_gain[window] = mp3_taken(bits, 3u);
    }
    // the first region has 8 bands, or 9 places of the short windows, and the second one has the rest
    side->regions[0] = 8u;
    side->regions[1] = MP3_PLACES;
    if (side->block == MP3_SHORT)
    {
        const int mixed = side->mixed != 0u;
        side->regions[0] = mixed ? 8u : 9u;
        side->bands = mixed ? s_mp3_mixed[head->row] : s_mp3_short[head->row];
        side->long_bands = mixed ? ((head->version == 0u) ? 8u : 6u) : 0u;
        side->short_bands = mixed ? 30u : 39u;
    }
    return side->block != 0u;
}

// The side information of the frame into `sides`, and the bytes that its main data starts before it into `before`. 1,
// or 0 where a value is past the format
static int mp3_sides_read(Mp3Bits *bits, const Mp3Head *head, Mp3Side sides[MP3_GRANULES][MP3_CHANNELS],
                          unsigned int *before)
{
    const int first = head->version == 0u;
    *before = mp3_taken(bits, first ? 9u : 8u);
    // private bits, then the bits of the bands that the second granule shares with the first
    const unsigned int private_bits = first ? ((head->channels == 1u) ? 5u : 3u) : head->channels;
    (void)mp3_taken(bits, private_bits);
    unsigned int shared[MP3_CHANNELS] = {0u, 0u};
    for (unsigned int channel = 0u; first && (channel < head->channels); channel += 1u)
    {
        shared[channel] = mp3_taken(bits, 4u);
    }
    int whole = 1;
    for (unsigned int granule = 0u; whole && (granule < (first ? 2u : 1u)); granule += 1u)
    {
        for (unsigned int channel = 0u; whole && (channel < head->channels); channel += 1u)
        {
            Mp3Side *const side = &sides[granule][channel];
            *side = (Mp3Side){.bands = s_mp3_long[head->row], .long_bands = 22u};
            side->bits = mp3_taken(bits, 12u);
            side->pairs = mp3_taken(bits, 9u);
            side->gain = mp3_taken(bits, 8u);
            side->compress = mp3_taken(bits, first ? 4u : 9u);
            whole = side->pairs <= (MP3_LINES / 2u);
            if (mp3_taken(bits, 1u) != 0u)
            {
                whole = mp3_blocks_read(bits, head, side) && whole;
            }
            else
            {
                side->table[0] = mp3_taken(bits, 5u);
                side->table[1] = mp3_taken(bits, 5u);
                side->table[2] = mp3_taken(bits, 5u);
                side->regions[0] = mp3_taken(bits, 4u) + 1u;
                side->regions[1] = mp3_taken(bits, 3u) + 1u;
            }
            side->regions[2] = MP3_PLACES;
            side->preflag = first ? mp3_taken(bits, 1u) : ((side->compress >= 500u) ? 1u : 0u);
            side->scale = mp3_taken(bits, 1u);
            side->fours = mp3_taken(bits, 1u);
            side->shared = ((granule != 0u) && (side->block != MP3_SHORT)) ? shared[channel] : 0u;
        }
    }
    return whole;
}

// ---- the scale factors ---------------------------------------------------------------------------------------------

// The bits of the scale factors in each of four runs into `sizes`. The answer is the row of the counts of the runs: 0
// for MPEG 1, and from 1 on for the later versions. The right channel of intensity stereo has three rows of its own
static unsigned int mp3_factor_sizes(const Mp3Head *head, const Mp3Side *side, unsigned int channel,
                                     unsigned int sizes[4])
{
    static const unsigned char s_first[16][2] = {{0u, 0u}, {0u, 1u}, {0u, 2u}, {0u, 3u}, {3u, 0u}, {1u, 1u},
                                                 {1u, 2u}, {1u, 3u}, {2u, 1u}, {2u, 2u}, {2u, 3u}, {3u, 1u},
                                                 {3u, 2u}, {3u, 3u}, {4u, 2u}, {4u, 3u}};
    // the states of each run, by which the value of the file divides
    static const unsigned char s_later[6][4] = {{5u, 5u, 4u, 4u}, {5u, 5u, 4u, 1u}, {4u, 3u, 1u, 1u},
                                                {5u, 6u, 6u, 1u}, {4u, 4u, 4u, 1u}, {4u, 3u, 1u, 1u}};
    if (head->version == 0u)
    {
        sizes[0] = s_first[side->compress][0];
        sizes[1] = sizes[0];
        sizes[2] = s_first[side->compress][1];
        sizes[3] = sizes[2];
        return 0u;
    }
    const int right = ((head->joint & 1u) != 0u) && (channel != 0u);
    unsigned int value = right ? (side->compress >> 1u) : side->compress;
    unsigned int row = right ? 3u : 0u;
    unsigned int states = (unsigned int)s_later[row][0] * s_later[row][1] * s_later[row][2] * s_later[row][3];
    while (value >= states)
    {
        value -= states;
        row += 1u;
        states = (unsigned int)s_later[row][0] * s_later[row][1] * s_later[row][2] * s_later[row][3];
    }
    for (unsigned int run = 4u; run > 0u; run -= 1u)
    {
        sizes[run - 1u] = value % s_later[row][run - 1u];
        value /= s_later[row][run - 1u];
    }
    return row + 1u;
}

// The scale factors of a granule of the channel `channel` into the state. The right channel keeps them as the
// positions of intensity stereo too
static void mp3_factors_read(Mp3State *state, Mp3Bits *bits, const Mp3Head *head, const Mp3Side *side,
                             unsigned int channel)
{
    // the scale factors of each run, for long blocks, for mixed blocks and for short blocks
    static const unsigned char s_runs[3][7][4] = {{{6u, 5u, 5u, 5u},
                                                   {6u, 5u, 5u, 5u},
                                                   {6u, 5u, 7u, 3u},
                                                   {11u, 10u, 0u, 0u},
                                                   {7u, 7u, 7u, 0u},
                                                   {6u, 6u, 6u, 3u},
                                                   {8u, 8u, 5u, 0u}},
                                                  {{8u, 9u, 6u, 12u},
                                                   {6u, 9u, 9u, 9u},
                                                   {6u, 9u, 12u, 6u},
                                                   {15u, 18u, 0u, 0u},
                                                   {6u, 15u, 12u, 0u},
                                                   {6u, 12u, 9u, 6u},
                                                   {6u, 18u, 9u, 0u}},
                                                  {{9u, 9u, 6u, 12u},
                                                   {9u, 9u, 9u, 9u},
                                                   {9u, 9u, 12u, 6u},
                                                   {18u, 18u, 0u, 0u},
                                                   {12u, 12u, 12u, 0u},
                                                   {12u, 9u, 9u, 6u},
                                                   {15u, 12u, 9u, 0u}}};
    unsigned int sizes[4];
    const unsigned int row = mp3_factor_sizes(head, side, channel, sizes);
    const unsigned int kind = (side->short_bands == 0u) ? 0u : ((side->long_bands != 0u) ? 1u : 2u);
    const unsigned char *const runs = s_runs[kind][row];
    unsigned char *const factors = state->factors[channel];
    unsigned int at = 0u;
    for (unsigned int run = 0u; run < 4u; run += 1u)
    {
        // a shared run keeps the factors of the granule before
        const int stays = ((side->shared >> (3u - run)) & 1u) != 0u;
        const unsigned int most = (1u << sizes[run]) - 1u;
        for (unsigned int factor = 0u; !stays && (factor < runs[run]); factor += 1u)
        {
            // a scale factor has 4 bits at most, or 5 in the later versions
            const unsigned int value = mp3_taken(bits, sizes[run]);
            factors[at + factor] = (unsigned char)value;
            // the largest value of a run is no position in the later versions
            const int none = (head->version != 0u) && (sizes[run] != 0u) && (value == most);
            state->positions[at + factor] =
                (channel != 0u) ? (unsigned char)(none ? MP3_POSITION_NONE : value) : state->positions[at + factor];
        }
        at += runs[run];
    }
    // the last band has no factor of its own
    for (; at < MP3_PLACES; at += 1u)
    {
        factors[at] = 0u;
    }
}

// The gain of the place `place` of the bands of a granule, as 2 to the power of a count of quarters. The count comes
// from the gain of the granule, the scale factor and the gain of the window
static float mp3_gain(const Mp3Side *side, const unsigned char *factors, unsigned int place)
{
    static const unsigned char s_preflag[22] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
                                                1u, 1u, 1u, 1u, 2u, 2u, 3u, 3u, 3u, 2u, 0u};
    static const float s_quarters[4] = {1.0f, 1.18920711500272106672f, 1.41421356237309504880f,
                                        1.68179283050742908606f};
    const int windowed = place >= side->long_bands;
    const unsigned int raised = ((side->preflag != 0u) && (side->short_bands == 0u)) ? s_preflag[place] : 0u;
    const unsigned int window = windowed ? side->window_gain[(place - side->long_bands) % 3u] : 0u;
    // each number is far inside an int
    const int quarters = (int)side->gain - 210 - (int)(8u * window) -
                         (int)((factors[place] + raised) << ((side->scale != 0u) ? 2u : 1u));
    // the shift of a number below 0 rounds down, and the rest is from 0 to 3
    const int whole = quarters >> 2;
    const float part = s_quarters[quarters & 3];
    // the exponent of a float has 8 bits, and a gain under them is silence
    const union {
        embed_u32 bits;
        float value;
    } power = {.bits = (whole > -127) ? ((embed_u32)(whole + 127) << 23u) : 0u};
    return part * power.value;
}

// ---- the lines -----------------------------------------------------------------------------------------------------

// one line of the value `value` at the gain `gain`, with its sign from the next bit where it is not 0
static float mp3_line_read(const Mp3State *state, Mp3Bits *bits, unsigned int value, float gain)
{
    if (value == 0u)
    {
        return 0.0f;
    }
    const float size = state->powers[value] * gain;
    return (mp3_taken(bits, 1u) != 0u) ? -size : size;
}

// the next pair of the table `table` into the two lines at `lines`, at the gain `gain`
static void mp3_pair_read(const Mp3State *state, Mp3Bits *bits, unsigned int table, float gain, float *lines)
{
    const short *const codes = s_mp3_pairs + s_mp3_pair_table[table];
    unsigned int width = 5u;
    int entry = codes[mp3_peek(bits) >> 27u];
    while (entry < 0)
    {
        bits->at += width;
        // the low 3 bits of an entry below 0 are from 1 to 5
        width = (unsigned int)entry & 7u;
        entry = codes[(int)(mp3_peek(bits) >> (32u - width)) - (entry >> 3)];
    }
    // the entry is from 0 on
    const unsigned int pair = (unsigned int)entry;
    bits->at += pair >> 8u;
    for (unsigned int side = 0u; side < 2u; side += 1u)
    {
        unsigned int value = (pair >> (4u * side)) & 15u;
        value += (value == 15u) ? mp3_taken(bits, s_mp3_pair_bits[table]) : 0u;
        lines[side] = mp3_line_read(state, bits, value, gain);
    }
}

// The lines of a granule from the codes at `bits`, whose last bit is `end`. The pairs come first, then the fours, and
// the rest is 0
static void mp3_lines_read(Mp3State *state, Mp3Bits *bits, const Mp3Side *side, unsigned int channel, unsigned int end)
{
    float *const lines = state->lines[channel];
    const unsigned char *const factors = state->factors[channel];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lines, .val = 0, .bytes = MP3_LINES * EMBED_SIZEOF(float));
    unsigned int at = 0u;
    unsigned int place = 0u;
    // the line after the band, and the place after the region
    unsigned int band_end = side->bands[0];
    unsigned int region = 0u;
    unsigned int region_end = side->regions[0];
    float gain = mp3_gain(side, factors, 0u);
    while ((at < (2u * side->pairs)) && (bits->at < end))
    {
        while (at >= band_end)
        {
            place += 1u;
            band_end += side->bands[place];
            gain = mp3_gain(side, factors, place);
            const int next = (place >= region_end) && (region < 2u);
            region += next ? 1u : 0u;
            region_end += next ? side->regions[region] : 0u;
        }
        mp3_pair_read(state, bits, side->table[region], gain, lines + at);
        at += 2u;
    }
    const unsigned char *const codes = s_mp3_fours[side->fours];
    while (((at + 4u) <= MP3_LINES) && (bits->at < end))
    {
        const unsigned int peek = mp3_peek(bits);
        unsigned int entry = codes[peek >> 28u];
        entry = ((entry & 8u) != 0u) ? entry : codes[(entry >> 3u) + ((peek << 4u) >> (32u - (entry & 3u)))];
        bits->at += entry & 7u;
        if (bits->at > end)
        {
            return;
        }
        for (unsigned int line = 0u; line < 4u; line += 1u)
        {
            while (at >= band_end)
            {
                place += 1u;
                band_end += side->bands[place];
                gain = mp3_gain(side, factors, place);
            }
            lines[at] = mp3_line_read(state, bits, (entry >> (7u - line)) & 1u, gain);
            at += 1u;
        }
    }
}

// ---- joint stereo --------------------------------------------------------------------------------------------------

// The `count` lines at `left` and `right` as the middle and the side of the two channels, turned into left and right
static void mp3_middle_turned(float *left, float *right, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float middle = left[at] * MP3_HALF_ROOT;
        const float side = right[at] * MP3_HALF_ROOT;
        left[at] = middle + side;
        right[at] = middle - side;
    }
}

// The two gains of the position `position` of intensity stereo into `gains`: 1, or 0 for no position
static int mp3_position_gains(const Mp3Head *head, const Mp3Side *side, unsigned int position, float gains[2])
{
    // the share of the left channel by the tangent of the position, in twelfths of a half turn
    static const float s_left[7] = {0.0f, 0.21132486540518711775f, 0.36602540378443864676f,
                                    0.5f, 0.63397459621556135324f, 0.78867513459481288225f,
                                    1.0f};
    // 2 to the power of minus a quarter, and of minus a half
    static const float s_steps[2] = {0.84089641525371454303f, 0.70710678118654752440f};
    if (head->version == 0u)
    {
        if (position >= 7u)
        {
            return 0;
        }
        gains[0] = s_left[position];
        gains[1] = 1.0f - s_left[position];
        return 1;
    }
    if (position == MP3_POSITION_NONE)
    {
        return 0;
    }
    float share = 1.0f;
    for (unsigned int step = 0u; step < ((position + 1u) / 2u); step += 1u)
    {
        share *= s_steps[side->compress & 1u];
    }
    const unsigned int lowered = ((position & 1u) != 0u) ? 0u : 1u;
    gains[lowered] = share;
    gains[1u - lowered] = 1.0f;
    return 1;
}

// The bands past the last line of the right channel take the left channel at the gains of their position. `side` is
// that of the right channel. The other bands are middle and side where the frame says it
static void mp3_intensity_turned(Mp3State *state, const Mp3Head *head, const Mp3Side *side)
{
    float *const left = state->lines[0];
    float *const right = state->lines[1];
    const unsigned int places = side->long_bands + side->short_bands;
    // the last place of each window that has a line, plus 1
    unsigned int tops[3] = {0u, 0u, 0u};
    unsigned int at = 0u;
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        int sounds = 0;
        for (unsigned int line = 0u; line < side->bands[place]; line += 1u)
        {
            sounds |= (right[at + line] != 0.0f) ? 1 : 0;
        }
        at += side->bands[place];
        tops[place % 3u] = sounds ? (place + 1u) : tops[place % 3u];
    }
    if (side->long_bands != 0u)
    {
        const unsigned int one = (tops[0] > tops[1]) ? tops[0] : tops[1];
        const unsigned int top = (one > tops[2]) ? one : tops[2];
        tops[0] = top;
        tops[1] = top;
        tops[2] = top;
    }
    // the last band has no position, and takes that of the band before it. A band with lines gives the middle
    const unsigned int windows = (side->short_bands != 0u) ? 3u : 1u;
    for (unsigned int window = 0u; window < windows; window += 1u)
    {
        const unsigned int last = places - windows + window;
        const unsigned int before = last - windows;
        const unsigned char middle = (head->version == 0u) ? 3u : 0u;
        state->positions[last] = (tops[last % 3u] > before) ? middle : state->positions[before];
    }
    const int middled = (head->joint & 2u) != 0u;
    at = 0u;
    for (unsigned int place = 0u; place < places; place += 1u)
    {
        const unsigned int count = side->bands[place];
        float gains[2];
        if ((place >= tops[place % 3u]) && mp3_position_gains(head, side, state->positions[place], gains))
        {
            for (unsigned int line = at; line < (at + count); line += 1u)
            {
                right[line] = left[line] * gains[1];
                left[line] = left[line] * gains[0];
            }
        }
        else if (middled)
        {
            mp3_middle_turned(left + at, right + at, count);
        }
        at += count;
    }
}

// ---- the transform -------------------------------------------------------------------------------------------------

// The lines of the short windows from `lines` on, each window after the other, turned into threes of the same line
static void mp3_short_ordered(Mp3State *state, float *lines, const unsigned char *bands)
{
    float *order = state->order;
    const float *from = lines;
    for (unsigned int place = 0u; bands[place] != 0u; place += 3u)
    {
        const unsigned int count = bands[place];
        for (unsigned int line = 0u; line < count; line += 1u)
        {
            for (unsigned int window = 0u; window < 3u; window += 1u)
            {
                order[(3u * line) + window] = from[(window * count) + line];
            }
        }
        from += 3u * count;
        order += 3u * count;
    }
    // the lines of the bands lie inside a granule
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lines, .src = state->order,
               .bytes = (embed_word)(from - lines) * EMBED_SIZEOF(float));
}

// the eight butterflies between each two of the first `bands` bands
static void mp3_bands_joined(float *lines, unsigned int bands)
{
    static const float s_same[8] = {0.857492925712f, 0.881741997318f, 0.949628649103f, 0.983314592492f,
                                    0.995517816067f, 0.999160558178f, 0.999899195243f, 0.999993155067f};
    static const float s_other[8] = {0.514495755427f, 0.471731968565f, 0.313377454204f, 0.181913199611f,
                                     0.094574192526f, 0.040965582885f, 0.014198568573f, 0.003699974673f};
    for (unsigned int band = 1u; band < bands; band += 1u)
    {
        float *const edge = lines + (band * MP3_SLOTS);
        for (unsigned int line = 0u; line < 8u; line += 1u)
        {
            const float above = edge[line];
            const float below = edge[-1 - (int)line];
            edge[line] = (above * s_same[line]) - (below * s_other[line]);
            edge[-1 - (int)line] = (above * s_other[line]) + (below * s_same[line]);
        }
    }
}

// The 18 lines of a band into its 36 samples at `out`, through the transform of a long block with the window `window`
static void mp3_long_turned(const Mp3State *state, const float *lines, unsigned int window, float *out)
{
    for (unsigned int line = 0u; line < MP3_SLOTS; line += 1u)
    {
        const float size = lines[line];
        const float *const row = state->longs[window][line];
        for (unsigned int slot = 0u; slot < (2u * MP3_SLOTS); slot += 1u)
        {
            out[slot] += size * row[slot];
        }
    }
}

// The 18 lines of a band as three short blocks into its 36 samples at `out`. The blocks start at the slots 6, 12 and 18
static void mp3_short_turned(const Mp3State *state, const float *lines, float *out)
{
    for (unsigned int line = 0u; line < MP3_SLOTS; line += 1u)
    {
        const unsigned int window = line % 3u;
        const float *const row = state->shorts[line / 3u];
        float *const block = out + (MP3_WINDOW_SHORT * (window + 1u));
        for (unsigned int slot = 0u; slot < (2u * MP3_WINDOW_SHORT); slot += 1u)
        {
            block[slot] += lines[line] * row[slot];
        }
    }
}

// The lines of the channel into the samples of its bands. The first half of each band adds to the second half of the
// granule before. An odd band has its odd samples with the other sign
static void mp3_bands_turned(Mp3State *state, const Mp3Side *side, unsigned int channel, unsigned int long_bands)
{
    for (unsigned int band = 0u; band < MP3_BANDS; band += 1u)
    {
        float *const lines = state->lines[channel] + (band * MP3_SLOTS);
        float *const half = state->halves[channel] + (band * MP3_SLOTS);
        float out[2u * MP3_SLOTS] = {0.0f};
        // the long bands of a mixed block take the window of a long block
        const unsigned int window = (band < long_bands) ? 0u : side->block;
        if (window == MP3_SHORT)
        {
            mp3_short_turned(state, lines, out);
        }
        else
        {
            mp3_long_turned(state, lines, window, out);
        }
        for (unsigned int slot = 0u; slot < MP3_SLOTS; slot += 1u)
        {
            const float sum = out[slot] + half[slot];
            lines[slot] = ((band & slot & 1u) != 0u) ? -sum : sum;
            half[slot] = out[MP3_SLOTS + slot];
        }
    }
}

// ---- the synthesis -------------------------------------------------------------------------------------------------

// The 32 samples of sound for the slot `slot` of the bands of the channel `channel`, into `out`, at the place of the
// ring that this slot takes. The ring has 16 parts of 64 values, and the newest part is at that place
static void mp3_slot_sounded(Mp3State *state, unsigned int channel, unsigned int slot, unsigned int place, float *out)
{
    float *const ring = state->ring[channel];
    float *const newest = ring + (place * 2u * MP3_BANDS);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = newest, .val = 0, .bytes = 2u * MP3_BANDS * EMBED_SIZEOF(float));
    for (unsigned int band = 0u; band < MP3_BANDS; band += 1u)
    {
        const float size = state->lines[channel][(band * MP3_SLOTS) + slot];
        const float *const row = state->matrix[band];
        for (unsigned int value = 0u; value < (2u * MP3_BANDS); value += 1u)
        {
            newest[value] += size * row[value];
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .val = 0, .bytes = MP3_BANDS * EMBED_SIZEOF(float));
    for (unsigned int part = 0u; part < 16u; part += 1u)
    {
        // each odd part gives its second half, and each even part its first one
        const float *const from =
            ring + (((place + part) & 15u) * 2u * MP3_BANDS) + (((part & 1u) != 0u) ? MP3_BANDS : 0u);
        const float *const window = state->window + (part * MP3_BANDS);
        for (unsigned int sample = 0u; sample < MP3_BANDS; sample += 1u)
        {
            out[sample] += from[sample] * window[sample];
        }
    }
}

// a sample of sound as 16 bits, a value past their range as the bound
static embed_i16 mp3_sample(float value)
{
    const float whole = value * 32768.0f;
    // a value that is no number fails both compares, and takes a bound
    const float low = (whole > -32768.0f) ? whole : -32768.0f;
    const float bound = (low < 32767.0f) ? low : 32767.0f;
    // the value lies inside 16 bits, and the cast cuts toward 0
    return (embed_i16)(bound + ((bound < 0.0f) ? -0.5f : 0.5f));
}

// the place in the file of the next sample, and where the samples of the call go
typedef struct
{
    const Mp3Cfg *args;
    unsigned int channels;
    unsigned long long at;
    unsigned long long before;
} Mp3Out;

// The samples of the bands of the granule into the samples of the call. A sample that the encoder added does not go
static void mp3_granule_sounded(Mp3State *state, Mp3Out *out)
{
    for (unsigned int slot = 0u; slot < MP3_SLOTS; slot += 1u)
    {
        state->place = (state->place + 15u) & 15u;
        for (unsigned int channel = 0u; channel < out->channels; channel += 1u)
        {
            float sound[MP3_BANDS];
            mp3_slot_sounded(state, channel, slot, state->place, sound);
            for (unsigned int sample = 0u; sample < MP3_BANDS; sample += 1u)
            {
                const unsigned long long own = out->at + sample;
                if ((own >= out->before) && ((own - out->before) < out->args->count))
                {
                    out->args->samples[((own - out->before) * out->channels) + channel] = mp3_sample(sound[sample]);
                }
            }
        }
        out->at += MP3_BANDS;
    }
}

// ---- the frames ----------------------------------------------------------------------------------------------------

// the tables of `state` worked out, and the rest at 0
static void mp3_state_begun(Mp3State *state)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state, .val = 0, .bytes = EMBED_SIZEOF(*state));
    for (unsigned int value = 0u; value < MP3_POWERS; value += 1u)
    {
        state->powers[value] = (float)value * arith_cbrt_f32((float)value);
    }
    for (unsigned int slot = 0u; slot < (2u * MP3_SLOTS); slot += 1u)
    {
        const double half = (double)slot + 0.5;
        const float wide = (float)arith_sin((MP3_PI / 36.0) * half);
        // the slope of a short block, which the start block goes down and the stop block goes up
        const float falls = (slot < 18u)   ? wide
                            : (slot < 24u) ? 1.0f
                            : (slot < 30u) ? (float)arith_sin((MP3_PI / 12.0) * (half - 18.0))
                                           : 0.0f;
        const float climbs = (slot < 6u)    ? 0.0f
                             : (slot < 12u) ? (float)arith_sin((MP3_PI / 12.0) * (half - 6.0))
                             : (slot < 18u) ? 1.0f
                                            : wide;
        for (unsigned int line = 0u; line < MP3_SLOTS; line += 1u)
        {
            const float wave = (float)arith_cos((MP3_PI / 72.0) * (double)(((2u * slot) + 19u) * ((2u * line) + 1u)));
            state->longs[0][line][slot] = wave * wide;
            state->longs[1][line][slot] = wave * falls;
            state->longs[3][line][slot] = wave * climbs;
        }
    }
    for (unsigned int slot = 0u; slot < (2u * MP3_WINDOW_SHORT); slot += 1u)
    {
        for (unsigned int line = 0u; line < MP3_WINDOW_SHORT; line += 1u)
        {
            state->shorts[line][slot] =
                (float)(arith_sin((MP3_PI / 12.0) * ((double)slot + 0.5)) *
                        arith_cos((MP3_PI / 24.0) * (double)(((2u * slot) + 7u) * ((2u * line) + 1u))));
        }
    }
    for (unsigned int value = 0u; value < (2u * MP3_BANDS); value += 1u)
    {
        for (unsigned int band = 0u; band < MP3_BANDS; band += 1u)
        {
            state->matrix[band][value] =
                (float)arith_cos((MP3_PI / 64.0) * (double)((16u + value) * ((2u * band) + 1u)));
        }
    }
    for (unsigned int at = 0u; at < (16u * MP3_BANDS); at += 1u)
    {
        // the second half of the window is the first one backward, with the other sign but at each multiple of 64
        const int first = at <= 256u;
        const float value = (float)s_mp3_window[first ? at : (512u - at)] / 65536.0f;
        state->window[at] = (first || ((at & 63u) == 0u)) ? value : -value;
    }
}

// The main data of the frame at `frame` put after the bytes that stay from the frames before, and its first bit into
// `bits`. 1, or 0 where the frames before do not have the `before` bytes that it starts in
static int mp3_main_taken(Mp3State *state, const unsigned char *frame, const Mp3Head *head, unsigned int before,
                          Mp3Bits *bits)
{
    const unsigned int from = head->head + mp3_side_bytes(head);
    const unsigned int own = head->bytes - from;
    const unsigned int start = state->held - ((before < state->held) ? before : state->held);
    const int whole = before <= state->held;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = state->main + state->held, .src = frame + from, .bytes = own);
    const unsigned int end = state->held + own;
    // a code can look past the last byte, at zeros
    EMBED_CALL(memor.set, MemoriaCfg, .dst = state->main + end, .val = 0, .bytes = MP3_PAST_BYTES);
    *bits = (Mp3Bits){.text = state->main, .at = start * 8u, .end = end * 8u};
    return whole;
}

// the last bytes of the main data, which stay for the next frame
static void mp3_main_held(Mp3State *state, const Mp3Bits *bits)
{
    const unsigned int end = bits->end / 8u;
    const unsigned int held = (end < MP3_HELD_BYTES) ? end : MP3_HELD_BYTES;
    EMBED_CALL(memor.move_down, MemoriaCfg, .dst = state->main, .src = state->main + (end - held), .bytes = held);
    state->held = held;
}

// the lines of a granule of both channels from their codes, and joint stereo on them
static void mp3_granule_read(Mp3State *state, const Mp3Head *head, const Mp3Side sides[MP3_CHANNELS], Mp3Bits *bits)
{
    for (unsigned int channel = 0u; channel < head->channels; channel += 1u)
    {
        const unsigned int end = bits->at + sides[channel].bits;
        const unsigned int bound = (end < bits->end) ? end : bits->end;
        mp3_factors_read(state, bits, head, &sides[channel], channel);
        mp3_lines_read(state, bits, &sides[channel], channel, bound);
        bits->at = bound;
    }
    if ((head->joint & 1u) != 0u)
    {
        mp3_intensity_turned(state, head, &sides[1]);
    }
    else if ((head->joint & 2u) != 0u)
    {
        mp3_middle_turned(state->lines[0], state->lines[1], MP3_LINES);
    }
}

// the lines of a granule turned into the samples of the bands
static void mp3_granule_turned(Mp3State *state, const Mp3Head *head, const Mp3Side sides[MP3_CHANNELS])
{
    for (unsigned int channel = 0u; channel < head->channels; channel += 1u)
    {
        const Mp3Side *const side = &sides[channel];
        // the long part of a mixed block has 36 lines, and 72 at the rate of 8000
        const unsigned int wide = (head->row == 1u) ? 4u : 2u;
        const unsigned int long_bands = (side->mixed != 0u) ? wide : 0u;
        const int shorts = side->block == MP3_SHORT;
        if (shorts)
        {
            mp3_short_ordered(state, state->lines[channel] + (long_bands * MP3_SLOTS), side->bands + side->long_bands);
        }
        mp3_bands_joined(state->lines[channel], shorts ? long_bands : MP3_BANDS);
        mp3_bands_turned(state, side, channel, long_bands);
    }
}

unsigned int mp3_read(const Mp3Cfg *args)
{
    Mp3Walk walk;
    if (!mp3_walked(args, &walk))
    {
        return MP3_NOT;
    }
    Mp3State *const state = (Mp3State *)args->cell;
    mp3_state_begun(state);
    Mp3Out out = {.args = args, .channels = walk.head.channels, .before = walk.before};
    const unsigned int granules = (walk.head.version == 0u) ? 2u : 1u;
    Mp3Head head;
    for (unsigned int at = mp3_frame_found(args, walk.first, &walk.head, &head); at < args->length;
         at = mp3_frame_found(args, at + head.bytes, &walk.head, &head))
    {
        const unsigned char *const frame = args->text + at;
        Mp3Side sides[MP3_GRANULES][MP3_CHANNELS];
        unsigned int before = 0u;
        // a read of the side information looks 4 bytes past its last bit at most, and the copy has that room
        unsigned char side_bytes[48] = {0u};
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side_bytes, .src = frame + head.head, .bytes = mp3_side_bytes(&head));
        Mp3Bits side_bits = {.text = side_bytes, .end = mp3_side_bytes(&head) * 8u};
        const int sided = mp3_sides_read(&side_bits, &head, sides, &before);
        Mp3Bits bits;
        const int whole = mp3_main_taken(state, frame, &head, before, &bits) && sided;
        for (unsigned int granule = 0u; granule < granules; granule += 1u)
        {
            if (whole)
            {
                mp3_granule_read(state, &head, sides[granule], &bits);
                mp3_granule_turned(state, &head, sides[granule]);
            }
            else
            {
                EMBED_CALL(memor.set, MemoriaCfg, .dst = state->lines, .val = 0, .bytes = EMBED_SIZEOF(state->lines));
            }
            mp3_granule_sounded(state, &out);
        }
        mp3_main_held(state, &bits);
    }
    return MP3_READ;
}
