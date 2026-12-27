// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gif.c: the write of a GIF file. The ground first makes each pixel of a frame opaque or empty. The opaque colors then
// start in one box. Each step cuts the box whose cut takes the most error away. The steps end where the palette is
// full or each box holds one color. Each box gives the mean of its colors to the palette.
//
// The cuts are a tree, and a color finds its box down that tree. The indexes of the pixels go through LZW into the
// file. One cell of this call holds the tree, the codes and the pixels.
//
// A quality above the default moves each color of the palette to the mean of the pixels that are nearest to it. A pixel
// then takes the nearest color, and not that of its box
#include "gif.h"

#include "../../graphics/raster/raster_over.h"
#include "../../platform/platform_pool.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

// the codes of LZW, the most bits of a code, and the values of a byte
#define GIF_CODES 4096u
#define GIF_CODE_BITS 12u
#define GIF_BYTE_VALUES 256u
// the boxes of a full palette with the boxes that the cuts took apart
#define GIF_BOXES ((2u * GIF_COLORS_MAX) - 1u)
// the channels of a color
#define GIF_CHANNELS 3u
// The bytes of a frame round its data. They are the control block, the descriptor and the palette, then the size of
// the first codes and the end of the data
#define GIF_CONTROL_BYTES 8ULL
#define GIF_DESCRIPTOR_BYTES 10ULL
#define GIF_AROUND (GIF_CONTROL_BYTES + GIF_DESCRIPTOR_BYTES + (GIF_CHANNELS * GIF_COLORS_MAX) + 2ULL)
// the data bytes of a full block
#define GIF_BLOCK 255ULL
// The least pixels between two clear codes. A table of 256 colors has room for 3838 codes after them
#define GIF_CLEAR_LEAST 3000ULL
// the sum of the shares of an error, in sixteenths, at the full strength
#define GIF_SHARES (16 * (int)GIF_DITHER_FULL)
// the alpha from which a pixel is opaque
#define GIF_ALPHA_HALF 128

// the passes of the means at the most quality, and those at the step under it
#define GIF_PASSES_MOST 6u
#define GIF_PASSES 2u

// the pixels from one color of the palette's work to the next, for each quality from 1. No step divides a row evenly
static const unsigned char s_steps[GIF_QUALITY_MOST] = {17u, 13u, 11u, 7u, 5u, 3u, 2u, 1u, 1u, 1u};
// the places of a square of 8 by 8 in the order that spreads them
static const unsigned char s_pattern[64] = {
    0u,  32u, 8u,  40u, 2u,  34u, 10u, 42u, 48u, 16u, 56u, 24u, 50u, 18u, 58u, 26u, 12u, 44u, 4u,  36u, 14u, 46u,
    6u,  38u, 60u, 28u, 52u, 20u, 62u, 30u, 54u, 22u, 3u,  35u, 11u, 43u, 1u,  33u, 9u,  41u, 51u, 19u, 59u, 27u,
    49u, 17u, 57u, 25u, 15u, 47u, 7u,  39u, 13u, 45u, 5u,  37u, 63u, 31u, 55u, 23u, 61u, 29u, 53u, 21u};

// the version of the format, and the block that says how many times the frames repeat
static const unsigned char s_version[6] = {'G', 'I', 'F', '8', '9', 'a'};
static const unsigned char s_repeat[19] = {0x21u, 0xffu, 11u, 'N', 'E', 'T', 'S', 'C', 'A', 'P',
                                           'E',   '2',   '.', '0', 3u,  1u,  0u,  0u,  0u};

// A box of the colors from `first` on, `count` of them. `gain` is the error that its best cut takes away, 0 where the
// box holds one color or has its cut. The cut is on the channel `axis`, after the value `cut`. The two boxes of a cut
// stand at `below` and after it. `below` is 0 for a box with no cut, and `entry` is then its place in the palette
typedef struct
{
    unsigned long long first;
    unsigned long long count;
    unsigned long long gain;
    unsigned int axis;
    unsigned int cut;
    unsigned int below;
    unsigned int entry;
} GifBox;

// The work of a frame: the boxes, the palette, and the codes of LZW. `refined` is 1 where the colors of the palette
// left the means of their boxes, and `channels` then has each channel of the palette. `next` gives the code of a string
// from the code of its start and its last byte, 0 where none is. `links` holds the place in `next` of each code, for
// the clear
typedef struct
{
    GifBox boxes[GIF_BOXES];
    Color palette[GIF_COLORS_MAX];
    unsigned int links[GIF_CODES];
    int channels[GIF_CHANNELS][GIF_COLORS_MAX];
    unsigned int refined;
    unsigned int palette_count;
    unsigned int boxes_count;
    unsigned short next[GIF_CODES * GIF_BYTE_VALUES];
} GifWork;

// The data of a frame as it goes out. It holds the place of the next byte and the place of the size of the open block.
// It also holds the bits that wait for a whole byte
typedef struct
{
    unsigned char *out;
    unsigned long long at;
    unsigned long long block;
    unsigned int bits;
    unsigned int held;
} GifData;

// whether the size of a frame is one that the write takes
static int gif_size_taken(const GifCfg *args)
{
    return (args->width != 0u) && (args->height != 0u) && (args->width <= GIF_SIDE_MAX) &&
           (args->height <= GIF_SIDE_MAX);
}

// `value` put at `out` in two bytes, the low byte first
static void gif_word_put(unsigned char *out, unsigned int value)
{
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out, .val = value, .width = MMGR_ENDIAN_16);
}

unsigned int gif_head(const GifCfg *args)
{
    if (!gif_size_taken(args))
    {
        return GIF_RANGE;
    }
    if (args->room < GIF_HEAD_BYTES)
    {
        return GIF_LARGE;
    }
    unsigned char *const out = args->out;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = s_version, .bytes = EMBED_SIZEOF(s_version));
    gif_word_put(out + 6u, args->width);
    gif_word_put(out + 8u, args->height);
    // eight bits a channel, with no palette of the whole file
    out[10] = 0x70u;
    out[11] = 0u;
    out[12] = 0u;
    unsigned long long size = 13ULL;
    if (args->forever)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + size, .src = s_repeat, .bytes = EMBED_SIZEOF(s_repeat));
        size += EMBED_SIZEOF(s_repeat);
    }
    *args->size_out = size;
    return GIF_WRITTEN;
}

unsigned int gif_end(const GifCfg *args)
{
    if (args->room < GIF_END_BYTES)
    {
        return GIF_LARGE;
    }
    args->out[0] = 0x3bu;
    *args->size_out = GIF_END_BYTES;
    return GIF_WRITTEN;
}

unsigned long long gif_frame_bound(const GifCfg *args)
{
    if (!gif_size_taken(args))
    {
        return 0ULL;
    }
    // a code for each pixel at most, then the clear codes, the end code and the first clear code
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    const unsigned long long codes = pixels + (pixels / GIF_CLEAR_LEAST) + 3ULL;
    const unsigned long long bytes = ((codes * GIF_CODE_BITS) + 7ULL) / 8ULL;
    return GIF_AROUND + bytes + (bytes / GIF_BLOCK) + 1ULL;
}

// the channel `axis` of a color, 0 for blue, 1 for green and 2 for red
EMBED_INLINE unsigned int gif_channel(Color color, unsigned int axis)
{
    return (color >> (8u * axis)) & 0xffu;
}

// `value` between 0 and 255
EMBED_INLINE int gif_byte_held(int value)
{
    return (value < 0) ? 0 : ((value > 255) ? 255 : value);
}

// The error `error` of the pixel at column `x` shared with the pixels after it, as Floyd and Steinberg share it. A row
// of errors has one place before its first pixel and one after its last
EMBED_INLINE void gif_error_shared(int *here, int *below, unsigned int x, int error)
{
    here[x + 2u] += 7 * error;
    below[x] += 3 * error;
    below[x + 1u] += 5 * error;
    below[x + 2u] += error;
}

// The cover of a premultiplied color: its alpha, or its largest channel where that is more. An additive light has no
// alpha, and it thus covers by its strength
EMBED_INLINE unsigned int gif_cover(Color color)
{
    unsigned int cover = ALPHA_OF(color);
    for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
    {
        const unsigned int value = gif_channel(color, axis);
        cover = (value > cover) ? value : cover;
    }
    return cover;
}

// The cover `cover` in the range of the option `option`, from 0 to 255
EMBED_INLINE int gif_alpha_ranged(unsigned int cover, unsigned int option)
{
    // half of the distance from the middle, the distance, or twice as much, each far inside an int
    const int apart = ((int)cover - GIF_ALPHA_HALF) * 2;
    const int ranged =
        (option == GIF_ALPHA_COMPRESS) ? (apart / 4) : ((option == GIF_ALPHA_EXPAND) ? apart : (apart / 2));
    return gif_byte_held(GIF_ALPHA_HALF + ranged);
}

// What the pattern or the noise adds to the alpha of the pixel `x`, `y`, from -128 to 127
EMBED_INLINE int gif_alpha_added(unsigned int type, unsigned int x, unsigned int y)
{
    // The products wrap, and each bit of the two places goes into the low byte
    unsigned int mixed = (x * 0x9e3779b1u) ^ (y * 0x85ebca77u);
    mixed = (mixed ^ (mixed >> 15u)) * 0xc2b2ae3du;
    mixed ^= mixed >> 13u;
    // a place of the pattern is below 64, and a byte below 256
    const int pattern = (4 * (int)s_pattern[((y % 8u) * 8u) + (x % 8u)]) - 126;
    return (type == GIF_ALPHA_NOISE) ? ((int)(mixed & 0xffu) - 128) : pattern;
}

// Each pixel of the raster into `taken`: opaque, or 0 for an empty one. `errors` holds two rows of errors of the alpha,
// and they start clear
static void gif_pixels_taken(const GifCfg *args, Color *taken, int *errors)
{
    const unsigned int width = args->width;
    const int strength = (int)args->alpha_dither;
    const int diffused = args->alpha_type == GIF_ALPHA_DIFFUSION;
    int *here = errors;
    int *below = errors + width + 2u;
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const row = &args->raster->pixels[(unsigned long long)y * width];
        Color *const out = &taken[(unsigned long long)y * width];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const Color color = (ALPHA_OF(row[x]) < args->alpha_threshold) ? 0u : row[x];
            if (args->ground_kind == GIF_GROUND_FULL)
            {
                out[x] = raster_over(color, args->ground);
                continue;
            }
            if ((color == 0u) || (args->ground_kind == GIF_GROUND_MATTE))
            {
                out[x] = (color == 0u) ? 0u : raster_over(color, args->ground);
                continue;
            }
            const unsigned int cover = gif_cover(color);
            const int added = diffused ? ((here[x + 1u] * strength) / GIF_SHARES)
                                       : ((gif_alpha_added(args->alpha_type, x, y) * strength) / (int)GIF_DITHER_FULL);
            const int wanted = gif_alpha_ranged(cover, args->alpha_option) + added;
            const int opaque = (cover == 255u) || (wanted >= GIF_ALPHA_HALF);
            if (diffused && (strength != 0) && (cover != 255u))
            {
                gif_error_shared(here, below, x, gif_byte_held(wanted) - (opaque ? 255 : 0));
            }
            // each channel is at most the cover, and thus its quotient is at most 255
            out[x] = opaque ? FORMATS_RGB((RED_OF(color) * 255u) / cover, (GREEN_OF(color) * 255u) / cover,
                                          (BLUE_OF(color) * 255u) / cover)
                            : 0u;
        }
        int *const read = here;
        here = below;
        below = read;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = below, .val = 0,
                   .bytes = ((embed_word)width + 2u) * EMBED_SIZEOF(int));
    }
}

// The best cut of the box `box` of `colors`, with its gain. The gain is the square error that two means in place of one
// take away. It comes from the count of each side and the distance of their means. A cut between two values always has
// a gain
static void gif_box_measured(const Color *colors, GifBox *box)
{
    unsigned int counts[GIF_CHANNELS][GIF_BYTE_VALUES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = counts, .val = 0, .bytes = EMBED_SIZEOF(counts));
    for (unsigned long long at = 0ULL; at < box->count; at += 1ULL)
    {
        const Color color = colors[box->first + at];
        counts[0][gif_channel(color, 0u)] += 1u;
        counts[1][gif_channel(color, 1u)] += 1u;
        counts[2][gif_channel(color, 2u)] += 1u;
    }
    box->gain = 0ULL;
    for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
    {
        unsigned long long sum = 0ULL;
        for (unsigned int value = 0u; value < GIF_BYTE_VALUES; value += 1u)
        {
            sum += (unsigned long long)value * counts[axis][value];
        }
        unsigned long long low = 0ULL;
        unsigned long long low_sum = 0ULL;
        for (unsigned int cut = 0u; cut < (GIF_BYTE_VALUES - 1u); cut += 1u)
        {
            low += counts[axis][cut];
            low_sum += (unsigned long long)cut * counts[axis][cut];
            const unsigned long long high = box->count - low;
            if ((counts[axis][cut] == 0u) || (high == 0ULL))
            {
                continue;
            }
            // The means have 8 bits after the point. A frame has 2^28 pixels at most, thus the weight is below 2^31 and
            // the gain is below 2^63
            const unsigned long long apart = (((sum - low_sum) << 8u) / high) - ((low_sum << 8u) / low);
            const unsigned long long gain = (((low * high) << 4u) / box->count) * apart * apart;
            if (gain > box->gain)
            {
                box->gain = gain;
                box->axis = axis;
                box->cut = cut;
            }
        }
    }
}

// the box `at` cut in two, its colors put on their sides of the cut
static void gif_box_cut(GifWork *work, Color *colors, unsigned int at)
{
    GifBox *const box = &work->boxes[at];
    unsigned long long low = box->first;
    unsigned long long high = box->first + box->count;
    while (low < high)
    {
        const Color color = colors[low];
        if (gif_channel(color, box->axis) <= box->cut)
        {
            low += 1ULL;
            continue;
        }
        high -= 1ULL;
        colors[low] = colors[high];
        colors[high] = color;
    }
    box->below = work->boxes_count;
    box->gain = 0ULL;
    const unsigned long long low_count = low - box->first;
    work->boxes[box->below] = (GifBox){.first = box->first, .count = low_count};
    work->boxes[box->below + 1u] = (GifBox){.first = low, .count = box->count - low_count};
    work->boxes_count += 2u;
    gif_box_measured(colors, &work->boxes[box->below]);
    gif_box_measured(colors, &work->boxes[box->below + 1u]);
}

// The palette of the `count` colors at `colors`, `most` colors at most. The colors change their order
static void gif_palette_made(GifWork *work, Color *colors, unsigned long long count, unsigned int most)
{
    work->palette_count = 0u;
    work->boxes_count = 1u;
    work->boxes[0] = (GifBox){.count = count};
    if (count == 0ULL)
    {
        return;
    }
    gif_box_measured(colors, &work->boxes[0]);
    for (unsigned int made = 1u; made < most; made += 1u)
    {
        unsigned int best = 0u;
        for (unsigned int at = 1u; at < work->boxes_count; at += 1u)
        {
            best = (work->boxes[at].gain > work->boxes[best].gain) ? at : best;
        }
        if (work->boxes[best].gain == 0ULL)
        {
            break;
        }
        gif_box_cut(work, colors, best);
    }
    for (unsigned int at = 0u; at < work->boxes_count; at += 1u)
    {
        GifBox *const box = &work->boxes[at];
        if (box->below != 0u)
        {
            continue;
        }
        unsigned long long sums[GIF_CHANNELS] = {0ULL, 0ULL, 0ULL};
        for (unsigned long long color = 0ULL; color < box->count; color += 1ULL)
        {
            for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
            {
                sums[axis] += gif_channel(colors[box->first + color], axis);
            }
        }
        const unsigned long long half = box->count / 2ULL;
        box->entry = work->palette_count;
        // each mean is at most 255
        work->palette[box->entry] =
            FORMATS_RGB((unsigned int)((sums[2] + half) / box->count), (unsigned int)((sums[1] + half) / box->count),
                        (unsigned int)((sums[0] + half) / box->count));
        work->palette_count += 1u;
    }
}

// the place in the palette of the color nearest to `color`, the first of two as near
static unsigned int gif_entry_near(const GifWork *work, Color color)
{
    int apart[GIF_COLORS_MAX];
    // a channel is a byte, and three squares of a difference fit an int
    const int blue = (int)gif_channel(color, 0u);
    const int green = (int)gif_channel(color, 1u);
    const int red = (int)gif_channel(color, 2u);
    for (unsigned int entry = 0u; entry < GIF_COLORS_MAX; entry += 1u)
    {
        const int one = work->channels[0][entry] - blue;
        const int two = work->channels[1][entry] - green;
        const int three = work->channels[2][entry] - red;
        apart[entry] = (one * one) + (two * two) + (three * three);
    }
    unsigned int best = 0u;
    for (unsigned int entry = 1u; entry < work->palette_count; entry += 1u)
    {
        best = (apart[entry] < apart[best]) ? entry : best;
    }
    return best;
}

// the channels of the palette from its colors
static void gif_channels_put(GifWork *work)
{
    for (unsigned int entry = 0u; entry < work->palette_count; entry += 1u)
    {
        for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
        {
            // a channel is a byte
            work->channels[axis][entry] = (int)gif_channel(work->palette[entry], axis);
        }
    }
}

// Each color of the palette moved to the mean of the colors that are nearest to it, `passes` times. A pass never adds
// to the error. A color of the palette with no such color stays
static void gif_palette_refined(GifWork *work, const Color *colors, unsigned long long count, unsigned int passes)
{
    gif_channels_put(work);
    for (unsigned int pass = 0u; pass < passes; pass += 1u)
    {
        unsigned long long sums[GIF_CHANNELS + 1u][GIF_COLORS_MAX];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = sums, .val = 0, .bytes = EMBED_SIZEOF(sums));
        Color before = 0u;
        unsigned int entry = 0u;
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            // an opaque color is not 0, and thus the first one finds its place
            entry = (colors[at] == before) ? entry : gif_entry_near(work, colors[at]);
            before = colors[at];
            for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
            {
                sums[axis][entry] += gif_channel(before, axis);
            }
            sums[GIF_CHANNELS][entry] += 1ULL;
        }
        for (unsigned int place = 0u; place < work->palette_count; place += 1u)
        {
            const unsigned long long held = sums[GIF_CHANNELS][place];
            if (held != 0ULL)
            {
                // each mean is at most 255
                work->palette[place] = FORMATS_RGB((unsigned int)((sums[2][place] + (held / 2ULL)) / held),
                                                   (unsigned int)((sums[1][place] + (held / 2ULL)) / held),
                                                   (unsigned int)((sums[0][place] + (held / 2ULL)) / held));
            }
        }
        gif_channels_put(work);
    }
    work->refined = 1u;
}

// The place in the palette of the box that the color `color` falls into, or of the nearest color of a refined palette
EMBED_INLINE unsigned int gif_entry_of(const GifWork *work, Color color)
{
    if (work->refined != 0u)
    {
        return gif_entry_near(work, color);
    }
    const GifBox *box = &work->boxes[0];
    while (box->below != 0u)
    {
        box = &work->boxes[box->below + ((gif_channel(color, box->axis) > box->cut) ? 1u : 0u)];
    }
    return box->entry;
}

// The index of each pixel of `taken` into `indexes`. An empty pixel takes the index after the palette's last. The error
// of each color goes to the pixels after it at the strength of the dither. `errors` holds two rows of errors of each
// channel, and they start clear
static void gif_indexes_put(const GifCfg *args, const GifWork *work, const Color *taken, unsigned char *indexes,
                            int *errors)
{
    const unsigned int width = args->width;
    const unsigned int row_errors = width + 2u;
    const int strength = (int)args->color_dither;
    int *here = errors;
    int *below = errors + ((embed_word)GIF_CHANNELS * row_errors);
    for (unsigned int y = 0u; y < args->height; y += 1u)
    {
        const Color *const row = &taken[(unsigned long long)y * width];
        unsigned char *const out = &indexes[(unsigned long long)y * width];
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            if (row[x] == 0u)
            {
                // the palette has fewer than 256 colors where a pixel can be empty
                out[x] = (unsigned char)work->palette_count;
                continue;
            }
            if (strength == 0)
            {
                // an entry of the palette is at most 255
                out[x] = (unsigned char)gif_entry_of(work, row[x]);
                continue;
            }
            int wanted[GIF_CHANNELS];
            for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
            {
                // a channel is a byte, and an int holds it
                wanted[axis] =
                    gif_byte_held((int)gif_channel(row[x], axis) +
                                  ((here[((embed_word)axis * row_errors) + x + 1u] * strength) / GIF_SHARES));
            }
            // each channel that the dither wants is 0 to 255
            const unsigned int entry = gif_entry_of(
                work, FORMATS_RGB((unsigned int)wanted[2], (unsigned int)wanted[1], (unsigned int)wanted[0]));
            for (unsigned int axis = 0u; axis < GIF_CHANNELS; axis += 1u)
            {
                const embed_word place = (embed_word)axis * row_errors;
                gif_error_shared(here + place, below + place, x,
                                 wanted[axis] - (int)gif_channel(work->palette[entry], axis));
            }
            out[x] = (unsigned char)entry;
        }
        int *const read = here;
        here = below;
        below = read;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = below, .val = 0,
                   .bytes = (embed_word)GIF_CHANNELS * row_errors * EMBED_SIZEOF(int));
    }
}

// a byte of the data, with the size of its block put where the block is full
EMBED_INLINE void gif_byte_put(GifData *data, unsigned int value)
{
    // the mask keeps a byte
    data->out[data->at] = (unsigned char)(value & 0xffu);
    data->at += 1ULL;
    if ((data->at - data->block) > GIF_BLOCK)
    {
        data->out[data->block] = (unsigned char)GIF_BLOCK;
        data->block = data->at;
        data->at += 1ULL;
    }
}

// the code `code` of `width` bits put after the codes before it, its low bit first
EMBED_INLINE void gif_code_put(GifData *data, unsigned int code, unsigned int width)
{
    // fewer than 8 bits wait, and a code has 12 at most
    data->bits |= code << data->held;
    data->held += width;
    while (data->held >= 8u)
    {
        gif_byte_put(data, data->bits);
        data->bits >>= 8u;
        data->held -= 8u;
    }
}

// The `count` indexes at `indexes` put as LZW codes, from the codes of `first_bits` bits on. Each index is a step of
// the longest string that the table holds. A reader adds each string one code later, and the width of a code follows
// that
static void gif_codes_put(GifWork *work, GifData *data, const unsigned char *indexes, unsigned long long count,
                          unsigned int first_bits)
{
    const unsigned int clear = 1u << first_bits;
    unsigned int width = first_bits + 1u;
    unsigned int last = clear + 1u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = work->next, .val = 0, .bytes = EMBED_SIZEOF(work->next));
    gif_code_put(data, clear, width);
    unsigned int held = indexes[0];
    for (unsigned long long at = 1ULL; at < count; at += 1ULL)
    {
        const unsigned int link = (held * GIF_BYTE_VALUES) + indexes[at];
        const unsigned int found = work->next[link];
        if (found != 0u)
        {
            held = found;
            continue;
        }
        gif_code_put(data, held, width);
        held = indexes[at];
        last += 1u;
        // a code is below 4096
        work->next[link] = (unsigned short)last;
        work->links[last] = link;
        width += (last == (1u << width)) ? 1u : 0u;
        if (last == (GIF_CODES - 1u))
        {
            gif_code_put(data, clear, width);
            for (unsigned int code = clear + 2u; code < GIF_CODES; code += 1u)
            {
                work->next[work->links[code]] = 0u;
            }
            width = first_bits + 1u;
            last = clear + 1u;
        }
    }
    gif_code_put(data, held, width);
    width += ((last + 1u) == (1u << width)) ? 1u : 0u;
    gif_code_put(data, clear + 1u, width);
    if (data->held != 0u)
    {
        gif_byte_put(data, data->bits);
    }
    // The last block takes its size, below 255, and an empty block ends the data. A block with no byte is that end
    const unsigned long long rest = data->at - data->block - 1ULL;
    data->out[data->block] = (unsigned char)rest;
    if (rest != 0ULL)
    {
        data->out[data->at] = 0u;
        data->at += 1ULL;
    }
}

// The control block, the descriptor and the palette of a frame put at `out`. The palette has `1 << bits` places. The
// answer is their bytes
static unsigned long long gif_frame_begun(const GifCfg *args, const GifWork *work, unsigned int bits,
                                          unsigned char *out)
{
    const int empties = args->ground_kind != GIF_GROUND_FULL;
    out[0] = 0x21u;
    out[1] = 0xf9u;
    out[2] = 4u;
    // a frame with empty pixels goes away before the next one, and a full frame stays under it
    out[3] = empties ? 0x09u : 0x04u;
    gif_word_put(out + 4u, args->delay);
    // the palette has fewer than 256 colors where a pixel can be empty
    out[6] = empties ? (unsigned char)work->palette_count : 0u;
    out[7] = 0u;
    unsigned char *const descriptor = out + GIF_CONTROL_BYTES;
    descriptor[0] = 0x2cu;
    gif_word_put(descriptor + 1u, 0u);
    gif_word_put(descriptor + 3u, 0u);
    gif_word_put(descriptor + 5u, args->width);
    gif_word_put(descriptor + 7u, args->height);
    // the bits are 1 to 8
    descriptor[9] = (unsigned char)(0x80u | (bits - 1u));
    unsigned char *const palette = descriptor + GIF_DESCRIPTOR_BYTES;
    const unsigned int places = 1u << bits;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = palette, .val = 0, .bytes = (embed_word)GIF_CHANNELS * places);
    for (unsigned int entry = 0u; entry < work->palette_count; entry += 1u)
    {
        const Color color = work->palette[entry];
        unsigned char *const place = palette + ((embed_word)GIF_CHANNELS * entry);
        // each channel is a byte
        place[0] = (unsigned char)RED_OF(color);
        place[1] = (unsigned char)GREEN_OF(color);
        place[2] = (unsigned char)BLUE_OF(color);
    }
    return GIF_CONTROL_BYTES + GIF_DESCRIPTOR_BYTES + ((unsigned long long)GIF_CHANNELS * places);
}

unsigned int gif_frame(const GifCfg *args)
{
    if (!gif_size_taken(args) || (args->raster->width != args->width) || (args->raster->height != args->height) ||
        (args->colors < GIF_COLORS_MIN) || (args->colors > GIF_COLORS_MAX) || (args->color_dither > GIF_DITHER_FULL) ||
        (args->alpha_dither > GIF_DITHER_FULL) || (args->alpha_threshold > 255u) ||
        (args->alpha_type > GIF_ALPHA_NOISE) || (args->alpha_option > GIF_ALPHA_EXPAND) ||
        (args->quality > GIF_QUALITY_MOST) || (args->ground_kind > GIF_GROUND_FULL) || (args->delay > GIF_DELAY_MAX))
    {
        return GIF_RANGE;
    }
    if (args->room < gif_frame_bound(args))
    {
        return GIF_LARGE;
    }
    // One cell of this call. It holds the work, then the pixels as the ground makes them, then their opaque colors. Two
    // rows of errors of each channel come last. The indexes take the room of the opaque colors after the palette
    const unsigned long long pixels = (unsigned long long)args->width * args->height;
    const unsigned long long errors_bytes = 2ULL * GIF_CHANNELS * (args->width + 2ULL) * EMBED_SIZEOF(int);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(GifWork) + (2ULL * pixels * EMBED_SIZEOF(Color)) + errors_bytes, args->owner);
    if (cell == EMBED_NULL)
    {
        return GIF_NO_CELL;
    }
    // Explicit casts read each part of the cell as what it holds, and each part starts on a step of its type
    GifWork *const work = (GifWork *)(void *)cell;
    Color *const taken = (Color *)(void *)(cell + EMBED_SIZEOF(GifWork));
    Color *const colors = taken + pixels;
    int *const errors = (int *)(void *)(colors + pixels);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = errors, .val = 0, .bytes = errors_bytes);
    gif_pixels_taken(args, taken, errors);
    const unsigned int quality = (args->quality != 0u) ? args->quality : GIF_QUALITY_DEFAULT;
    unsigned long long opaque = 0ULL;
    for (unsigned long long at = 0ULL; at < pixels; at += s_steps[quality - 1u])
    {
        // a pixel that is empty leaves its place to the next one
        colors[opaque] = taken[at];
        opaque += (taken[at] != 0u) ? 1ULL : 0ULL;
    }
    const unsigned int empty = (args->ground_kind == GIF_GROUND_FULL) ? 0u : 1u;
    gif_palette_made(work, colors, opaque, args->colors - empty);
    work->refined = 0u;
    // a palette below its most colors has each color exactly
    if ((quality > GIF_QUALITY_DEFAULT) && (work->palette_count == (args->colors - empty)))
    {
        gif_palette_refined(work, colors, opaque, (quality == GIF_QUALITY_MOST) ? GIF_PASSES_MOST : GIF_PASSES);
    }
    unsigned char *const indexes = (unsigned char *)colors;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = errors, .val = 0, .bytes = errors_bytes);
    gif_indexes_put(args, work, taken, indexes, errors);
    for (unsigned long long at = 0ULL; (args->shown != EMBED_NULL) && (at < pixels); at += 1ULL)
    {
        // the index after the palette's last is the empty one
        const unsigned int entry = indexes[at];
        args->shown->pixels[at] = (entry < work->palette_count) ? (work->palette[entry] | 0xff000000u) : 0u;
    }
    unsigned int bits = 1u;
    while ((1u << bits) < (work->palette_count + empty))
    {
        bits += 1u;
    }
    unsigned char *const out = args->out;
    const unsigned long long begun = gif_frame_begun(args, work, bits, out);
    // the format starts its codes at 2 bits or more
    const unsigned int first_bits = (bits < 2u) ? 2u : bits;
    out[begun] = (unsigned char)first_bits;
    GifData data = {.out = out, .at = begun + 2ULL, .block = begun + 1ULL};
    gif_codes_put(work, &data, indexes, pixels, first_bits);
    *args->size_out = data.at;
    g_platform_guard->buf_release(cell, args->owner);
    return GIF_WRITTEN;
}
