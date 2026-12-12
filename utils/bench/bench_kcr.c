// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// bench_kcr.c: the lossless coder of includes/codecs/kcr on files, built by bench_kcr.sh into build/bench/kcr.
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
#include "includes/codecs/kcr/kcr_codec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CODER_TOWER 0u
#define CODER_WEIGHTED 1u
#define CODER_SC 2u
#define CODER_TOWER_ONE 3u
#define CODER_TOWER_97M 4u
#define CODER_TOWER_137 5u
#define CODERS 6u
#define CODER_TOWERS ((1u << CODER_TOWER) | (1u << CODER_TOWER_ONE) | (1u << CODER_TOWER_97M) | (1u << CODER_TOWER_137))
#define CODER_UNMIXED 0x80u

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

static void *must(void *pointer)
{
    if (pointer == NULL)
    {
        fprintf(stderr, "kcr: out of memory\n");
        exit(2);
    }
    return pointer;
}

static unsigned char *read_all(const char *path, unsigned long long *length)
{
    FILE *file = fopen(path, "rb");
    if (file == NULL)
    {
        perror(path);
        exit(2);
    }
    fseek(file, 0L, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0L, SEEK_SET);
    unsigned char *bytes = must(malloc((size_t)size + 1u));
    if (fread(bytes, 1u, (size_t)size, file) != (size_t)size)
    {
        fprintf(stderr, "kcr: short read of %s\n", path);
        exit(2);
    }
    fclose(file);
    *length = (unsigned long long)size;
    return bytes;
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

// The coders named: tower, weighted, sc or select, each with -fast after it or not
static int coders_named(const char *name, unsigned int *allowed, unsigned int *mix)
{
    const size_t length = strlen(name);
    const int fast = (length > 5u) && (strcmp(name + length - 5u, "-fast") == 0);
    char base[16];
    snprintf(base, sizeof(base), "%.*s", (int)(fast ? (length - 5u) : length), name);
    *mix = fast ? 0u : 1u;
    if (strcmp(base, "tower") == 0)
    {
        *allowed = 1u << CODER_TOWER;
    }
    else if (strcmp(base, "tower97") == 0)
    {
        *allowed = 1u << CODER_TOWER_97M;
    }
    else if (strcmp(base, "tower137") == 0)
    {
        *allowed = 1u << CODER_TOWER_137;
    }
    else if (strcmp(base, "tower1") == 0)
    {
        *allowed = 1u << CODER_TOWER_ONE;
    }
    else if (strcmp(base, "weighted") == 0)
    {
        *allowed = 1u << CODER_WEIGHTED;
    }
    else if (strcmp(base, "sc") == 0)
    {
        *allowed = 1u << CODER_SC;
    }
    else if (strcmp(base, "select") == 0)
    {
        *allowed = (1u << CODER_TOWER_97M) | (1u << CODER_TOWER_137) | (1u << CODER_WEIGHTED) | (1u << CODER_SC);
    }
    else
    {
        return 0;
    }
    return 1;
}

// `encoding` takes the two outputs, `carry` the two residual planes, and an encode with the tower allowed its work copy
static void coder_open(Coder *coder, unsigned long long width, unsigned long long height, unsigned int allowed,
                       unsigned int mix, int encoding, int carry)
{
    const unsigned long long pixels = width * height;
    coder->width = width;
    coder->height = height;
    coder->allowed = allowed;
    coder->mix = mix;
    const unsigned int towers = CODER_TOWERS;
    coder->work = (encoding && ((allowed & towers) != 0u)) ? must(malloc(pixels * sizeof(int))) : NULL;
    coder->line = must(malloc(2ULL * ((width > height) ? width : height) * sizeof(int)));
    coder->scratch = must(malloc(KCR_PLANE_SCRATCH(width) * sizeof(int)));
    coder->capacity = (pixels * 3ULL) + 4096ULL;
    coder->best = encoding ? must(malloc(coder->capacity)) : NULL;
    coder->trial = encoding ? must(malloc(coder->capacity)) : NULL;
    coder->best_residuals = carry ? must(malloc(pixels * sizeof(int))) : NULL;
    coder->trial_residuals = (carry && encoding) ? must(malloc(pixels * sizeof(int))) : NULL;
    coder->model = must(malloc(sizeof(KcrModel)));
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
        KcrTower tower;
        kcr_tower_plan(extent, &tower);
        if (which == CODER_TOWER_ONE)
        {
            kcr_tower_limit(&tower, 1u);
        }
        kcr_tower_ruleset(&tower, (which == CODER_TOWER_97M)   ? KCR_RULESET_97M
                                  : (which == CODER_TOWER_137) ? KCR_RULESET_137
                                                               : KCR_RULESET_53);
        KcrContextSource source = {NULL};
        if (role == KCR_ROLE_ENCODE)
        {
            memcpy(coder->work, values, pixels * sizeof(int));
            if (!kcr_tower_lift(&tower, coder->work, coder->line))
            {
                return 0ULL;
            }
            kcr_context_code(&tower, coder->work, &source, coder->model, &range);
        }
        else
        {
            memset(values, 0, pixels * sizeof(int));
            kcr_context_code(&tower, values, &source, coder->model, &range);
            kcr_tower_lower(&tower, values, coder->line);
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

// The shortest allowed coder of one frame: its number, and its bytes in `*chosen`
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
            coder_run(coder, which, KCR_ROLE_ENCODE, values, previous, reference, NULL, 0ULL);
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
        fprintf(stderr, "kcr: no coder takes the frame\n");
        exit(1);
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

static int encode_pgm(const char *in_path, const char *out_path, const char *coders)
{
    unsigned int allowed = 0u;
    unsigned int mix = 1u;
    if (!coders_named(coders, &allowed, &mix))
    {
        fprintf(stderr, "kcr: the coders are tower, tower1, tower97, tower137, weighted, sc or select, -fast or not\n");
        return 2;
    }
    unsigned long long length = 0ULL;
    unsigned char *pgm = read_all(in_path, &length);
    unsigned long long at = 2ULL;
    const unsigned long long width = (unsigned long long)pgm_number(pgm, length, &at);
    const unsigned long long height = (unsigned long long)pgm_number(pgm, length, &at);
    const unsigned int max_value = (unsigned int)pgm_number(pgm, length, &at);
    at += 1ULL;
    const unsigned long long pixels = width * height;
    const unsigned long long sample_bytes = (max_value > 255u) ? 2ULL : 1ULL;
    if ((pgm[0] != 'P') || (pgm[1] != '5') || ((at + (pixels * sample_bytes)) > length))
    {
        fprintf(stderr, "kcr: %s is no binary PGM with all its samples\n", in_path);
        return 2;
    }
    const int offset = (int)((max_value + 1u) / 2u);
    int *values = must(malloc(pixels * sizeof(int)));
    for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
    {
        const unsigned char *sample = &pgm[at + (index * sample_bytes)];
        values[index] = ((sample_bytes == 2ULL) ? ((sample[0] << 8) | sample[1]) : sample[0]) - offset;
    }
    free(pgm);
    Coder coder;
    coder_open(&coder, width, height, allowed, mix, 1, 0);
    unsigned long long coded = 0ULL;
    const unsigned char *chosen = NULL;
    const unsigned int which = frame_encode(&coder, values, NULL, NULL, &coded, &chosen);
    unsigned char head[17];
    memcpy(head, "KCR2", 4u);
    put32(head + 4, (unsigned int)width);
    put32(head + 8, (unsigned int)height);
    put32(head + 12, max_value);
    head[16] = (unsigned char)(which | ((mix == 0u) ? CODER_UNMIXED : 0u));
    FILE *out = fopen(out_path, "wb");
    if ((out == NULL) || (fwrite(head, 1u, 17u, out) != 17u) || (fwrite(chosen, 1u, (size_t)coded, out) != coded))
    {
        perror(out_path);
        return 2;
    }
    fclose(out);
    return 0;
}

static int decode_pgm(const char *in_path, const char *out_path)
{
    unsigned long long length = 0ULL;
    unsigned char *file = read_all(in_path, &length);
    if ((length < 17ULL) || (memcmp(file, "KCR2", 4u) != 0))
    {
        fprintf(stderr, "kcr: %s is no kcr frame\n", in_path);
        return 2;
    }
    const unsigned long long width = get32(file + 4);
    const unsigned long long height = get32(file + 8);
    const unsigned int max_value = get32(file + 12);
    const unsigned int which = file[16] & ~CODER_UNMIXED;
    const unsigned int mix = ((file[16] & CODER_UNMIXED) != 0u) ? 0u : 1u;
    const unsigned long long pixels = width * height;
    Coder coder;
    coder_open(&coder, width, height, 0u, mix, 0, 0);
    int *values = must(malloc(pixels * sizeof(int)));
    if ((which >= CODERS) || (coder_run(&coder, which, KCR_ROLE_DECODE, values, NULL, NULL, file + 17, length - 17ULL) == 0ULL))
    {
        fprintf(stderr, "kcr: %s does not decode\n", in_path);
        return 1;
    }
    const int offset = (int)((max_value + 1u) / 2u);
    const unsigned long long sample_bytes = (max_value > 255u) ? 2ULL : 1ULL;
    FILE *out = fopen(out_path, "wb");
    if (out == NULL)
    {
        perror(out_path);
        return 2;
    }
    fprintf(out, "P5\n%llu %llu\n%u\n", width, height, max_value);
    for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
    {
        const int value = values[index] + offset;
        if ((value < 0) || (value > (int)max_value))
        {
            fprintf(stderr, "kcr: a decoded sample is outside the PGM's range\n");
            return 1;
        }
        if (sample_bytes == 2ULL)
        {
            fputc((value >> 8) & 0xFF, out);
        }
        fputc(value & 0xFF, out);
    }
    fclose(out);
    return 0;
}

static int encode_stream(char **argv)
{
    unsigned int allowed = 0u;
    unsigned int mix = 1u;
    if (!coders_named(argv[8], &allowed, &mix))
    {
        fprintf(stderr, "kcr: the coders are tower, tower1, tower97, tower137, weighted, sc or select, -fast or not\n");
        return 2;
    }
    const unsigned long long width = strtoull(argv[4], NULL, 10);
    const unsigned long long height = strtoull(argv[5], NULL, 10);
    const unsigned long long frames = strtoull(argv[6], NULL, 10);
    const unsigned int max_value = (unsigned int)strtoul(argv[7], NULL, 10);
    const unsigned long long pixels = width * height;
    // one frame at a time: the memory holds one frame of the input, whatever the count of frames
    FILE *in = fopen(argv[2], "rb");
    if (in == NULL)
    {
        perror(argv[2]);
        return 2;
    }
    fseek(in, 0L, SEEK_END);
    const unsigned long long length = (unsigned long long)ftell(in);
    fseek(in, 0L, SEEK_SET);
    if (length != (frames * pixels * 2ULL))
    {
        fprintf(stderr, "kcr: %s holds %llu bytes, not %llu frames\n", argv[2], length, frames);
        return 2;
    }
    unsigned char *raw = must(malloc(pixels * 2ULL));
    const int offset = (int)((max_value + 1u) / 2u);
    Coder coder;
    coder_open(&coder, width, height, allowed, mix, 1, 1);
    int *values = must(malloc(pixels * sizeof(int)));
    int *before = must(calloc(pixels, sizeof(int)));
    int *reference = must(calloc(pixels, sizeof(int)));
    int has_before = 0;
    FILE *out = fopen(argv[3], "wb");
    if (out == NULL)
    {
        perror(argv[3]);
        return 2;
    }
    unsigned char head[20];
    memcpy(head, "KCS2", 4u);
    put32(head + 4, (unsigned int)width);
    put32(head + 8, (unsigned int)height);
    put32(head + 12, (unsigned int)frames);
    put32(head + 16, max_value);
    fwrite(head, 1u, 20u, out);
    for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
    {
        if (fread(raw, 1u, (size_t)(pixels * 2ULL), in) != (size_t)(pixels * 2ULL))
        {
            fprintf(stderr, "kcr: short read of frame %llu\n", frame);
            return 2;
        }
        for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
        {
            values[index] = (raw[2ULL * index] | (raw[(2ULL * index) + 1ULL] << 8)) - offset;
        }
        unsigned long long coded = 0ULL;
        const unsigned char *chosen = NULL;
        const unsigned int which = frame_encode(&coder, values, has_before ? before : NULL,
                                                (frame > 0ULL) ? reference : NULL, &coded, &chosen);
        unsigned char frame_head[5];
        frame_head[0] = (unsigned char)(which | ((mix == 0u) ? CODER_UNMIXED : 0u));
        put32(frame_head + 1, (unsigned int)coded);
        fwrite(frame_head, 1u, 5u, out);
        fwrite(chosen, 1u, (size_t)coded, out);
        // the plane path's residuals carry to the next frame; a tower's frame carries none. Each frame's samples are
        // the next frame's reference
        has_before = (which == CODER_WEIGHTED) || (which == CODER_SC);
        if (has_before)
        {
            memcpy(before, coder.best_residuals, pixels * sizeof(int));
        }
        memcpy(reference, values, pixels * sizeof(int));
    }
    fclose(in);
    fclose(out);
    return 0;
}

static int decode_stream(char **argv)
{
    FILE *in = fopen(argv[2], "rb");
    unsigned char head[20];
    if ((in == NULL) || (fread(head, 1u, 20u, in) != 20u) || (memcmp(head, "KCS2", 4u) != 0))
    {
        fprintf(stderr, "kcr: %s is no kcr stream\n", argv[2]);
        return 2;
    }
    const unsigned long long width = get32(head + 4);
    const unsigned long long height = get32(head + 8);
    const unsigned long long frames = get32(head + 12);
    const unsigned int max_value = get32(head + 16);
    const unsigned long long pixels = width * height;
    const int offset = (int)((max_value + 1u) / 2u);
    Coder coder;
    coder_open(&coder, width, height, 0u, 1u, 0, 1);
    int *values = must(malloc(pixels * sizeof(int)));
    int *before = must(calloc(pixels, sizeof(int)));
    int *reference = must(calloc(pixels, sizeof(int)));
    int has_before = 0;
    FILE *out = fopen(argv[3], "wb");
    if (out == NULL)
    {
        perror(argv[3]);
        return 2;
    }
    // one frame's bytes at a time; a frame larger than an encode's room for it is no frame of this coder
    unsigned char *bytes = must(malloc(coder.capacity));
    for (unsigned long long frame = 0ULL; frame < frames; frame += 1ULL)
    {
        unsigned char frame_head[5];
        if (fread(frame_head, 1u, 5u, in) != 5u)
        {
            fprintf(stderr, "kcr: the stream ends inside frame %llu\n", frame);
            return 1;
        }
        const unsigned int which = frame_head[0] & ~CODER_UNMIXED;
        coder.mix = ((frame_head[0] & CODER_UNMIXED) != 0u) ? 0u : 1u;
        const unsigned long long coded = get32(frame_head + 1);
        if ((which >= CODERS) || (coded > coder.capacity) || (fread(bytes, 1u, (size_t)coded, in) != (size_t)coded) ||
            (coder_run(&coder, which, KCR_ROLE_DECODE, values, has_before ? before : NULL,
                       (frame > 0ULL) ? reference : NULL, bytes, coded) == 0ULL))
        {
            fprintf(stderr, "kcr: frame %llu does not decode\n", frame);
            return 1;
        }
        for (unsigned long long index = 0ULL; index < pixels; index += 1ULL)
        {
            const int value = values[index] + offset;
            fputc(value & 0xFF, out);
            fputc((value >> 8) & 0xFF, out);
        }
        has_before = (which == CODER_WEIGHTED) || (which == CODER_SC);
        if (has_before)
        {
            memcpy(before, coder.best_residuals, pixels * sizeof(int));
        }
        memcpy(reference, values, pixels * sizeof(int));
    }
    fclose(in);
    fclose(out);
    return 0;
}

int main(int argc, char **argv)
{
    if ((argc == 5) && (strcmp(argv[1], "enc") == 0))
    {
        return encode_pgm(argv[2], argv[3], argv[4]);
    }
    if ((argc == 4) && (strcmp(argv[1], "dec") == 0))
    {
        return decode_pgm(argv[2], argv[3]);
    }
    if ((argc == 9) && (strcmp(argv[1], "senc") == 0))
    {
        return encode_stream(argv);
    }
    if ((argc == 4) && (strcmp(argv[1], "sdec") == 0))
    {
        return decode_stream(argv);
    }
    fprintf(stderr, "kcr enc <in.pgm> <out> <coders> | dec <in> <out.pgm> | senc <in.u16le> <out> <width> <height> "
                    "<frames> <maxval> <coders> | sdec <in> <out.u16le>\n");
    return 2;
}
