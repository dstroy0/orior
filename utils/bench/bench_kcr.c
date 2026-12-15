// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bench_kcr.c: the engine's context coder (src/cu/engine/analysis/compression) on files, built by bench_kcr.sh
// into build/bench/kcr. It links no C library: its files, cells and copies are the platform's and MMgr's.
//
// `kcr enc <in.pgm> <out.kcr> <coders>` codes one frame alone, and `kcr dec <in.kcr> <out.pgm>` decodes it.
// `kcr senc <in.u16le> <out.kcs> <width> <height> <frames> <maxval> <coders>` codes a stream of frames, and
// `kcr sdec <in.kcs> <out.u16le>` decodes it.
//
// <coders> is tower, tower1 (one floor), tower97 (9/7-M), tower137 (13/7), weighted, sc, or select: the shortest of
// tower97, tower137, weighted and sc, frame by frame. A coder
// with -fast after it codes each token decision by one model. kcr codes each sample as itself less (maxval + 1) / 2.
//
// The stream gives each frame the samples of the frame before, as the reference of the plane path. Where the plane
// path coded the frame before, its residuals also join the context. Each frame of either file starts with one byte
// that names its coder, with the high bit set where one model coded it.
#include "src/cu/engine/analysis/compression/kcr_codec.h"
#include "src/cu/engine/analysis/tower/tower_lifting.h"
#include "includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CODER_TOWER 0u
#define CODER_WEIGHTED 1u
#define CODER_SC 2u
#define CODER_TOWER_ONE 3u
#define CODER_TOWER_97M 4u
#define CODER_TOWER_137 5u
#define CODERS 6u
#define CODER_TOWERS ((1u << CODER_TOWER) | (1u << CODER_TOWER_ONE) | (1u << CODER_TOWER_97M) | (1u << CODER_TOWER_137))
#define CODER_UNMIXED 0x80u

#define BENCH_PLACE platform_place_g_program_owner

// The largest photograph measured, 7216 x 5412, holds its samples, the tower's copy and two outputs: about 630 MB.
// The pool takes its pages as the program touches them
const unsigned long long g_program_pool_bytes = 1ULL << 31;

typedef struct
{
    unsigned long long width;
    unsigned long long height;
    unsigned int mix;
    unsigned int allowed;
    int *work;
    int *line;
    int *scratch;
    // Two outputs only: the shortest so far and the one on trial. They swap when the trial is shorter, and so do their
    // residuals, which only the stream keeps for its next frame. A decode writes its residuals into `best_residuals`
    unsigned char *best;
    unsigned char *trial;
    int *best_residuals;
    int *trial_residuals;
    unsigned long long capacity;
    KcrModel *model;
} Coder;

static void bench_say(const char *text)
{
    unsigned long long length = 0ULL;
    while (text[length] != '\0')
    {
        length += 1ULL;
    }
    platform_terminal_write(1, text, length);
}

// `number` in decimal at `out`, which has room for 20 digits: the count of digits
static unsigned int bench_digits(unsigned long long number, char *out)
{
    char reversed[20];
    unsigned int count = 0u;
    do
    {
        reversed[count] = (char)('0' + (number % 10ULL));
        number /= 10ULL;
        count += 1u;
    } while (number != 0ULL);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        out[at] = reversed[count - 1u - at];
    }
    return count;
}

static int bench_same(const char *left, const char *right)
{
    while ((*left != '\0') && (*left == *right))
    {
        left += 1;
        right += 1;
    }
    return *left == *right;
}

// A decimal argument, digits only: 1, or 0 where it holds anything else or passes 2^64
static int bench_number(const char *text, unsigned long long *out)
{
    unsigned long long value = 0ULL;
    if (*text == '\0')
    {
        return 0;
    }
    for (; *text != '\0'; text += 1)
    {
        if ((*text < '0') || (*text > '9'))
        {
            return 0;
        }
        const unsigned long long digit = (unsigned long long)(*text - '0');
        if (value > ((0xFFFFFFFFFFFFFFFFULL - digit) / 10ULL))
        {
            return 0;
        }
        value = (value * 10ULL) + digit;
    }
    *out = value;
    return 1;
}

static void *bench_cell(unsigned long long bytes)
{
    return platform_cell_taken((bytes == 0ULL) ? 1ULL : bytes, BENCH_PLACE, 0);
}

static void *bench_cell_cleared(unsigned long long bytes)
{
    return platform_cell_cleared((bytes == 0ULL) ? 1ULL : bytes, 1ULL, BENCH_PLACE, 0);
}

static void bench_release(void *cell)
{
    platform_cell_released(cell, BENCH_PLACE);
}

// The whole file at `path` in a cell, its length in `length`: the cell, or NULL where the platform cannot read it
static unsigned char *bench_read_all(const char *path, unsigned long long *length)
{
    unsigned long long size = 0ULL;
    if (!platform_file_size(path, &size))
    {
        return 0;
    }
    unsigned char *bytes = (unsigned char *)bench_cell(size);
    if ((bytes == 0) || !platform_file_read(path, bytes, size, length) || (*length != size))
    {
        bench_release(bytes);
        return 0;
    }
    return bytes;
}

static int bench_write(PlatformFile *file, const void *bytes, unsigned long long count)
{
    return (count == 0ULL) || (platform_file_write_items(bytes, 1u, (size_t)count, file) == (size_t)count);
}

static int bench_read(PlatformFile *file, void *bytes, unsigned long long count)
{
    return (count == 0ULL) || (platform_file_read_items(bytes, 1u, (size_t)count, file) == (size_t)count);
}

static void put32(unsigned char *at, unsigned int value)
{
    for (unsigned int byte = 0u; byte < 4u; byte += 1u)
    {
        at[byte] = (unsigned char)((value >> (8u * byte)) & 0xFFu);
    }
}

static unsigned int get32(const unsigned char *at)
{
    return (unsigned int)at[0] | ((unsigned int)at[1] << 8) | ((unsigned int)at[2] << 16) | ((unsigned int)at[3] << 24);
}

static int bench_magic(const unsigned char *bytes, const char *magic)
{
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        if (bytes[at] != (unsigned char)magic[at])
        {
            return 0;
        }
    }
    return 1;
}

// The coders named: tower, weighted, sc or select, each with -fast after it or not
static int coders_named(const char *name, unsigned int *allowed, unsigned int *mix)
{
    unsigned long long length = 0ULL;
    while (name[length] != '\0')
    {
        length += 1ULL;
    }
    const int fast = (length > 5ULL) && bench_same(name + length - 5ULL, "-fast");
    const unsigned long long base_length = fast ? (length - 5ULL) : length;
    char base[16];
    if (base_length >= sizeof(base))
    {
        return 0;
    }
    for (unsigned long long at = 0ULL; at < base_length; at += 1ULL)
    {
        base[at] = name[at];
    }
    base[base_length] = '\0';
    *mix = fast ? 0u : 1u;
    if (bench_same(base, "tower"))
    {
        *allowed = 1u << CODER_TOWER;
    }
    else if (bench_same(base, "tower97"))
    {
        *allowed = 1u << CODER_TOWER_97M;
    }
    else if (bench_same(base, "tower137"))
    {
        *allowed = 1u << CODER_TOWER_137;
    }
    else if (bench_same(base, "tower1"))
    {
        *allowed = 1u << CODER_TOWER_ONE;
    }
    else if (bench_same(base, "weighted"))
    {
        *allowed = 1u << CODER_WEIGHTED;
    }
    else if (bench_same(base, "sc"))
    {
        *allowed = 1u << CODER_SC;
    }
    else if (bench_same(base, "select"))
    {
        *allowed = (1u << CODER_TOWER_97M) | (1u << CODER_TOWER_137) | (1u << CODER_WEIGHTED) | (1u << CODER_SC);
    }
    else
    {
        return 0;
    }
    return 1;
}

static void coder_close(Coder *coder)
{
    bench_release(coder->work);
    bench_release(coder->line);
    bench_release(coder->scratch);
    bench_release(coder->best);
    bench_release(coder->trial);
    bench_release(coder->best_residuals);
    bench_release(coder->trial_residuals);
    bench_release(coder->model);
}

// `encoding` takes the two outputs, `carry` the two residual planes, and an encode with the tower allowed its work copy.
// 1, or 0 where the pool cannot meet a cell
static int coder_open(Coder *coder, unsigned long long width, unsigned long long height, unsigned int allowed,
                      unsigned int mix, int encoding, int carry)
{
    const unsigned long long pixels = width * height;
    memor.set(&(MemoriaCfg){.dst = coder, .bytes = sizeof(Coder), .val = 0u});
    coder->width = width;
    coder->height = height;
    coder->allowed = allowed;
    coder->mix = mix;
    coder->capacity = (pixels * 3ULL) + 4096ULL;
    const int towers = encoding && ((allowed & CODER_TOWERS) != 0u);
    coder->work = towers ? (int *)bench_cell(pixels * sizeof(int)) : 0;
    coder->line = (int *)bench_cell(2ULL * ((width > height) ? width : height) * sizeof(int));
    coder->scratch = (int *)bench_cell(KCR_PLANE_SCRATCH(width) * sizeof(int));
    coder->best = encoding ? (unsigned char *)bench_cell(coder->capacity) : 0;
    coder->trial = encoding ? (unsigned char *)bench_cell(coder->capacity) : 0;
    coder->best_residuals = carry ? (int *)bench_cell(pixels * sizeof(int)) : 0;
    coder->trial_residuals = (carry && encoding) ? (int *)bench_cell(pixels * sizeof(int)) : 0;
    coder->model = (KcrModel *)bench_cell(sizeof(KcrModel));
    if ((towers && (coder->work == 0)) || (coder->line == 0) || (coder->scratch == 0) ||
        (encoding && ((coder->best == 0) || (coder->trial == 0))) || (carry && (coder->best_residuals == 0)) ||
        (carry && encoding && (coder->trial_residuals == 0)) || (coder->model == 0))
    {
        coder_close(coder);
        bench_say("kcr: the pool cannot hold the coder\n");
        return 0;
    }
    return 1;
}

// One coder over `values`, encoded into the trial output, or decoded from `in` into `values`. `previous` is the
// residuals of the frame before and `reference` its samples, either NULL. Returns the bytes written or 1 on a decode,
// and 0 where the coder refuses the frame
static unsigned long long coder_run(Coder *coder, unsigned int which, unsigned int role, int *values,
                                    const int *previous, const int *reference, const unsigned char *in,
                                    unsigned long long in_bytes)
{
    const unsigned long long pixels = coder->width * coder->height;
    KcrRange range;
    kcr_model_reset(coder->model, coder->mix);
    if (role == KCR_ROLE_ENCODE)
    {
        kcr_range_start(&range, KCR_ROLE_ENCODE, coder->trial, coder->capacity);
    }
    else
    {
        kcr_range_start(&range, KCR_ROLE_DECODE, (unsigned char *)in, in_bytes);
    }
    if (((1u << which) & CODER_TOWERS) != 0u)
    {
        const unsigned long long extent[4] = {1ULL, 1ULL, coder->height, coder->width};
        const unsigned int floors_max = (which == CODER_TOWER_ONE) ? 1u : TOWER_FLOORS_MAX;
        const TowerLiftingStep *rules = (which == CODER_TOWER_97M)   ? TOWER_RULESET_97M
                                        : (which == CODER_TOWER_137) ? TOWER_RULESET_137
                                                                     : 0;
        unsigned int floors = 0u;
        TowerFloors plan;
        tower_floors(extent, &plan);
        floors = (floors_max < plan.count) ? floors_max : plan.count;
        KcrContextSource source = {0};
        if (role == KCR_ROLE_ENCODE)
        {
            memor.cpy(&(MemoriaCfg){.dst = coder->work, .src = values, .bytes = pixels * sizeof(int)});
            if (tower_host_lift_by(extent, rules, 2u, floors_max, coder->work, coder->line, &floors) != 0L)
            {
                return 0ULL;
            }
            kcr_context_code(extent, floors, coder->work, &source, coder->model, &range);
        }
        else
        {
            memor.set(&(MemoriaCfg){.dst = values, .bytes = pixels * sizeof(int), .val = 0u});
            kcr_context_code(extent, floors, values, &source, coder->model, &range);
            (void)tower_host_lower_by(extent, rules, 2u, floors_max, values, coder->line);
            return 1ULL;
        }
    }
    else
    {
        const unsigned int predictor = (which == CODER_SC) ? KCR_PREDICT_SELF_CORRECTING : KCR_PREDICT_WEIGHTED;
        int *residuals = (role == KCR_ROLE_ENCODE) ? coder->trial_residuals : coder->best_residuals;
        KcrPlane plane = {coder->width, coder->height, predictor, KCR_CONTEXT_RESIDUALS, previous,
                          coder->scratch, 0u, residuals, reference};
        if (!kcr_plane_code(&plane, values, coder->model, &range))
        {
            return 0ULL;
        }
        if (role == KCR_ROLE_DECODE)
        {
            return 1ULL;
        }
    }
    const unsigned long long length = kcr_range_finish(&range);
    return (range.overflow != 0) ? 0ULL : length;
}

// The shortest allowed coder of one frame: its number, and its bytes in `*chosen`. CODERS where no coder takes it
static unsigned int frame_encode(Coder *coder, int *values, const int *previous, const int *reference,
                                 unsigned long long *length, const unsigned char **chosen)
{
    unsigned int best = CODERS;
    for (unsigned int which = 0u; which < CODERS; which += 1u)
    {
        if ((coder->allowed & (1u << which)) == 0u)
        {
            continue;
        }
        const unsigned long long bytes =
            coder_run(coder, which, KCR_ROLE_ENCODE, values, previous, reference, 0, 0ULL);
        if ((bytes != 0ULL) && ((best == CODERS) || (bytes < *length)))
        {
            best = which;
            *length = bytes;
            unsigned char *swap = coder->best;
            coder->best = coder->trial;
            coder->trial = swap;
            int *swap_residuals = coder->best_residuals;
            coder->best_residuals = coder->trial_residuals;
            coder->trial_residuals = swap_residuals;
        }
    }
    if (best == CODERS)
    {
        bench_say("kcr: no coder takes the frame\n");
    }
    *chosen = coder->best;
    return best;
}

static int pgm_number(const unsigned char *bytes, unsigned long long length, unsigned long long *at)
{
    while ((*at < length) && ((bytes[*at] == ' ') || (bytes[*at] == '\n') || (bytes[*at] == '\r') ||
                              (bytes[*at] == '\t') || (bytes[*at] == '#')))
    {
        if (bytes[*at] == '#')
        {
            while ((*at < length) && (bytes[*at] != '\n'))
            {
                *at += 1ULL;
            }
        }
        else
        {
            *at += 1ULL;
        }
    }
    int value = 0;
    while ((*at < length) && (bytes[*at] >= '0') && (bytes[*at] <= '9'))
    {
        value = (value * 10) + (bytes[*at] - '0');
        *at += 1ULL;
    }
    return value;
}

// the frame of `values` coded and written as a kcr frame file: 0, or the exit code of the failure
static int encode_values(const char *out_path, Coder *coder, int *values, unsigned long long width,
                         unsigned long long height, unsigned int max_value, unsigned int mix)
{
    unsigned long long coded = 0ULL;
    const unsigned char *chosen = 0;
    const unsigned int which = frame_encode(coder, values, 0, 0, &coded, &chosen);
    if (which == CODERS)
    {
        return 1;
    }
    unsigned char head[17];
    head[0] = 'K';
    head[1] = 'C';
    head[2] = 'R';
    head[3] = '2';
    put32(head + 4, (unsigned int)width);
    put32(head + 8, (unsigned int)height);
    put32(head + 12, max_value);
    head[16] = (unsigned char)(which | ((mix == 0u) ? CODER_UNMIXED : 0u));
    PlatformFile *out = platform_file_open(out_path, "wb");
    const int written = (out != 0) && bench_write(out, head, 17ULL) && bench_write(out, chosen, coded);
    if ((platform_file_close(out) != 0) || !written)
    {
        bench_say("kcr: the frame file cannot be written\n");
        return 2;
    }
    return 0;
}

static int encode_pgm(const char *in_path, const char *out_path, const char *coders)
{
    unsigned int allowed = 0u;
    unsigned int mix = 1u;
    if (!coders_named(coders, &allowed, &mix))
    {
        bench_say("kcr: the coders are tower, tower1, tower97, tower137, weighted, sc or select, -fast or not\n");
        return 2;
    }
    unsigned long long length = 0ULL;
    unsigned char *pgm = bench_read_all(in_path, &length);
    if ((pgm == 0) || (length < 2ULL))
    {
        bench_release(pgm);
        bench_say("kcr: the PGM cannot be read\n");
        return 2;
    }
    unsigned long long at = 2ULL;
    const unsigned long long width = (unsigned long long)pgm_number(pgm, length, &at);
    const unsigned long long height = (unsigned long long)pgm_number(pgm, length, &at);
    const unsigned int max_value = (unsigned int)pgm_number(pgm, length, &at);
    at += 1ULL;
    const unsigned long long pixels = width * height;
    const unsigned long long sample_bytes = (max_value > 255u) ? 2ULL : 1ULL;
    if ((pgm[0] != 'P') || (pgm[1] != '5') || ((at + (pixels * sample_bytes)) > length))
    {
        bench_release(pgm);
        bench_say("kcr: the file is no binary PGM with all its samples\n");
        return 2;
    }
    const int offset = (int)((max_value + 1u) / 2u);
    int *values = (int *)bench_cell(pixels * sizeof(int));
    if (values == 0)
    {
        bench_release(pgm);
        bench_say("kcr: the pool cannot hold the frame\n");
        return 2;
    }
    for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
    {
        const unsigned char *sample = &pgm[at + (index * sample_bytes)];
        values[index] = ((sample_bytes == 2ULL) ? ((sample[0] << 8) | sample[1]) : sample[0]) - offset;
    }
    bench_release(pgm);
    Coder coder;
    int status = 2;
    if (coder_open(&coder, width, height, allowed, mix, 1, 0))
    {
        status = encode_values(out_path, &coder, values, width, height, max_value, mix);
        coder_close(&coder);
    }
    bench_release(values);
    return status;
}

// the decoded frame of `values` written as a binary PGM: 0, or the exit code of the failure
static int write_pgm(const char *out_path, const int *values, unsigned long long width, unsigned long long height,
                     unsigned int max_value)
{
    const unsigned long long pixels = width * height;
    const int offset = (int)((max_value + 1u) / 2u);
    const unsigned long long sample_bytes = (max_value > 255u) ? 2ULL : 1ULL;
    char head[72];
    unsigned int used = 0u;
    head[used] = 'P';
    head[used + 1u] = '5';
    head[used + 2u] = '\n';
    used += 3u;
    used += bench_digits(width, head + used);
    head[used] = ' ';
    used += 1u;
    used += bench_digits(height, head + used);
    head[used] = '\n';
    used += 1u;
    used += bench_digits(max_value, head + used);
    head[used] = '\n';
    used += 1u;
    unsigned char *samples = (unsigned char *)bench_cell(pixels * sample_bytes);
    if (samples == 0)
    {
        bench_say("kcr: the pool cannot hold the decoded frame\n");
        return 2;
    }
    for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
    {
        const int value = values[index] + offset;
        if ((value < 0) || (value > (int)max_value))
        {
            bench_release(samples);
            bench_say("kcr: a decoded sample is outside the PGM's range\n");
            return 1;
        }
        if (sample_bytes == 2ULL)
        {
            samples[2ULL * index] = (unsigned char)((value >> 8) & 0xFF);
            samples[(2ULL * index) + 1ULL] = (unsigned char)(value & 0xFF);
        }
        else
        {
            samples[index] = (unsigned char)(value & 0xFF);
        }
    }
    PlatformFile *out = platform_file_open(out_path, "wb");
    const int written = (out != 0) && bench_write(out, head, used) && bench_write(out, samples, pixels * sample_bytes);
    bench_release(samples);
    if ((platform_file_close(out) != 0) || !written)
    {
        bench_say("kcr: the PGM cannot be written\n");
        return 2;
    }
    return 0;
}

static int decode_pgm(const char *in_path, const char *out_path)
{
    unsigned long long length = 0ULL;
    unsigned char *file = bench_read_all(in_path, &length);
    if ((file == 0) || (length < 17ULL) || !bench_magic(file, "KCR2"))
    {
        bench_release(file);
        bench_say("kcr: the file is no kcr frame\n");
        return 2;
    }
    const unsigned long long width = get32(file + 4);
    const unsigned long long height = get32(file + 8);
    const unsigned int max_value = get32(file + 12);
    const unsigned int which = file[16] & ~CODER_UNMIXED;
    const unsigned int mix = ((file[16] & CODER_UNMIXED) != 0u) ? 0u : 1u;
    const unsigned long long pixels = width * height;
    int status = 2;
    Coder coder;
    int *values = (int *)bench_cell(pixels * sizeof(int));
    if ((values != 0) && coder_open(&coder, width, height, 0u, mix, 0, 0))
    {
        if ((which >= CODERS) ||
            (coder_run(&coder, which, KCR_ROLE_DECODE, values, 0, 0, file + 17, length - 17ULL) == 0ULL))
        {
            bench_say("kcr: the frame does not decode\n");
            status = 1;
        }
        else
        {
            status = write_pgm(out_path, values, width, height, max_value);
        }
        coder_close(&coder);
    }
    bench_release(values);
    bench_release(file);
    return status;
}

// The cells of a stream, each taken together and released together. `before` holds the residuals of the frame before,
// where the plane path coded it, and `reference` the samples of the frame before
typedef struct
{
    Coder coder;
    unsigned char *raw;
    int *values;
    int *before;
    int *reference;
    unsigned char *bytes;
    int coder_open;
} StreamWork;

static void stream_close(StreamWork *work)
{
    if (work->coder_open)
    {
        coder_close(&work->coder);
    }
    bench_release(work->raw);
    bench_release(work->values);
    bench_release(work->before);
    bench_release(work->reference);
    bench_release(work->bytes);
}

// The plane path's residuals carry to the next frame; a tower's frame carries none. Each frame's samples are the next
// frame's reference
static int stream_carry(StreamWork *work, unsigned long long pixels, unsigned int which)
{
    const int has_before = (which == CODER_WEIGHTED) || (which == CODER_SC);
    if (has_before)
    {
        memor.cpy(&(MemoriaCfg){.dst = work->before, .src = work->coder.best_residuals, .bytes = pixels * sizeof(int)});
    }
    memor.cpy(&(MemoriaCfg){.dst = work->reference, .src = work->values, .bytes = pixels * sizeof(int)});
    return has_before;
}

// Each frame of the input read, coded and written: 0, or the exit code of the failure
static int stream_encode_frames(StreamWork *work, PlatformFile *in, PlatformFile *out, unsigned long long pixels,
                                unsigned long long frames, unsigned int max_value, unsigned int mix)
{
    const int offset = (int)((max_value + 1u) / 2u);
    int has_before = 0;
    for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
    {
        if (!bench_read(in, work->raw, pixels * 2ULL))
        {
            bench_say("kcr: the input ends inside a frame\n");
            return 2;
        }
        for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
        {
            work->values[index] = (work->raw[2ULL * index] | (work->raw[(2ULL * index) + 1ULL] << 8)) - offset;
        }
        unsigned long long coded = 0ULL;
        const unsigned char *chosen = 0;
        const unsigned int which = frame_encode(&work->coder, work->values, has_before ? work->before : 0,
                                                (frame > 0ULL) ? work->reference : 0, &coded, &chosen);
        if (which == CODERS)
        {
            return 1;
        }
        unsigned char frame_head[5];
        frame_head[0] = (unsigned char)(which | ((mix == 0u) ? CODER_UNMIXED : 0u));
        put32(frame_head + 1, (unsigned int)coded);
        if (!bench_write(out, frame_head, 5ULL) || !bench_write(out, chosen, coded))
        {
            bench_say("kcr: the stream cannot be written\n");
            return 2;
        }
        has_before = stream_carry(work, pixels, which);
    }
    return 0;
}

static int encode_stream(char **argv)
{
    unsigned int allowed = 0u;
    unsigned int mix = 1u;
    unsigned long long width = 0ULL;
    unsigned long long height = 0ULL;
    unsigned long long frames = 0ULL;
    unsigned long long max_value = 0ULL;
    if (!coders_named(argv[8], &allowed, &mix) || !bench_number(argv[4], &width) || !bench_number(argv[5], &height) ||
        !bench_number(argv[6], &frames) || !bench_number(argv[7], &max_value) || (max_value > 0xFFFFULL))
    {
        bench_say("kcr: senc takes numbers for its sizes and maxval, and the coders tower, tower1, tower97, "
                  "tower137, weighted, sc or select, -fast or not\n");
        return 2;
    }
    const unsigned long long pixels = width * height;
    unsigned long long length = 0ULL;
    if (!platform_file_size(argv[2], &length) || (length != (frames * pixels * 2ULL)))
    {
        bench_say("kcr: the input does not hold the frames named\n");
        return 2;
    }
    // one frame at a time: the memory holds one frame of the input, whatever the count of frames
    StreamWork work;
    memor.set(&(MemoriaCfg){.dst = &work, .bytes = sizeof(work), .val = 0u});
    work.coder_open = coder_open(&work.coder, width, height, allowed, mix, 1, 1);
    work.raw = (unsigned char *)bench_cell(pixels * 2ULL);
    work.values = (int *)bench_cell(pixels * sizeof(int));
    work.before = (int *)bench_cell_cleared(pixels * sizeof(int));
    work.reference = (int *)bench_cell_cleared(pixels * sizeof(int));
    int status = 2;
    if (work.coder_open && (work.raw != 0) && (work.values != 0) && (work.before != 0) && (work.reference != 0))
    {
        PlatformFile *in = platform_file_open(argv[2], "rb");
        PlatformFile *out = platform_file_open(argv[3], "wb");
        unsigned char head[20];
        head[0] = 'K';
        head[1] = 'C';
        head[2] = 'S';
        head[3] = '2';
        put32(head + 4, (unsigned int)width);
        put32(head + 8, (unsigned int)height);
        put32(head + 12, (unsigned int)frames);
        put32(head + 16, (unsigned int)max_value);
        if ((in == 0) || (out == 0) || !bench_write(out, head, 20ULL))
        {
            bench_say("kcr: the stream's files cannot be opened\n");
        }
        else
        {
            status = stream_encode_frames(&work, in, out, pixels, frames, (unsigned int)max_value, mix);
        }
        (void)platform_file_close(in);
        if ((platform_file_close(out) != 0) && (status == 0))
        {
            bench_say("kcr: the stream cannot be written\n");
            status = 2;
        }
    }
    else
    {
        bench_say("kcr: the pool cannot hold the stream\n");
    }
    stream_close(&work);
    return status;
}

// Each frame of the stream read, decoded and written: 0, or the exit code of the failure
static int stream_decode_frames(StreamWork *work, PlatformFile *in, PlatformFile *out, unsigned long long pixels,
                                unsigned long long frames, unsigned int max_value)
{
    const int offset = (int)((max_value + 1u) / 2u);
    int has_before = 0;
    for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
    {
        unsigned char frame_head[5];
        if (!bench_read(in, frame_head, 5ULL))
        {
            bench_say("kcr: the stream ends inside a frame\n");
            return 1;
        }
        const unsigned int which = frame_head[0] & ~CODER_UNMIXED;
        work->coder.mix = ((frame_head[0] & CODER_UNMIXED) != 0u) ? 0u : 1u;
        const unsigned long long coded = get32(frame_head + 1);
        if ((which >= CODERS) || (coded > work->coder.capacity) || !bench_read(in, work->bytes, coded) ||
            (coder_run(&work->coder, which, KCR_ROLE_DECODE, work->values, has_before ? work->before : 0,
                       (frame > 0ULL) ? work->reference : 0, work->bytes, coded) == 0ULL))
        {
            bench_say("kcr: a frame does not decode\n");
            return 1;
        }
        for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
        {
            const int value = work->values[index] + offset;
            work->raw[2ULL * index] = (unsigned char)(value & 0xFF);
            work->raw[(2ULL * index) + 1ULL] = (unsigned char)((value >> 8) & 0xFF);
        }
        if (!bench_write(out, work->raw, pixels * 2ULL))
        {
            bench_say("kcr: the frames cannot be written\n");
            return 2;
        }
        has_before = stream_carry(work, pixels, which);
    }
    return 0;
}

static int decode_stream(char **argv)
{
    PlatformFile *in = platform_file_open(argv[2], "rb");
    unsigned char head[20];
    if ((in == 0) || !bench_read(in, head, 20ULL) || !bench_magic(head, "KCS2"))
    {
        (void)platform_file_close(in);
        bench_say("kcr: the file is no kcr stream\n");
        return 2;
    }
    const unsigned long long width = get32(head + 4);
    const unsigned long long height = get32(head + 8);
    const unsigned long long frames = get32(head + 12);
    const unsigned int max_value = get32(head + 16);
    const unsigned long long pixels = width * height;
    StreamWork work;
    memor.set(&(MemoriaCfg){.dst = &work, .bytes = sizeof(work), .val = 0u});
    work.coder_open = coder_open(&work.coder, width, height, 0u, 1u, 0, 1);
    work.raw = (unsigned char *)bench_cell(pixels * 2ULL);
    work.values = (int *)bench_cell(pixels * sizeof(int));
    work.before = (int *)bench_cell_cleared(pixels * sizeof(int));
    work.reference = (int *)bench_cell_cleared(pixels * sizeof(int));
    // one frame's bytes at a time; a frame larger than an encode's room for it is no frame of this coder
    work.bytes = work.coder_open ? (unsigned char *)bench_cell(work.coder.capacity) : 0;
    int status = 2;
    if (work.coder_open && (work.raw != 0) && (work.values != 0) && (work.before != 0) && (work.reference != 0) &&
        (work.bytes != 0))
    {
        PlatformFile *out = platform_file_open(argv[3], "wb");
        if (out == 0)
        {
            bench_say("kcr: the frames' file cannot be opened\n");
        }
        else
        {
            status = stream_decode_frames(&work, in, out, pixels, frames, max_value);
        }
        if ((platform_file_close(out) != 0) && (status == 0))
        {
            bench_say("kcr: the frames cannot be written\n");
            status = 2;
        }
    }
    else
    {
        bench_say("kcr: the pool cannot hold the stream\n");
    }
    (void)platform_file_close(in);
    stream_close(&work);
    return status;
}

int program_main(int argc, char **argv)
{
    if ((argc == 5) && bench_same(argv[1], "enc"))
    {
        return encode_pgm(argv[2], argv[3], argv[4]);
    }
    if ((argc == 4) && bench_same(argv[1], "dec"))
    {
        return decode_pgm(argv[2], argv[3]);
    }
    if ((argc == 9) && bench_same(argv[1], "senc"))
    {
        return encode_stream(argv);
    }
    if ((argc == 4) && bench_same(argv[1], "sdec"))
    {
        return decode_stream(argv);
    }
    bench_say("kcr enc <in.pgm> <out> <coders> | dec <in> <out.pgm> | senc <in.u16le> <out> <width> <height> "
              "<frames> <maxval> <coders> | sdec <in> <out.u16le>\n");
    return 2;
}
