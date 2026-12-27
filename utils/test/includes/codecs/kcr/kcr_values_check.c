// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_values_check.c: the rows of theory/noise_catalog/NoiseCatalog/Values.lean on the C of the coder of a plane. The
// Lean proves that a floor comes back where the coder codes each value before a context reads it. These rows test that
// on the coder itself, with its workers. Each call of a value goes through a call of this file, which marks the value.
// Each call of the contexts tests the marks of the places that Values.lean says it reads.
//
//     utils/test/includes/codecs/kcr/kcr_values_check.sh
#include "../../../../../includes/codecs/kcr/kcr_strip.h"

#define CHECK_MOST 700000u
#define CHECK_VALUES 4096u

static unsigned int s_passed;
static unsigned int s_failed;
static unsigned long long s_walk = 0x9E3779B97F4A7C15ULL;
static int s_values[CHECK_MOST];
static int s_back[CHECK_MOST];
static int s_before[CHECK_MOST];
// the lattice of the run, and a mark for each value that the run coded
static int *s_base;
static unsigned char s_coded[CHECK_MOST];
// the faults of the run's calls, which its workers add to, and the sites that went through the strips
static unsigned int s_faults;
static unsigned int s_sites;
// the sites that the run codes one more time. An encode whose room ran out codes its lattice again in a larger one
static unsigned int s_again;

static void check_fault(int holds)
{
    if (!holds)
    {
        (void)__atomic_fetch_add(&s_faults, 1u, __ATOMIC_RELAXED);
    }
}

static int check_known(const int *values, unsigned long long at)
{
    return __atomic_load_n(&s_coded[(values - s_base) + (long long)at], __ATOMIC_ACQUIRE) != 0u;
}

// Band.at of Values.lean: the place of column `x` of row `row`
static unsigned long long check_at(const unsigned long long stride[4], const KcrBand *band, unsigned long long row,
                                   unsigned long long x)
{
    const unsigned long long ny = band->size[2];
    const unsigned long long nz = band->size[1];
    return ((band->origin[0] + (row / (ny * nz))) * stride[0]) + ((band->origin[1] + ((row / ny) % nz)) * stride[1]) +
           ((band->origin[2] + (row % ny)) * stride[2]) + band->origin[3] + x;
}

static void check_row_found(const unsigned long long stride[4], const KcrBand *band, unsigned long long row,
                            KcrStripRow *found)
{
    kcr_strip_row_found(stride, band, row, found);
    check_fault(found->start == check_at(stride, band, row, 0ULL));
    check_fault((found->y == (row % band->size[2])) && (found->t == (row / (band->size[2] * band->size[1]))));
}

// Reads of Values.lean: each place holds its value before the site, and each context lies in its table
static unsigned long long check_contexts(const unsigned long long stride[4], const KcrBand *band, const int *values,
                                         const int *previous, const KcrStripRow *found, unsigned long long x,
                                         KcrContexts *contexts)
{
    const unsigned long long at = kcr_strip_contexts(stride, band, values, previous, found, x, contexts);
    const int north = found->y > 0ULL;
    check_fault(at == (found->start + x));
    check_fault((x < 1ULL) || check_known(values, at - 1ULL));
    check_fault((x < 2ULL) || check_known(values, at - 2ULL));
    check_fault(!north || check_known(values, at - stride[2]));
    check_fault(!north || (x < 1ULL) || check_known(values, at - stride[2] - 1ULL));
    check_fault(!north || ((x + 1ULL) >= band->size[3]) || check_known(values, at - stride[2] + 1ULL));
    check_fault((found->y < 2ULL) || check_known(values, at - (2ULL * stride[2])));
    check_fault((found->t < 1ULL) || check_known(values, at - stride[0]));
    check_fault((band->parent_ok == 0) || check_known(values, found->parent_row + kcr_parent_column(band, x)));
    if (check_known(values, at))
    {
        (void)__atomic_fetch_add(&s_again, 1u, __ATOMIC_RELAXED);
    }
    check_fault((contexts->class_at < 40u) && (contexts->bucket < 32u) && (contexts->second < 96u) &&
                (contexts->third < 144u) && (contexts->sign < 9u));
    (void)__atomic_fetch_add(&s_sites, 1u, __ATOMIC_RELAXED);
    return at;
}

static void check_marked(const int *value)
{
    __atomic_store_n(&s_coded[value - s_base], 1u, __ATOMIC_RELEASE);
}

static void check_strip_value(KcrRange *range, KcrStripModel *own, const KcrModel *shared, const KcrContexts *contexts,
                              int *value, unsigned int role)
{
    kcr_strip_value(range, own, shared, contexts, value, role);
    check_marked(value);
}

static void check_head_value(KcrRange *range, KcrModel *model, KcrApm *apm, const KcrContexts *contexts, int *value,
                             unsigned int role)
{
    kcr_head_value(range, model, apm, contexts, value, role);
    check_marked(value);
}

// the coder whole, with its four calls through this file
#define kcr_strip_row_found check_row_found
#define kcr_strip_contexts check_contexts
#define kcr_strip_value check_strip_value
#define kcr_head_value check_head_value
#include "../../../../../includes/codecs/kcr/compression_context.c"
#undef kcr_strip_row_found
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

// a fixed walk of 64-bit words (xorshift64), the same on every run
static unsigned long long check_next(void)
{
    s_walk ^= s_walk << 13u;
    s_walk ^= s_walk >> 7u;
    s_walk ^= s_walk << 17u;
    return s_walk;
}

// a run begins over the lattice `values`: no value has a mark, and no call has a fault
static void check_begun(int *values)
{
    s_base = values;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_coded, .bytes = EMBED_SIZEOF(s_coded), .val = 0);
    s_faults = 0u;
    s_sites = 0u;
    s_again = 0u;
}

// Whether the run coded each of `count` values with no fault, and some of them through strips. The run is one pass over
// the lattice, or with `more` a count of whole passes past one
static int check_whole(unsigned long long count, int more)
{
    const unsigned int first = s_sites - s_again;
    int whole = (s_faults == 0u) && (first != 0u) && ((s_sites % first) == 0u) && ((s_again != 0u) == (more != 0));
    for (unsigned long long at = 0ULL; whole && (at < count); at += 1ULL)
    {
        whole = (s_coded[at] != 0u);
    }
    return whole;
}

// The lattice of `extent` coded and decoded, with the marks tested both ways, and then decoded from damaged streams.
// `kind` 0 draws small values, 1 draws wide ones, and 2 draws mostly 0. A damaged decode can refuse. It must stop, and
// each of its contexts must read coded values and lie in its table
static void check_floor(const char *name, const unsigned long long extent[4], unsigned int planes, unsigned int kind,
                        int before, unsigned int damaged)
{
    const unsigned long long count = extent[0] * extent[1] * extent[2] * extent[3];
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const unsigned long long word = check_next();
        const unsigned long long span = (kind == 0u) ? 33ULL : ((kind == 1u) ? (1ULL << 30u) : 3ULL);
        const int value = (int)((word >> 8u) % span) - (int)(span / 2ULL);
        s_values[at] = ((kind == 2u) && ((word & 15ULL) != 0ULL)) ? 0 : value;
        s_before[at] = value / 2;
    }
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
    code.previous = before ? s_before : EMBED_NULL;
    check_begun(s_values);
    const int coded = (compression_context_encode(&code) == 0L) && check_whole(count, kind == 1u);
    check_line(name, "the encode codes each value after each value that its contexts read", coded);
    back.stream = stream;
    back.bits = bits;
    back.coefficients = s_back;
    back.error = &error;
    back.planes = planes;
    back.previous = before ? s_before : EMBED_NULL;
    check_begun(s_back);
    int same = coded && (compression_context_decode(&back) == 0L) && check_whole(count, 0);
    for (unsigned long long at = 0ULL; same && (at < count); at += 1ULL)
    {
        same = (s_back[at] == s_values[at]);
    }
    check_line(name, "the decode keeps that order, and each value comes back", same);
    // Explicit cast: the limbs lie in the cells of this call, and the damage goes into them
    unsigned int *const limbs = (unsigned int *)(unsigned long long)stream;
    const unsigned long long words = bits / 32ULL;
    int stops = coded && (words != 0ULL);
    for (unsigned int round = 0u; stops && (round < damaged); round += 1u)
    {
        for (unsigned int harm = 0u; harm < 8u; harm += 1u)
        {
            limbs[check_next() % words] = (unsigned int)check_next();
        }
        check_begun(s_back);
        (void)compression_context_decode(&back);
        stops = (s_faults == 0u) && (s_again == 0u);
    }
    if (damaged != 0u)
    {
        check_line(name, "each damaged stream stops, and its contexts read coded values inside their tables", stops);
    }
    compression_cells_release(&cells);
}

// The values of the value's row: each power of two to 2^31, its neighbors, and their negatives, then random words
static int check_value_at(unsigned int at)
{
    const long long power = 1LL << ((at / 6u) % 31u);
    const long long near = power + (long long)((at / 2u) % 3u) - 1LL;
    const long long word = (long long)(check_next() >> (33u + (check_next() % 31ULL)));
    const long long drawn = (at < 186u) ? near : word;
    return (int)(((at & 1u) != 0u) ? -drawn : drawn);
}

// value_follow on the two coders of a value, over random contexts
static int check_values(int strip, KcrModel *model, KcrApm *apm, KcrStripModel *own, unsigned char *bytes,
                        unsigned long long room)
{
    static KcrContexts contexts[CHECK_VALUES];
    unsigned long long length = 0ULL;
    for (unsigned int role = KCR_ROLE_ENCODE; role <= KCR_ROLE_DECODE; role += 1u)
    {
        kcr_model_reset(model, 1u);
        kcr_apm_reset(&(*apm)[0][0][0], (unsigned long long)KCR_TOKENS * KCR_BUCKETS * KCR_APM_POINTS);
        kcr_strip_model_begun(own, model, (const KcrApm *)apm, 3u);
        KcrRange range;
        kcr_range_start(&range, role, bytes, (role == KCR_ROLE_ENCODE) ? room : length);
        for (unsigned int at = 0u; at < CHECK_VALUES; at += 1u)
        {
            if (role == KCR_ROLE_ENCODE)
            {
                const unsigned long long word = check_next();
                contexts[at] = (KcrContexts){3u,
                                             (unsigned int)(word % 32ULL),
                                             (unsigned int)((word >> 8u) % 96ULL),
                                             (unsigned int)((word >> 16u) % 144ULL),
                                             (unsigned int)((word >> 24u) % 9ULL),
                                             0u};
                s_values[at] = check_value_at(at);
            }
            int *const value = (role == KCR_ROLE_ENCODE) ? &s_values[at] : &s_back[at];
            if (strip)
            {
                kcr_strip_value(&range, own, model, &contexts[at], value, role);
            }
            else
            {
                kcr_head_value(&range, model, apm, &contexts[at], value, role);
            }
        }
        length = (role == KCR_ROLE_ENCODE) ? kcr_range_finish(&range) : length;
    }
    int same = (length <= room);
    for (unsigned int at = 0u; same && (at < CHECK_VALUES); at += 1u)
    {
        same = (s_back[at] == s_values[at]);
    }
    return same;
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static KcrModel model;
    static KcrApm apm;
    static KcrStripModel own;
    static unsigned char bytes[CHECK_VALUES * 16u];
    check_line("value", "4,096 values of the head, each power of two to 2^30 among them, come back",
               check_values(0, &model, &apm, &own, bytes, EMBED_SIZEOF(bytes)));
    check_line("value", "4,096 values of a strip, each power of two to 2^30 among them, come back",
               check_values(1, &model, &apm, &own, bytes, EMBED_SIZEOF(bytes)));

    const unsigned long long wide[4] = {1ULL, 1ULL, 601ULL, 715ULL};
    const unsigned long long narrow[4] = {1ULL, 1ULL, 3500ULL, 129ULL};
    const unsigned long long frames[4] = {5ULL, 1ULL, 291ULL, 333ULL};
    const unsigned long long slabs[4] = {2ULL, 5ULL, 211ULL, 257ULL};
    check_floor("wide", wide, 1u, 0u, 0, 12u);
    check_floor("wide with a lattice before", wide, 1u, 0u, 1, 0u);
    check_floor("narrow, mostly 0", narrow, 1u, 2u, 0, 12u);
    check_floor("frames", frames, 1u, 0u, 0, 12u);
    check_floor("frames of wide values", frames, 1u, 1u, 0, 0u);
    check_floor("two planes of slabs", slabs, 2u, 0u, 0, 12u);

    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  kcr_values_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
