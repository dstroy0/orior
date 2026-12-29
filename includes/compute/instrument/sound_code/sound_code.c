// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// sound_code.c: the frames of a recording through one transform each, then the medians and the axes of all of them
#include "sound_code.h"
#include "../fourier/fourier.h"
#include "../symmetric_eigen/symmetric_eigen.h"
#include "base/arith/arith.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define SOUND_PI 3.14159265358979323846
// the lowest band is below the pitch of a person, and the highest one is above the noise of a consonant
#define SOUND_LOW 80.0
#define SOUND_HIGH 8000.0
#define SOUND_BANDS 64u
// the seconds of a window: three periods of a voice at 100 Hz, and short beside the start of a stop
#define SOUND_WINDOW 0.032
// the pitch of a person, and the share of its energy that a frame with a voice has at its period
#define SOUND_PITCH_LOW 60.0
#define SOUND_PITCH_HIGH 400.0
#define SOUND_VOICED 0.35
// what keeps a silent frame out of the logarithm of 0
#define SOUND_TINY 1e-12
// the level, the pitch and the voice of a frame, beside its segment
#define SOUND_LEVEL SOUND_CODE_SEGMENT
#define SOUND_PITCH (SOUND_CODE_SEGMENT + 1u)
#define SOUND_VOICE (SOUND_CODE_SEGMENT + 2u)
#define SOUND_COLUMNS (SOUND_CODE_SEGMENT + SOUND_CODE_PROSODY)

// The sizes of one recording, and the tables of its frames. `band_of` is the band of each frequency of the window, or
// SOUND_BANDS where it is in none
typedef struct
{
    unsigned int width;
    unsigned int hop;
    unsigned int frames;
    unsigned int shortest;
    unsigned int longest;
    double rate;
    double gains[SOUND_BANDS];
    FourierPlan plan;
    FourierPlan bands;
    FourierValue *line;
    double *window;
    unsigned int *band_of;
} SoundFrames;

static void sound_sized(unsigned int count, unsigned int rate, SoundFrames *frames)
{
    *frames = (SoundFrames){.rate = (double)rate};
    // Explicit casts of counts of samples below the rate
    frames->width = (unsigned int)arith_round_even(SOUND_WINDOW * (double)rate);
    frames->hop = (unsigned int)arith_round_even(SOUND_CODE_HOP * (double)rate);
    const int whole = (frames->width > 2u) && (frames->hop != 0u) && (count >= frames->width);
    frames->frames = whole ? (1u + ((count - frames->width) / frames->hop)) : 0u;
    const unsigned int shortest = (unsigned int)arith_round_even((double)rate / SOUND_PITCH_HIGH);
    const unsigned int longest = (unsigned int)arith_round_even((double)rate / SOUND_PITCH_LOW);
    frames->shortest = (shortest > 1u) ? shortest : 1u;
    frames->longest = ((longest + 1u) < frames->width) ? longest : (whole ? (frames->width - 1u) : 0u);
}

unsigned long long sound_code_bytes(unsigned int count, unsigned int rate)
{
    SoundFrames frames;
    sound_sized(count, rate, &frames);
    // the numbers of the frames, a column with its sort, the fields, and the tables of a transform of two windows
    return ((unsigned long long)frames.frames * ((SOUND_COLUMNS + 3ULL) * EMBED_SIZEOF(double))) +
           ((unsigned long long)frames.width * 1024ULL) + (1ULL << 22u);
}

static double sound_center(unsigned int band)
{
    const double first = arith_log(SOUND_LOW);
    const double step = (arith_log(SOUND_HIGH) - first) / ((double)SOUND_BANDS - 1.0);
    return arith_exp(((band + 1u) == SOUND_BANDS) ? arith_log(SOUND_HIGH) : (first + ((double)band * step)));
}

// The loss at a frequency, on straight lines between the frequencies of the test and even outside of them
static double sound_loss(const double *loss, double frequency)
{
    double low = 250.0;
    if ((loss == EMBED_NULL) || (frequency <= low))
    {
        return (loss == EMBED_NULL) ? 0.0 : loss[0];
    }
    for (unsigned int at = 1u; at < SOUND_CODE_TEST; at += 1u)
    {
        const double high = 2.0 * low;
        if (frequency <= high)
        {
            return loss[at - 1u] + (((loss[at] - loss[at - 1u]) * (frequency - low)) / (high - low));
        }
        low = high;
    }
    return loss[SOUND_CODE_TEST - 1u];
}

// The bands with their gains, the window of Hann, and the band of each frequency. An edge is the geometric mean of the
// two centers beside it
static void sound_tables(const double *loss, SoundFrames *frames)
{
    double edges[SOUND_BANDS + 1u];
    for (unsigned int band = 0u; band < SOUND_BANDS; band += 1u)
    {
        const double here = sound_center(band);
        const double gain = arith_pow(10.0, -sound_loss(loss, here) / 20.0);
        frames->gains[band] = gain * gain;
        edges[band] = (band == 0u) ? ((here * here) / sound_center(1u)) : arith_root(sound_center(band - 1u) * here);
    }
    const double last = sound_center(SOUND_BANDS - 1u);
    edges[SOUND_BANDS] = (last * last) / sound_center(SOUND_BANDS - 2u);
    for (unsigned int at = 0u; at < frames->width; at += 1u)
    {
        const double turn = (2.0 * SOUND_PI * (double)at) / ((double)frames->width - 1.0);
        const double frequency = ((double)at * frames->rate) / (double)frames->width;
        unsigned int band = 0u;
        frames->window[at] = 0.5 - (0.5 * arith_cos(turn));
        while ((band < SOUND_BANDS) && (frequency >= edges[band + 1u]))
        {
            band += 1u;
        }
        frames->band_of[at] = (frequency >= edges[0]) ? band : SOUND_BANDS;
    }
}

// The amounts of the envelope along the bands, and the level. The smooth envelope is the first terms of the transform
// of the logarithms, and the amounts of its own transform are those terms again. No step back and forth is necessary
static void sound_segment(const SoundFrames *frames, const double *power, double *row)
{
    FourierValue logs[SOUND_BANDS];
    double sum = 0.0;
    for (unsigned int band = 0u; band < SOUND_BANDS; band += 1u)
    {
        const double loudness = arith_cbrt(power[band] * frames->gains[band]);
        logs[band] = (FourierValue){.real = arith_log(loudness + SOUND_TINY)};
        sum += loudness;
    }
    fourier_line(&frames->bands, logs, 0);
    for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
    {
        const FourierValue term = logs[at + 1u];
        row[at] = ((at + 1u) < SOUND_CODE_TERMS) ? arith_hypot(term.real, term.imaginary) : 0.0;
    }
    row[SOUND_LEVEL] = arith_log(sum + SOUND_TINY);
}

// The pitch from the correlation of a frame with itself, and its share of the energy. Both are 0 with no voice
static void sound_pitch(const SoundFrames *frames, double *row)
{
    const FourierValue *const line = frames->line;
    const double energy = (line[0].real > 0.0) ? line[0].real : 1.0;
    unsigned int best = frames->shortest;
    for (unsigned int lag = frames->shortest; lag <= frames->longest; lag += 1u)
    {
        best = (line[lag].real > line[best].real) ? lag : best;
    }
    const double strength = line[best].real / energy;
    const int voiced = (frames->longest > frames->shortest) && (strength >= SOUND_VOICED);
    row[SOUND_PITCH] = voiced ? (1.0 / ((double)best / frames->rate)) : 0.0;
    row[SOUND_VOICE] = voiced ? strength : 0.0;
}

// One frame. A window with as many zeros after it has the spectrum of the window at each second frequency. One
// transform thus gives the bands, and its way back gives the correlation
static void sound_frame(const SoundFrames *frames, const double *samples, double *row)
{
    FourierValue *const line = frames->line;
    double power[SOUND_BANDS] = {0.0};
    for (unsigned int at = 0u; at < (2u * frames->width); at += 1u)
    {
        line[at] = (FourierValue){.real = (at < frames->width) ? (samples[at] * frames->window[at]) : 0.0};
    }
    fourier_line(&frames->plan, line, 0);
    for (unsigned int at = 0u; at < (2u * frames->width); at += 1u)
    {
        line[at] = (FourierValue){.real = (line[at].real * line[at].real) + (line[at].imaginary * line[at].imaginary)};
    }
    for (unsigned int at = 0u; at <= (frames->width / 2u); at += 1u)
    {
        const unsigned int band = frames->band_of[at];
        power[(band < SOUND_BANDS) ? band : 0u] += (band < SOUND_BANDS) ? line[2u * at].real : 0.0;
    }
    sound_segment(frames, power, row);
    fourier_line(&frames->plan, line, 1);
    sound_pitch(frames, row);
}

static int sound_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the median of `count` numbers, which the call sorts. `spare` is the second half of their room
static double sound_median(double *numbers, unsigned int count, double *spare)
{
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = numbers, .bytes = EMBED_SIZEOF(double), .scratch = spare,
                     .count = (embed_word)count, .order = sound_order);
    const double upper = numbers[count / 2u];
    return ((count % 2u) != 0u) ? upper : ((numbers[(count / 2u) - 1u] + upper) / 2.0);
}

// The pitch as octaves from the median of the frames with a voice, and its change from the frame before to the frame
// after. The column of the pitch gets the first one, and the column after the voice gets the second one
static void sound_prosody(double *rows, unsigned int frames, double *room)
{
    unsigned int spoken = 0u;
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        const double pitch = rows[(frame * SOUND_COLUMNS) + SOUND_PITCH];
        room[spoken] = pitch;
        spoken += (pitch > 0.0) ? 1u : 0u;
    }
    const double middle = (spoken != 0u) ? sound_median(room, spoken, &room[frames]) : 0.0;
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        double *const pitch = &rows[(frame * SOUND_COLUMNS) + SOUND_PITCH];
        *pitch = (*pitch > 0.0) ? arith_log2(*pitch / middle) : 0.0;
    }
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        const unsigned int before = (frame == 0u) ? 0u : (frame - 1u);
        const unsigned int after = ((frame + 1u) < frames) ? (frame + 1u) : frame;
        const double change =
            rows[(after * SOUND_COLUMNS) + SOUND_PITCH] - rows[(before * SOUND_COLUMNS) + SOUND_PITCH];
        rows[(frame * SOUND_COLUMNS) + SOUND_VOICE + 1u] =
            (after != before) ? (change / (double)(after - before)) : 0.0;
    }
}

// The segment numbers of each frame turned onto the axes of their covariance, the one with the most variance first. The
// largest part of an axis is above 0, as the sign of an axis says nothing. 0 where the axes do not settle
static int sound_turned(double *rows, unsigned int frames)
{
    double matrix[SOUND_CODE_SEGMENT * SOUND_CODE_SEGMENT] = {0.0};
    double means[SOUND_CODE_SEGMENT] = {0.0};
    double values[SOUND_CODE_SEGMENT];
    double spare[SOUND_CODE_SEGMENT];
    unsigned int order[SOUND_CODE_SEGMENT];
    for (unsigned int at = 0u; at < (frames * SOUND_CODE_SEGMENT); at += 1u)
    {
        const unsigned int column = at % SOUND_CODE_SEGMENT;
        means[column] += rows[((at / SOUND_CODE_SEGMENT) * SOUND_COLUMNS) + column] / (double)frames;
    }
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        double *const row = &rows[frame * SOUND_COLUMNS];
        for (unsigned int one = 0u; one < SOUND_CODE_SEGMENT; one += 1u)
        {
            row[one] -= means[one];
        }
        for (unsigned int one = 0u; one < SOUND_CODE_SEGMENT; one += 1u)
        {
            for (unsigned int other = 0u; other < SOUND_CODE_SEGMENT; other += 1u)
            {
                matrix[(one * SOUND_CODE_SEGMENT) + other] += row[one] * row[other];
            }
        }
    }
    if (!symmetric_eigen_vectors(matrix, SOUND_CODE_SEGMENT, values, spare))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
    {
        unsigned int above = 0u;
        for (unsigned int other = 0u; other < SOUND_CODE_SEGMENT; other += 1u)
        {
            above += ((values[other] > values[at]) || ((values[other] == values[at]) && (other < at))) ? 1u : 0u;
        }
        order[above] = at;
    }
    for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
    {
        double *const axis = &matrix[at * SOUND_CODE_SEGMENT];
        double largest = 0.0;
        for (unsigned int one = 0u; one < SOUND_CODE_SEGMENT; one += 1u)
        {
            largest = (arith_abs(axis[one]) > arith_abs(largest)) ? axis[one] : largest;
        }
        for (unsigned int one = 0u; (largest < 0.0) && (one < SOUND_CODE_SEGMENT); one += 1u)
        {
            axis[one] = -axis[one];
        }
    }
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        double *const row = &rows[frame * SOUND_COLUMNS];
        double turned[SOUND_CODE_SEGMENT];
        for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
        {
            turned[at] = 0.0;
            for (unsigned int one = 0u; one < SOUND_CODE_SEGMENT; one += 1u)
            {
                turned[at] += row[one] * matrix[(order[at] * SOUND_CODE_SEGMENT) + one];
            }
        }
        for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
        {
            row[at] = turned[at];
        }
    }
    return 1;
}

// each number of a column as 1 where it is above the median of the column
static void sound_cut(const double *rows, unsigned int frames, unsigned int column, double *room, unsigned char *bits,
                      unsigned int stride)
{
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        room[frame] = rows[(frame * SOUND_COLUMNS) + column];
    }
    const double middle = sound_median(room, frames, &room[frames]);
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        bits[frame * stride] = (rows[(frame * SOUND_COLUMNS) + column] > middle) ? 1u : 0u;
    }
}

static void sound_cuts(const double *rows, double *room, SoundCode *code)
{
    // the level, the pitch, its change and the voice, in the order of the field
    static const unsigned int s_prosody[SOUND_CODE_PROSODY] = {SOUND_LEVEL, SOUND_PITCH, SOUND_VOICE + 1u, SOUND_VOICE};
    for (unsigned int at = 0u; at < SOUND_CODE_SEGMENT; at += 1u)
    {
        if ((at + 1u) < SOUND_CODE_TERMS)
        {
            sound_cut(rows, code->frames, at, room, &code->segment[at], SOUND_CODE_SEGMENT);
        }
    }
    for (unsigned int at = 0u; at < SOUND_CODE_PROSODY; at += 1u)
    {
        sound_cut(rows, code->frames, s_prosody[at], room, &code->prosody[at], SOUND_CODE_PROSODY);
    }
}

SoundCodeAnswer sound_code_made(const double *samples, unsigned int count, unsigned int rate, const double *loss,
                                unsigned int place, SoundCode *code)
{
    SoundFrames frames;
    sound_sized(count, rate, &frames);
    *code = (SoundCode){.frames = frames.frames, .place = place};
    if (frames.frames == 0u)
    {
        return SOUND_CODE_SHORT;
    }
    const unsigned long long numbers = (unsigned long long)frames.frames * EMBED_SIZEOF(double);
    const int planned = fourier_planned(2u * frames.width, place, &frames.plan);
    const int banded = fourier_planned(SOUND_BANDS, place, &frames.bands);
    // the cells of the work go back at the end of this call: the temporary tier
    frames.line = (FourierValue *)platform_cell_taken(2ULL * frames.width * EMBED_SIZEOF(FourierValue), place,
                                                      PLATFORM_TIER_TEMPORARY);
    frames.window = (double *)platform_cell_taken(frames.width * EMBED_SIZEOF(double), place, PLATFORM_TIER_TEMPORARY);
    frames.band_of =
        (unsigned int *)platform_cell_taken(frames.width * EMBED_SIZEOF(unsigned int), place, PLATFORM_TIER_TEMPORARY);
    double *const rows = (double *)platform_cell_taken(numbers * SOUND_COLUMNS, place, PLATFORM_TIER_TEMPORARY);
    double *const room = (double *)platform_cell_taken(2ULL * numbers, place, PLATFORM_TIER_TEMPORARY);
    // the fields outlast this call, and their caller gives them back: the persistent tier. The bits past the terms are
    // 0
    code->segment = (unsigned char *)platform_cell_cleared(frames.frames, SOUND_CODE_SEGMENT + SOUND_CODE_PROSODY,
                                                           place, PLATFORM_TIER_PERSISTENT);
    int ok = planned && banded && (frames.line != EMBED_NULL) && (frames.window != EMBED_NULL) &&
             (frames.band_of != EMBED_NULL) && (rows != EMBED_NULL) && (room != EMBED_NULL) &&
             (code->segment != EMBED_NULL);
    if (ok)
    {
        code->prosody = &code->segment[(unsigned long long)frames.frames * SOUND_CODE_SEGMENT];
        sound_tables(loss, &frames);
        for (unsigned int frame = 0u; frame < frames.frames; frame += 1u)
        {
            sound_frame(&frames, &samples[(unsigned long long)frame * frames.hop], &rows[frame * SOUND_COLUMNS]);
        }
        sound_prosody(rows, frames.frames, room);
        // one frame has no variance, and its numbers stay on their own axes
        ok = (frames.frames < 2u) || sound_turned(rows, frames.frames);
    }
    if (ok)
    {
        sound_cuts(rows, room, code);
    }
    platform_cell_released(room, place);
    platform_cell_released(rows, place);
    platform_cell_released(frames.band_of, place);
    platform_cell_released(frames.window, place);
    platform_cell_released(frames.line, place);
    fourier_released(&frames.bands);
    fourier_released(&frames.plan);
    if (!ok)
    {
        sound_code_released(code);
    }
    return ok ? SOUND_CODE_MADE : SOUND_CODE_NO_ROOM;
}

void sound_code_released(SoundCode *code)
{
    platform_cell_released(code->segment, code->place);
    *code = (SoundCode){.place = code->place};
}

static int sound_state_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

void sound_code_use(const unsigned char *field, unsigned int frames, unsigned int bits, unsigned int width,
                    unsigned int *room, SoundCodeUse *use)
{
    const double all = (double)(1ULL << width);
    double apart = 0.0;
    unsigned int start = 0u;
    *use = (SoundCodeUse){0};
    for (unsigned int frame = 0u; frame < frames; frame += 1u)
    {
        room[frame] = 0u;
        for (unsigned int bit = 0u; bit < width; bit += 1u)
        {
            room[frame] = (room[frame] << 1u) | field[(frame * bits) + bit];
        }
    }
    (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = room, .bytes = EMBED_SIZEOF(unsigned int), .scratch = &room[frames],
                     .count = (embed_word)frames, .order = sound_state_order);
    // the frames of one state are one run after the sort
    for (unsigned int frame = 1u; frame <= frames; frame += 1u)
    {
        if ((frame == frames) || (room[frame] != room[start]))
        {
            const double share = (double)(frame - start) / (double)frames;
            use->states += 1u;
            use->entropy -= share * arith_log2(share);
            apart += arith_abs(share - (1.0 / all));
            start = frame;
        }
    }
    use->from_even = (apart + ((all - (double)use->states) / all)) / 2.0;
}
