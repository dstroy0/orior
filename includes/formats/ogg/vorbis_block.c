// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_block.c: the blocks of a Vorbis stream (vorbis_internal.h). A block goes through these steps:
// - The floor of each channel gives the places of its curve.
// - The residues give the lines, and the couples of channels turn back into their two channels.
// - Each line takes the height of the curve.
// - The inverse transform gives the samples, and the window lowers both ends.
// - The first half adds to the second half of the block before
#include "../../base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "vorbis_internal.h"

#define VORBIS_PI 3.14159265358979323846
// the natural logarithm of the first step of a floor, 1.0649863e-07. The steps go up to 1 by one factor
#define VORBIS_STEP_FIRST (-16.05505230)

void vorbis_work_begun(const VorbisSetup *setup, VorbisWork *work)
{
    for (unsigned int size = 0u; size < 2u; size += 1u)
    {
        const unsigned int lines = setup->block[size] / 2u;
        for (unsigned int at = 0u; at < lines; at += 1u)
        {
            const double wave = arith_sin((VORBIS_PI / (2.0 * (double)lines)) * ((double)at + 0.5));
            work->slope[size][at] = (float)arith_sin((VORBIS_PI / 2.0) * wave * wave);
        }
        for (unsigned int at = 0u; at < (lines / 2u); at += 1u)
        {
            const double before = (VORBIS_PI / (double)lines) * ((double)at + 0.25);
            const double after = (VORBIS_PI / (double)lines) * (double)at;
            work->before[size][at][0] = (float)arith_cos(before);
            work->before[size][at][1] = -(float)arith_sin(before);
            work->after[size][at][0] = (float)arith_cos(after);
            work->after[size][at][1] = -(float)arith_sin(after);
        }
    }
    for (unsigned int at = 0u; at < (VORBIS_LINES / 2u); at += 1u)
    {
        const double turn = (4.0 * VORBIS_PI / (double)VORBIS_LINES) * (double)at;
        work->turns[at][0] = (float)arith_cos(turn);
        work->turns[at][1] = -(float)arith_sin(turn);
    }
    for (unsigned int at = 0u; at < 256u; at += 1u)
    {
        work->steps[at] = arith_exp_f32((float)(VORBIS_STEP_FIRST * (double)(255u - at) / 255.0));
    }
    work->half = 0u;
}

int vorbis_head_read(const VorbisSetup *setup, VorbisBits *bits, VorbisHead *head)
{
    // the first bit of a packet of sound is 0
    const unsigned int kind = vorbis_taken(bits, 1u);
    head->mode = vorbis_taken(bits, vorbis_width(setup->modes - 1u));
    if ((kind != 0u) || (head->mode >= setup->modes) || (bits->at > bits->end))
    {
        return 0;
    }
    // a long block says the sizes of the blocks at its two sides, and a short one meets each as a short one
    const unsigned int is_long = setup->mode[head->mode].is_long;
    head->size = setup->block[is_long];
    head->left = (is_long != 0u) ? vorbis_taken(bits, 1u) : 0u;
    head->right = (is_long != 0u) ? vorbis_taken(bits, 1u) : 0u;
    return bits->at <= bits->end;
}

// The next code of `book`, as its place in the order of the codes, or VORBIS_NONE at the end of the packet
static unsigned int vorbis_code_next(VorbisBits *bits, const VorbisBook *book)
{
    const unsigned long long peek = vorbis_peek(bits);
    // the mask leaves the bits of the look
    unsigned int own = book->fast[(unsigned int)(peek & (VORBIS_FAST - 1u))];
    if ((own == VORBIS_NONE) && (book->used != 0u))
    {
        // The last code that is not past the bits, with the first bit highest. A code has 32 bits at most
        const unsigned int turned = vorbis_reversed((unsigned int)(peek & 0xffffffffULL));
        unsigned int from = 0u;
        unsigned int to = book->used;
        while ((to - from) > 1u)
        {
            const unsigned int middle = from + ((to - from) / 2u);

            const int past = book->codes[middle].code > turned;
            from = past ? from : middle;
            to = past ? middle : to;
        }
        own = from;
    }
    if (own == VORBIS_NONE)
    {
        return VORBIS_NONE;
    }
    bits->at += book->codes[own].entry & 255u;
    return (bits->at <= bits->end) ? own : VORBIS_NONE;
}

// ---- the floors ----------------------------------------------------------------------------------------------------

// the height at `place` of the line from the place `below` of the floor to the place `above`
static int vorbis_height(const VorbisFloor *floor, const int *heights, unsigned int below, unsigned int above,
                         unsigned int place)
{
    // a place has 16 bits, and a height is from 0 to 255
    const int rise = heights[above] - heights[below];
    const int run = (int)floor->place[above] - (int)floor->place[below];
    const int size = ((rise < 0) ? -rise : rise) * ((int)place - (int)floor->place[below]);
    const int step = size / run;
    return heights[below] + ((rise < 0) ? -step : step);
}

// The heights of the curve of `floor` from the packet into `heights`. A place that the packet leaves on its line is
// -1. 1, or 0 for a channel with no sound
static int vorbis_floor_taken(const VorbisSetup *setup, VorbisBits *bits, const VorbisFloor *floor, int *heights)
{
    static const int s_ranges[4] = {256, 128, 86, 64};
    if (vorbis_taken(bits, 1u) == 0u)
    {
        return 0;
    }
    const int range = s_ranges[floor->multiplier - 1u];
    // the range is 64 or more
    const unsigned int width = vorbis_width((unsigned int)range - 1u);
    // each height of the packet has 24 bits at most
    int taken[VORBIS_FLOOR_PLACES] = {(int)vorbis_taken(bits, width), 0};
    taken[1] = (int)vorbis_taken(bits, width);
    unsigned int at = 2u;
    for (unsigned int part = 0u; part < floor->parts; part += 1u)
    {
        const unsigned int own = floor->part_class[part];
        const unsigned int width_own = floor->class_bits[own];
        unsigned int choices = 0u;
        if (width_own != 0u)
        {
            const VorbisBook *const book = &setup->book[floor->class_book[own]];
            const unsigned int code = vorbis_code_next(bits, book);
            if (code == VORBIS_NONE)
            {
                return 0;
            }
            choices = book->codes[code].entry >> 8u;
        }
        for (unsigned int place = 0u; place < floor->class_places[own]; place += 1u)
        {
            const unsigned int number = floor->books[own][choices & ((1u << width_own) - 1u)];
            choices >>= width_own;
            if (number != VORBIS_BOOK_NONE)
            {
                const VorbisBook *const book = &setup->book[number];
                const unsigned int code = vorbis_code_next(bits, book);
                if (code == VORBIS_NONE)
                {
                    return 0;
                }
                taken[at] = (int)(book->codes[code].entry >> 8u);
            }
            at += 1u;
        }
    }
    // the places that the packet moves, and the ends of the lines that it moves them from, stay in the curve
    unsigned char moved[VORBIS_FLOOR_PLACES] = {1u, 1u};
    heights[0] = taken[0];
    heights[1] = taken[1];
    for (unsigned int place = 2u; place < floor->count; place += 1u)
    {
        const unsigned int below = floor->below[place];
        const unsigned int above = floor->above[place];
        const int line = vorbis_height(floor, heights, below, above, floor->place[place]);
        const int over = range - line;
        const int room = 2 * ((over < line) ? over : line);
        const int value = taken[place];
        const int odd = (value & 1) != 0;
        // past the room of both sides, the value goes to the side with more room
        const int far = (over > line) ? value : (line - (value - over) - 1);
        const int near = odd ? (line - ((value + 1) / 2)) : (line + (value / 2));
        const int height = (value == 0) ? line : ((value >= room) ? far : near);
        heights[place] = (height < 0) ? 0 : ((height > 255) ? 255 : height);
        moved[place] = (value != 0) ? 1u : 0u;
        moved[below] = (value != 0) ? 1u : moved[below];
        moved[above] = (value != 0) ? 1u : moved[above];
    }
    for (unsigned int place = 0u; place < floor->count; place += 1u)
    {
        heights[place] = (moved[place] != 0u) ? heights[place] : -1;
    }
    return bits->at <= bits->end;
}

// The step of a floor for the height `height`
static float vorbis_step(const VorbisWork *work, int height)
{
    // the bound keeps the height inside the steps
    return work->steps[(unsigned int)((height < 0) ? 0 : ((height > 255) ? 255 : height))];
}

// The `count` lines at `lines` times the curve of `floor` through its heights
static void vorbis_curve_put(const VorbisWork *work, const VorbisFloor *floor, const int *heights, float *lines,
                             unsigned int count)
{
    // the multiplier is from 1 to 4
    const int multiplier = (int)floor->multiplier;
    unsigned int at = 0u;
    int from = heights[0] * multiplier;
    for (unsigned int own = 1u; own < floor->count; own += 1u)
    {
        const unsigned int place = floor->order[own];
        if (heights[place] < 0)
        {
            continue;
        }
        const int to = heights[place] * multiplier;
        const unsigned int end = floor->place[place];
        // the line steps by whole heights, and the rest goes over in turn, as Bresenham has it
        const int run = (int)end - (int)at;
        const int whole = (to - from) / run;
        const int rise = to - from;
        const int rest = ((rise < 0) ? -rise : rise) - (((whole < 0) ? -whole : whole) * run);
        const int turn = (rise < 0) ? -1 : 1;
        int height = from;
        int error = 0;
        for (unsigned int line = at; (line < end) && (line < count); line += 1u)
        {
            lines[line] *= vorbis_step(work, height);
            error += rest;
            const int over = error >= run;
            height += whole + (over ? turn : 0);
            error -= over ? run : 0;
        }
        at = end;
        from = to;
    }
    const float last = vorbis_step(work, from);
    for (unsigned int line = at; line < count; line += 1u)
    {
        lines[line] *= last;
    }
}

// ---- the residues --------------------------------------------------------------------------------------------------

// the vectors of `book` added to the `count` values at `values`: 1, or 0 at the end of the packet
static int vorbis_part_added(VorbisBits *bits, const VorbisBook *book, unsigned int form, float *values,
                             unsigned int count)
{
    const unsigned int dimensions = book->dimensions;
    // the first form steps through the part, and thus the values of a vector stand apart
    const unsigned int vectors = (count + dimensions - 1u) / dimensions;
    const unsigned int apart = (form == 0u) ? (count / dimensions) : 1u;
    for (unsigned int vector = 0u; vector < ((form == 0u) ? apart : vectors); vector += 1u)
    {
        const unsigned int code = vorbis_code_next(bits, book);
        if (code == VORBIS_NONE)
        {
            return 0;
        }
        const float *const from = book->vectors + ((embed_word)code * dimensions);
        const unsigned int first = (form == 0u) ? vector : (vector * dimensions);
        for (unsigned int value = 0u; (value < dimensions) && ((first + (value * apart)) < count); value += 1u)
        {
            values[first + (value * apart)] += from[value];
        }
    }
    return 1;
}

// The residue `residue` for `runs` runs of `count` lines each, at `lines`, each run VORBIS_LINES apart. A run whose
// `skipped` is 1 takes none. The end of the packet ends the residue
static void vorbis_residue_taken(const VorbisSetup *setup, VorbisWork *work, VorbisBits *bits,
                                 const VorbisResidue *residue, float *const *lines, const unsigned char *skipped,
                                 unsigned int runs, unsigned int count)
{
    const VorbisBook *const class_book = &setup->book[residue->class_book];
    const unsigned int begin = (residue->begin < count) ? residue->begin : count;
    const unsigned int end = (residue->end < count) ? residue->end : count;
    const unsigned int parts = (end - begin) / residue->part;
    const unsigned int words = class_book->dimensions;
    for (unsigned int pass = 0u; pass < VORBIS_PASSES; pass += 1u)
    {
        for (unsigned int part = 0u; part < parts; part += 1u)
        {
            // one code gives the classes of the next `words` parts of a run
            for (unsigned int run = 0u; (pass == 0u) && ((part % words) == 0u) && (run < runs); run += 1u)
            {
                const unsigned int code = (skipped[run] == 0u) ? vorbis_code_next(bits, class_book) : 0u;
                if (code == VORBIS_NONE)
                {
                    return;
                }
                unsigned int rest = (skipped[run] == 0u) ? (class_book->codes[code].entry >> 8u) : 0u;
                for (unsigned int word = words; word > 0u; word -= 1u)
                {
                    const unsigned int place = part + word - 1u;
                    if (place < parts)
                    {
                        // a class is under 64
                        work->classes[(run * parts) + place] = (unsigned char)(rest % residue->classes);
                    }
                    rest /= residue->classes;
                }
            }
            for (unsigned int run = 0u; run < runs; run += 1u)
            {
                const unsigned int book = residue->books[work->classes[(run * parts) + part]][pass];
                if ((skipped[run] == 0u) && (book != VORBIS_BOOK_NONE) &&
                    !vorbis_part_added(bits, &setup->book[book], residue->form,
                                       lines[run] + begin + (part * residue->part), residue->part))
                {
                    return;
                }
            }
        }
    }
}

// the lines of the channels of the submap `own` from their residue. work->sounds says the channels that have lines
static void vorbis_submap_taken(const VorbisSetup *setup, VorbisWork *work, VorbisBits *bits,
                                const VorbisMapping *mapping, unsigned int own, unsigned int count)
{
    const VorbisResidue *const residue = &setup->residue[mapping->residues[own]];
    float *lines[OGG_CHANNELS];
    unsigned char skipped[OGG_CHANNELS];
    unsigned int runs = 0u;
    unsigned int sounding = 0u;
    for (unsigned int channel = 0u; channel < setup->channels; channel += 1u)
    {
        if (mapping->submap[channel] == own)
        {
            lines[runs] = work->lines[channel];
            skipped[runs] = (work->sounds[channel] != 0u) ? 0u : 1u;
            sounding += work->sounds[channel];
            runs += 1u;
        }
    }
    if (sounding == 0u)
    {
        return;
    }
    if (residue->form != 2u)
    {
        vorbis_residue_taken(setup, work, bits, residue, lines, skipped, runs, count);
        return;
    }
    // the third form has the lines of all channels in one run, side by side
    float *const joined = work->joined;
    static const unsigned char s_none[1] = {0u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = joined, .val = 0, .bytes = (embed_word)runs * count * EMBED_SIZEOF(float));
    vorbis_residue_taken(setup, work, bits, residue, &joined, s_none, 1u, runs * count);
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        for (unsigned int line = 0u; line < count; line += 1u)
        {
            lines[run][line] = joined[(line * runs) + run];
        }
    }
}

// The lines of a magnitude and an angle turned back into those of two channels
static void vorbis_couple_turned(float *magnitude, float *angle, unsigned int count)
{
    for (unsigned int line = 0u; line < count; line += 1u)
    {
        const float size = magnitude[line];
        const float turn = angle[line];
        const float signed_turn = (size > 0.0f) ? turn : -turn;
        const float other = size - signed_turn;
        const float raised = size + signed_turn;
        magnitude[line] = (turn > 0.0f) ? size : raised;
        angle[line] = (turn > 0.0f) ? other : size;
    }
}

// ---- the transform -------------------------------------------------------------------------------------------------

// the product of the two complex numbers `one` and `other` into `out`
static inline void vorbis_product(const float *one, const float *other, float *out)
{
    const float real = (one[0] * other[0]) - (one[1] * other[1]);
    out[1] = (one[0] * other[1]) + (one[1] * other[0]);
    out[0] = real;
}

// The Fourier transform of the `count` complex numbers at `values`, in place, where `count` is a power of two
static void vorbis_fourier(const VorbisWork *work, float (*values)[2], unsigned int count)
{
    // each number goes to the place with its bits in the other order
    for (unsigned int at = 1u, other = 0u; at < count; at += 1u)
    {
        unsigned int bit = count >> 1u;
        for (; (other & bit) != 0u; bit >>= 1u)
        {
            other ^= bit;
        }
        other |= bit;
        if (at < other)
        {
            const float real = values[at][0];
            const float imaginary = values[at][1];
            values[at][0] = values[other][0];
            values[at][1] = values[other][1];
            values[other][0] = real;
            values[other][1] = imaginary;
        }
    }
    for (unsigned int half = 1u; half < count; half *= 2u)
    {
        // the turns are for the largest transform, and a smaller one takes each `stride` of them
        const unsigned int stride = (VORBIS_LINES / 4u) / half;
        for (unsigned int from = 0u; from < count; from += 2u * half)
        {
            for (unsigned int at = 0u; at < half; at += 1u)
            {
                float *const low = values[from + at];
                float *const high = values[from + at + half];
                float turned[2];
                vorbis_product(high, work->turns[at * stride], turned);
                high[0] = low[0] - turned[0];
                high[1] = low[1] - turned[1];
                low[0] += turned[0];
                low[1] += turned[1];
            }
        }
    }
}

// The samples of the block from its `size` / 2 lines at `lines`, into work->block. The cosine transform of the fourth
// kind gives half of them. The rest have the same values in the other order, or with the other sign
static void vorbis_block_turned(VorbisWork *work, const float *lines, unsigned int is_long, unsigned int size)
{
    const unsigned int count = size / 2u;
    const unsigned int half = count / 2u;
    for (unsigned int at = 0u; at < half; at += 1u)
    {
        const float pair[2] = {lines[2u * at], lines[count - 1u - (2u * at)]};
        vorbis_product(pair, work->before[is_long][at], work->turned[at]);
    }
    vorbis_fourier(work, work->turned, half);
    float *const block = work->block;
    for (unsigned int at = 0u; at < half; at += 1u)
    {
        float pair[2];
        vorbis_product(work->turned[at], work->after[is_long][at], pair);
        // each value of the transform has two places in the block
        const unsigned int places[2] = {2u * at, count - 1u - (2u * at)};
        const float values[2] = {pair[0], -pair[1]};
        for (unsigned int own = 0u; own < 2u; own += 1u)
        {
            const unsigned int place = places[own];
            const int upper = place >= half;
            block[upper ? (place - half) : (count + half + place)] = upper ? values[own] : -values[own];
            block[count + half - 1u - place] = -values[own];
        }
    }
}

// The slope of a side of the block: the samples from `size` / 4 on in the direction of `step`, over the window of the
// size `slope`. The samples before the slope are 0
static void vorbis_slope_put(const VorbisSetup *setup, VorbisWork *work, unsigned int size, unsigned int slope,
                             int rises)
{
    const unsigned int count = setup->block[slope] / 2u;
    const unsigned int first = (size / 4u) - (count / 2u);
    float *const block = work->block;
    for (unsigned int at = 0u; at < first; at += 1u)
    {
        block[rises ? at : (size - 1u - at)] = 0.0f;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        block[rises ? (first + at) : (size - 1u - first - at)] *= work->slope[slope][at];
    }
}

// The samples that end with this block, from the second half of the block before and the first half of this one, into
// `lines`. The second half of this one goes into `half`
static void vorbis_halves_added(const VorbisWork *work, float *lines, float *half, unsigned int size)
{
    const unsigned int before = work->half;
    const unsigned int count = vorbis_samples_ended(before * 2u, size);
    const unsigned int own_half = size / 2u;
    // the middles of the two slopes meet, and thus the longer half starts first
    const unsigned int lead = (before > own_half) ? ((before - own_half) / 2u) : 0u;
    const unsigned int skip = (own_half > before) ? ((own_half - before) / 2u) : 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const float old = (at < before) ? half[at] : 0.0f;
        const float own = (at >= lead) ? work->block[at - lead + skip] : 0.0f;
        lines[at] = old + own;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = half, .src = work->block + own_half,
               .bytes = own_half * EMBED_SIZEOF(float));
}

unsigned int vorbis_block_read(const VorbisSetup *setup, VorbisWork *work, VorbisBits *bits, const VorbisHead *head)
{
    const VorbisMode *const mode = &setup->mode[head->mode];
    const VorbisMapping *const mapping = &setup->mapping[mode->mapping];
    const unsigned int count = head->size / 2u;
    unsigned char curved[OGG_CHANNELS];
    for (unsigned int channel = 0u; channel < setup->channels; channel += 1u)
    {
        const VorbisFloor *const floor = &setup->floor[mapping->floors[mapping->submap[channel]]];
        curved[channel] = vorbis_floor_taken(setup, bits, floor, work->heights[channel]) ? 1u : 0u;
        work->sounds[channel] = curved[channel];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = work->lines[channel], .val = 0, .bytes = count * EMBED_SIZEOF(float));
    }
    // a couple with one channel of sound has lines for both
    for (unsigned int couple = 0u; couple < mapping->couples; couple += 1u)
    {
        const unsigned char either = work->sounds[mapping->magnitude[couple]] | work->sounds[mapping->angle[couple]];
        work->sounds[mapping->magnitude[couple]] = either;
        work->sounds[mapping->angle[couple]] = either;
    }
    for (unsigned int own = 0u; own < mapping->submaps; own += 1u)
    {
        vorbis_submap_taken(setup, work, bits, mapping, own, count);
    }
    for (unsigned int couple = mapping->couples; couple > 0u; couple -= 1u)
    {
        vorbis_couple_turned(work->lines[mapping->magnitude[couple - 1u]], work->lines[mapping->angle[couple - 1u]],
                             count);
    }
    for (unsigned int channel = 0u; channel < setup->channels; channel += 1u)
    {
        float *const lines = work->lines[channel];
        if (curved[channel] != 0u)
        {
            const VorbisFloor *const floor = &setup->floor[mapping->floors[mapping->submap[channel]]];
            vorbis_curve_put(work, floor, work->heights[channel], lines, count);
            vorbis_block_turned(work, lines, mode->is_long, head->size);
            vorbis_slope_put(setup, work, head->size, head->left, 1);
            vorbis_slope_put(setup, work, head->size, head->right, 0);
        }
        else
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = work->block, .val = 0, .bytes = head->size * EMBED_SIZEOF(float));
        }
        vorbis_halves_added(work, lines, work->halves[channel], head->size);
    }
    const unsigned int ended = vorbis_samples_ended(work->half * 2u, head->size);
    work->half = count;
    return ended;
}
