// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_workers_check.c: the rows of theory/noise_catalog/NoiseCatalog/Workers.lean on the C of the coder of a plane. The
// Lean proves that the workers change no value and no byte. These rows code one lattice with 1 to 16 workers, with
// pauses at random places, and compare each byte. Each read of a context tests row_reads of the Lean: no job reads a
// value that another job of its round codes.
//
//     utils/test/includes/codecs/kcr/kcr_workers_check.sh
#include "../../../../../includes/codecs/kcr/compression.h"
#include "../../../../../includes/codecs/kcr/kcr_internal.h"
#include "../../../../../includes/codecs/kcr/kcr_strip.h"
#include "../../../../../includes/platform/platform.h"

#define CHECK_VALUES 524288u
#define CHECK_LIMBS (CHECK_VALUES * 2u)
#define CHECK_STRIPS 4096u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0xA0761D6478BD642FULL;
static int s_values[CHECK_VALUES];
static int s_back[CHECK_VALUES];
static unsigned int s_stream[CHECK_LIMBS];
// the tag of the job that coded each value: its floor, its round and its strip. It is 1 for the head and for a first
// column, as no job of a round codes them. It is 0 for a value with no code yet
static unsigned long long s_tag[CHECK_VALUES];
// the thread that coded the last row of each strip
static unsigned int s_last[CHECK_STRIPS];
static const int *s_base;
static unsigned int s_faults;
static unsigned int s_reads;
static unsigned int s_moves;
static unsigned int s_threads;
static unsigned int s_run;
static unsigned int s_workers = 1u;
static _Thread_local unsigned long long s_now;
static _Thread_local unsigned long long s_pause;
static _Thread_local unsigned int s_seen;
static _Thread_local unsigned int s_id;

static unsigned long long check_processors(void)
{
    return s_workers;
}

// the tag of column `x` of row `row`: Later of Workers.lean, or 1 for a first column
static unsigned long long check_tag(const KcrBand *band, unsigned long long row, unsigned long long x)
{
    const unsigned long long round = row + (x / KCR_STRIP_COLUMNS);
    const unsigned long long place = (band->origin[2] * 65536ULL) + band->origin[3] + (x / KCR_STRIP_COLUMNS);
    return ((x % KCR_STRIP_COLUMNS) == 0ULL) ? 1ULL
                                             : ((((unsigned long long)band->level + 1ULL) << 56u) |
                                                ((round & 0xFFFFFFULL) << 32u) | (place & 0xFFFFFFFFULL));
}

// row_reads of Workers.lean at one read: the value has its code, and a value of this floor and round is of the
// job's own strip
static void check_read(const int *values, unsigned long long at)
{
    const unsigned long long tag = __atomic_load_n(&s_tag[&values[at] - s_base], __ATOMIC_RELAXED);
    const int other = ((tag >> 32u) == (s_now >> 32u)) && (tag != s_now);
    const int fault = (s_now > 1ULL) && ((tag == 0ULL) || other);
    (void)__atomic_fetch_add(&s_faults, fault ? 1u : 0u, __ATOMIC_RELAXED);
    (void)__atomic_fetch_add(&s_reads, (s_now > 1ULL) ? 1u : 0u, __ATOMIC_RELAXED);
}

static unsigned long long check_contexts(const unsigned long long stride[4], const KcrBand *band, const int *values,
                                         const int *previous, const KcrStripRow *found, unsigned long long x,
                                         KcrContexts *contexts)
{
    const unsigned long long row = (found->t * band->size[2] * band->size[1]) + found->y;
    const unsigned long long at = kcr_strip_contexts(stride, band, values, previous, found, x, contexts);
    s_now = check_tag(band, row, x);
    if (x >= 1ULL)
    {
        check_read(values, at - 1ULL);
    }
    if (x >= 2ULL)
    {
        check_read(values, at - 2ULL);
    }
    if (found->y > 0ULL)
    {
        check_read(values, at - stride[2]);
        if ((x + 1ULL) < band->size[3])
        {
            check_read(values, (at - stride[2]) + 1ULL);
        }
        if (x >= 1ULL)
        {
            check_read(values, (at - stride[2]) - 1ULL);
        }
    }
    if (found->y > 1ULL)
    {
        check_read(values, at - (2ULL * stride[2]));
    }
    if (found->t > 0ULL)
    {
        check_read(values, at - stride[0]);
    }
    if (band->parent_ok != 0)
    {
        check_read(values, found->parent_row + kcr_parent_column(band, x));
    }
    return at;
}

// A pause of a random length at one value in 256. It moves the workers against each other
static void check_paused(void)
{
    if (s_seen != s_run)
    {
        s_seen = s_run;
        s_id = __atomic_add_fetch(&s_threads, 1u, __ATOMIC_RELAXED);
        s_pause = 0x9E3779B97F4A7C15ULL * (unsigned long long)((s_run * 64u) + s_id);
    }
    s_pause ^= s_pause << 13u;
    s_pause ^= s_pause >> 7u;
    s_pause ^= s_pause << 17u;
    if ((s_workers > 1u) && ((s_pause & 255ULL) == 0ULL))
    {
        for (unsigned long long spin = (s_pause >> 8u) & 4095ULL; spin != 0ULL; spin -= 1ULL)
        {
            __atomic_signal_fence(__ATOMIC_SEQ_CST);
        }
    }
}

static void check_strip_value(KcrRange *range, KcrStripModel *own, const KcrModel *shared, const KcrContexts *contexts,
                              int *value, unsigned int role)
{
    check_paused();
    kcr_strip_value(range, own, shared, contexts, value, role);
    __atomic_store_n(&s_tag[value - s_base], s_now, __ATOMIC_RELAXED);
    if (s_now > 1ULL)
    {
        const unsigned int strip = (unsigned int)(((unsigned long long)own / EMBED_SIZEOF(*own)) % CHECK_STRIPS);
        const unsigned int last = __atomic_exchange_n(&s_last[strip], s_id, __ATOMIC_RELAXED);
        (void)__atomic_fetch_add(&s_moves, ((last != 0u) && (last != s_id)) ? 1u : 0u, __ATOMIC_RELAXED);
    }
}

static void check_head_value(KcrRange *range, KcrModel *model, KcrApm *apm, const KcrContexts *contexts, int *value,
                             unsigned int role)
{
    kcr_head_value(range, model, apm, contexts, value, role);
    __atomic_store_n(&s_tag[value - s_base], 1ULL, __ATOMIC_RELAXED);
}

// the coder whole, with its count of processors and three calls through this file
#define platform_processors check_processors
#define kcr_strip_contexts check_contexts
#define kcr_strip_value check_strip_value
#define kcr_head_value check_head_value
#include "../../../../../includes/codecs/kcr/compression_context.c"
#undef platform_processors
#undef kcr_strip_contexts
#undef kcr_strip_value
#undef kcr_head_value

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static void check_count(const char *name, unsigned long long count)
{
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "        ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, " ");
    mmgr_line_decimal(out, count, 1u);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

static void check_begun(const int *values, unsigned int workers)
{
    s_base = values;
    s_workers = workers;
    s_run += 1u;
    s_threads = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tag, .bytes = EMBED_SIZEOF(s_tag), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_last, .bytes = EMBED_SIZEOF(s_last), .val = 0);
}

// One lattice coded by each count of workers. Each other code must equal the code of 1 worker
static void check_floor(const char *name, const unsigned long long extent[4], unsigned int planes,
                        unsigned long long *most)
{
    static const unsigned int crews[7] = {1u, 2u, 3u, 4u, 8u, 16u, 4u};
    const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned long long word = check_next();
        s_values[at] = (int)((word >> 8u) % (((at / 4096ULL) % 3ULL == 0ULL) ? 3ULL : 65ULL)) - 1;
    }
    unsigned long long first = 0ULL;
    int alike = 1;
    int back_alike = 1;
    s_faults = 0u;
    for (unsigned int crew = 0u; crew < 7u; crew += 1u)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        CompressionCells cells;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
        unsigned long long bits = 0ULL;
        unsigned long long chunks = 0ULL;
        const unsigned long long *offsets = EMBED_NULL;
        const unsigned int *stream = EMBED_NULL;
        CompressionContextEncodeRequest code;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
        CompressionContextDecodeRequest back;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &back, .bytes = EMBED_SIZEOF(back), .val = 0);
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            code.extent[axis] = extent[axis];
            back.extent[axis] = extent[axis];
        }
        code.coefficients = s_values;
        code.chunks = &chunks;
        code.bits = &bits;
        code.offsets = &offsets;
        code.stream = &stream;
        code.error = &error;
        code.planes = planes;
        code.cells = &cells;
        check_begun(s_values, crews[crew]);
        alike = alike && (compression_context_encode(&code) == 0L) && (((bits + 31ULL) / 32ULL) <= CHECK_LIMBS);
        *most = (s_threads > *most) ? s_threads : *most;
        first = (crew == 0u) ? bits : first;
        alike = alike && (bits == first) && (bits != 0ULL);
        // a code is whole bytes, and its last limb can hold fewer than 4 of them
        for (unsigned long long limb = 0ULL; alike && (limb < ((bits + 31ULL) / 32ULL)); limb += 1ULL)
        {
            s_stream[limb] = (crew == 0u) ? stream[limb] : s_stream[limb];
            alike = (s_stream[limb] == stream[limb]);
        }
        back.stream = s_stream;
        back.bits = first;
        back.coefficients = s_back;
        back.error = &error;
        back.planes = planes;
        check_begun(s_back, crews[crew]);
        back_alike = back_alike && alike && (compression_context_decode(&back) == 0L);
        for (unsigned long long at = 0ULL; back_alike && (at < count); at += 1ULL)
        {
            back_alike = (s_back[at] == s_values[at]);
        }
        compression_cells_release(&cells);
    }
    check_line(name, "1, 2, 3, 4, 8 and 16 workers write the same bytes", alike);
    check_line(name, "each count of workers decodes the code of 1 worker", back_alike);
    check_line(name, "a job reads coded values alone, and none that another job of its round codes", s_faults == 0u);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    const unsigned long long wide[4] = {1ULL, 1ULL, 401ULL, 1027ULL};
    const unsigned long long frames[4] = {5ULL, 1ULL, 291ULL, 333ULL};
    const unsigned long long slabs[4] = {2ULL, 5ULL, 211ULL, 227ULL};
    unsigned long long most = 0ULL;
    check_floor("wide", wide, 1u, &most);
    check_floor("frames", frames, 1u, &most);
    check_floor("two planes of slabs", slabs, 2u, &most);
    check_line("reached", "many threads coded values, and strips moved between them",
               (most > 2ULL) && (s_moves != 0u) && (s_reads != 0u));
    check_count("the most threads that coded values in one encode:", most);
    check_count("strips that moved to another thread:", s_moves);
    check_count("reads tested:", s_reads);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  kcr_workers_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
