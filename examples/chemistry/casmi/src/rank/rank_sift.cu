// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_sift.cu: casmi_driver --rank TRAIN CFG sift. Two tests of the reserved queries, on the record machine and the
// stored bits.
//
// - bound: a measured m/z x = n / d as a range of neutral masses in femtodaltons. Let M = n |z| 10^16. An ion I is
//   inside the envelope exactly where ceil(M N_high / (d (D_high + N_high))) <= I <= floor(M N_low / (d (D_low +
//   N_low))), and I >= 1. I = 10 (molecules m + added) - z e rises with m, and so m has a range too. The device gives
//   the two ends of that range for each query and for each query peak. The host reads them and sets no value of its
//   own against a measured one.
// - check: each train formula's mass inside its query's range exactly where the window stage puts it inside.
// - sift: each formula over the train's element sets whose mass is inside a query's range. Each element of a set
//   counts from 1 to the most that a train formula of that set holds. Two valence conditions then hold on each.
// - pick: each formula of the sift, its pieces the sub-formulas of its ion's formula. A piece explains a peak where
//   the piece's mass is inside that peak's range. The device sums each formula's explained intensity and compares it
//   with the answer's. The answer's place counts the formulas whose sum is not below its own.

#include "../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "rank_internal.h"
#include "rank_mass.h"

#include "../../../../../includes/platform/platform_device.h"

#include "../../../../../src/cu/engine/engine.h"
#include "../mass/mass.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the elements that the sift reads, carbon and hydrogen first
#define RANK_SIFT_ELEMENTS 17u
#define RANK_SIFT_CARBON 0u
#define RANK_SIFT_HYDROGEN 1u
#define RANK_SIFT_NONE RANK_SIFT_ELEMENTS

// the most element sets the train's formulas name
#define RANK_SIFT_SETS_MAX 4096u

// the adduct record: molecules and charge in 8 bits each, then the added mass in 64 bits, each two's complement
#define RANK_SIFT_SMALL_BITS 8u
#define RANK_SIFT_SMALL_MAX 127LL
#define RANK_SIFT_CHARGE_OFFSET 8u
#define RANK_SIFT_ADDED_OFFSET 16u
#define RANK_SIFT_ADDED_BITS 64u
#define RANK_SIFT_ADDUCT_LIMBS 3u

// the target record, a measured m/z: its mantissa at bit 0 and its exponent at bit 64
#define RANK_SIFT_EXPONENT_OFFSET 64u
#define RANK_SIFT_TARGET_LIMBS 3u

// 10^12, the unit of a reciprocal place
#define RANK_SIFT_PICO 1000000000000ULL

// one element's symbol and its least and its highest valence
typedef struct
{
    const char *symbol;
    unsigned int least;
    unsigned int most;
} RankSiftValence;

static const RankSiftValence s_rank_sift_valence[RANK_SIFT_ELEMENTS] = {
    {"C", 4u, 4u},  {"H", 1u, 1u},  {"N", 3u, 5u},  {"O", 2u, 2u},  {"F", 1u, 1u},  {"Cl", 1u, 1u},
    {"Br", 1u, 1u}, {"I", 1u, 5u},  {"S", 2u, 6u},  {"P", 3u, 5u},  {"Si", 4u, 4u}, {"B", 3u, 3u},
    {"As", 3u, 5u}, {"Se", 2u, 6u}, {"Sn", 2u, 4u}, {"Na", 1u, 1u}, {"K", 1u, 1u}};

// each element's monoisotope in the isotope table, and its mass in femtodaltons
typedef struct
{
    unsigned int isotope[RANK_SIFT_ELEMENTS];
    long long mass[RANK_SIFT_ELEMENTS];
} RankSiftTable;

// a formula as a count of each element, and the set of the elements whose count is above 0, bit e for element e
typedef struct
{
    unsigned int mask;
    unsigned int count[RANK_SIFT_ELEMENTS];
} RankSiftCounts;

// an element set of the train's formulas, and the most of each element that a formula of the set holds
typedef struct
{
    unsigned int mask;
    unsigned int most[RANK_SIFT_ELEMENTS];
} RankSiftSet;

static RankSiftSet s_rank_sift_sets[RANK_SIFT_SETS_MAX];

// the reasons that a query's answer is not among its sift's formulas, each counted
typedef struct
{
    unsigned long long unread;
    unsigned long long no_set;
    unsigned long long over_most;
    unsigned long long outside;
    unsigned long long valence;
} RankSiftLost;

// ---- host integers ----

// the larger and the smaller of two counts
EMBED_HOST_DEVICE static long long rank_sift_larger(long long one, long long other)
{
    return (one > other) ? one : other;
}

EMBED_HOST_DEVICE static long long rank_sift_smaller(long long one, long long other)
{
    return (one < other) ? one : other;
}

// The limbs of the stage's masses, which the order of the bins reads
static unsigned int s_rank_sift_limbs = RANK_MASS_LIMBS_LEAST;

// A range of masses from a lane's record: its least end, at least 1, and its most end. Each is two's complement in its
// field of the bound program
EMBED_HOST_DEVICE static void rank_sift_range_read(const unsigned int *record, unsigned int record_limbs,
                                                   RankField least_field, RankField most_field, unsigned int *low,
                                                   unsigned int *high, unsigned int *one, unsigned int limbs)
{
    rank_mass_field(record, record_limbs, least_field, low, limbs);
    rank_mass_field(record, record_limbs, most_field, high, limbs);
    rank_mass_of(1LL, one, limbs);
    rank_mass_larger(low, one, low, limbs);
}

// ---- the elements ----

// each element's monoisotope and mass from NIST's table; 0 where a symbol names no monoisotope
static int rank_sift_table_built(RankSiftTable *table)
{
    unsigned int isotope_count = 0u;
    const CasmiIsotope *const isotope = casmi_isotope_table(&isotope_count);
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        const char *const symbol = s_rank_sift_valence[element].symbol;
        const embed_word length =
            EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = symbol, .cap = PLATFORM_TEXT_TO_TERMINATOR);
        const long long found = casmi_isotope_monoisotope(symbol, length);
        if (found < 0LL)
        {
            return 0;
        }
        // found is an index below the isotope table's count, and so it fits unsigned int
        table->isotope[element] = (unsigned int)found;
        table->mass[element] = isotope[found].mass;
    }
    return 1;
}

// the element of an isotope, RANK_SIFT_NONE where the sift reads no element of it
static unsigned int rank_sift_element_of(const RankSiftTable *table, unsigned int isotope)
{
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        if (table->isotope[element] == isotope)
        {
            return element;
        }
    }
    return RANK_SIFT_NONE;
}

// times the formula's counts added into count; 0 where a count above 0 is of an element that the sift does not read
static int rank_sift_counts_added(const RankSiftTable *table, const CasmiFormula *formula, long long times,
                                  long long *count)
{
    for (unsigned int at = 0u; at < formula->element_count; at += 1u)
    {
        if (formula->count[at] == 0LL)
        {
            continue;
        }
        const unsigned int element = rank_sift_element_of(table, formula->isotope[at]);
        if (element == RANK_SIFT_NONE)
        {
            return 0;
        }
        count[element] += times * formula->count[at];
    }
    return 1;
}

// signed counts as a formula; 0 where a count is below 0 or above 2^31
EMBED_HOST_DEVICE static int rank_sift_counts_of(const long long *count, RankSiftCounts *out)
{
    const RankSiftCounts cleared = {0u, {0u}};
    *out = cleared;
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        if ((count[element] < 0LL) || (count[element] > (1LL << 31)))
        {
            return 0;
        }
        // the count is in [0, 2^31], and so it fits unsigned int
        out->count[element] = (unsigned int)count[element];
        out->mask |= (count[element] != 0LL) ? (1u << element) : 0u;
    }
    return 1;
}

// A formula's mass in femtodaltons into out. Room holds two masses
static void rank_sift_mass(const RankSiftTable *table, const RankSiftCounts *counts, unsigned int *out,
                           unsigned int *room, unsigned int limbs)
{
    unsigned int *const each = room;
    unsigned int *const part = &room[limbs];
    rank_mass_of(0LL, out, limbs);
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        rank_mass_of(table->mass[element], each, limbs);
        rank_mass_times(each, (long long)counts->count[element], part, limbs);
        rank_mass_sum(out, part, out, limbs);
    }
}

// the least and the highest valence of each element, as the walks read them on the host and on the device
typedef struct
{
    unsigned int least[RANK_SIFT_ELEMENTS];
    unsigned int most[RANK_SIFT_ELEMENTS];
} RankSiftValences;

static void rank_sift_valences_read(RankSiftValences *out)
{
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        out->least[element] = s_rank_sift_valence[element].least;
        out->most[element] = s_rank_sift_valence[element].most;
    }
}

// The two valence conditions of a closed-shell molecule. The least valences sum to an even count. The highest
// valences reach 2 (atoms - 1), the bonds of a tree over the atoms
EMBED_HOST_DEVICE static int rank_sift_valence_passed(const RankSiftCounts *counts, const RankSiftValences *valence)
{
    unsigned long long least = 0ULL;
    unsigned long long most = 0ULL;
    unsigned long long atoms = 0ULL;
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        least += (unsigned long long)counts->count[element] * valence->least[element];
        most += (unsigned long long)counts->count[element] * valence->most[element];
        atoms += counts->count[element];
    }
    return ((least % 2ULL) == 0ULL) && ((most + 2ULL) >= (2ULL * atoms));
}

// 1 where two formulas hold the same counts
EMBED_HOST_DEVICE static int rank_sift_counts_equal(const RankSiftCounts *one, const RankSiftCounts *other)
{
    int equal = one->mask == other->mask;
    for (unsigned int element = 0u; equal && (element < RANK_SIFT_ELEMENTS); element += 1u)
    {
        equal = one->count[element] == other->count[element];
    }
    return equal;
}

static int rank_sift_same(const RankSiftCounts *one, const RankSiftCounts *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = EMBED_SIZEOF(*one)) == 0;
}

// the order of two formulas by their element sets, for memor.sort
static int rank_sift_mask_order(const void *left, const void *right)
{
    const unsigned int one = ((const RankSiftCounts *)left)->mask;
    const unsigned int other = ((const RankSiftCounts *)right)->mask;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the order of two keys of 64 bits, for memor.sort
static int rank_sift_key_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// ---- the sift ----

// The masses of a walk's room: the mass grown at each level of the elements, then the element's mass. Then the mass
// with carbon, and three masses of the bounds of hydrogen
#define RANK_SIFT_WALK_EACH (RANK_SIFT_ELEMENTS + 1u)
#define RANK_SIFT_WALK_GROWN (RANK_SIFT_ELEMENTS + 2u)
#define RANK_SIFT_WALK_SPAN (RANK_SIFT_ELEMENTS + 3u)
#define RANK_SIFT_WALK_MASSES (RANK_SIFT_ELEMENTS + 6u)

// The counts of hydrogen that put a formula of mass `grown` with them inside [low, high]. They start at the larger of
// `least` and the least count that reaches `low`. They end at the smaller of `most` and the most count that stays at
// `high` or below.
// 1 where the counts are not empty, and the two ends into *from and *to. Room holds three masses
EMBED_HOST_DEVICE static int rank_sift_hydrogen_span(const unsigned int *low, const unsigned int *high,
                                                     const unsigned int *grown, long long hydrogen, long long least,
                                                     long long most, unsigned int *room, unsigned int limbs,
                                                     long long *from, long long *to)
{
    unsigned int *const lower = room;
    unsigned int *const upper = &room[limbs];
    unsigned int *const end = &room[2u * limbs];
    rank_mass_difference(low, grown, lower, limbs);
    rank_mass_quotient(lower, hydrogen, 1, lower, limbs);
    rank_mass_of(least, end, limbs);
    rank_mass_larger(lower, end, lower, limbs);
    rank_mass_difference(high, grown, upper, limbs);
    rank_mass_quotient(upper, hydrogen, 0, upper, limbs);
    rank_mass_of(most, end, limbs);
    rank_mass_smaller(upper, end, upper, limbs);
    if (rank_mass_compare(lower, upper, limbs) > 0)
    {
        return 0;
    }
    // the two ends are inside [least, most], and so each fits a signed 64-bit value
    (void)rank_mass_small(lower, limbs, from);
    (void)rank_mass_small(upper, limbs, to);
    return 1;
}

// One element set's formulas of mass inside [low, high]. Each element of the set from 1 to its most, carbon and
// hydrogen last, hydrogen solved from the mass. The walk counts each formula that passes valence. It puts the formula
// at out[used] where `out` is not EMBED_NULL. answer_at takes the count before the formula that equals `answer`, where
// it is not EMBED_NULL. The room holds RANK_SIFT_WALK_MASSES masses
typedef struct
{
    const long long *mass;
    const RankSiftValences *valence;
    unsigned int other[RANK_SIFT_ELEMENTS];
    unsigned int others;
    const unsigned int *most;
    const unsigned int *low;
    const unsigned int *high;
    unsigned int *room;
    unsigned int limbs;
    const RankSiftCounts *answer;
    RankSiftCounts *out;
    unsigned long long used;
    unsigned long long answer_at;
} RankSiftWalk;

EMBED_HOST_DEVICE static void rank_sift_hydrogens(RankSiftWalk *walk, const unsigned int *mass, RankSiftCounts *counts)
{
    const unsigned int limbs = walk->limbs;
    unsigned int *const each = &walk->room[RANK_SIFT_WALK_EACH * limbs];
    unsigned int *const grown = &walk->room[RANK_SIFT_WALK_GROWN * limbs];
    rank_mass_of(walk->mass[RANK_SIFT_CARBON], each, limbs);
    rank_mass_sum(mass, each, grown, limbs);
    for (unsigned int carbons = 1u;
         (carbons <= walk->most[RANK_SIFT_CARBON]) && (rank_mass_compare(grown, walk->high, limbs) <= 0); carbons += 1u)
    {
        long long least = 0LL;
        long long most = 0LL;
        const int spanned = rank_sift_hydrogen_span(walk->low, walk->high, grown, walk->mass[RANK_SIFT_HYDROGEN], 1LL,
                                                    (long long)walk->most[RANK_SIFT_HYDROGEN],
                                                    &walk->room[RANK_SIFT_WALK_SPAN * limbs], limbs, &least, &most);
        counts->count[RANK_SIFT_CARBON] = carbons;
        for (long long hydrogens = least; spanned && (hydrogens <= most); hydrogens += 1LL)
        {
            // hydrogens is in [1, the set's most], and so it fits unsigned int
            counts->count[RANK_SIFT_HYDROGEN] = (unsigned int)hydrogens;
            if (rank_sift_valence_passed(counts, walk->valence))
            {
                const int same = (walk->answer != EMBED_NULL) && rank_sift_counts_equal(counts, walk->answer);
                walk->answer_at = same ? walk->used : walk->answer_at;
                if (walk->out != EMBED_NULL)
                {
                    walk->out[walk->used] = *counts;
                }
                walk->used += 1ULL;
            }
        }
        rank_mass_sum(grown, each, grown, limbs);
    }
    counts->count[RANK_SIFT_CARBON] = 0u;
    counts->count[RANK_SIFT_HYDROGEN] = 0u;
}

// the walk at one level of the elements, from the mass of the levels before it. Level l grows its mass in mass l + 1
// of the room
EMBED_HOST_DEVICE static void rank_sift_others(RankSiftWalk *walk, unsigned int level, const unsigned int *mass,
                                               RankSiftCounts *counts)
{
    if (level == walk->others)
    {
        rank_sift_hydrogens(walk, mass, counts);
        return;
    }
    const unsigned int limbs = walk->limbs;
    const unsigned int element = walk->other[level];
    unsigned int *const each = &walk->room[RANK_SIFT_WALK_EACH * limbs];
    unsigned int *const grown = &walk->room[(level + 1u) * limbs];
    rank_mass_of(walk->mass[element], each, limbs);
    rank_mass_sum(mass, each, grown, limbs);
    for (unsigned int count = 1u; (count <= walk->most[element]) && (rank_mass_compare(grown, walk->high, limbs) <= 0);
         count += 1u)
    {
        counts->count[element] = count;
        rank_sift_others(walk, level + 1u, grown, counts);
        rank_mass_of(walk->mass[element], each, limbs);
        rank_mass_sum(grown, each, grown, limbs);
    }
    counts->count[element] = 0u;
}

// One set's formulas of mass inside [low, high], from a walk that has its mass, valence, room, limbs, answer and out.
// The walk's count, its answer's place and its other elements start again
EMBED_HOST_DEVICE static void rank_sift_set_walked(const RankSiftSet *set, const unsigned int *low,
                                                   const unsigned int *high, RankSiftWalk *walk)
{
    walk->most = set->most;
    walk->low = low;
    walk->high = high;
    walk->used = 0ULL;
    walk->answer_at = ~0ULL;
    walk->others = 0u;
    for (unsigned int element = RANK_SIFT_HYDROGEN + 1u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        if ((set->mask >> element) & 1u)
        {
            walk->other[walk->others] = element;
            walk->others += 1u;
        }
    }
    RankSiftCounts counts = {set->mask, {0u}};
    rank_mass_of(0LL, walk->room, walk->limbs);
    rank_sift_others(walk, 0u, walk->room, &counts);
}

// ---- the pieces ----

// The fragments of one peak's range: each formula of mass inside [low, high], of one atom at least, each count at
// most its bound. An ion of charge 1 takes the fragments whose highest valences plus 1 reach 2 (atoms - 1). The walk
// counts them where `out` is EMBED_NULL, and else puts them at out[used]. A formula of the sift explains the peak
// exactly where one of these fragments is a piece of its ion's formula. Its ion's formula must also be inside the
// bound. The room holds RANK_SIFT_WALK_MASSES masses
typedef struct
{
    const long long *mass;
    const RankSiftValences *valence;
    unsigned int other[RANK_SIFT_ELEMENTS];
    unsigned int others;
    const unsigned int *bound;
    const unsigned int *low;
    const unsigned int *high;
    unsigned int *room;
    unsigned int limbs;
    RankSiftCounts *out;
    unsigned long long used;
} RankSiftFragmentWalk;

// a fragment of `atoms` atoms other than carbon and hydrogen, of highest valences `most` and of mass `mass`. Then each
// count of carbon and hydrogen that puts it inside the range
EMBED_HOST_DEVICE static void rank_sift_fragment_hydrogens(RankSiftFragmentWalk *walk, const unsigned int *mass,
                                                           long long atoms, long long most, RankSiftCounts *counts)
{
    const unsigned int limbs = walk->limbs;
    unsigned int *const each = &walk->room[RANK_SIFT_WALK_EACH * limbs];
    unsigned int *const grown = &walk->room[RANK_SIFT_WALK_GROWN * limbs];
    rank_mass_of(walk->mass[RANK_SIFT_CARBON], each, limbs);
    rank_mass_copy(mass, grown, limbs);
    for (long long carbons = 0LL;
         (carbons <= (long long)walk->bound[RANK_SIFT_CARBON]) && (rank_mass_compare(grown, walk->high, limbs) <= 0);
         carbons += 1LL)
    {
        const long long empty = ((atoms + carbons) == 0LL) ? 1LL : 0LL;
        const long long valence = most + (2LL * carbons) - (2LL * atoms) + 3LL;
        const long long top = rank_sift_smaller((long long)walk->bound[RANK_SIFT_HYDROGEN], valence);
        long long least = 0LL;
        long long highest = 0LL;
        const int spanned =
            (top >= empty) &&
            rank_sift_hydrogen_span(walk->low, walk->high, grown, walk->mass[RANK_SIFT_HYDROGEN], empty, top,
                                    &walk->room[RANK_SIFT_WALK_SPAN * limbs], limbs, &least, &highest);
        for (long long hydrogens = least; spanned && (hydrogens <= highest); hydrogens += 1LL)
        {
            if (walk->out != EMBED_NULL)
            {
                // each count is at most its bound, below 2^31
                counts->count[RANK_SIFT_CARBON] = (unsigned int)carbons;
                counts->count[RANK_SIFT_HYDROGEN] = (unsigned int)hydrogens;
                walk->out[walk->used] = *counts;
            }
            walk->used += 1ULL;
        }
        rank_mass_sum(grown, each, grown, limbs);
    }
    counts->count[RANK_SIFT_CARBON] = 0u;
    counts->count[RANK_SIFT_HYDROGEN] = 0u;
}

// the fragment walk at one level of the elements. Level l grows its mass in mass l + 1 of the room
EMBED_HOST_DEVICE static void rank_sift_fragment_others(RankSiftFragmentWalk *walk, unsigned int level,
                                                        const unsigned int *mass, long long atoms, long long most,
                                                        RankSiftCounts *counts)
{
    if (level == walk->others)
    {
        rank_sift_fragment_hydrogens(walk, mass, atoms, most, counts);
        return;
    }
    const unsigned int limbs = walk->limbs;
    const unsigned int element = walk->other[level];
    const long long valence = (long long)walk->valence->most[element];
    unsigned int *const each = &walk->room[RANK_SIFT_WALK_EACH * limbs];
    unsigned int *const grown = &walk->room[(level + 1u) * limbs];
    rank_mass_copy(mass, grown, limbs);
    for (long long count = 0LL;
         (count <= (long long)walk->bound[element]) && (rank_mass_compare(grown, walk->high, limbs) <= 0); count += 1LL)
    {
        // the count is at most its bound, below 2^31
        counts->count[element] = (unsigned int)count;
        rank_sift_fragment_others(walk, level + 1u, grown, atoms + count, most + (count * valence), counts);
        rank_mass_of(walk->mass[element], each, limbs);
        rank_mass_sum(grown, each, grown, limbs);
    }
    counts->count[element] = 0u;
}

// the fragments of one peak's range, from no atom at all
EMBED_HOST_DEVICE static void rank_sift_fragments_walked(RankSiftFragmentWalk *walk)
{
    RankSiftCounts counts = {0u, {0u}};
    rank_mass_of(0LL, walk->room, walk->limbs);
    rank_sift_fragment_others(walk, 0u, walk->room, 0LL, 0LL, &counts);
}

// ---- the walks and the cover on the device ----

// The blocks and the threads of the walks, each thread a walk at a time with its own room. The blocks and the threads
// of the cover, each block a formula at a time
#define RANK_SIFT_WALK_BLOCKS 368u
#define RANK_SIFT_WALK_THREADS 128u
#define RANK_SIFT_COVER_BLOCKS 512u
#define RANK_SIFT_COVER_THREADS 128u

// each element's mass and valences, as the walks read them on the device
typedef struct
{
    long long mass[RANK_SIFT_ELEMENTS];
    RankSiftValences valence;
} RankSiftFacts;

// 1 where each count of the fragment is at most the parent's over the listed elements: the fragment is a piece of it
EMBED_HOST_DEVICE static int rank_sift_piece_of(const RankSiftCounts *fragment, const RankSiftCounts *parent,
                                                const unsigned int *element, unsigned int elements)
{
    for (unsigned int at = 0u; at < elements; at += 1u)
    {
        if (fragment->count[element[at]] > parent->count[element[at]])
        {
            return 0;
        }
    }
    return 1;
}

// 1 where `parent` less `fragment` is a neutral molecule: each count from 0 to 2^31, and the two valence conditions of
// a closed shell. An even-electron ion less a neutral molecule is an even-electron ion. An empty loss is the parent
EMBED_HOST_DEVICE static int rank_sift_loss_neutral(const RankSiftCounts *parent, const RankSiftCounts *fragment,
                                                    const RankSiftValences *valence)
{
    unsigned long long least = 0ULL;
    unsigned long long most = 0ULL;
    unsigned long long atoms = 0ULL;
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        const long long loss = (long long)parent->count[element] - (long long)fragment->count[element];
        if ((loss < 0LL) || (loss > (1LL << 31)))
        {
            return 0;
        }
        // the loss is in [0, 2^31], and so it reads as an unsigned count
        least += (unsigned long long)loss * valence->least[element];
        most += (unsigned long long)loss * valence->most[element];
        atoms += (unsigned long long)loss;
    }
    return ((least % 2ULL) == 0ULL) && ((most + 2ULL) >= (2ULL * atoms));
}

// The formulas of each pair of a query and a set counted, one thread a pair at a time. Each pair gets its count of
// formulas and its answer's place, ~0 where none. A query whose range is empty has none
typedef struct
{
    const RankSiftFacts *facts;
    const RankSiftSet *sets;
    unsigned int set_count;
    const unsigned int *query_low;
    const unsigned int *query_high;
    const RankSiftCounts *answer;
    const unsigned char *answer_read;
    unsigned long long pairs;
    unsigned int limbs;
    unsigned int *room;
    unsigned long long *found;
    unsigned long long *answer_at;
} RankSiftFormulaLaunch;

PLATFORM_DEVICE_KERNEL(rank_sift_formula_kernel, RankSiftFormulaLaunch launch)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned long long threads = (unsigned long long)gridDim.x * blockDim.x;
    const unsigned int limbs = launch.limbs;
    RankSiftWalk walk = {};
    walk.mass = launch.facts->mass;
    walk.valence = &launch.facts->valence;
    walk.room = &launch.room[thread * RANK_SIFT_WALK_MASSES * limbs];
    walk.limbs = limbs;
    for (unsigned long long pair = thread; pair < launch.pairs; pair += threads)
    {
        const unsigned long long query = pair / launch.set_count;
        const unsigned long long set = pair % launch.set_count;
        const unsigned int *const low = &launch.query_low[query * limbs];
        const unsigned int *const high = &launch.query_high[query * limbs];
        if (rank_mass_compare(low, high, limbs) > 0)
        {
            launch.found[pair] = 0ULL;
            launch.answer_at[pair] = ~0ULL;
            continue;
        }
        walk.answer = launch.answer_read[query] ? &launch.answer[query] : EMBED_NULL;
        rank_sift_set_walked(&launch.sets[set], low, high, &walk);
        launch.found[pair] = walk.used;
        launch.answer_at[pair] = walk.answer_at;
    }
}
#endif

// A formula's ion: molecules times the formula plus the adduct's terms. 1 where its counts read, and then the elements
// that it holds past carbon and hydrogen into `other`, and those with carbon and hydrogen first into `element`
EMBED_HOST_DEVICE static int rank_sift_ion_of(const RankSiftCounts *formula, long long molecules, const long long *term,
                                              int terms_read, RankSiftCounts *whole, unsigned int *element,
                                              unsigned int *elements, unsigned int *other, unsigned int *others)
{
    long long count[RANK_SIFT_ELEMENTS];
    for (unsigned int each = 0u; each < RANK_SIFT_ELEMENTS; each += 1u)
    {
        count[each] = (molecules * (long long)formula->count[each]) + term[each];
    }
    const int read = terms_read && rank_sift_counts_of(count, whole);
    *elements = 0u;
    *others = 0u;
    for (unsigned int each = 0u; read && (each < RANK_SIFT_ELEMENTS); each += 1u)
    {
        if ((whole->count[each] != 0u) || (each <= RANK_SIFT_HYDROGEN))
        {
            element[*elements] = each;
            *elements += 1u;
        }
        if ((whole->count[each] != 0u) && (each > RANK_SIFT_HYDROGEN))
        {
            other[*others] = each;
            *others += 1u;
        }
    }
    return read;
}

// The fragments of each pair of a formula and a peak of one query, one thread a pair at a time. A formula's fragments
// are the pieces of its ion: each count at most the ion's. The count pass puts each pair's count. The fill pass, where
// `first` is not EMBED_NULL, puts each pair's fragments at out[first[pair]]. A peak that is not lit, or whose range is
// empty, has none, as has a formula whose ion does not read
typedef struct
{
    const RankSiftFacts *facts;
    const RankSiftCounts *formula;
    unsigned int formulas;
    long long molecules;
    long long term[RANK_SIFT_ELEMENTS];
    int terms_read;
    const unsigned char *lit;
    const unsigned int *peak_low;
    const unsigned int *peak_high;
    unsigned long long peak_first;
    unsigned long long peaks;
    unsigned int limbs;
    unsigned int *room;
    unsigned long long *count;
    const unsigned long long *first;
    RankSiftCounts *out;
} RankSiftFragmentLaunch;

PLATFORM_DEVICE_KERNEL(rank_sift_fragment_kernel, RankSiftFragmentLaunch launch)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    const unsigned long long threads = (unsigned long long)gridDim.x * blockDim.x;
    const unsigned int limbs = launch.limbs;
    const unsigned long long items = (unsigned long long)launch.formulas * launch.peaks;
    RankSiftCounts whole;
    unsigned int element[RANK_SIFT_ELEMENTS];
    unsigned int elements = 0u;
    RankSiftFragmentWalk walk = {};
    walk.mass = launch.facts->mass;
    walk.valence = &launch.facts->valence;
    walk.bound = whole.count;
    walk.room = &launch.room[thread * RANK_SIFT_WALK_MASSES * limbs];
    walk.limbs = limbs;
    for (unsigned long long item = thread; item < items; item += threads)
    {
        const unsigned long long formula = item / launch.peaks;
        const unsigned long long named = launch.peak_first + (item % launch.peaks);
        walk.used = 0ULL;
        walk.out = (launch.first != EMBED_NULL) ? &launch.out[launch.first[item]] : EMBED_NULL;
        const int read = rank_sift_ion_of(&launch.formula[formula], launch.molecules, launch.term, launch.terms_read,
                                          &whole, element, &elements, walk.other, &walk.others);
        if (read && launch.lit[named] &&
            (rank_mass_compare(&launch.peak_low[named * limbs], &launch.peak_high[named * limbs], limbs) <= 0))
        {
            walk.low = &launch.peak_low[named * limbs];
            walk.high = &launch.peak_high[named * limbs];
            rank_sift_fragments_walked(&walk);
        }
        if (launch.first == EMBED_NULL)
        {
            launch.count[item] = walk.used;
        }
    }
}
#endif

// The cover of one query's formulas, each over its own fragments. In the tree, each fragment of a peak joins where the
// loss from the ion to it is a neutral molecule. It also joins where the loss to it from a heavier fragment of the
// tree is one. Two neutral losses in turn can sum to a loss that is not one, as two of water do. The peaks go from the
// heaviest. A fragment explains its peak, and a peak with a joined fragment is a peak of the tree.
//
// Each formula gives 1 in `read` where its ion's formula reads. It gives its explained peaks, heaviest first, at
// entries[formula * peaks], and their count. It gives its peaks of the tree and its fragments joined through the tree
// alone. Each block holds `tree_room` fragments
typedef struct
{
    const RankSiftFacts *facts;
    const RankSiftCounts *formula;
    unsigned int formulas;
    long long molecules;
    long long term[RANK_SIFT_ELEMENTS];
    int terms_read;
    const RankSiftCounts *fragment;
    const unsigned long long *fragment_first;
    unsigned long long peaks;
    unsigned long long peak_first;
    unsigned int *tree;
    unsigned long long tree_room;
    unsigned int *entries;
    unsigned int *read;
    unsigned int *explained;
    unsigned int *held;
    unsigned int *chained;
} RankSiftCoverLaunch;

// One block a formula. Each thread reads the fragments of a peak in their order, and so the block agrees on each of
// them. The threads test the fragments of the tree in turn, and the block joins a fragment where any of them reaches
// it. The tree's order and each count are those of one thread in turn
PLATFORM_DEVICE_KERNEL(rank_sift_cover_kernel, RankSiftCoverLaunch launch)
#if defined(__CUDACC__)
{
    unsigned int *const tree = &launch.tree[(unsigned long long)blockIdx.x * launch.tree_room];
    const RankSiftValences *const valence = &launch.facts->valence;
    for (unsigned int formula = blockIdx.x; formula < launch.formulas; formula += gridDim.x)
    {
        RankSiftCounts whole;
        unsigned int element[RANK_SIFT_ELEMENTS];
        unsigned int elements = 0u;
        unsigned int other[RANK_SIFT_ELEMENTS];
        unsigned int others = 0u;
        const int read = rank_sift_ion_of(&launch.formula[formula], launch.molecules, launch.term, launch.terms_read,
                                          &whole, element, &elements, other, &others);
        unsigned int explained_count = 0u;
        unsigned int held_count = 0u;
        unsigned int chained_count = 0u;
        const unsigned long long *const first = &launch.fragment_first[(unsigned long long)formula * launch.peaks];
        unsigned long long size = 0ULL;
        for (unsigned long long back = read ? launch.peaks : 0ULL; back != 0ULL; back -= 1ULL)
        {
            const unsigned long long peak = back - 1ULL;
            int held = 0;
            for (unsigned long long at = first[peak]; at < first[peak + 1ULL]; at += 1ULL)
            {
                const RankSiftCounts *const fragment = &launch.fragment[at];
                const int direct = rank_sift_loss_neutral(&whole, fragment, valence);
                int reached = 0;
                if (!direct)
                {
                    for (unsigned long long step = threadIdx.x; (reached == 0) && (step < size); step += blockDim.x)
                    {
                        const RankSiftCounts *const parent = &launch.fragment[tree[step]];
                        reached = rank_sift_piece_of(fragment, parent, element, elements) &&
                                  rank_sift_loss_neutral(parent, fragment, valence);
                    }
                    reached = __syncthreads_or(reached);
                }
                chained_count += ((reached != 0) && !direct) ? 1u : 0u;
                if (direct || (reached != 0))
                {
                    if (threadIdx.x == 0u)
                    {
                        // the fragment's number is below the query's fragments, which the host holds below 2^32
                        tree[size] = (unsigned int)at;
                    }
                    size += 1ULL;
                    held = 1;
                    __syncthreads();
                }
            }
            held_count += held ? 1u : 0u;
            if (first[peak + 1ULL] != first[peak])
            {
                if (threadIdx.x == 0u)
                {
                    // the peak's number among every query peak, below 2^32 as the run's records count them
                    launch.entries[((unsigned long long)formula * launch.peaks) + explained_count] =
                        (unsigned int)(launch.peak_first + peak);
                }
                explained_count += 1u;
            }
        }
        if (threadIdx.x == 0u)
        {
            launch.read[formula] = read ? 1u : 0u;
            launch.explained[formula] = explained_count;
            launch.held[formula] = held_count;
            launch.chained[formula] = chained_count;
        }
        __syncthreads();
    }
}
#endif

// What the pick puts over every query: the formulas' groups so far, the explained peaks, and the ions whose formula
// did not read. Then the peaks of the trees and the fragments joined through the tree alone
typedef struct
{
    unsigned long long group_at;
    unsigned long long entry_used;
    unsigned long long parent_refused;
    unsigned long long tree_used;
    unsigned long long chained;
    int ok;
} RankSiftCover;

// The device's cells of the sift and the pick, each with its room. The facts, the sets, the queries and the peaks go
// in once. The rooms of the walks, the pairs' counts, answers and places, and every formula of the sift. Then the
// pick's cells of one query at a time. They are its formulas, its fragments and their places, and the trees. Then its
// explained peaks and each formula's four counts
typedef struct
{
    RankSiftFacts *facts;
    embed_word facts_room;
    RankSiftSet *sets;
    embed_word sets_room;
    unsigned int *query_low;
    embed_word query_low_room;
    unsigned int *query_high;
    embed_word query_high_room;
    RankSiftCounts *answer;
    embed_word answer_room;
    unsigned char *answer_read;
    embed_word answer_read_room;
    unsigned char *lit;
    embed_word lit_room;
    unsigned int *peak_low;
    embed_word peak_low_room;
    unsigned int *peak_high;
    embed_word peak_high_room;
    unsigned int *room;
    embed_word room_room;
    unsigned long long *found;
    embed_word found_room;
    unsigned long long *answer_at;
    embed_word answer_at_room;
    RankSiftCounts *formula;
    embed_word formula_room;
    unsigned long long *fragment_count;
    embed_word fragment_count_room;
    unsigned long long *fragment_first;
    embed_word fragment_first_room;
    RankSiftCounts *fragment;
    embed_word fragment_room;
    unsigned int *tree;
    embed_word tree_room;
    unsigned int *entries;
    embed_word entries_room;
    unsigned int *counts;
    embed_word counts_room;
} RankSiftWalkDevice;

// the device's cells of the sift and the pick given back, the newest first
static void rank_sift_walk_given(RankSiftWalkDevice *device)
{
    void *const cells[] = {
        device->counts,         device->entries,   device->tree,      device->fragment,    device->fragment_first,
        device->fragment_count, device->formula,   device->answer_at, device->found,       device->room,
        device->peak_high,      device->peak_low,  device->lit,       device->answer_read, device->answer,
        device->query_high,     device->query_low, device->sets,      device->facts};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(cells) / EMBED_SIZEOF(cells[0])); cell += 1u)
    {
        platform_device_given(cells[cell], platform_place_g_program_owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
}

// ---- the programs ----

// top / bottom rounded down and up as steps, bottom above 0. The quotient rounds toward zero and the remainder takes
// the sign of top
static unsigned int rank_sift_floor_steps(ExactRecordProgram *program, unsigned int top, unsigned int bottom)
{
    const unsigned int zero = exact_record_constant(program, 0ULL);
    return exact_record_difference(program, exact_record_quotient(program, top, bottom),
                                   exact_record_above(program, zero, exact_record_remainder(program, top, bottom)));
}

static unsigned int rank_sift_ceiling_steps(ExactRecordProgram *program, unsigned int top, unsigned int bottom)
{
    const unsigned int zero = exact_record_constant(program, 0ULL);
    return exact_record_sum(program, exact_record_quotient(program, top, bottom),
                            exact_record_above(program, exact_record_remainder(program, top, bottom), zero));
}

// The bound program. Member 0 is a measured m/z, member 1 an adduct record and member 2 the envelope. Its outputs are
// the least and the most neutral mass, in femtodaltons, whose ion is inside the envelope
static int rank_sift_bound_position(SimResults *results, const RankEnvelopeLayout *envelope_layout,
                                    unsigned int two_bits, RankMachine *machine)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int numerator_field = exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, 0u);
    const unsigned int exponent_field =
        exact_record_member_field(&program, RANK_EXPONENT_BITS, RANK_SIFT_EXPONENT_OFFSET);
    const unsigned int molecules_field = exact_record_member_field(&program, RANK_SIFT_SMALL_BITS, 0u);
    const unsigned int charge_field =
        exact_record_member_field(&program, RANK_SIFT_SMALL_BITS, RANK_SIFT_CHARGE_OFFSET);
    const unsigned int added_field = exact_record_member_field(&program, RANK_SIFT_ADDED_BITS, RANK_SIFT_ADDED_OFFSET);
    unsigned int fields[RANK_ENVELOPE_FIELDS];
    rank_envelope_fields(&program, envelope_layout, fields);
    const unsigned int numerator = exact_record_read_unsigned(&program, numerator_field, 0u);
    const unsigned int denominator =
        rank_denominator_steps(&program, exact_record_read_unsigned(&program, exponent_field, 0u), two_bits);
    const unsigned int molecules = exact_record_read(&program, molecules_field, 1u);
    const unsigned int charge = exact_record_read(&program, charge_field, 1u);
    const unsigned int added = exact_record_read(&program, added_field, 1u);
    const unsigned int low_error = exact_record_read(&program, fields[RANK_LOW_D], 2u);
    const unsigned int low_mass = exact_record_read(&program, fields[RANK_LOW_N], 2u);
    const unsigned int high_error = exact_record_read(&program, fields[RANK_HIGH_D], 2u);
    const unsigned int high_mass = exact_record_read(&program, fields[RANK_HIGH_N], 2u);
    // M = n |z| 10^16, then the least and the most ion
    const unsigned int measured = exact_record_product(
        &program, exact_record_product(&program, numerator, exact_record_absolute(&program, charge)),
        exact_record_constant(&program, RANK_PER_DALTON));
    const unsigned int least_ion = rank_sift_ceiling_steps(
        &program, exact_record_product(&program, measured, high_mass),
        exact_record_product(&program, denominator, exact_record_sum(&program, high_error, high_mass)));
    const unsigned int most_ion = rank_sift_floor_steps(
        &program, exact_record_product(&program, measured, low_mass),
        exact_record_product(&program, denominator, exact_record_sum(&program, low_error, low_mass)));
    // m = (I + z e - 10 added) / (10 molecules), from the least positive ion
    const unsigned int ten = exact_record_constant(&program, (unsigned long long)CASMI_TENTHS_PER_FEMTODALTON);
    const unsigned int offset = exact_record_difference(
        &program,
        exact_record_product(&program, charge,
                             exact_record_constant(&program, (unsigned long long)CASMI_ELECTRON_MASS_2022)),
        exact_record_product(&program, ten, added));
    const unsigned int divisor = exact_record_product(&program, ten, molecules);
    unsigned int outputs[2];
    outputs[0] = rank_sift_ceiling_steps(
        &program,
        exact_record_sum(&program, exact_record_max(&program, least_ion, exact_record_constant(&program, 1ULL)),
                         offset),
        divisor);
    outputs[1] = rank_sift_floor_steps(&program, exact_record_sum(&program, most_ion, offset), divisor);
    const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {RANK_SIFT_TARGET_LIMBS, RANK_SIFT_ADDUCT_LIMBS,
                                                           envelope_layout->limbs};
    const int ok = rank_machine_load(results, "bound", &program, outputs, 2u, 3u, limbs, machine);
    exact_record_close(&program);
    return ok;
}

// the intensity program: I = m 2^s, the intensity on its row's least power of two, as the norm reads it
static int rank_sift_intensity_position(SimResults *results, unsigned int shift_bits, unsigned int limbs,
                                        RankMachine *machine)
{
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int mantissa_field = exact_record_member_field(&program, RANK_MANTISSA_FIELD_BITS, 0u);
    const unsigned int shift_field = exact_record_member_field(&program, shift_bits, RANK_SIFT_EXPONENT_OFFSET);
    unsigned int intensity = exact_record_product(
        &program, exact_record_read_unsigned(&program, mantissa_field, 0u),
        exact_record_two_to(&program, exact_record_read_unsigned(&program, shift_field, 0u), shift_bits));
    const unsigned int member_limbs[ENGINE_RECORD_MEMBERS_MAX] = {limbs, 0u, 0u};
    const int ok = rank_machine_load(results, "intensity", &program, &intensity, 1u, 1u, member_limbs, machine);
    exact_record_close(&program);
    return ok;
}

// a measured m/z's record: its mantissa and its exponent
static void rank_sift_target_put(unsigned long long stored, unsigned int *record)
{
    unsigned long long mantissa = 0ULL;
    unsigned int exponent = 0u;
    rank_double(stored, &mantissa, &exponent);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = RANK_SIFT_TARGET_LIMBS * EMBED_SIZEOF(unsigned int),
               .val = 0);
    rank_put_unsigned(record, 0u, RANK_MANTISSA_FIELD_BITS, mantissa);
    rank_put_unsigned(record, RANK_SIFT_EXPONENT_OFFSET, RANK_EXPONENT_BITS, exponent);
}

// an adduct's record: molecules, charge and the added mass
static void rank_sift_adduct_put(long long molecules, long long charge, long long added, unsigned int *record)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = RANK_SIFT_ADDUCT_LIMBS * EMBED_SIZEOF(unsigned int),
               .val = 0);
    OriorExactInteger value;
    rank_exact_signed(molecules, &value);
    rank_field_put(record, 0u, RANK_SIFT_SMALL_BITS, &value);
    rank_exact_signed(charge, &value);
    rank_field_put(record, RANK_SIFT_CHARGE_OFFSET, RANK_SIFT_SMALL_BITS, &value);
    rank_exact_signed(added, &value);
    rank_field_put(record, RANK_SIFT_ADDED_OFFSET, RANK_SIFT_ADDED_BITS, &value);
}

// ---- the lines ----

// the order of two counts, for memor.sort
static int rank_sift_count_order(const void *left, const void *right)
{
    const unsigned long long one = *(const unsigned long long *)left;
    const unsigned long long other = *(const unsigned long long *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// the median, the 90th percentile and the max of `count` counts, which the call sorts
static void rank_sift_spread_line(SimResults *results, const char *name, unsigned long long *counts,
                                  unsigned long long *room, unsigned long long count)
{
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = counts, .bytes = EMBED_SIZEOF(unsigned long long), .scratch = room,
               .count = count, .order = rank_sift_count_order);
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, name);
    rank_line_decimal(results, ": median ", (count != 0ULL) ? counts[count / 2ULL] : 0ULL);
    rank_line_decimal(results, ", 90th ", (count != 0ULL) ? counts[(count * 9ULL) / 10ULL] : 0ULL);
    rank_line_decimal(results, ", max ", (count != 0ULL) ? counts[count - 1ULL] : 0ULL);
    rank_line_end(results);
}

// The answer's place among each kept query's formulas by a count of each formula. The place counts the formulas whose
// count is not below the answer's, ties against it. One line of the answers first and in the first 25. Then the mean
// reciprocal place, and that of a random place among the same count, each in parts per million, floored
static void rank_sift_count_places(SimResults *results, const char *name, unsigned long long query_count,
                                   const unsigned char *kept, const unsigned long long *answer_group,
                                   const unsigned long long *query_group_first, const unsigned long long *count)
{
    unsigned long long scored = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long listed = 0ULL;
    unsigned long long reciprocal = 0ULL;
    unsigned long long chance = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        if (!kept[each] || (answer_group[each] == ~0ULL))
        {
            continue;
        }
        const unsigned long long own = count[answer_group[each]];
        unsigned long long place = 0ULL;
        for (unsigned long long group = query_group_first[each]; group < query_group_first[each + 1ULL]; group += 1ULL)
        {
            place += (count[group] >= own) ? 1ULL : 0ULL;
        }
        const unsigned long long formulas = query_group_first[each + 1ULL] - query_group_first[each];
        unsigned long long harmonic = 0ULL;
        for (unsigned long long at = 1ULL; at <= formulas; at += 1ULL)
        {
            harmonic += RANK_SIFT_PICO / at;
        }
        scored += 1ULL;
        first += (place == 1ULL) ? 1ULL : 0ULL;
        listed += (place <= 25ULL) ? 1ULL : 0ULL;
        reciprocal += RANK_SIFT_PICO / place;
        chance += harmonic / formulas;
    }
    const unsigned long long per_million = RANK_SIFT_PICO / 1000000ULL;
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, name);
    rank_line_decimal(results, ": queries ", scored);
    rank_line_decimal(results, "; answer first ", first);
    rank_line_decimal(results, ", in the first 25 ", listed);
    rank_line_decimal(results, "; mean reciprocal place ",
                      (scored != 0ULL) ? (reciprocal / (scored * per_million)) : 0ULL);
    rank_line_decimal(results, " ppm, at a random place ", (scored != 0ULL) ? (chance / (scored * per_million)) : 0ULL);
    mmgr_line_put(&results->line, " ppm");
    rank_line_end(results);
}

// 1 where the sift reads the adduct: a charge, and molecules and charge inside the small fields
static int rank_sift_adduct_fits(const CasmiAdduct *adduct)
{
    return (adduct->charge != 0LL) && (adduct->molecules >= 1LL) && (adduct->molecules <= RANK_SIFT_SMALL_MAX) &&
           (adduct->charge >= -RANK_SIFT_SMALL_MAX) && (adduct->charge <= RANK_SIFT_SMALL_MAX);
}

// the set of a mask in the sets, which are in mask order; RANK_SIFT_SETS_MAX where no set has it
static unsigned int rank_sift_set_of(unsigned int set_count, unsigned int mask)
{
    unsigned int low = 0u;
    unsigned int high = set_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        low = (s_rank_sift_sets[middle].mask < mask) ? (middle + 1u) : low;
        high = (s_rank_sift_sets[middle].mask < mask) ? high : middle;
    }
    return ((low < set_count) && (s_rank_sift_sets[low].mask == mask)) ? low : RANK_SIFT_SETS_MAX;
}

// Each query peak's intensity on the device, I = m 2^s, the intensity on its row's least power of two. The answer is
// a cell of the temporary tier that the caller gives back, its records in the program's output layout. The call takes
// the output cell first and gives back its input cell before it returns. EMBED_NULL where a cell, the program or the
// sweep failed
static unsigned int *rank_sift_intensities(SimResults *results, const RankSiftRun *run,
                                           const unsigned long long *peak_first, RankField *field, unsigned int *limbs,
                                           unsigned long long *microseconds)
{
    const RankSet *const set = run->set;
    const unsigned long long peak_total = peak_first[run->query_count];
    const unsigned int intensity_limbs = (RANK_SIFT_EXPONENT_OFFSET + run->shift_bits + 31u) / 32u;
    RankMachine intensity;
    if (!rank_sift_intensity_position(results, run->shift_bits, intensity_limbs, &intensity))
    {
        return EMBED_NULL;
    }
    const unsigned int out_limbs = intensity.layout.out_limbs;
    unsigned int *const intensities =
        (unsigned int *)rank_cell((peak_total + 1ULL) * out_limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const intensity_records =
        (unsigned int *)rank_cell((peak_total + 1ULL) * intensity_limbs, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        rank_cell_released(intensity_records);
        rank_cell_released(intensities);
        rank_machine_release(&intensity);
        return EMBED_NULL;
    }
    for (unsigned long long each = 0ULL; each < run->query_count; each += 1ULL)
    {
        const unsigned int spectrum = run->query[each];
        const unsigned long long intensity_first = set->intensity.row_start[spectrum];
        for (unsigned long long peak = peak_first[each]; peak < peak_first[each + 1ULL]; peak += 1ULL)
        {
            unsigned long long mantissa = 0ULL;
            unsigned int exponent = 0u;
            rank_double(rank_value(&set->intensity, intensity_first + (peak - peak_first[each])), &mantissa, &exponent);
            unsigned int *const record = &intensity_records[peak * intensity_limbs];
            rank_put_unsigned(record, 0u, RANK_MANTISSA_FIELD_BITS, mantissa);
            rank_put_unsigned(record, RANK_SIFT_EXPONENT_OFFSET, run->shift_bits,
                              (mantissa != 0ULL) ? (exponent - run->intensity_floor[spectrum]) : 0u);
        }
    }
    const unsigned int *const intensity_in[ENGINE_RECORD_MEMBERS_MAX] = {intensity_records, EMBED_NULL, EMBED_NULL};
    const unsigned long long intensity_bodies[ENGINE_RECORD_MEMBERS_MAX] = {peak_total, 0ULL, 0ULL};
    const int ok = rank_sweep(results, "intensity", &intensity, intensity_in, intensity_bodies, EMBED_NULL, peak_total,
                              intensities, microseconds);
    *field = rank_output(&intensity, 0u);
    *limbs = out_limbs;
    rank_machine_release(&intensity);
    rank_cell_released(intensity_records);
    if (!ok)
    {
        rank_cell_released(intensities);
        return EMBED_NULL;
    }
    return intensities;
}

// ---- the overlap ----

// One bin of a query peak, RANK_SIFT_BIN_WORDS words: the query's mode, and the peak's number among every query peak.
// Then the low end and the high end of its fragment range or its loss range in femtodaltons, a mass each
#define RANK_SIFT_BIN_WORDS(limbs_) (2u + (2u * (limbs_)))
#define RANK_SIFT_BIN_MODE 0u
#define RANK_SIFT_BIN_PEAK 1u
#define RANK_SIFT_BIN_LOW 2u

// A range of a lit peak of a streamed spectrum, RANK_SIFT_RANGE_WORDS words: its low end, then its high end
#define RANK_SIFT_RANGE_WORDS(limbs_) (2u * (limbs_))

// the two kinds of bin: a fragment that stays at its mass, and a loss that stays when the fragment moves by Δ
#define RANK_SIFT_STAYED 0u
#define RANK_SIFT_MOVED 1u
#define RANK_SIFT_KINDS 2u

// the formula differences that the overlap line writes, the commonest first
#define RANK_SIFT_DELTAS_SHOWN 24u

// the order of two bins by their low end, then by their peak, for memor.sort. The bins have s_rank_sift_limbs limbs
static int rank_sift_bin_order(const void *left, const void *right)
{
    const unsigned int *const one = (const unsigned int *)left;
    const unsigned int *const other = (const unsigned int *)right;
    const int low = rank_mass_compare(&one[RANK_SIFT_BIN_LOW], &other[RANK_SIFT_BIN_LOW], s_rank_sift_limbs);
    if (low != 0)
    {
        return low;
    }
    return (one[RANK_SIFT_BIN_PEAK] < other[RANK_SIFT_BIN_PEAK])
               ? -1
               : ((one[RANK_SIFT_BIN_PEAK] > other[RANK_SIFT_BIN_PEAK]) ? 1 : 0);
}

// the neighbors that the stream keeps for each query, each of its own structure
#define RANK_SIFT_NEIGHBORS 8u

// the bits of a query's count of moved peaks in its word of the block's counts, above its count of stayed ones
#define RANK_SIFT_MOVED_SHIFT 16u
#define RANK_SIFT_STAYED_MASK 0xFFFFu

// A neighbor: a structure. Its first spectrum in the set, and its number. Then of its best spectrum the query peaks
// that it covers, the lit peaks, and the covered peaks that stay. Last, the count of its spectra that hold a query peak
typedef struct
{
    unsigned int spectrum;
    unsigned int structure;
    unsigned int held;
    unsigned int lit;
    unsigned int stayed;
    unsigned int spectra;
} RankSiftNeighbor;

// A spectrum's score for a query: the counts of its covered peaks, the stayed ones below the moved ones, and its lit
// peaks. Its structure goes first, for the order of a query's scores
typedef struct
{
    unsigned int structure;
    unsigned int count;
    unsigned int lit;
} RankSiftScore;

// the query peaks that a count word holds, stayed and moved
static unsigned int rank_sift_count_held(unsigned int count)
{
    return (count & RANK_SIFT_STAYED_MASK) + (count >> RANK_SIFT_MOVED_SHIFT);
}

// The order of two scores h^2 / r of `count` and `lit`. It is -1 where the first is the higher. It is 1 where it is
// the lower, and 0 where equal. h is below 2^16 and r below 2^32, and the two sides cross-multiply exactly, each below
// 2^64. A spectrum that holds a peak lights at least one. Thus r is not 0
static int rank_sift_score_order(unsigned int count, unsigned int lit, unsigned int other_count, unsigned int other_lit)
{
    const unsigned long long held = rank_sift_count_held(count);
    const unsigned long long other_held = rank_sift_count_held(other_count);
    const unsigned long long one_side = held * held * other_lit;
    const unsigned long long other_side = other_held * other_held * lit;
    return (one_side > other_side) ? -1 : ((one_side < other_side) ? 1 : 0);
}

// the order of a query's scores: by structure, and inside a structure the highest score first
static int rank_sift_scored_order(const void *left, const void *right)
{
    const RankSiftScore *const one = (const RankSiftScore *)left;
    const RankSiftScore *const other = (const RankSiftScore *)right;
    if (one->structure != other->structure)
    {
        return (one->structure < other->structure) ? -1 : 1;
    }
    return rank_sift_score_order(one->count, one->lit, other->count, other->lit);
}

// A structure's run of scores among a query's sorted scores: its first score and its count
typedef struct
{
    const RankSiftScore *first;
    unsigned int count;
} RankSiftScoreRun;

// The order of two runs: their scores in turn, the highest first, and the first that differs decides. Where one run
// ends first, the longer run is the higher, as each score is above 0. Equal runs go by the lower structure
static int rank_sift_run_order(const RankSiftScoreRun *one, const RankSiftScoreRun *other)
{
    const unsigned int shorter = (one->count < other->count) ? one->count : other->count;
    for (unsigned int at = 0u; at < shorter; at += 1u)
    {
        const int order = rank_sift_score_order(one->first[at].count, one->first[at].lit, other->first[at].count,
                                                other->first[at].lit);
        if (order != 0)
        {
            return order;
        }
    }
    if (one->count != other->count)
    {
        return (one->count > other->count) ? -1 : 1;
    }
    return (one->first->structure < other->first->structure) ? -1 : 1;
}

// The run `put` into `kept`, `count` runs in their order at most RANK_SIFT_NEIGHBORS, where it is above the lowest or
// a place is empty. The new count
static unsigned int rank_sift_run_kept(RankSiftScoreRun *kept, unsigned int count, const RankSiftScoreRun *put)
{
    unsigned int place = count;
    while ((place != 0u) && (rank_sift_run_order(put, &kept[place - 1u]) < 0))
    {
        place -= 1u;
    }
    if (place >= RANK_SIFT_NEIGHBORS)
    {
        return count;
    }
    const unsigned int last = (count < RANK_SIFT_NEIGHBORS) ? count : (RANK_SIFT_NEIGHBORS - 1u);
    for (unsigned int at = last; at > place; at -= 1u)
    {
        kept[at] = kept[at - 1u];
    }
    kept[place] = *put;
    return (count < RANK_SIFT_NEIGHBORS) ? (count + 1u) : count;
}

// ---- the stream on the device ----

// A streamed spectrum. The host puts its precursor's stored bits, its first lane in the piece, its peaks and its mode.
// It also puts its number in the set, its structure, and its first m/z and intensity among the piece's values. The
// read kernel then puts its precursor's range at its place among the piece's precursors, a range each. It also puts
// its count of ranges, which start at its first lane and rise with their m/z at both ends. A spectrum whose precursor
// has no range keeps no ranges
typedef struct
{
    unsigned long long precursor;
    unsigned int first;
    unsigned int count;
    unsigned int peaks;
    unsigned int mode;
    unsigned int spectrum;
    unsigned int structure;
    unsigned int mz_first;
    unsigned int intensity_first;
} RankSiftStreamed;

// The tallies of the read kernel over the stage: the spectra that keep their precursor's range, and their ranges. Then
// the spectra whose ranges do not rise at both ends
#define RANK_SIFT_TALLY_KEPT 0u
#define RANK_SIFT_TALLY_RANGES 1u
#define RANK_SIFT_TALLY_FALLING 2u
#define RANK_SIFT_TALLIES 3u

// the warps of a block of the stream, each of 32 threads
#define RANK_SIFT_WARP_THREADS 32u

// the threads of a block of the stream, and its blocks, each of which takes spectrum after spectrum of a piece
#define RANK_SIFT_STREAM_THREADS 256u
#define RANK_SIFT_STREAM_BLOCKS 1024u

// the shared bytes of a block that the counts of the queries take at max, inside the 48 KiB that every device gives
#define RANK_SIFT_SHARED_BYTES 48000ULL

// The masses of a thread's room in the stream kernel and in the read kernel. A run of masses of at most
// RANK_SIFT_LOCAL_LIMBS limbs gives the kernels no room, and each thread keeps its masses in a local array
#define RANK_SIFT_STREAM_MASSES 5u
#define RANK_SIFT_LOCAL_LIMBS RANK_MASS_WIDTH_MOST

#if defined(__CUDACC__)
// the first of `count` bins in low order whose low end is at least `low`; `count` where none is
__device__ static unsigned long long rank_sift_device_bin_first(const unsigned int *bins, unsigned long long count,
                                                                const unsigned int *low, unsigned int limbs)
{
    const unsigned int words = RANK_SIFT_BIN_WORDS(limbs);
    unsigned long long first = 0ULL;
    unsigned long long last = count;
    while (first < last)
    {
        const unsigned long long middle = first + ((last - first) / 2ULL);
        const int below = rank_mass_compare(&bins[(middle * words) + RANK_SIFT_BIN_LOW], low, limbs) < 0;
        first = below ? (middle + 1ULL) : first;
        last = below ? last : middle;
    }
    return first;
}

// 1 where some range of a spectrum's `count` overlaps [low, high]: the first range whose high end reaches `low`, and
// its low end at most `high`. The high ends rise, and so the search is binary
__device__ static int rank_sift_device_overlapped(const unsigned int *ranges, unsigned int count,
                                                  const unsigned int *low, const unsigned int *high, unsigned int limbs)
{
    const unsigned int words = RANK_SIFT_RANGE_WORDS(limbs);
    unsigned int first = 0u;
    unsigned int last = count;
    while (first < last)
    {
        const unsigned int middle = first + ((last - first) / 2u);
        const int below = rank_mass_compare(&ranges[(middle * words) + limbs], low, limbs) < 0;
        first = below ? (middle + 1u) : first;
        last = below ? last : middle;
    }
    return (first < count) && (rank_mass_compare(&ranges[first * words], high, limbs) <= 0);
}
#endif

// A pair of the stream: a query, and the place in the piece of a spectrum that holds a peak of it. Then the counts of
// the covered peaks, the stayed ones below the moved ones
#define RANK_SIFT_PAIR_QUERY 0u
#define RANK_SIFT_PAIR_SPECTRUM 1u
#define RANK_SIFT_PAIR_COUNT 2u
#define RANK_SIFT_PAIR_WORDS 3u

// The sums of a pass of the stream: each structure's first spectrum, and the pairs of a piece, `pair_count` of them.
// The first pass, `census` 1, adds the census and the first spectra, and puts each pair. The second puts only the
// pairs of a query and a structure whose bit `candidates` sets. The bit of query q and structure s is at
// q * structures + s
typedef struct
{
    unsigned int *first_spectrum;
    unsigned int *pairs;
    unsigned long long *pair_count;
    const unsigned int *candidates;
    unsigned int structures;
    unsigned int census;
} RankSiftSums;

// The stream of one piece: each spectrum's ranges against the bins of each kind, one block a spectrum. A bin that a
// range overlaps in the mode of the spectrum holds its query peak. The ranges rise. Thus the ranges between two ranges
// of a spectrum overlap each bin that both of the two overlap.
//
// The count skips a bin that the range before holds. A peak that both kinds cover counts as stayed. Each query that
// the spectrum holds puts a pair of its counts, and the spectrum adds to the sums of its structure. A kernel built for
// LIMBS limbs keeps each thread's masses in a local array. The kernel of a count read at run time, LIMBS 0, keeps them
// in the thread's RANK_SIFT_STREAM_MASSES masses of `room`
typedef struct
{
    const RankSiftStreamed *streamed;
    unsigned int streamed_count;
    unsigned int query_count;
    const unsigned int *ranges;
    const unsigned int *precursors;
    const unsigned int *stayed_bins;
    unsigned long long stayed_count;
    const unsigned int *moved_bins;
    unsigned long long moved_count;
    const unsigned int *stayed_widest;
    const unsigned int *moved_widest;
    const unsigned int *query_of_peak;
    const unsigned int *peak_low;
    const unsigned int *peak_high;
    unsigned int *touched_room;
    unsigned long long *stayed_census;
    unsigned long long *moved_census;
    RankSiftSums sums;
    unsigned int *room;
    unsigned int limbs;
} RankSiftStreamLaunch;

#if defined(__CUDACC__)
// 1 where the structure is a candidate of the query: the pass sets its bit
__device__ static int rank_sift_device_candidate(const RankSiftSums *sums, unsigned int query, unsigned int structure)
{
    const unsigned long long bit = ((unsigned long long)query * sums->structures) + structure;
    return (structure != RANK_ABSENT) && (((sums->candidates[bit >> 5u] >> (bit & 31u)) & 1u) != 0u);
}

template <unsigned int LIMBS> __device__ static void rank_sift_device_stream(const RankSiftStreamLaunch *launch)
{
    const RankSiftStreamed *const streamed = launch->streamed;
    const unsigned int streamed_count = launch->streamed_count;
    const unsigned int query_count = launch->query_count;
    const unsigned int *const ranges = launch->ranges;
    const unsigned int *const precursors = launch->precursors;
    const unsigned int *const stayed_bins = launch->stayed_bins;
    const unsigned long long stayed_count = launch->stayed_count;
    const unsigned int *const moved_bins = launch->moved_bins;
    const unsigned long long moved_count = launch->moved_count;
    const unsigned int *const stayed_widest = launch->stayed_widest;
    const unsigned int *const moved_widest = launch->moved_widest;
    const unsigned int *const query_of_peak = launch->query_of_peak;
    const unsigned int *const peak_low = launch->peak_low;
    const unsigned int *const peak_high = launch->peak_high;
    unsigned int *const touched_room = launch->touched_room;
    unsigned long long *const stayed_census = launch->stayed_census;
    unsigned long long *const moved_census = launch->moved_census;
    const RankSiftSums sums = launch->sums;
    const unsigned int limbs = (LIMBS != 0u) ? LIMBS : launch->limbs;
    extern __shared__ unsigned int counts[];
    __shared__ unsigned int touched_count;
    unsigned int *const touched = touched_room + ((unsigned long long)blockIdx.x * query_count);
    for (unsigned int query = threadIdx.x; query < query_count; query += blockDim.x)
    {
        counts[query] = 0u;
    }
    if (threadIdx.x == 0u)
    {
        touched_count = 0u;
    }
    __syncthreads();
    const unsigned int range_words = RANK_SIFT_RANGE_WORDS(limbs);
    const unsigned int bin_words = RANK_SIFT_BIN_WORDS(limbs);
    unsigned int local_room[RANK_SIFT_STREAM_MASSES * ((LIMBS != 0u) ? LIMBS : 1u)];
    unsigned int *const key = (LIMBS != 0u)
                                  ? local_room
                                  : &launch->room[(((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x) *
                                                  RANK_SIFT_STREAM_MASSES * limbs];
    unsigned int *const loss_low = &key[limbs];
    unsigned int *const loss_high = &key[2u * limbs];
    unsigned int *const before_low = &key[3u * limbs];
    unsigned int *const before_high = &key[4u * limbs];
    for (unsigned int each = blockIdx.x; each < streamed_count; each += gridDim.x)
    {
        const RankSiftStreamed one = streamed[each];
        const unsigned int *const own = &ranges[(unsigned long long)one.first * range_words];
        const unsigned int *const precursor_low = &precursors[(unsigned long long)each * range_words];
        const unsigned int *const precursor_high = &precursor_low[limbs];
        for (unsigned int peak = threadIdx.x; peak < one.count; peak += blockDim.x)
        {
            const unsigned int *const low = &own[peak * range_words];
            const unsigned int *const high = &low[limbs];
            const unsigned int *const last_low = (peak != 0u) ? &own[(peak - 1u) * range_words] : low;
            const unsigned int *const last_high = &last_low[limbs];
            rank_mass_difference(low, stayed_widest, key, limbs);
            for (unsigned long long at = rank_sift_device_bin_first(stayed_bins, stayed_count, key, limbs);
                 (at < stayed_count) &&
                 (rank_mass_compare(&stayed_bins[(at * bin_words) + RANK_SIFT_BIN_LOW], high, limbs) <= 0);
                 at += 1ULL)
            {
                const unsigned int *const bin = &stayed_bins[at * bin_words];
                const unsigned int *const bin_low = &bin[RANK_SIFT_BIN_LOW];
                const unsigned int *const bin_high = &bin_low[limbs];
                const int before = (peak != 0u) && (rank_mass_compare(last_high, bin_low, limbs) >= 0) &&
                                   (rank_mass_compare(last_low, bin_high, limbs) <= 0);
                if ((rank_mass_compare(bin_high, low, limbs) < 0) || (bin[RANK_SIFT_BIN_MODE] != one.mode) || before)
                {
                    continue;
                }
                const unsigned int bin_peak = bin[RANK_SIFT_BIN_PEAK];
                const unsigned int query = query_of_peak[bin_peak];
                if (!rank_sift_device_candidate(&sums, query, one.structure))
                {
                    continue;
                }
                atomicAdd(&stayed_census[bin_peak], (unsigned long long)sums.census);
                if (atomicAdd(&counts[query], 1u) == 0u)
                {
                    touched[atomicAdd(&touched_count, 1u)] = query;
                }
            }
            rank_mass_difference(precursor_low, high, loss_low, limbs);
            rank_mass_difference(precursor_high, low, loss_high, limbs);
            rank_mass_difference(precursor_high, last_low, before_high, limbs);
            rank_mass_difference(precursor_low, last_high, before_low, limbs);
            rank_mass_difference(loss_low, moved_widest, key, limbs);
            for (unsigned long long at = rank_sift_device_bin_first(moved_bins, moved_count, key, limbs);
                 (at < moved_count) &&
                 (rank_mass_compare(&moved_bins[(at * bin_words) + RANK_SIFT_BIN_LOW], loss_high, limbs) <= 0);
                 at += 1ULL)
            {
                const unsigned int *const bin = &moved_bins[at * bin_words];
                const unsigned int *const bin_low = &bin[RANK_SIFT_BIN_LOW];
                const unsigned int *const bin_high = &bin_low[limbs];
                const int before = (peak != 0u) && (rank_mass_compare(before_high, bin_low, limbs) >= 0) &&
                                   (rank_mass_compare(before_low, bin_high, limbs) <= 0);
                if ((rank_mass_compare(bin_high, loss_low, limbs) < 0) || (bin[RANK_SIFT_BIN_MODE] != one.mode) ||
                    before)
                {
                    continue;
                }
                const unsigned int bin_peak = bin[RANK_SIFT_BIN_PEAK];
                const unsigned int query = query_of_peak[bin_peak];
                if (!rank_sift_device_candidate(&sums, query, one.structure))
                {
                    continue;
                }
                atomicAdd(&moved_census[bin_peak], (unsigned long long)sums.census);
                if (rank_sift_device_overlapped(own, one.count, &peak_low[(unsigned long long)bin_peak * limbs],
                                                &peak_high[(unsigned long long)bin_peak * limbs], limbs))
                {
                    continue;
                }
                if (atomicAdd(&counts[query], 1u << RANK_SIFT_MOVED_SHIFT) == 0u)
                {
                    touched[atomicAdd(&touched_count, 1u)] = query;
                }
            }
        }
        __syncthreads();
        // In the first pass, the spectrum's number to its structure's first. Each pass takes a place for each pair of
        // a candidate. In the first pass that is a structure of the query's sift, and in the second a structure at its
        // bar
        const unsigned int touched_end = touched_count;
        if ((threadIdx.x == 0u) && sums.census && (one.structure != RANK_ABSENT))
        {
            atomicMin(&sums.first_spectrum[one.structure], one.spectrum);
        }
        for (unsigned int at = threadIdx.x; at < touched_end; at += blockDim.x)
        {
            const unsigned int query = touched[at];
            const unsigned int count = counts[query];
            counts[query] = 0u;
            if (!rank_sift_device_candidate(&sums, query, one.structure))
            {
                continue;
            }
            const unsigned long long place = atomicAdd(sums.pair_count, 1ULL);
            // the pair of the query and the spectrum: the query, the spectrum's place in the piece, and its counts
            unsigned int *const pair = &sums.pairs[place * RANK_SIFT_PAIR_WORDS];
            pair[RANK_SIFT_PAIR_QUERY] = query;
            pair[RANK_SIFT_PAIR_SPECTRUM] = each;
            pair[RANK_SIFT_PAIR_COUNT] = count;
        }
        __syncthreads();
        if (threadIdx.x == 0u)
        {
            touched_count = 0u;
        }
        __syncthreads();
    }
}
#endif

// The stream kernel of each count of RANK_MASS_WIDTHS, and that of a count read at run time
#if defined(__CUDACC__)
#define RANK_SIFT_STREAM_KERNEL(limbs_)                                                                                \
    PLATFORM_DEVICE_KERNEL(rank_sift_stream_kernel_##limbs_, RankSiftStreamLaunch launch)                              \
    {                                                                                                                  \
        rank_sift_device_stream<limbs_##u>(&launch);                                                                   \
    }
#else
#define RANK_SIFT_STREAM_KERNEL(limbs_)                                                                                \
    PLATFORM_DEVICE_KERNEL(rank_sift_stream_kernel_##limbs_, RankSiftStreamLaunch launch)
#endif
RANK_MASS_WIDTHS(RANK_SIFT_STREAM_KERNEL)
RANK_SIFT_STREAM_KERNEL(0)

// The stream kernel of the launch's count of limbs over `blocks` blocks, each with `shared` bytes of shared memory
#define RANK_SIFT_STREAM_CASE(limbs_)                                                                                  \
    case limbs_##u:                                                                                                    \
        return PLATFORM_DEVICE_LAUNCH(rank_sift_stream_kernel_##limbs_, blocks, RANK_SIFT_STREAM_THREADS, shared,      \
                                      launch);
static int rank_sift_stream_launched(unsigned int blocks, unsigned int shared, RankSiftStreamLaunch launch)
{
    switch (launch.limbs)
    {
        RANK_MASS_WIDTHS(RANK_SIFT_STREAM_CASE)
    default:
        return PLATFORM_DEVICE_LAUNCH(rank_sift_stream_kernel_0, blocks, RANK_SIFT_STREAM_THREADS, shared, launch);
    }
}

// Each streamed spectrum's lanes, one block a spectrum: the precursor's lane, then a lane for each peak. A lane's
// target record is its m/z's mantissa and exponent, as rank_sift_target_put puts them. Its index reads its own target,
// the adduct of its mode and the envelope of its mode
PLATFORM_DEVICE_KERNEL(rank_sift_lanes_kernel, const RankSiftStreamed *streamed, unsigned int streamed_count,
                       const unsigned long long *mz, unsigned int piece_record, unsigned int *targets,
                       unsigned int *index)
#if defined(__CUDACC__)
{
    for (unsigned int each = blockIdx.x; each < streamed_count; each += gridDim.x)
    {
        const RankSiftStreamed one = streamed[each];
        for (unsigned int at = threadIdx.x; at <= one.peaks; at += blockDim.x)
        {
            const unsigned long long lane = (unsigned long long)one.first + at;
            const unsigned long long stored = (at == 0u) ? one.precursor : mz[one.mz_first + (at - 1u)];
            const unsigned long long biased = (stored >> RANK_MANTISSA_BITS) & RANK_EXPONENT_MASK;
            const unsigned long long fraction = stored & ((1ULL << RANK_MANTISSA_BITS) - 1ULL);
            const unsigned long long mantissa = fraction | ((biased != 0ULL) ? (1ULL << RANK_MANTISSA_BITS) : 0ULL);
            // the exponent is below 2^11, and a mantissa below 2^53 fills its low word and 21 bits of the next
            const unsigned int exponent =
                (mantissa == 0ULL) ? RANK_UNIT_EXPONENT : (unsigned int)((biased != 0ULL) ? biased : 1ULL);
            unsigned int *const record = &targets[lane * RANK_SIFT_TARGET_LIMBS];
            record[0] = (unsigned int)(mantissa & 0xFFFFFFFFULL);
            record[1] = (unsigned int)(mantissa >> 32u);
            record[2] = exponent;
            // the lane is below the piece's lanes, which fit unsigned int
            index[3ULL * lane] = (unsigned int)lane;
            index[(3ULL * lane) + 1ULL] = piece_record + one.mode;
            index[(3ULL * lane) + 2ULL] = one.mode;
        }
    }
}
#endif

// Each streamed spectrum's ranges read from the bound program's records, one block a spectrum. A peak keeps its range
// where its intensity is above 0 and its range is not empty. The kept ranges go to the spectrum's first lane on, in the
// order of their peaks. Each warp counts its kept peaks by a ballot. Each thread's place is the kept peaks before it.
//
// A spectrum whose precursor has no range keeps none. Each thread keeps its masses in its RANK_SIFT_STREAM_MASSES
// masses of `room`, or in a local array where `room` is EMBED_NULL
PLATFORM_DEVICE_KERNEL(rank_sift_read_kernel, RankSiftStreamed *streamed, unsigned int streamed_count,
                       const unsigned long long *intensity, const unsigned int *out, unsigned int record_limbs,
                       RankField least_field, RankField most_field, unsigned int *ranges, unsigned int *precursors,
                       unsigned long long *tally, unsigned int *room, unsigned int limbs)
#if defined(__CUDACC__)
{
    __shared__ unsigned int warp_kept[RANK_SIFT_STREAM_THREADS / RANK_SIFT_WARP_THREADS];
    __shared__ unsigned int kept;
    __shared__ unsigned int falling;
    const unsigned int warp = threadIdx.x / RANK_SIFT_WARP_THREADS;
    const unsigned int warp_lane = threadIdx.x % RANK_SIFT_WARP_THREADS;
    const unsigned int warps = blockDim.x / RANK_SIFT_WARP_THREADS;
    const unsigned int range_words = RANK_SIFT_RANGE_WORDS(limbs);
    unsigned int local_room[RANK_SIFT_STREAM_MASSES * RANK_SIFT_LOCAL_LIMBS];
    unsigned int *const low =
        (room == EMBED_NULL)
            ? local_room
            : &room[(((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x) * RANK_SIFT_STREAM_MASSES * limbs];
    unsigned int *const high = &low[limbs];
    unsigned int *const one_mass = &low[2u * limbs];
    unsigned int *const precursor_low = &low[3u * limbs];
    unsigned int *const precursor_high = &low[4u * limbs];
    for (unsigned int each = blockIdx.x; each < streamed_count; each += gridDim.x)
    {
        const RankSiftStreamed one = streamed[each];
        const unsigned int *const precursor = &out[(unsigned long long)one.first * record_limbs];
        rank_sift_range_read(precursor, record_limbs, least_field, most_field, precursor_low, precursor_high, one_mass,
                             limbs);
        const int ranged = rank_mass_compare(precursor_low, precursor_high, limbs) <= 0;
        if (threadIdx.x == 0u)
        {
            kept = 0u;
            falling = 0u;
        }
        __syncthreads();
        for (unsigned int base = 0u; ranged && (base < one.peaks); base += blockDim.x)
        {
            const unsigned int at = base + threadIdx.x;
            int valid = 0;
            if (at < one.peaks)
            {
                const unsigned int *const record = &out[((unsigned long long)one.first + 1ULL + at) * record_limbs];
                rank_sift_range_read(record, record_limbs, least_field, most_field, low, high, one_mass, limbs);
                const unsigned long long stored = intensity[one.intensity_first + at];
                const int lit = (stored & ~(1ULL << RANK_SIGN_BIT)) != 0ULL;
                valid = lit && (rank_mass_compare(low, high, limbs) <= 0);
            }
            const unsigned int ballot = __ballot_sync(0xFFFFFFFFu, valid);
            if (warp_lane == 0u)
            {
                warp_kept[warp] = (unsigned int)__popc(ballot);
            }
            __syncthreads();
            unsigned int place = kept + (unsigned int)__popc(ballot & ((1u << warp_lane) - 1u));
            for (unsigned int before = 0u; before < warp; before += 1u)
            {
                place += warp_kept[before];
            }
            if (valid)
            {
                unsigned int *const range = &ranges[((unsigned long long)one.first + place) * range_words];
                rank_mass_copy(low, range, limbs);
                rank_mass_copy(high, &range[limbs], limbs);
            }
            __syncthreads();
            if (threadIdx.x == 0u)
            {
                for (unsigned int counted = 0u; counted < warps; counted += 1u)
                {
                    kept += warp_kept[counted];
                }
            }
            __syncthreads();
        }
        const unsigned int *const own = &ranges[(unsigned long long)one.first * range_words];
        for (unsigned int at = threadIdx.x + 1u; ranged && (at < kept); at += blockDim.x)
        {
            const unsigned int *const range = &own[at * range_words];
            const unsigned int *const last = &own[(at - 1u) * range_words];
            if ((rank_mass_compare(range, last, limbs) < 0) ||
                (rank_mass_compare(&range[limbs], &last[limbs], limbs) < 0))
            {
                falling = 1u;
            }
        }
        __syncthreads();
        if (threadIdx.x == 0u)
        {
            unsigned int *const put = &precursors[(unsigned long long)each * range_words];
            rank_mass_copy(precursor_low, put, limbs);
            rank_mass_copy(precursor_high, &put[limbs], limbs);
            streamed[each].count = ranged ? kept : 0u;
            atomicAdd(&tally[RANK_SIFT_TALLY_KEPT], ranged ? 1ULL : 0ULL);
            atomicAdd(&tally[RANK_SIFT_TALLY_RANGES], ranged ? (unsigned long long)kept : 0ULL);
            atomicAdd(&tally[RANK_SIFT_TALLY_FALLING], (ranged && (falling != 0u)) ? 1ULL : 0ULL);
        }
        __syncthreads();
    }
}
#endif

// the device's cells of the stream, each taken once at its bound for the stage
typedef struct
{
    unsigned long long *mz;
    embed_word mz_room;
    unsigned long long *intensity;
    embed_word intensity_room;
    unsigned int *targets;
    embed_word targets_room;
    unsigned int *index;
    embed_word index_room;
    unsigned int *adducts;
    embed_word adducts_room;
    unsigned int *envelopes;
    embed_word envelopes_room;
    unsigned int *out;
    embed_word out_room;
    unsigned long long *tally;
    embed_word tally_room;
    RankSiftStreamed *streamed;
    embed_word streamed_room;
    unsigned int *ranges;
    embed_word ranges_room;
    unsigned int *precursors;
    embed_word precursors_room;
    unsigned int *stayed_bins;
    embed_word stayed_bins_room;
    unsigned int *moved_bins;
    embed_word moved_bins_room;
    unsigned int *widest;
    embed_word widest_room;
    unsigned int *query_of_peak;
    embed_word query_of_peak_room;
    unsigned int *peak_low;
    embed_word peak_low_room;
    unsigned int *peak_high;
    embed_word peak_high_room;
    unsigned int *touched;
    embed_word touched_room;
    unsigned long long *stayed_census;
    embed_word stayed_census_room;
    unsigned long long *moved_census;
    embed_word moved_census_room;
    unsigned int *room;
    embed_word room_room;
    unsigned int *candidates;
    embed_word candidates_room;
    unsigned int *first_spectrum;
    embed_word first_spectrum_room;
    unsigned long long *pair_count;
    embed_word pair_count_room;
    unsigned int *pairs;
    embed_word pairs_room;
    RankSiftStreamed *streamed_other;
    embed_word streamed_other_room;
} RankSiftStreamDevice;

// the device's cells of the stream given back, the newest first
static void rank_sift_stream_given(RankSiftStreamDevice *device)
{
    void *const cells[] = {
        device->pairs,      device->streamed_other, device->pair_count,    device->first_spectrum, device->candidates,
        device->room,       device->moved_census,   device->stayed_census, device->touched,        device->peak_high,
        device->peak_low,   device->query_of_peak,  device->widest,        device->moved_bins,     device->stayed_bins,
        device->precursors, device->ranges,         device->streamed,      device->tally,          device->out,
        device->envelopes,  device->adducts,        device->index,         device->targets,        device->intensity,
        device->mz};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(cells) / EMBED_SIZEOF(cells[0])); cell += 1u)
    {
        platform_device_given(cells[cell], platform_place_g_program_owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = device, .bytes = EMBED_SIZEOF(*device), .val = 0);
}

// `count` values of a column from value `first` copied into `out` on the host
static void rank_sift_column_copied(unsigned long long *out, const RankColumn *column, unsigned long long first,
                                    unsigned long long count)
{
    unsigned long long done = 0ULL;
    while (done < count)
    {
        const unsigned long long at = first + done;
        const unsigned long long in_block = RANK_BLOCK_VALUES - (at & (RANK_BLOCK_VALUES - 1ULL));
        const unsigned long long part = ((count - done) < in_block) ? (count - done) : in_block;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &out[done],
                   .src = &column->block[at >> RANK_BLOCK_SHIFT][at & (RANK_BLOCK_VALUES - 1ULL)],
                   .bytes = (embed_word)(part * EMBED_SIZEOF(unsigned long long)));
        done += part;
    }
}

// A piece of the stream on the host, in cells that the copy engines read. It has its spectra, and its values of the
// m/z and the intensity columns. Its first spectrum in the set, the spectrum past its last, its lanes, the bound of its
// pairs and its count of spectra. A piece of no spectra ends the pass
typedef struct
{
    RankSiftStreamed *streamed;
    unsigned long long *mz;
    unsigned long long *intensity;
    unsigned long long opened;
    unsigned long long next;
    unsigned long long mz_count;
    unsigned long long intensity_count;
    unsigned long long intensity_base;
    unsigned long long lanes;
    unsigned long long pair_bound;
    unsigned int count;
} RankSiftPiece;

// The facts that a piece's build reads: the set, the run, each mode's count of queries, and the pairs' capacity. Then
// 1 for each structure that is a candidate of a query
typedef struct
{
    const RankSet *set;
    const RankSiftRun *run;
    const unsigned long long *mode_queries;
    unsigned long long pair_capacity;
    const unsigned char *wanted;
} RankSiftPieceFacts;

// The next piece from spectrum `next`. It has each reference spectrum of a mode whose intensity row is as long as its
// m/z row. With each it has its first lane, and its first m/z and intensity among the piece's values. A piece holds
// RANK_CHUNK_LANES lanes and values of each column past the spectrum that opens it. It holds at most the spectra that
// its pairs can take.
//
// Empty pieces go by. The spectra whose rows differ add to *rows_differing
static void rank_sift_piece_built(const RankSiftPieceFacts *facts, unsigned long long next,
                                  unsigned long long *rows_differing, RankSiftPiece *piece)
{
    const RankSet *const set = facts->set;
    const RankSiftRun *const run = facts->run;
    const unsigned long long spectra = set->file_spectra[0];
    piece->count = 0u;
    while ((piece->count == 0u) && (next < spectra))
    {
        const unsigned long long opened = next;
        const unsigned long long mz_base = set->mz.row_start[opened];
        const unsigned long long intensity_base = set->intensity.row_start[opened];
        unsigned long long lanes = 0ULL;
        unsigned long long pair_bound = 0ULL;
        while (next < spectra)
        {
            const unsigned int spectrum_mode = run->mode[next];
            const unsigned long long pairs_most =
                (spectrum_mode < RANK_MODES) ? facts->mode_queries[spectrum_mode] : 0ULL;
            const int fits = (lanes < RANK_CHUNK_LANES) && ((set->mz.row_start[next] - mz_base) < RANK_CHUNK_LANES) &&
                             ((set->intensity.row_start[next] - intensity_base) < RANK_CHUNK_LANES) &&
                             ((pair_bound + pairs_most) <= facts->pair_capacity);
            if ((next != opened) && !fits)
            {
                break;
            }
            const unsigned long long peaks = set->mz.row_start[next + 1ULL] - set->mz.row_start[next];
            const int rows_same = (set->intensity.row_start[next + 1ULL] - set->intensity.row_start[next]) == peaks;
            *rows_differing += rows_same ? 0ULL : 1ULL;
            const unsigned int structure = set->text[RANK_KEY][next];
            const int wanted = (structure != RANK_ABSENT) && facts->wanted[structure];
            if (run->reference[next] && (spectrum_mode != RANK_ABSENT) && rows_same && wanted)
            {
                pair_bound += pairs_most;
                // the lanes and the values of a piece and the spectrum's number are below 2^32, as the set counts them
                const RankSiftStreamed put = {rank_value(&set->precursor, set->precursor.row_start[next]),
                                              (unsigned int)lanes,
                                              0u,
                                              (unsigned int)peaks,
                                              spectrum_mode,
                                              (unsigned int)next,
                                              set->text[RANK_KEY][next],
                                              (unsigned int)(set->mz.row_start[next] - mz_base),
                                              (unsigned int)(set->intensity.row_start[next] - intensity_base)};
                piece->streamed[piece->count] = put;
                piece->count += 1u;
                lanes += 1ULL + peaks;
            }
            next += 1ULL;
        }
        piece->opened = opened;
        piece->next = next;
        piece->mz_count = set->mz.row_start[next] - mz_base;
        piece->intensity_count = set->intensity.row_start[next] - intensity_base;
        piece->intensity_base = intensity_base;
        piece->lanes = lanes;
        piece->pair_bound = pair_bound;
        if (piece->count != 0u)
        {
            rank_sift_column_copied(piece->mz, &set->mz, mz_base, piece->mz_count);
            rank_sift_column_copied(piece->intensity, &set->intensity, intensity_base, piece->intensity_count);
        }
    }
    piece->next = next;
}

// A piece's spectra and values carried into the device by the copy engines, and `done` reached when they are there
static int rank_sift_piece_carried(const RankSiftPiece *piece, RankSiftStreamed *streamed, unsigned long long *mz,
                                   unsigned long long *intensity, PlatformDeviceMark *done)
{
    return (piece->count == 0u) ||
           (platform_device_carried_into(streamed, piece->streamed,
                                         (unsigned long long)piece->count * EMBED_SIZEOF(RankSiftStreamed), EMBED_NULL,
                                         done) &&
            platform_device_carried_into(mz, piece->mz, piece->mz_count * EMBED_SIZEOF(unsigned long long), EMBED_NULL,
                                         done) &&
            platform_device_carried_into(intensity, piece->intensity,
                                         piece->intensity_count * EMBED_SIZEOF(unsigned long long), EMBED_NULL, done));
}

// a structure's formula as counts; 0 where it has none or the sift does not read it
static int rank_sift_structure_counts(const RankSiftRun *run, const RankSiftTable *table, unsigned int structure,
                                      RankSiftCounts *out)
{
    const unsigned int text = (structure != RANK_ABSENT) ? run->formula_text_of_structure[structure] : RANK_ABSENT;
    if (text == RANK_ABSENT)
    {
        return 0;
    }
    CasmiFormula read;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
    const CasmiFormulaRead request = {rank_string(run->set, RANK_FORMULA, text),
                                      rank_string_length(run->set, RANK_FORMULA, text), &read};
    long long count[RANK_SIFT_ELEMENTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
    return (casmi_formula_read(&request) >= 0LL) && rank_sift_counts_added(table, &read, 1LL, count) &&
           rank_sift_counts_of(count, out);
}

// a formula difference, each element's count of the answer less the neighbor's, and the queries that show it
typedef struct
{
    long long count[RANK_SIFT_ELEMENTS];
    unsigned long long queries;
} RankSiftDelta;

// the order of two differences by their counts, which groups equal ones, for memor.sort
static int rank_sift_delta_order(const void *left, const void *right)
{
    const RankSiftDelta *const one = (const RankSiftDelta *)left;
    const RankSiftDelta *const other = (const RankSiftDelta *)right;
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        if (one->count[element] != other->count[element])
        {
            return (one->count[element] < other->count[element]) ? -1 : 1;
        }
    }
    return 0;
}

// the order of two differences by their queries, the most first, for memor.sort
static int rank_sift_delta_queries_order(const void *left, const void *right)
{
    const RankSiftDelta *const one = (const RankSiftDelta *)left;
    const RankSiftDelta *const other = (const RankSiftDelta *)right;
    return (one->queries > other->queries) ? -1
                                           : ((one->queries < other->queries) ? 1 : rank_sift_delta_order(left, right));
}

// a formula difference written as each element's signed count, or 0 where every count is 0
static void rank_sift_delta_put(SimResults *results, const RankSiftDelta *delta)
{
    int written = 0;
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        const long long count = delta->count[element];
        if (count == 0LL)
        {
            continue;
        }
        mmgr_line_put(&results->line, (count > 0LL) ? " +" : " -");
        mmgr_line_put(&results->line, s_rank_sift_valence[element].symbol);
        mmgr_line_decimal(&results->line, (unsigned long long)((count > 0LL) ? count : -count), 1u);
        written = 1;
    }
    mmgr_line_put(&results->line, written ? "" : " 0");
}

// What the overlap reads from the bound stage: each query peak's range, its first peak, and 1 for a lit peak. Then
// each query's precursor as a piece of charge 1, with the answers' formulas. Each end of a range is a mass of `limbs`
// limbs
typedef struct
{
    const RankSiftTable *table;
    const unsigned long long *peak_first;
    const unsigned int *peak_low;
    const unsigned int *peak_high;
    const unsigned char *peak_lit;
    const unsigned int *precursor_low;
    const unsigned int *precursor_high;
    const unsigned int *query_low;
    const unsigned int *query_high;
    const RankSiftCounts *answer;
    const unsigned char *answer_read;
    unsigned int limbs;
    unsigned int set_count;
} RankSiftOverlapRun;

// The text of string `id` of a text column, and its length into *length
static const char *rank_sift_text(const RankSet *set, unsigned int column, unsigned int id, unsigned int *length)
{
    const RankStrings *const strings = &set->strings[column];
    // a string of the set is below 2^32 bytes, as its reader bounds it
    *length = (unsigned int)(strings->offset[id + 1u] - strings->offset[id] - 1ULL);
    return &strings->bytes[strings->offset[id]];
}

// a query's record for the graph stage: its peaks, its charge, its mass range and the room of its masses, and no
// neighbor yet
static void rank_sift_query_neighbor(const RankSiftRun *run, const RankSiftOverlapRun *from, unsigned long long each,
                                     unsigned int *mass_room, RankGraphNeighbor *neighbor)
{
    const unsigned long long peak_first = from->peak_first[each];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = neighbor, .bytes = EMBED_SIZEOF(*neighbor), .val = 0);
    neighbor->element_mass = from->table->mass;
    neighbor->charge = (run->mode[run->query[each]] == 0u) ? 1LL : -1LL;
    neighbor->peak_low = &from->peak_low[peak_first * from->limbs];
    neighbor->peak_high = &from->peak_high[peak_first * from->limbs];
    neighbor->peak_lit = &from->peak_lit[peak_first];
    // a query's peaks are below 2^32, as the run's records count them
    neighbor->peaks = (unsigned int)(from->peak_first[each + 1ULL] - peak_first);
    neighbor->mass_low = &from->query_low[each * from->limbs];
    neighbor->mass_high = &from->query_high[each * from->limbs];
    neighbor->mass_limbs = from->limbs;
    neighbor->mass_room = mass_room;
}

// 1 where the graph stage takes the query: it has a neighbor and a mass range
static int rank_sift_graph_taken(const RankSiftOverlapRun *from, const RankSiftNeighbor *row, unsigned long long each)
{
    return (row[0].spectrum != RANK_ABSENT) &&
           (rank_mass_compare(&from->query_low[each * from->limbs], &from->query_high[each * from->limbs],
                              from->limbs) <= 0);
}

// the color rounds that the report counts, the last of them all rounds from it on
#define RANK_SIFT_ROUNDS 12u

// Each row of a table, ended by a new line, as a line of the results, from row end to row end
static void rank_sift_table_put(SimResults *results, PlatformText *table)
{
    const embed_word bytes = (embed_word)platform_text_size(table);
    const char *const text = (bytes != 0u) ? platform_text_bytes(table) : EMBED_NULL;
    embed_word row_at = 0u;
    while (row_at < bytes)
    {
        const char *const row_end =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = &text[row_at], .cap = bytes - row_at, .byte = '\n');
        const embed_word row_bytes = (row_end != EMBED_NULL) ? (embed_word)(row_end - &text[row_at]) : (bytes - row_at);
        mmgr_line_put_n(&results->line, &text[row_at], row_bytes);
        rank_line_end(results);
        row_at += row_bytes + 1u;
    }
}

// the order of two changes by their counts, for memor.sort
static int rank_sift_change_order(const void *left, const void *right)
{
    const RankGraphChange *const one = (const RankGraphChange *)left;
    const RankGraphChange *const other = (const RankGraphChange *)right;
    for (unsigned int count = 0u; count < RANK_GRAPH_CHANGE_WORDS; count += 1u)
    {
        if (one->count[count] != other->count[count])
        {
            return (one->count[count] < other->count[count]) ? -1 : 1;
        }
    }
    return 0;
}

// the order of two changes by their queries, the most first, for memor.sort
static int rank_sift_change_queries_order(const void *left, const void *right)
{
    const RankGraphChange *const one = (const RankGraphChange *)left;
    const RankGraphChange *const other = (const RankGraphChange *)right;
    return (one->queries > other->queries)
               ? -1
               : ((one->queries < other->queries) ? 1 : rank_sift_change_order(left, right));
}

// The changes of the lost answers, `count` of them, as distinct changes, the commonest first, each printed with its
// queries. `room` holds `count` changes
static void rank_sift_changes_put(SimResults *results, RankGraphChange *changes, RankGraphChange *room,
                                  unsigned long long count)
{
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = changes, .bytes = EMBED_SIZEOF(RankGraphChange), .scratch = room,
               .count = count, .order = rank_sift_change_order);
    unsigned long long distinct = 0ULL;
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        if ((distinct != 0ULL) && (rank_sift_change_order(&changes[distinct - 1ULL], &changes[at]) == 0))
        {
            changes[distinct - 1ULL].queries += 1u;
            continue;
        }
        changes[distinct] = changes[at];
        changes[distinct].queries = 1u;
        distinct += 1ULL;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = changes, .bytes = EMBED_SIZEOF(RankGraphChange), .scratch = room,
               .count = distinct, .order = rank_sift_change_queries_order);
    mmgr_line_put(&results->line, "  graph: changes from the nearest neighbor to the lost answer, formula | shape:");
    rank_line_decimal(results, " distinct ", distinct);
    rank_line_end(results);
    for (unsigned long long at = 0ULL; at < distinct; at += 1ULL)
    {
        rank_line_decimal(results, "    queries ", changes[at].queries);
        mmgr_line_put(&results->line, ":");
        rank_graph_change_put(&results->line, &changes[at]);
        rank_line_end(results);
    }
}

// A8 on each query's neighbors in their row's order: their candidates in one list, and the place of the answer
// in it. The cut of every neighbor goes first, on the device, and then each query's edits and list on the host. Each
// line printed, and MRR@25 over every query. Each query's list into run->lists where it is not EMBED_NULL. 0 where a
// cell, the cut or the text of the lists failed
// ---- the weight of a peak by its holders (W4) ----

// The candidates of each query of the lists, and its answer, through the cut of the device. The cut takes a batch of
// queries at a time of at most RANK_SIFT_WEIGH_JOBS jobs. Each peak that some candidate explains weighs 1 over its
// holders. They are the candidates whose fragments explain it, as an ion or as a loss. A candidate's weight is the sum
// over its peaks.
//
// Let L be the least common multiple of the counts of holders. Each weight is then the whole sum of L
// over each peak's holders. Thus the weights compare as exact integers
#define RANK_SIFT_WEIGH_JOBS 16384u
#define RANK_SIFT_WEIGH_DOCUMENTS (RANK_GRAPH_POOL_MAX + 1u)

// The frames of the collision energy that the pairs of one instrument take. The first is the energy in the laboratory.
// Then the energy in the center of mass, E · g / (g + M), with nitrogen and with argon at rest. Last, the precursor's
// m/z, which a method often sets the energy by
#define RANK_SIFT_FRAME_LAB 0u
#define RANK_SIFT_FRAME_NITROGEN 1u
#define RANK_SIFT_FRAME_ARGON 2u
#define RANK_SIFT_FRAME_PRECURSOR 3u
#define RANK_SIFT_FRAMES 4u

// The masses of the gas molecules in units of 1 / RANK_SIFT_GAS_SCALE Da, from the NIST table of isotopes: 14N at
// 14.00307400443 Da, twice, and 40Ar at 39.9623831237 Da
#define RANK_SIFT_NITROGEN 2800614800886LL
#define RANK_SIFT_ARGON 3996238312370LL
#define RANK_SIFT_GAS_SCALE 100000000000LL

// The half widths of the window that the weight takes again. Each is in steps, RANK_GRAPH_OFFSET_SLOTS of them a half
// width of the bin. A peak counts where its nearest fit is at most that many steps from the bin's center. The first is
// the whole bin
#define RANK_SIFT_WINDOWS 9u
static const unsigned int RANK_SIFT_WINDOW_SLOTS[RANK_SIFT_WINDOWS] = {
    RANK_GRAPH_OFFSET_SLOTS, 112u, 96u, 80u, 64u, 48u, 32u, 16u, 8u};

// What the weight measures. First the queries weighed and the jobs cut. Then the jobs whose query passed the peak bits,
// and the queries whose L passed the width.
//
// Of the answers in the list: their count, and their reciprocal places and firsts by three orders. The orders are the
// list's order, the weight, and the list's order with the weight inside each tie run. Then those whose tie run holds
// more than the answer.
//
// Of the answers out of the list: their count, their reciprocal places by the weight, and those first and in the
// first 25. Then the answers that explain more, as many and fewer peaks than their query's first neighbor. Then the
// time of the cut and of the weights.
//
// For each window of RANK_SIFT_WINDOW_SLOTS, over each query weighed: the reciprocal places and firsts by the weight
// inside that window. Also the queries whose L passed the width there. Last, the answers' explained peaks and the
// other documents'. They count by the steps of their nearest fit from the center of the bin, and those below the
// center
typedef struct
{
    unsigned long long queries;
    unsigned long long jobs;
    unsigned long long peaks_past;
    unsigned long long width_past;
    unsigned long long listed;
    unsigned long long listed_reciprocal[3];
    unsigned long long listed_first[3];
    unsigned long long listed_tied;
    unsigned long long unlisted;
    unsigned long long unlisted_reciprocal;
    unsigned long long unlisted_first;
    unsigned long long unlisted_inside;
    unsigned long long against_neighbor[3];
    unsigned long long cut_microseconds;
    unsigned long long weigh_microseconds;
    unsigned long long energies[3];
    unsigned long long points[RANK_GRAPH_CUT_MEASURES];
    unsigned long long points_past[RANK_GRAPH_CUT_MEASURES];
    unsigned long long pairs[RANK_GRAPH_CUT_MEASURES][4];
    unsigned long long frame_pairs[RANK_SIFT_FRAMES][RANK_GRAPH_CUT_MEASURES][4];
    unsigned long long frame_points_out;
    unsigned long long frame_pairs_out;
    unsigned long long molecule_pairs[RANK_SIFT_FRAMES][RANK_GRAPH_CUT_MEASURES][4];
    unsigned long long molecule_points;
    unsigned long long shift_pairs;
    unsigned long long shift_graphs_differ;
    unsigned long long shift_count[3];
    unsigned long long shift_sum[3];
    unsigned long long shift_against_kept[2][3];
    unsigned long long energy_against_mz[4];
    unsigned long long window_reciprocal[RANK_SIFT_WINDOWS];
    unsigned long long window_first[RANK_SIFT_WINDOWS];
    unsigned long long window_past[RANK_SIFT_WINDOWS];
    unsigned long long window_queries;
    unsigned long long offset_answer[RANK_GRAPH_OFFSET_SLOTS + 1u];
    unsigned long long offset_other[RANK_GRAPH_OFFSET_SLOTS + 1u];
    unsigned long long offset_answer_below;
    unsigned long long offset_other_below;
} RankSiftWeighed;

// The bonds of a pair of one molecule as its energy rises. A lost bond explains a peak alone at the lower energy and
// not at the higher. A gained bond is the reverse. A kept bond does at both
#define RANK_SIFT_SHIFT_LOST 0u
#define RANK_SIFT_SHIFT_GAINED 1u
#define RANK_SIFT_SHIFT_KEPT 2u

// A query of one collision energy against its answer's cut. It has the stored bits of the energy and of the
// precursor's m/z. It has the text ids of the instrument and of the answer's InChIKey14. It has each measure of the cut
// over the answer's explained peaks, its sum and the count of peaks that it takes
typedef struct
{
    unsigned long long energy_bits;
    unsigned long long precursor_bits;
    unsigned long long sum[RANK_GRAPH_CUT_MEASURES];
    unsigned int peaks[RANK_GRAPH_CUT_MEASURES];
    unsigned int instrument;
    unsigned int molecule;
    unsigned int single_bonds[RANK_GRAPH_VOTED_BOND_WORDS];
    unsigned short bond_energy[RANK_GRAPH_VOTED_BONDS];
} RankSiftEnergyPoint;

// The double of stored bits `bits`, at least 0, times 2^1075 as an exact integer in `out`. The answer is 1 where it
// fits
static int rank_sift_double_exact(unsigned long long bits, OriorExactInteger *out)
{
    unsigned long long mantissa = 0ULL;
    unsigned int exponent = 0u;
    rank_double(bits, &mantissa, &exponent);
    // the mantissa is below 2^53, inside a signed 64-bit number
    orior_exact_from_i64((long long)mantissa, out);
    return orior_exact_shift_left(out, exponent) == ORIOR_EXACT_OK;
}

// The center-of-mass form of a point: its energy E times 2^1075 in `energy`. For each gas of mass g, its (g + M) times
// 2^1075 times RANK_SIFT_GAS_SCALE goes in `nitrogen` and `argon`, M the ion's mass. Each adduct of the competition is
// of one charge. Thus M is the precursor's m/z. The answer is 1 where each fits
static int rank_sift_frame_exact(const RankSiftEnergyPoint *point, OriorExactInteger *energy,
                                 OriorExactInteger *nitrogen, OriorExactInteger *argon)
{
    OriorExactInteger mass;
    OriorExactInteger scale;
    OriorExactInteger gas;
    orior_exact_from_i64(RANK_SIFT_GAS_SCALE, &scale);
    int fits = ((point->energy_bits >> RANK_SIGN_BIT) == 0ULL) && ((point->precursor_bits >> RANK_SIGN_BIT) == 0ULL) &&
               rank_sift_double_exact(point->energy_bits, energy) &&
               rank_sift_double_exact(point->precursor_bits, &mass) &&
               (orior_exact_multiply(&mass, &scale, &mass) == ORIOR_EXACT_OK);
    const long long gases[2] = {RANK_SIFT_NITROGEN, RANK_SIFT_ARGON};
    OriorExactInteger *const out[2] = {nitrogen, argon};
    for (unsigned int each = 0u; fits && (each < 2u); each += 1u)
    {
        orior_exact_from_i64(gases[each], &gas);
        fits = (orior_exact_shift_left(&gas, RANK_UNIT_EXPONENT) == ORIOR_EXACT_OK) &&
               (orior_exact_add(&gas, &mass, out[each]) == ORIOR_EXACT_OK);
    }
    return fits;
}

// The most peaks of a point that a measure takes. Each sum of a measure is at most 4 times 1072 times
// RANK_GRAPH_CUT_SCALE times its count, below 2^16 times its count. So each cross product of two points is below 2^62
#define RANK_SIFT_POINT_PEAKS (1ULL << 23u)

// the holders of each peak of a query, the units L over each count of holders, and each document's weight
static unsigned short s_rank_sift_holders[RANK_GRAPH_PEAK_BITS];
static OriorExactInteger s_rank_sift_unit[RANK_SIFT_WEIGH_DOCUMENTS + 1u];
static unsigned char s_rank_sift_unit_used[RANK_SIFT_WEIGH_DOCUMENTS + 1u];
static OriorExactInteger s_rank_sift_weight[RANK_SIFT_WEIGH_DOCUMENTS];

// The place of the lowest bit set in `bits`, which is not 0. The call isolates the bit, then places it by five masked
// steps. The call embed_lane_mask_first places a byte the same way where the compiler has no count of trailing zeros
static unsigned int rank_sift_bit_place(unsigned int bits)
{
    const unsigned int low = bits & (0u - bits);
    unsigned int place = 0u;
    place += ((low & 0xFFFF0000u) != 0u) ? 16u : 0u;
    place += ((low & 0xFF00FF00u) != 0u) ? 8u : 0u;
    place += ((low & 0xF0F0F0F0u) != 0u) ? 4u : 0u;
    place += ((low & 0xCCCCCCCCu) != 0u) ? 2u : 0u;
    place += ((low & 0xAAAAAAAAu) != 0u) ? 1u : 0u;
    return place;
}

// the count of the set bits of a cut's peaks
static unsigned int rank_sift_peaks_counted(const RankGraphVoted *voted)
{
    unsigned int count = 0u;
    for (unsigned int word = 0u; word < RANK_GRAPH_PEAK_WORDS; word += 1u)
    {
        for (unsigned int bits = voted->peak_bits[word]; bits != 0u; bits &= bits - 1u)
        {
            count += 1u;
        }
    }
    return count;
}

// The bits of word `word` of a cut's explained peaks whose nearest fit is at most `window` steps from the center of
// its bin
static unsigned int rank_sift_window_bits(const RankGraphVoted *voted, unsigned int word, unsigned int window)
{
    unsigned int held = 0u;
    for (unsigned int bits = voted->peak_bits[word]; bits != 0u; bits &= bits - 1u)
    {
        const unsigned int bit = rank_sift_bit_place(bits);
        const unsigned int slots = (unsigned int)voted->peak_offset[(word * 32u) + bit] >> 1u;
        held |= (slots <= window) ? (1u << bit) : 0u;
    }
    return held;
}

// The weights of the documents of one query: `documents` cuts from voted[0], over `peaks` peaks. Each peak is inside
// a window of `window` steps from the center of its bin. 0 where L passes the width
static int rank_sift_weights_put(const RankGraphVoted *voted, unsigned int documents, unsigned int peaks,
                                 unsigned int window)
{
    const unsigned int words = (peaks + 31u) / 32u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rank_sift_holders, .bytes = EMBED_SIZEOF(s_rank_sift_holders), .val = 0);
    for (unsigned int document = 0u; document < documents; document += 1u)
    {
        for (unsigned int word = 0u; word < words; word += 1u)
        {
            for (unsigned int bits = rank_sift_window_bits(&voted[document], word, window); bits != 0u;
                 bits &= bits - 1u)
            {
                s_rank_sift_holders[(word * 32u) + rank_sift_bit_place(bits)] += 1u;
            }
        }
    }
    // L, the least common multiple of the counts of holders that a peak has
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rank_sift_unit_used, .bytes = EMBED_SIZEOF(s_rank_sift_unit_used),
               .val = 0);
    for (unsigned int peak = 0u; peak < peaks; peak += 1u)
    {
        s_rank_sift_unit_used[s_rank_sift_holders[peak]] = 1u;
    }
    OriorExactInteger multiple;
    orior_exact_from_i64(1LL, &multiple);
    int fits = 1;
    for (unsigned int holders = 2u; fits && (holders <= documents); holders += 1u)
    {
        if (!s_rank_sift_unit_used[holders])
        {
            continue;
        }
        OriorExactInteger count;
        OriorExactInteger common;
        orior_exact_from_i64((long long)holders, &count);
        fits = (orior_exact_gcd(&multiple, &count, &common) == ORIOR_EXACT_OK) &&
               (orior_exact_divide_exact(&count, &common, &count) == ORIOR_EXACT_OK) &&
               (orior_exact_multiply(&multiple, &count, &multiple) == ORIOR_EXACT_OK);
    }
    for (unsigned int holders = 1u; fits && (holders <= documents); holders += 1u)
    {
        if (s_rank_sift_unit_used[holders])
        {
            OriorExactInteger count;
            orior_exact_from_i64((long long)holders, &count);
            fits = orior_exact_divide_exact(&multiple, &count, &s_rank_sift_unit[holders]) == ORIOR_EXACT_OK;
        }
    }
    for (unsigned int document = 0u; fits && (document < documents); document += 1u)
    {
        OriorExactInteger *const weight = &s_rank_sift_weight[document];
        orior_exact_zero(weight);
        for (unsigned int word = 0u; fits && (word < words); word += 1u)
        {
            for (unsigned int bits = rank_sift_window_bits(&voted[document], word, window); fits && (bits != 0u);
                 bits &= bits - 1u)
            {
                const unsigned int peak = (word * 32u) + rank_sift_bit_place(bits);
                fits = orior_exact_add(weight, &s_rank_sift_unit[s_rank_sift_holders[peak]], weight) == ORIOR_EXACT_OK;
            }
        }
    }
    return fits;
}

// The answer's place among the documents by weight: 1 and the documents above it. Where the answer is document
// `answer` of the list, add those of its weight before it in the list. Where it is not, add all of them
static unsigned int rank_sift_weighed_place(unsigned int documents, unsigned int answer, int listed)
{
    unsigned int place = 1u;
    for (unsigned int document = 0u; document < documents; document += 1u)
    {
        if (document == answer)
        {
            continue;
        }
        const int against = orior_exact_compare(&s_rank_sift_weight[document], &s_rank_sift_weight[answer]);
        place += ((against > 0) || ((against == 0) && (!listed || (document < answer)))) ? 1u : 0u;
    }
    return place;
}

// The answer's place by the weight inside each window of RANK_SIFT_WINDOW_SLOTS, and each document's explained peaks
// by the steps of their nearest fit, into *out. The weights of each window take the place of the whole bin's
static void rank_sift_windows_weighed(const RankGraphVoted *voted, unsigned int documents, unsigned int peaks,
                                      unsigned int answer, int listed, RankSiftWeighed *out)
{
    const unsigned int words = (peaks + 31u) / 32u;
    out->window_queries += 1ULL;
    for (unsigned int window = 0u; window < RANK_SIFT_WINDOWS; window += 1u)
    {
        if (!rank_sift_weights_put(voted, documents, peaks, RANK_SIFT_WINDOW_SLOTS[window]))
        {
            out->window_past[window] += 1ULL;
            continue;
        }
        const unsigned int place = rank_sift_weighed_place(documents, answer, listed);
        out->window_reciprocal[window] += (place <= RANK_LIST_MAX) ? (RANK_SIFT_PICO / place) : 0ULL;
        out->window_first[window] += (place == 1u) ? 1ULL : 0ULL;
    }
    for (unsigned int document = 0u; document < documents; document += 1u)
    {
        unsigned long long *const by_slot = (document == answer) ? out->offset_answer : out->offset_other;
        unsigned long long *const below = (document == answer) ? &out->offset_answer_below : &out->offset_other_below;
        for (unsigned int word = 0u; word < words; word += 1u)
        {
            for (unsigned int bits = voted[document].peak_bits[word]; bits != 0u; bits &= bits - 1u)
            {
                const unsigned int key = voted[document].peak_offset[(word * 32u) + rank_sift_bit_place(bits)];
                by_slot[key >> 1u] += 1ULL;
                *below += key & 1u;
            }
        }
    }
}

// The least step of a count by step at or below which more than `part` of `parts` of its total lies
static unsigned int rank_sift_slot_part(const unsigned long long *by_slot, unsigned long long total,
                                        unsigned long long part, unsigned long long parts)
{
    unsigned long long below = 0ULL;
    unsigned int slot = 0u;
    while ((slot < RANK_GRAPH_OFFSET_SLOTS) && (((below + by_slot[slot]) * parts) <= (total * part)))
    {
        below += by_slot[slot];
        slot += 1u;
    }
    return slot;
}

// one count by step written after `before`: its total, its 10th, 50th and 90th percentiles in steps, and those below
// the center
static void rank_sift_line_slots(SimResults *results, const char *before, const unsigned long long *by_slot,
                                 unsigned long long below)
{
    unsigned long long total = 0ULL;
    for (unsigned int slot = 0u; slot <= RANK_GRAPH_OFFSET_SLOTS; slot += 1u)
    {
        total += by_slot[slot];
    }
    rank_line_decimal(results, before, total);
    rank_line_decimal(results, ", 10th ", rank_sift_slot_part(by_slot, total, 1ULL, 10ULL));
    rank_line_decimal(results, ", 25th ", rank_sift_slot_part(by_slot, total, 1ULL, 4ULL));
    rank_line_decimal(results, ", 50th ", rank_sift_slot_part(by_slot, total, 1ULL, 2ULL));
    rank_line_decimal(results, ", 75th ", rank_sift_slot_part(by_slot, total, 3ULL, 4ULL));
    rank_line_decimal(results, ", 90th ", rank_sift_slot_part(by_slot, total, 9ULL, 10ULL));
    rank_line_decimal(results, ", below the centre ", below);
}

// The order of the means of a measure on two points: -1, 0 or 1, and 2 where either point does not take the measure.
// A point takes a measure where its count is above 0 and below RANK_SIFT_POINT_PEAKS. The means compare by their
// cross products
static int rank_sift_cut_order(const RankSiftEnergyPoint *left, const RankSiftEnergyPoint *right, unsigned int measure)
{
    if ((left->peaks[measure] == 0u) || (left->peaks[measure] >= RANK_SIFT_POINT_PEAKS) ||
        (right->peaks[measure] == 0u) || (right->peaks[measure] >= RANK_SIFT_POINT_PEAKS))
    {
        return 2;
    }
    const unsigned long long left_cross = left->sum[measure] * right->peaks[measure];
    const unsigned long long right_cross = right->sum[measure] * left->peaks[measure];
    return (left_cross < right_cross) ? -1 : (int)(left_cross > right_cross);
}

// The bonds of one molecule's pair, `low` at the lower energy and `high` at the higher, into out. For each bond lost,
// gained or kept: its count and the sum of its energies. Then each lost and each gained bond against each kept bond of
// the pair: above, below or equal in energy. Both points hold one graph. A pair whose energies of the bonds differ
// counts in out->shift_graphs_differ and takes no part
static void rank_sift_bonds_shifted(const RankSiftEnergyPoint *low, const RankSiftEnergyPoint *high,
                                    RankSiftWeighed *out)
{
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = low->bond_energy, .other = high->bond_energy,
                   .bytes = EMBED_SIZEOF(low->bond_energy)) != 0)
    {
        out->shift_graphs_differ += 1ULL;
        return;
    }
    out->shift_pairs += 1ULL;
    for (unsigned int word = 0u; word < RANK_GRAPH_VOTED_BOND_WORDS; word += 1u)
    {
        const unsigned int kinds[3] = {low->single_bonds[word] & ~high->single_bonds[word],
                                       high->single_bonds[word] & ~low->single_bonds[word],
                                       low->single_bonds[word] & high->single_bonds[word]};
        for (unsigned int kind = 0u; kind < 3u; kind += 1u)
        {
            for (unsigned int bits = kinds[kind]; bits != 0u; bits &= bits - 1u)
            {
                const unsigned int bond = (word * 32u) + rank_sift_bit_place(bits);
                out->shift_count[kind] += 1ULL;
                out->shift_sum[kind] += low->bond_energy[bond];
            }
        }
    }
    // each lost and each gained bond against each kept bond
    for (unsigned int kind = RANK_SIFT_SHIFT_LOST; kind <= RANK_SIFT_SHIFT_GAINED; kind += 1u)
    {
        for (unsigned int word = 0u; word < RANK_GRAPH_VOTED_BOND_WORDS; word += 1u)
        {
            const unsigned int moved = (kind == RANK_SIFT_SHIFT_LOST)
                                           ? (low->single_bonds[word] & ~high->single_bonds[word])
                                           : (high->single_bonds[word] & ~low->single_bonds[word]);
            for (unsigned int bits = moved; bits != 0u; bits &= bits - 1u)
            {
                const unsigned short energy = low->bond_energy[(word * 32u) + rank_sift_bit_place(bits)];
                for (unsigned int kept_word = 0u; kept_word < RANK_GRAPH_VOTED_BOND_WORDS; kept_word += 1u)
                {
                    for (unsigned int kept = low->single_bonds[kept_word] & high->single_bonds[kept_word]; kept != 0u;
                         kept &= kept - 1u)
                    {
                        const unsigned short other = low->bond_energy[(kept_word * 32u) + rank_sift_bit_place(kept)];
                        out->shift_against_kept[kind][(energy > other) ? 0u : ((energy < other) ? 1u : 2u)] += 1ULL;
                    }
                }
            }
        }
    }
}

// A collision energy of a query spectrum: its stored bits, and 1 in `more` where the spectrum holds more than one
typedef struct
{
    unsigned long long bits;
    unsigned long long more;
} RankSiftEnergyKey;

// the order of two energies by their stored bits, then by `more`, for memor.sort
static int rank_sift_energy_key_order(const void *left, const void *right)
{
    const RankSiftEnergyKey *const one = (const RankSiftEnergyKey *)left;
    const RankSiftEnergyKey *const other = (const RankSiftEnergyKey *)right;
    if (one->bits != other->bits)
    {
        return (one->bits < other->bits) ? -1 : 1;
    }
    return (one->more < other->more) ? -1 : ((one->more > other->more) ? 1 : 0);
}

// The double of stored bits `bits`, at least 0, written exactly after `before`. A double is m · 2^(E - 1075), a
// fraction of a power of two. Thus its decimal ends. Each step takes the next digit as the fraction times 10 over the
// power of two. The call writes a value below 2^-8 as its stored bits, because its fraction passes 64 bits
static void rank_sift_line_double(SimResults *results, const char *before, unsigned long long bits)
{
    unsigned long long mantissa = 0ULL;
    unsigned int exponent = 0u;
    rank_double(bits, &mantissa, &exponent);
    if ((exponent + 60u) < RANK_UNIT_EXPONENT)
    {
        rank_line_decimal(results, before, bits);
        mmgr_line_put(&results->line, " (stored bits)");
        return;
    }
    if (exponent >= RANK_UNIT_EXPONENT)
    {
        rank_line_decimal(results, before, mantissa << (exponent - RANK_UNIT_EXPONENT));
        return;
    }
    const unsigned int shift = RANK_UNIT_EXPONENT - exponent;
    // the shift is at most 60. Thus the fraction is below 2^60 and ten times it below 2^64
    const unsigned long long mask = (shift >= 64u) ? ~0ULL : ((1ULL << shift) - 1ULL);
    unsigned long long fraction = mantissa & mask;
    rank_line_decimal(results, before, mantissa >> shift);
    if (fraction != 0ULL)
    {
        mmgr_line_put(&results->line, ".");
    }
    while (fraction != 0ULL)
    {
        fraction *= 10ULL;
        rank_line_decimal(results, "", fraction >> shift);
        fraction &= mask;
    }
}

// Each collision energy of the queries' spectra. Each distinct value has the count of spectra of one energy that hold
// it, and of spectra of more. Then the count of spectra of each count of energies. The keys are the stored bits, each
// at least 0. Thus they sort as their values. 0 where the pool refuses a cell
static int rank_sift_energies_listed(SimResults *results, const RankSiftRun *run)
{
    const RankSet *const set = run->set;
    unsigned long long total = 0ULL;
    for (unsigned long long query = 0ULL; query < run->query_count; query += 1ULL)
    {
        const unsigned int spectrum = run->query[query];
        total += set->energy.row_start[spectrum + 1ULL] - set->energy.row_start[spectrum];
    }
    // each energy's key: its stored bits, and 1 where its spectrum holds more than one energy
    RankSiftEnergyKey *const keys = (RankSiftEnergyKey *)rank_cell(total + 1ULL, EMBED_SIZEOF(RankSiftEnergyKey), 1);
    RankSiftEnergyKey *const room = (RankSiftEnergyKey *)rank_cell(total + 1ULL, EMBED_SIZEOF(RankSiftEnergyKey), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    // the count of spectra of 1 to 7 energies, and of 8 or more
    unsigned long long by_count[9] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long filled = 0ULL;
    for (unsigned long long query = 0ULL; query < run->query_count; query += 1ULL)
    {
        const unsigned int spectrum = run->query[query];
        const unsigned long long first = set->energy.row_start[spectrum];
        const unsigned long long count = set->energy.row_start[spectrum + 1ULL] - first;
        by_count[(count < 8ULL) ? count : 8ULL] += 1ULL;
        for (unsigned long long value = first; value < (first + count); value += 1ULL)
        {
            const unsigned long long bits = rank_value(&set->energy, value);
            keys[filled].bits = bits;
            keys[filled].more = (count > 1ULL) ? 1ULL : 0ULL;
            filled += 1ULL;
        }
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(RankSiftEnergyKey), .scratch = room,
               .count = filled, .order = rank_sift_energy_key_order);
    rank_line_decimal(results, "  graph: query spectra by their count of collision energies: none ", by_count[0]);
    for (unsigned int count = 1u; count < 9u; count += 1u)
    {
        rank_line_decimal(results, (count < 8u) ? ", " : ", 8 or more ", (count < 8u) ? count : by_count[8]);
        if (count < 8u)
        {
            rank_line_decimal(results, " ", by_count[count]);
        }
    }
    rank_line_end(results);
    mmgr_line_put(&results->line, "  graph: each collision energy of the queries, eV, the spectra of one and of more:");
    for (unsigned long long at = 0ULL; at < filled;)
    {
        const unsigned long long value = keys[at].bits;
        unsigned long long alone = 0ULL;
        unsigned long long among = 0ULL;
        for (; (at < filled) && (keys[at].bits == value); at += 1ULL)
        {
            alone += 1ULL - keys[at].more;
            among += keys[at].more;
        }
        rank_sift_line_double(results, " ", value);
        rank_line_decimal(results, " ", alone);
        rank_line_decimal(results, "/", among);
    }
    rank_line_end(results);
    rank_cell_released(room);
    rank_cell_released(keys);
    return 1;
}

// A spectrum's precursor error under its group. The group is the library times the instruments' count, plus the
// instrument. The error's stored bits go in the order of their values. A value at least 0 sets the sign bit, and a
// value below 0 turns every bit
typedef struct
{
    unsigned long long group;
    unsigned long long order;
} RankSiftErrorKey;

// the order of two errors by their group, then by their value, for memor.sort
static int rank_sift_error_key_order(const void *left, const void *right)
{
    const RankSiftErrorKey *const one = (const RankSiftErrorKey *)left;
    const RankSiftErrorKey *const other = (const RankSiftErrorKey *)right;
    if (one->group != other->group)
    {
        return (one->group < other->group) ? -1 : 1;
    }
    return (one->order < other->order) ? -1 : ((one->order > other->order) ? 1 : 0);
}

// the error of an order key written exactly after `before`, its sign first
static void rank_sift_line_error(SimResults *results, const char *before, unsigned long long order)
{
    const int below = (order >> RANK_SIGN_BIT) == 0ULL;
    const unsigned long long bits = below ? ~order : (order & ~(1ULL << RANK_SIGN_BIT));
    mmgr_line_put(&results->line, before);
    mmgr_line_put(&results->line, below ? "-" : "+");
    rank_sift_line_double(results, "", bits & ~(1ULL << RANK_SIGN_BIT));
}

// Each spectrum's precursor error in ppm over every spectrum of the set, in groups by its library and its instrument.
// For each group: its count, its least, its 10th, 50th and 90th percentiles and its most, each written exactly. The
// spectra of no error, or of more than one, count on their own. 0 where the pool refuses a cell
static int rank_sift_errors_listed(SimResults *results, const RankSet *set)
{
    const unsigned long long instruments = set->strings[RANK_INSTRUMENT].count + 1ULL;
    unsigned long long held = 0ULL;
    for (unsigned long long spectrum = 0ULL; spectrum < set->spectra; spectrum += 1ULL)
    {
        held += ((set->error.row_start[spectrum + 1ULL] - set->error.row_start[spectrum]) == 1ULL) ? 1ULL : 0ULL;
    }
    RankSiftErrorKey *const keys = (RankSiftErrorKey *)rank_cell(held + 1ULL, EMBED_SIZEOF(RankSiftErrorKey), 1);
    RankSiftErrorKey *const room = (RankSiftErrorKey *)rank_cell(held + 1ULL, EMBED_SIZEOF(RankSiftErrorKey), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned long long filled = 0ULL;
    for (unsigned long long spectrum = 0ULL; spectrum < set->spectra; spectrum += 1ULL)
    {
        const unsigned long long first = set->error.row_start[spectrum];
        if ((set->error.row_start[spectrum + 1ULL] - first) != 1ULL)
        {
            continue;
        }
        // an absent library or instrument takes the last place of its kind
        const unsigned int library = set->text[RANK_LIBRARY][spectrum];
        const unsigned int instrument = set->text[RANK_INSTRUMENT][spectrum];
        const unsigned long long library_place =
            (library != RANK_ABSENT) ? library : (unsigned long long)set->strings[RANK_LIBRARY].count;
        const unsigned long long instrument_place = (instrument != RANK_ABSENT) ? instrument : (instruments - 1ULL);
        const unsigned long long bits = rank_value(&set->error, first);
        keys[filled].group = (library_place * instruments) + instrument_place;
        keys[filled].order = ((bits >> RANK_SIGN_BIT) != 0ULL) ? ~bits : (bits | (1ULL << RANK_SIGN_BIT));
        filled += 1ULL;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = keys, .bytes = EMBED_SIZEOF(RankSiftErrorKey), .scratch = room,
               .count = filled, .order = rank_sift_error_key_order);
    rank_line_decimal(results, "  errors: spectra of one precursor error ", filled);
    rank_line_decimal(results, ", of none or of more ", set->spectra - filled);
    rank_line_end(results);
    for (unsigned long long at = 0ULL; at < filled;)
    {
        const unsigned long long group = keys[at].group;
        unsigned long long end = at;
        while ((end < filled) && (keys[end].group == group))
        {
            end += 1ULL;
        }
        const unsigned long long count = end - at;
        const unsigned long long library = group / instruments;
        const unsigned long long instrument = group % instruments;
        mmgr_line_put(&results->line, "  errors: ");
        mmgr_line_put(&results->line, (library < set->strings[RANK_LIBRARY].count)
                                          ? rank_string(set, RANK_LIBRARY, (unsigned int)library)
                                          : "(no library)");
        mmgr_line_put(&results->line, " / ");
        mmgr_line_put(&results->line, (instrument < (instruments - 1ULL))
                                          ? rank_string(set, RANK_INSTRUMENT, (unsigned int)instrument)
                                          : "(no instrument)");
        rank_line_decimal(results, ": spectra ", count);
        rank_sift_line_error(results, ", least ", keys[at].order);
        rank_sift_line_error(results, ", 10th ", keys[at + ((count * 1ULL) / 10ULL)].order);
        rank_sift_line_error(results, ", 50th ", keys[at + (count / 2ULL)].order);
        rank_sift_line_error(results, ", 90th ", keys[at + ((count * 9ULL) / 10ULL)].order);
        rank_sift_line_error(results, ", most ", keys[end - 1ULL].order);
        rank_line_end(results);
        at = end;
    }
    rank_cell_released(room);
    rank_cell_released(keys);
    return 1;
}

// For each pair of points of one instrument: each frame of the energy against each measure of the cut. The counts go
// into out->frame_pairs: concordant, discordant, of one frame value, of one mean. A point of no instrument, or whose
// doubles have no exact form, takes no pair and counts in out->frame_points_out. A pair whose products do not fit
// counts in out->frame_pairs_out. The pairs of one answer's molecule count again in out->molecule_pairs.
//
// The points in such a pair count in out->molecule_points. The molecule is then the same, and only the spectrum's
// energy and adduct differ. The call writes the points of each instrument on one line. 0 where the pool refuses a cell
static int rank_sift_frames_counted(SimResults *results, const RankSet *set, const RankSiftEnergyPoint *points,
                                    unsigned long long point_count, RankSiftWeighed *out)
{
    const unsigned int instruments = set->strings[RANK_INSTRUMENT].count;
    // each point's energy and its two sums of gas and mass, and each instrument's count of points
    OriorExactInteger *const exact =
        (OriorExactInteger *)rank_cell((point_count * 3ULL) + 1ULL, EMBED_SIZEOF(OriorExactInteger), 1);
    unsigned int *const exact_fits = (unsigned int *)rank_cell(point_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const by_instrument =
        (unsigned long long *)rank_cell(instruments + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    // 1 where a point pairs with another of its answer's molecule
    unsigned int *const molecule_paired = (unsigned int *)rank_cell(point_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long one = 0ULL; one < point_count; one += 1ULL)
    {
        const RankSiftEnergyPoint *const point = &points[one];
        exact_fits[one] =
            (point->instrument != RANK_ABSENT) &&
            rank_sift_frame_exact(point, &exact[3ULL * one], &exact[(3ULL * one) + 1ULL], &exact[(3ULL * one) + 2ULL]);
        out->frame_points_out += exact_fits[one] ? 0ULL : 1ULL;
        by_instrument[exact_fits[one] ? point->instrument : instruments] += 1ULL;
    }
    OriorExactInteger left_product;
    OriorExactInteger right_product;
    for (unsigned long long one = 0ULL; one < point_count; one += 1ULL)
    {
        for (unsigned long long other = one + 1ULL; exact_fits[one] && (other < point_count); other += 1ULL)
        {
            const RankSiftEnergyPoint *const left = &points[one];
            const RankSiftEnergyPoint *const right = &points[other];
            if (!exact_fits[other] || (left->instrument != right->instrument))
            {
                continue;
            }
            // each frame's order of the two points. Each double is at least 0. Thus its stored bits order as its
            // value. Each center-of-mass energy E · g / (g + M) goes by E1 · (g + M2) against E2 · (g + M1)
            int by_frame[RANK_SIFT_FRAMES];
            by_frame[RANK_SIFT_FRAME_LAB] =
                (left->energy_bits < right->energy_bits) ? -1 : (int)(left->energy_bits > right->energy_bits);
            by_frame[RANK_SIFT_FRAME_PRECURSOR] = (left->precursor_bits < right->precursor_bits)
                                                      ? -1
                                                      : (int)(left->precursor_bits > right->precursor_bits);
            int fits = 1;
            for (unsigned int gas = 1u; gas <= 2u; gas += 1u)
            {
                fits = fits &&
                       (orior_exact_multiply(&exact[3ULL * one], &exact[(3ULL * other) + gas], &left_product) ==
                        ORIOR_EXACT_OK) &&
                       (orior_exact_multiply(&exact[3ULL * other], &exact[(3ULL * one) + gas], &right_product) ==
                        ORIOR_EXACT_OK);
                by_frame[gas] = fits ? orior_exact_compare(&left_product, &right_product) : 0;
            }
            out->frame_pairs_out += fits ? 0ULL : 1ULL;
            out->energy_against_mz[(by_frame[RANK_SIFT_FRAME_LAB] == 0)                                     ? 2u
                                   : (by_frame[RANK_SIFT_FRAME_PRECURSOR] == 0)                             ? 3u
                                   : (by_frame[RANK_SIFT_FRAME_LAB] == by_frame[RANK_SIFT_FRAME_PRECURSOR]) ? 0u
                                                                                                            : 1u] +=
                1ULL;
            const unsigned int same_molecule =
                (fits && (left->molecule != RANK_ABSENT) && (left->molecule == right->molecule)) ? 1u : 0u;
            for (unsigned int measure = 0u; fits && (measure < RANK_GRAPH_CUT_MEASURES); measure += 1u)
            {
                const int by_cut = rank_sift_cut_order(left, right, measure);
                for (unsigned int frame = 0u; (by_cut != 2) && (frame < RANK_SIFT_FRAMES); frame += 1u)
                {
                    const unsigned int kind =
                        (by_frame[frame] == 0) ? 2u : ((by_cut == 0) ? 3u : ((by_frame[frame] == by_cut) ? 0u : 1u));
                    out->frame_pairs[frame][measure][kind] += 1ULL;
                    out->molecule_pairs[frame][measure][kind] += same_molecule ? 1ULL : 0ULL;
                }
            }
            if (same_molecule && (by_frame[RANK_SIFT_FRAME_LAB] != 0))
            {
                rank_sift_bonds_shifted((by_frame[RANK_SIFT_FRAME_LAB] < 0) ? left : right,
                                        (by_frame[RANK_SIFT_FRAME_LAB] < 0) ? right : left, out);
            }
            molecule_paired[one] |= same_molecule;
            molecule_paired[other] |= same_molecule;
        }
    }
    for (unsigned long long one = 0ULL; one < point_count; one += 1ULL)
    {
        out->molecule_points += molecule_paired[one];
    }
    mmgr_line_put(&results->line, "  graph: queries of one energy by instrument:");
    for (unsigned int instrument = 0u; instrument < instruments; instrument += 1u)
    {
        if (by_instrument[instrument] != 0ULL)
        {
            mmgr_line_put(&results->line, " ");
            mmgr_line_put(&results->line, rank_string(set, RANK_INSTRUMENT, instrument));
            rank_line_decimal(results, " ", by_instrument[instrument]);
        }
    }
    rank_line_decimal(results, "; of none, or with no exact form ", by_instrument[instruments]);
    rank_line_end(results);
    rank_cell_released(molecule_paired);
    rank_cell_released(by_instrument);
    rank_cell_released(exact_fits);
    rank_cell_released(exact);
    return 1;
}

// The weights of the lists' candidates and the answers, into *out. `answer_list` holds each query's answer's place in
// its list, RANK_ABSENT where the list does not hold it. `list_run` holds each list entry's tie run in the graph's
// order. `voted` and `jobs` are the cut of the neighbors, for each query's first neighbor. 0 where a cell or the cut
// failed
static int rank_sift_graph_weighed(SimResults *results, const RankSiftRun *run, const RankSiftOverlapRun *from,
                                   RankSiftNeighbor *neighbors, const unsigned int *answer_list,
                                   const unsigned short *list_run, const RankGraphVoted *neighbor_voted,
                                   unsigned int neighbor_jobs, RankSiftWeighed *out)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    RankGraphLists *const lists = run->lists;
    const RankSet *const set = run->set;
    RankGraphNeighbor *const job_neighbor =
        (RankGraphNeighbor *)rank_cell(RANK_SIFT_WEIGH_JOBS + 1ULL, EMBED_SIZEOF(RankGraphNeighbor), 1);
    RankGraphVoted *const voted =
        (RankGraphVoted *)rank_cell(RANK_SIFT_WEIGH_JOBS + 1ULL, EMBED_SIZEOF(RankGraphVoted), 1);
    unsigned int *const mass_room = (unsigned int *)rank_cell((unsigned long long)RANK_GRAPH_HOST_MASSES * from->limbs,
                                                              EMBED_SIZEOF(unsigned int), 1);
    // each query of a batch, its first job and its candidates' count, and 1 where its answer has a job of its own
    unsigned long long *const batch_query =
        (unsigned long long *)rank_cell(RANK_SIFT_WEIGH_JOBS + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const batch_first =
        (unsigned int *)rank_cell(RANK_SIFT_WEIGH_JOBS + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const batch_count =
        (unsigned int *)rank_cell(RANK_SIFT_WEIGH_JOBS + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    // each query of one collision energy whose answer explains a peak: its energy and its answer's sum and count
    RankSiftEnergyPoint *const points =
        (RankSiftEnergyPoint *)rank_cell(run->query_count + 1ULL, EMBED_SIZEOF(RankSiftEnergyPoint), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    void *const cells[] = {points, batch_count, batch_first, batch_query, mass_room, voted, job_neighbor};
    unsigned long long point_count = 0ULL;
    const char *const list_bytes = platform_text_bytes(lists->smiles);
    // each query's first neighbor's cut, for the answer's peaks against it
    unsigned int neighbor_job = 0u;
    int ok = 1;
    unsigned long long each = 0ULL;
    while (ok && (each < run->query_count))
    {
        // a batch: the queries whose candidates and answer fit the jobs
        unsigned int jobs = 0u;
        unsigned int batch = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = voted,
                   .bytes = (embed_word)RANK_SIFT_WEIGH_JOBS * EMBED_SIZEOF(RankGraphVoted), .val = 0);
        for (; each < run->query_count; each += 1ULL)
        {
            RankSiftNeighbor *const row = &neighbors[each * RANK_SIFT_NEIGHBORS];
            const unsigned int count = lists->count[each];
            const unsigned int spectrum = run->query[each];
            const unsigned int answer_id = set->text[RANK_SMILES][spectrum];
            if (!rank_sift_graph_taken(from, row, each) || (count == 0u) || (answer_id == RANK_ABSENT))
            {
                continue;
            }
            if ((jobs + count + 1u) > RANK_SIFT_WEIGH_JOBS)
            {
                break;
            }
            batch_query[batch] = each;
            batch_first[batch] = jobs;
            batch_count[batch] = count;
            batch += 1u;
            for (unsigned int candidate = 0u; candidate <= count; candidate += 1u)
            {
                RankGraphNeighbor *const job = &job_neighbor[jobs];
                rank_sift_query_neighbor(run, from, each, mass_room, job);
                if (candidate < count)
                {
                    const char *const smiles = &list_bytes[lists->offset[(each * RANK_GRAPH_POOL_MAX) + candidate]];
                    job->smiles = smiles;
                    // a SMILES of the list is below RANK_GRAPH_SMILES_BYTES and ends at its terminator
                    job->smiles_length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = smiles,
                                                                  .cap = RANK_GRAPH_SMILES_BYTES);
                }
                else
                {
                    job->smiles = rank_sift_text(set, RANK_SMILES, answer_id, &job->smiles_length);
                }
                // the query's number is below 2^32, as the run's records count them
                voted[jobs].query = (unsigned int)each;
                jobs += 1u;
            }
        }
        if (jobs == 0u)
        {
            break;
        }
        unsigned long long pair_microseconds = 0ULL;
        ok = rank_graph_cut(results, job_neighbor, voted, jobs, &out->cut_microseconds, &pair_microseconds);
        out->jobs += jobs;
        const unsigned long long weigh_started = engine_clock_microseconds();
        for (unsigned int at = 0u; ok && (at < batch); at += 1u)
        {
            const unsigned long long query = batch_query[at];
            const RankGraphVoted *const first_voted = &voted[batch_first[at]];
            const unsigned int count = batch_count[at];
            const unsigned int listed_place = answer_list[query];
            const int listed = listed_place != RANK_ABSENT;
            // the documents: the candidates, and the answer's own cut where the list does not hold it
            const unsigned int documents = count + (listed ? 0u : 1u);
            const unsigned int answer = listed ? listed_place : count;
            const unsigned int peaks = job_neighbor[batch_first[at]].peaks;
            out->queries += 1ULL;
            if (first_voted[0].peaks_past)
            {
                out->peaks_past += (unsigned long long)count + 1ULL;
                continue;
            }
            if (!rank_sift_weights_put(first_voted, documents, peaks, RANK_GRAPH_OFFSET_SLOTS))
            {
                out->width_past += 1ULL;
                continue;
            }
            // the query's collision energies, and the answer's measures of the cut where it has one
            const unsigned int spectrum = run->query[query];
            const unsigned long long energies =
                set->energy.row_start[spectrum + 1ULL] - set->energy.row_start[spectrum];
            out->energies[(energies < 2ULL) ? energies : 2ULL] += 1ULL;
            if ((energies == 1ULL) && (first_voted[answer].cut_peaks[RANK_GRAPH_CUT_LEAST] != 0u))
            {
                RankSiftEnergyPoint *const point = &points[point_count];
                point->energy_bits = rank_value(&set->energy, set->energy.row_start[spectrum]);
                point->precursor_bits = rank_value(&set->precursor, set->precursor.row_start[spectrum]);
                point->instrument = set->text[RANK_INSTRUMENT][spectrum];
                point->molecule = set->text[RANK_KEY][spectrum];
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = point->single_bonds, .src = first_voted[answer].single_bonds,
                           .bytes = EMBED_SIZEOF(point->single_bonds));
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = point->bond_energy, .src = first_voted[answer].bond_energy,
                           .bytes = EMBED_SIZEOF(point->bond_energy));
                for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
                {
                    point->sum[measure] = first_voted[answer].cut_sum[measure];
                    point->peaks[measure] = first_voted[answer].cut_peaks[measure];
                }
                point_count += 1ULL;
            }
            const unsigned int place = rank_sift_weighed_place(documents, answer, listed);
            const unsigned long long reciprocal = (place <= RANK_LIST_MAX) ? (RANK_SIFT_PICO / place) : 0ULL;
            if (listed)
            {
                const unsigned int list_place = listed_place + 1u;
                out->listed += 1ULL;
                out->listed_reciprocal[0] += (list_place <= RANK_LIST_MAX) ? (RANK_SIFT_PICO / list_place) : 0ULL;
                out->listed_reciprocal[1] += reciprocal;
                out->listed_first[0] += (list_place == 1u) ? 1ULL : 0ULL;
                out->listed_first[1] += (place == 1u) ? 1ULL : 0ULL;
                // the place by the graph's order with the weight inside each tie run. It counts the entries before the
                // run. Then each entry of the run above the answer by weight, or of its weight and before it
                const unsigned short *const run_of = &list_run[query * RANK_GRAPH_POOL_MAX];
                const unsigned int run_first = run_of[listed_place];
                unsigned int tie_place = run_first + 1u;
                unsigned int run_end = run_first;
                for (; (run_end < count) && (run_of[run_end] == run_first); run_end += 1u)
                {
                    if (run_end == listed_place)
                    {
                        continue;
                    }
                    const int against = orior_exact_compare(&s_rank_sift_weight[run_end], &s_rank_sift_weight[answer]);
                    tie_place += ((against > 0) || ((against == 0) && (run_end < listed_place))) ? 1u : 0u;
                }
                out->listed_reciprocal[2] += (tie_place <= RANK_LIST_MAX) ? (RANK_SIFT_PICO / tie_place) : 0ULL;
                out->listed_first[2] += (tie_place == 1u) ? 1ULL : 0ULL;
                out->listed_tied += ((run_end - run_first) > 1u) ? 1ULL : 0ULL;
            }
            else
            {
                out->unlisted += 1ULL;
                out->unlisted_reciprocal += reciprocal;
                out->unlisted_first += (place == 1u) ? 1ULL : 0ULL;
                out->unlisted_inside += (place <= RANK_LIST_MAX) ? 1ULL : 0ULL;
            }
            // the answer's explained peaks against its query's first neighbor's
            while ((neighbor_job < neighbor_jobs) && (neighbor_voted[neighbor_job].query < query))
            {
                neighbor_job += 1u;
            }
            if ((neighbor_job < neighbor_jobs) && (neighbor_voted[neighbor_job].query == query) &&
                !neighbor_voted[neighbor_job].peaks_past)
            {
                const unsigned int answer_peaks = rank_sift_peaks_counted(&first_voted[count]);
                const unsigned int neighbor_peaks = rank_sift_peaks_counted(&neighbor_voted[neighbor_job]);
                out->against_neighbor[(answer_peaks > neighbor_peaks) ? 0u
                                                                      : ((answer_peaks == neighbor_peaks) ? 1u : 2u)] +=
                    1ULL;
            }
            rank_sift_windows_weighed(first_voted, documents, peaks, answer, listed, out);
        }
        out->weigh_microseconds += engine_clock_microseconds() - weigh_started;
    }
    // For each measure, over each pair of points that it takes. A pair is concordant where the higher collision energy
    // has the higher mean. It is discordant where it has the lower, and tied where either is equal. A point takes a
    // measure where its count is above 0 and below RANK_SIFT_POINT_PEAKS.
    //
    // A collision energy is a double at least 0. Thus its stored bits order as its value. Each mean is a sum over a
    // count, and the means compare by their cross products
    for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
    {
        for (unsigned long long one = 0ULL; one < point_count; one += 1ULL)
        {
            const RankSiftEnergyPoint *const left = &points[one];
            if (left->peaks[measure] == 0u)
            {
                continue;
            }
            if (left->peaks[measure] >= RANK_SIFT_POINT_PEAKS)
            {
                out->points_past[measure] += 1ULL;
                continue;
            }
            out->points[measure] += 1ULL;
            for (unsigned long long other = one + 1ULL; other < point_count; other += 1ULL)
            {
                const RankSiftEnergyPoint *const right = &points[other];
                if ((right->peaks[measure] == 0u) || (right->peaks[measure] >= RANK_SIFT_POINT_PEAKS))
                {
                    continue;
                }
                const int by_energy =
                    (left->energy_bits < right->energy_bits) ? -1 : (left->energy_bits > right->energy_bits);
                const unsigned long long left_cross = left->sum[measure] * right->peaks[measure];
                const unsigned long long right_cross = right->sum[measure] * left->peaks[measure];
                const int by_cut = (left_cross < right_cross) ? -1 : (left_cross > right_cross);
                out->pairs[measure][(by_energy == 0) ? 2u : ((by_cut == 0) ? 3u : ((by_energy == by_cut) ? 0u : 1u))] +=
                    1ULL;
            }
        }
    }
    ok = ok && rank_sift_frames_counted(results, set, points, point_count, out) &&
         rank_sift_energies_listed(results, run) && rank_sift_errors_listed(results, set);
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(cells) / EMBED_SIZEOF(cells[0])); cell += 1u)
    {
        rank_cell_released(cells[cell]);
    }
    return ok;
}

static int rank_sift_graph(SimResults *results, const RankSiftRun *run, const RankSiftOverlapRun *from,
                           RankSiftNeighbor *neighbors, unsigned long long *spread, unsigned long long *spread_room)
{
    RankGraphLists *const lists = run->lists;
    static char written[RANK_GRAPH_SMILES_BYTES];
    int lists_whole = 1;
    const unsigned long long started = engine_clock_microseconds();
    const RankSet *const set = run->set;

    // Each query's neighbors in their order, one job of the cut each
    const unsigned long long jobs_most = (run->query_count * RANK_SIFT_NEIGHBORS) + 1ULL;
    RankGraphNeighbor *const job_neighbor =
        (RankGraphNeighbor *)rank_cell(jobs_most, EMBED_SIZEOF(RankGraphNeighbor), 1);
    RankGraphVoted *const voted = (RankGraphVoted *)rank_cell(jobs_most, EMBED_SIZEOF(RankGraphVoted), 1);
    unsigned int *const mass_room = (unsigned int *)rank_cell((unsigned long long)RANK_GRAPH_HOST_MASSES * from->limbs,
                                                              EMBED_SIZEOF(unsigned int), 1);
    // each lost answer's change from its nearest neighbor, and the room of their sort
    RankGraphChange *const changes =
        (RankGraphChange *)rank_cell(run->query_count + 1ULL, EMBED_SIZEOF(RankGraphChange), 1);
    RankGraphChange *const change_room =
        (RankGraphChange *)rank_cell(run->query_count + 1ULL, EMBED_SIZEOF(RankGraphChange), 1);
    // each query's answer's place in its list, RANK_ABSENT where the list does not hold it
    unsigned int *const answer_list = (unsigned int *)rank_cell(run->query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    // each list entry's tie run: the first entry of the run of entries that tie in the graph's order
    unsigned short *const list_run =
        (unsigned short *)rank_cell((run->query_count * RANK_GRAPH_POOL_MAX) + 1ULL, EMBED_SIZEOF(unsigned short), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned long long change_count = 0ULL;
    // the lost answers that each kind of move makes in one step, and those that some kind makes
    unsigned long long moved[RANK_GRAPH_MOVE_KINDS + 1u];
    unsigned long long two_moved[5] = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long two_opened = 0ULL;
    // the time over the lost answers of the one-move test, the invariants and the two-move search
    unsigned long long lost_microseconds[3] = {0ULL, 0ULL, 0ULL};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = moved, .bytes = EMBED_SIZEOF(moved), .val = 0);
    // the leftovers' table, a text on the movable tier as it grows over the queries, and its rows
    PlatformText leftovers;
    platform_text_begun(&leftovers, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    unsigned long long leftover_count = 0ULL;
    // The invariants over the lost answers of their nearest neighbor's formula. First the pairs each separates, of all
    // and of those of one shape, and the pairs compared of each. Then the first color round that separates them, and
    // the table of the pairs that no invariant separates
    unsigned long long separated[RANK_GRAPH_INVARIANTS][2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = separated, .bytes = EMBED_SIZEOF(separated), .val = 0);
    unsigned long long compared[2] = {0ULL, 0ULL};
    unsigned long long rounds[RANK_SIFT_ROUNDS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rounds, .bytes = EMBED_SIZEOF(rounds), .val = 0);
    PlatformText unseparated;
    platform_text_begun(&unseparated, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    unsigned long long unseparated_count = 0ULL;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = voted, .bytes = (embed_word)(jobs_most * EMBED_SIZEOF(RankGraphVoted)),
               .val = 0);
    unsigned int jobs = 0u;
    for (unsigned long long each = 0ULL; each < run->query_count; each += 1ULL)
    {
        RankSiftNeighbor *const row = &neighbors[each * RANK_SIFT_NEIGHBORS];
        if (!rank_sift_graph_taken(from, row, each))
        {
            continue;
        }
        for (unsigned int place = 0u; (place < RANK_SIFT_NEIGHBORS) && (row[place].spectrum != RANK_ABSENT);
             place += 1u)
        {
            const unsigned int neighbor_id = set->text[RANK_SMILES][row[place].spectrum];
            if (neighbor_id == RANK_ABSENT)
            {
                continue;
            }
            RankGraphNeighbor *const job = &job_neighbor[jobs];
            rank_sift_query_neighbor(run, from, each, mass_room, job);
            job->smiles = rank_sift_text(set, RANK_SMILES, neighbor_id, &job->smiles_length);
            // the query's number is below 2^32, as the run's records count them
            voted[jobs].query = (unsigned int)each;
            jobs += 1u;
        }
    }
    unsigned long long cut_microseconds = 0ULL;
    unsigned long long pair_microseconds = 0ULL;
    if (!rank_graph_cut(results, job_neighbor, voted, jobs, &cut_microseconds, &pair_microseconds))
    {
        platform_text_ended(&unseparated);
        platform_text_ended(&leftovers);
        rank_cell_released(list_run);
        rank_cell_released(answer_list);
        rank_cell_released(change_room);
        rank_cell_released(changes);
        rank_cell_released(mass_room);
        rank_cell_released(voted);
        rank_cell_released(job_neighbor);
        return 0;
    }

    unsigned long long tried = 0ULL;
    unsigned long long unread = 0ULL;
    unsigned long long full = 0ULL;
    unsigned long long with_candidates = 0ULL;
    unsigned long long answers_read = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long listed = 0ULL;
    unsigned long long anywhere = 0ULL;
    unsigned long long paired = 0ULL;
    unsigned long long answer_paired = 0ULL;
    unsigned long long reciprocal = 0ULL;
    unsigned long long weighted_reciprocal[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long weighted_first[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    unsigned long long canon_refused = 0ULL;
    unsigned long long weight_past = 0ULL;
    unsigned long long stayed_peaks = 0ULL;
    unsigned long long moved_peaks = 0ULL;
    unsigned long long spread_count = 0ULL;
    // the fragments, and the time of the edits, the close and the writing of the SMILES
    unsigned long long fragments = 0ULL;
    unsigned long long edit_microseconds = 0ULL;
    unsigned long long close_microseconds = 0ULL;
    unsigned long long written_microseconds = 0ULL;
    // By the answer's neighbor place: the answers found, and those first among their neighbor's candidates. Then the
    // candidates of their neighbor ahead of them, those of as many votes, and the candidates of earlier neighbors
    unsigned long long by_place[RANK_SIFT_NEIGHBORS][5];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = by_place, .bytes = EMBED_SIZEOF(by_place), .val = 0);
    // by the reach of the answer's formula, 0 to 2 edits or none: the queries, and those whose answer is a candidate
    unsigned long long reach[RANK_GRAPH_REACH_NONE + 1u][2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = reach, .bytes = EMBED_SIZEOF(reach), .val = 0);
    unsigned int job = 0u;
    for (unsigned long long each = 0ULL; each < run->query_count; each += 1ULL)
    {
        const unsigned int spectrum = run->query[each];
        if (lists != EMBED_NULL)
        {
            lists->count[each] = 0u;
        }
        RankSiftNeighbor *const row = &neighbors[each * RANK_SIFT_NEIGHBORS];
        if (!rank_sift_graph_taken(from, row, each))
        {
            // a lost answer of a query with no neighbor or no mass range
            const unsigned int structure = set->text[RANK_KEY][spectrum];
            if ((structure != RANK_ABSENT) && (set->text[RANK_SMILES][spectrum] != RANK_ABSENT))
            {
                unsigned int key_length = 0u;
                const char *const key = rank_sift_text(set, RANK_KEY, structure, &key_length);
                mmgr_line_put(&results->line, "  lost ");
                mmgr_line_put_n(&results->line, key, key_length);
                mmgr_line_put(&results->line, ": no neighbor or no mass range");
                rank_line_end(results);
            }
            continue;
        }
        tried += 1ULL;
        RankGraphNeighbor neighbor;
        rank_sift_query_neighbor(run, from, each, mass_room, &neighbor);
        RankGraphFound found;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &found, .bytes = EMBED_SIZEOF(found), .val = 0);
        rank_graph_opened();
        const unsigned int job_first = job;
        for (; (job < jobs) && (voted[job].query == each); job += 1u)
        {
            (void)rank_graph_candidates(&job_neighbor[job], &voted[job], &found);
        }
        const unsigned int answer_id = set->text[RANK_SMILES][spectrum];
        unsigned int answer_length = 0u;
        const char *const answer =
            (answer_id != RANK_ABSENT) ? rank_sift_text(set, RANK_SMILES, answer_id, &answer_length) : EMBED_NULL;
        const unsigned int kept = rank_graph_closed(&neighbor, answer, answer_length, &found);
        const unsigned long long written_started = engine_clock_microseconds();
        // The list takes the candidates of at most one edit. Those of two come after them, and in the molecule's list
        // they push down the structures that the matching list gives
        answer_list[each] = RANK_ABSENT;
        unsigned int written_place = 0u;
        for (unsigned int place = 0u; (lists != EMBED_NULL) && (place < kept); place += 1u)
        {
            unsigned int length = 0u;
            if ((rank_graph_candidate_edits(place) == 2u) || !rank_graph_candidate_smiles(place, written, &length))
            {
                continue;
            }
            answer_list[each] = ((place + 1u) == found.answer_place) ? lists->count[each] : answer_list[each];
            // the entry's tie run starts at the entry before it where the two tie, and at the entry itself where not.
            // An entry's place in the list is below RANK_GRAPH_POOL_MAX, inside unsigned short
            const unsigned long long entry = (each * RANK_GRAPH_POOL_MAX) + lists->count[each];
            list_run[entry] = ((lists->count[each] != 0u) && rank_graph_candidates_tied(written_place, place))
                                  ? list_run[entry - 1ULL]
                                  : (unsigned short)lists->count[each];
            written_place = place;
            lists->offset[(each * RANK_GRAPH_POOL_MAX) + lists->count[each]] = platform_text_size(lists->smiles);
            lists_whole = lists_whole && (mmgr_line_put_n(&lists->smiles->line, written, (embed_word)length + 1u) ==
                                          ((embed_word)length + 1u));
            lists->count[each] += 1u;
        }
        written_microseconds += engine_clock_microseconds() - written_started;
        fragments += found.fragments;
        edit_microseconds += found.edit_microseconds;
        close_microseconds += found.close_microseconds;
        unread += found.unread;
        full += found.full;
        stayed_peaks += found.stayed_peaks;
        moved_peaks += found.moved_peaks;
        with_candidates += (found.candidates != 0u) ? 1ULL : 0ULL;
        answers_read += found.answer_read;
        first += (found.answer_place == 1u) ? 1ULL : 0ULL;
        listed += ((found.answer_place != 0u) && (found.answer_place <= RANK_LIST_MAX)) ? 1ULL : 0ULL;
        anywhere += (found.answer_place != 0u) ? 1ULL : 0ULL;
        paired += found.paired;
        answer_paired += found.answer_paired;
        if (found.answer_read && (found.answer_reach <= RANK_GRAPH_REACH_NONE))
        {
            reach[found.answer_reach][0] += 1ULL;
            reach[found.answer_reach][1] += (found.answer_place != 0u) ? 1ULL : 0ULL;
        }
        // A lost answer, one that no candidate is: its key, the reach of its formula, and its change from its nearest
        // neighbor
        if (found.answer_read && (found.answer_place == 0u) && rank_graph_change_read(&changes[change_count]))
        {
            unsigned int key_length = 0u;
            const unsigned int structure = set->text[RANK_KEY][spectrum];
            const char *const key = rank_sift_text(set, RANK_KEY, structure, &key_length);
            mmgr_line_put(&results->line, "  lost ");
            mmgr_line_put_n(&results->line, key, key_length);
            rank_line_decimal(results, ": reach ", found.answer_reach);
            rank_line_decimal(results, ", neighbor ", changes[change_count].neighbor + 1u);
            const unsigned long long moves_started = engine_clock_microseconds();
            const unsigned int moves = rank_graph_moves_reached();
            lost_microseconds[0] += engine_clock_microseconds() - moves_started;
            for (unsigned int kind = 0u; kind < RANK_GRAPH_MOVE_KINDS; kind += 1u)
            {
                if ((moves >> kind) & 1u)
                {
                    rank_line_decimal(results, ", M", kind + 1u);
                }
                moved[kind] += ((moves >> kind) & 1u) ? 1ULL : 0ULL;
            }
            mmgr_line_put(&results->line, ";");
            rank_graph_change_put(&results->line, &changes[change_count]);
            rank_line_end(results);
            moved[RANK_GRAPH_MOVE_KINDS] += (moves != 0u) ? 1ULL : 0ULL;
            const unsigned int near_job = job_first + changes[change_count].neighbor;
            // the invariants against the nearest neighbor of the answer's formula, over the pairs of one formula and
            // over those of one shape too
            unsigned int differing = 0u;
            unsigned int round = 0u;
            const unsigned long long invariants_started = engine_clock_microseconds();
            const int invariants_read = rank_graph_invariants_compared(&differing, &round);
            lost_microseconds[1] += engine_clock_microseconds() - invariants_started;
            if (invariants_read)
            {
                int shape_same = 1;
                for (unsigned int count = 0u; count < RANK_GRAPH_CHANGE_WORDS; count += 1u)
                {
                    shape_same = shape_same && (changes[change_count].count[count] == 0);
                }
                for (unsigned int invariant = 0u; invariant < RANK_GRAPH_INVARIANTS; invariant += 1u)
                {
                    separated[invariant][0] += ((differing >> invariant) & 1u) ? 1ULL : 0ULL;
                    separated[invariant][1] += (shape_same && ((differing >> invariant) & 1u)) ? 1ULL : 0ULL;
                }
                compared[0] += 1ULL;
                compared[1] += shape_same ? 1ULL : 0ULL;
                rounds[(round < RANK_SIFT_ROUNDS) ? round : (RANK_SIFT_ROUNDS - 1u)] += 1ULL;
                if ((differing == 0u) && (near_job < job))
                {
                    mmgr_line_put(&unseparated.line, "    ");
                    mmgr_line_put_n(&unseparated.line, key, key_length);
                    mmgr_line_put(&unseparated.line, " | ");
                    mmgr_line_put_n(&unseparated.line, job_neighbor[near_job].smiles,
                                    job_neighbor[near_job].smiles_length);
                    mmgr_line_put(&unseparated.line, " | ");
                    mmgr_line_put_n(&unseparated.line, answer, answer_length);
                    mmgr_line_put(&unseparated.line, "\n");
                    unseparated_count += 1ULL;
                }
            }
            // A leftover, which no move makes in one step, goes to the search of two moves of M1 and M2
            unsigned long long opened = 0ULL;
            const unsigned long long two_started = engine_clock_microseconds();
            const unsigned int two = (moves == 0u) ? rank_graph_two_moves_reached(&opened) : 0u;
            lost_microseconds[2] += engine_clock_microseconds() - two_started;
            for (unsigned int pair = 0u; pair < 4u; pair += 1u)
            {
                two_moved[pair] += ((two >> pair) & 1u) ? 1ULL : 0ULL;
            }
            two_moved[4] += (two != 0u) ? 1ULL : 0ULL;
            two_opened += opened;
            // A leftover's key, its nearest neighbor's SMILES, its own SMILES and its change, into the leftovers'
            // table. Where two moves make it, the two moves go in too
            if ((moves == 0u) && (near_job < job))
            {
                mmgr_line_put(&leftovers.line, "    ");
                mmgr_line_put_n(&leftovers.line, key, key_length);
                mmgr_line_put(&leftovers.line, " | ");
                mmgr_line_put_n(&leftovers.line, job_neighbor[near_job].smiles, job_neighbor[near_job].smiles_length);
                mmgr_line_put(&leftovers.line, " | ");
                mmgr_line_put_n(&leftovers.line, answer, answer_length);
                mmgr_line_put(&leftovers.line, " |");
                rank_graph_change_put(&leftovers.line, &changes[change_count]);
                // the two moves, M1 or M2 each, that make it
                static const char *const s_two_name[4] = {" | two moves M1 M1", " | two moves M1 M2",
                                                          " | two moves M2 M1", " | two moves M2 M2"};
                for (unsigned int pair = 0u; pair < 4u; pair += 1u)
                {
                    if ((two >> pair) & 1u)
                    {
                        mmgr_line_put(&leftovers.line, s_two_name[pair]);
                    }
                }
                mmgr_line_put(&leftovers.line, "\n");
                leftover_count += 1ULL;
            }
            change_count += 1ULL;
        }
        if (found.answer_neighbor < RANK_SIFT_NEIGHBORS)
        {
            unsigned long long *const tally = by_place[found.answer_neighbor];
            tally[0] += 1ULL;
            tally[1] += (found.answer_inside == 1u) ? 1ULL : 0ULL;
            tally[2] += found.answer_inside - 1u;
            tally[3] += found.answer_tied;
            tally[4] += found.answer_place - found.answer_inside;
        }
        reciprocal += ((found.answer_place != 0u) && (found.answer_place <= RANK_LIST_MAX))
                          ? (RANK_SIFT_PICO / found.answer_place)
                          : 0ULL;
        for (unsigned int kind = 0u; kind < 4u; kind += 1u)
        {
            const unsigned int weighted = found.answer_weighted[kind];
            weighted_reciprocal[kind] +=
                ((weighted != 0u) && (weighted <= RANK_LIST_MAX)) ? (RANK_SIFT_PICO / weighted) : 0ULL;
            weighted_first[kind] += (weighted == 1u) ? 1ULL : 0ULL;
        }
        canon_refused += found.canon_refused;
        weight_past += found.weight_past;
        spread[spread_count] = found.candidates;
        spread_count += 1ULL;
    }
    rank_line_decimal(results, "  graph: queries with a neighbor and a mass range ", tried);
    rank_line_decimal(results, ", neighbors each at most ", RANK_SIFT_NEIGHBORS);
    rank_line_decimal(results, "; neighbors unread ", unread);
    rank_line_decimal(results, ", past the fragment bound ", full);
    rank_line_decimal(results, "; query peaks that a fragment explains stayed ", stayed_peaks);
    rank_line_decimal(results, ", moved by Δ ", moved_peaks);
    rank_line_end(results);
    rank_line_decimal(results, "  graph: fragments ", fragments);
    rank_line_decimal(results, "; cut on the device ", cut_microseconds);
    rank_line_decimal(results, " us, of them the pairs of edits ", pair_microseconds);
    rank_line_decimal(results, " us, edits ", edit_microseconds);
    rank_line_decimal(results, " us, close ", close_microseconds);
    rank_line_decimal(results, " us, SMILES written ", written_microseconds);
    mmgr_line_put(&results->line, " us");
    rank_line_end(results);
    rank_sift_spread_line(results, "graph: candidates of a query", spread, spread_room, spread_count);
    rank_line_decimal(results, "  graph: queries with a candidate ", with_candidates);
    rank_line_decimal(results, "; answers read ", answers_read);
    rank_line_decimal(results, "; the answer first ", first);
    rank_line_decimal(results, ", in the first 25 ", listed);
    rank_line_decimal(results, ", among the candidates ", anywhere);
    rank_line_decimal(results, "; candidates of two edits ", paired);
    rank_line_decimal(results, ", the answer one of them ", answer_paired);
    rank_line_end(results);
    for (unsigned int place = 0u; place < RANK_SIFT_NEIGHBORS; place += 1u)
    {
        const unsigned long long *const tally = by_place[place];
        rank_line_decimal(results, "    answers of neighbor ", place + 1u);
        rank_line_decimal(results, ": ", tally[0]);
        rank_line_decimal(results, ", first of the neighbor's ", tally[1]);
        rank_line_decimal(results, "; ahead of them, of the neighbor ", tally[2]);
        rank_line_decimal(results, " (of as many votes ", tally[3]);
        rank_line_decimal(results, "), of earlier neighbors ", tally[4]);
        rank_line_end(results);
    }
    for (unsigned int edits = 0u; edits <= RANK_GRAPH_REACH_NONE; edits += 1u)
    {
        if (edits == RANK_GRAPH_REACH_NONE)
        {
            mmgr_line_put(&results->line, "    answers whose formula no count of edits to 2");
        }
        else
        {
            rank_line_decimal(results, "    answers whose formula edits ", edits);
        }
        rank_line_decimal(results, " reaches from a neighbor: ", reach[edits][0]);
        rank_line_decimal(results, ", among the candidates ", reach[edits][1]);
        rank_line_end(results);
    }
    rank_sift_changes_put(results, changes, change_room, change_count);
    rank_line_decimal(results, "  graph: lost answers ", change_count);
    mmgr_line_put(&results->line, "; one move from a neighbor makes them:");
    for (unsigned int kind = 0u; kind < RANK_GRAPH_MOVE_KINDS; kind += 1u)
    {
        rank_line_decimal(results, " M", kind + 1u);
        rank_line_decimal(results, " ", moved[kind]);
        mmgr_line_put(&results->line, ",");
    }
    rank_line_decimal(results, " some move ", moved[RANK_GRAPH_MOVE_KINDS]);
    rank_line_end(results);
    rank_line_decimal(results, "  graph: leftovers that two moves make: M1 M1 ", two_moved[0]);
    rank_line_decimal(results, ", M1 M2 ", two_moved[1]);
    rank_line_decimal(results, ", M2 M1 ", two_moved[2]);
    rank_line_decimal(results, ", M2 M2 ", two_moved[3]);
    rank_line_decimal(results, ", some pair ", two_moved[4]);
    rank_line_decimal(results, "; first moves inside the bound ", two_opened);
    rank_line_end(results);
    unsigned long long invariant_microseconds[4];
    rank_graph_invariant_microseconds_read(invariant_microseconds);
    rank_line_decimal(results, "  graph: time over the lost answers, one move ", lost_microseconds[0]);
    rank_line_decimal(results, " us, invariants ", lost_microseconds[1]);
    rank_line_decimal(results, " us (tables ", invariant_microseconds[0]);
    rank_line_decimal(results, ", polynomials ", invariant_microseconds[1]);
    rank_line_decimal(results, ", colour round ", invariant_microseconds[2]);
    rank_line_decimal(results, ", canonical ", invariant_microseconds[3]);
    rank_line_decimal(results, "), two moves ", lost_microseconds[2]);
    unsigned long long two_tested = 0ULL;
    unsigned long long two_test_microseconds = 0ULL;
    rank_graph_two_tests_read(&two_tested, &two_test_microseconds);
    rank_line_decimal(results, " us (second moves tested against the answer ", two_tested);
    rank_line_decimal(results, ", in ", two_test_microseconds);
    mmgr_line_put(&results->line, " us)");
    rank_line_end(results);
    rank_line_decimal(
        results,
        "  graph: leftovers, which no move makes in one step, key | neighbor | answer | change: ", leftover_count);
    rank_line_end(results);
    rank_sift_table_put(results, &leftovers);
    platform_text_ended(&leftovers);
    rank_line_decimal(results,
                      "  graph: invariants of the lost answers against the nearest neighbor of their formula, ",
                      compared[0]);
    rank_line_decimal(results, " pairs, of them of one shape ", compared[1]);
    mmgr_line_put(&results->line, "; the pairs that each separates, of all and of one shape");
    rank_line_end(results);
    for (unsigned int invariant = 0u; invariant < RANK_GRAPH_INVARIANTS; invariant += 1u)
    {
        mmgr_line_put(&results->line, "    ");
        mmgr_line_put(&results->line, rank_graph_invariant_name(invariant));
        rank_line_decimal(results, ": ", separated[invariant][0]);
        rank_line_decimal(results, ", ", separated[invariant][1]);
        rank_line_end(results);
    }
    mmgr_line_put(&results->line, "  graph: the first colour round that separates a pair, 1 on, then none:");
    for (unsigned int round = 1u; round < RANK_SIFT_ROUNDS; round += 1u)
    {
        rank_line_decimal(results, " ", rounds[round]);
    }
    rank_line_decimal(results, "; ", rounds[0]);
    rank_line_end(results);
    rank_line_decimal(results,
                      "  graph: pairs that no invariant separates, key | neighbor | answer: ", unseparated_count);
    rank_line_end(results);
    rank_sift_table_put(results, &unseparated);
    platform_text_ended(&unseparated);
    rank_line_decimal(results, "  graph: MRR@25 over the queries, ppm ",
                      (run->query_count != 0ULL) ? ((reciprocal / run->query_count) / 1000000ULL) : 0ULL);
    rank_line_decimal(results, "; ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us");
    rank_line_end(results);
    // the answer's place under each weighting of the makings, over the queries whose answer is a candidate
    mmgr_line_put(&results->line, "  graph: MRR@25 by the weighting of the makings, ppm: makings ");
    static const char *const s_weighting_name[4] = {"", "; orbit makings ", "; makings over |Aut| ",
                                                    "; orbit makings over |Aut| "};
    for (unsigned int kind = 0u; kind < 4u; kind += 1u)
    {
        rank_line_decimal(results, s_weighting_name[kind],
                          (run->query_count != 0ULL) ? ((weighted_reciprocal[kind] / run->query_count) / 1000000ULL)
                                                     : 0ULL);
    }
    rank_line_decimal(results, "; first by each: ", weighted_first[0]);
    rank_line_decimal(results, " ", weighted_first[1]);
    rank_line_decimal(results, " ", weighted_first[2]);
    rank_line_decimal(results, " ", weighted_first[3]);
    rank_line_end(results);
    rank_line_decimal(results, "  graph: canonical searches past their bound ", canon_refused);
    rank_line_decimal(results, ", fractions past the width ", weight_past);
    rank_line_end(results);
    if (!lists_whole)
    {
        mmgr_line_put(&results->line, "  graph: the text of the lists refused a SMILES");
        rank_line_end(results);
    }
    // the weight of each candidate by the holders of its peaks, where the lists hold the candidates
    RankSiftWeighed weighed;
    const int weighed_whole =
        (lists != EMBED_NULL) && lists_whole &&
        rank_sift_graph_weighed(results, run, from, neighbors, answer_list, list_run, voted, jobs, &weighed);
    if (weighed_whole)
    {
        rank_line_decimal(results, "  graph: peaks weighed by their holders, queries ", weighed.queries);
        rank_line_decimal(results, ", cuts ", weighed.jobs);
        rank_line_decimal(results, ", cuts past the peak bits ", weighed.peaks_past);
        rank_line_decimal(results, ", queries past the width ", weighed.width_past);
        rank_line_decimal(results, "; cut ", weighed.cut_microseconds);
        rank_line_decimal(results, " us, weights ", weighed.weigh_microseconds);
        mmgr_line_put(&results->line, " us");
        rank_line_end(results);
        rank_line_decimal(results, "  graph: answers in the list ", weighed.listed);
        rank_line_decimal(results, ", MRR@25 ppm by the list ",
                          (weighed.listed != 0ULL) ? ((weighed.listed_reciprocal[0] / weighed.listed) / 1000000ULL)
                                                   : 0ULL);
        rank_line_decimal(results, ", by the weight ",
                          (weighed.listed != 0ULL) ? ((weighed.listed_reciprocal[1] / weighed.listed) / 1000000ULL)
                                                   : 0ULL);
        rank_line_decimal(results, "; first by the list ", weighed.listed_first[0]);
        rank_line_decimal(results, ", by the weight ", weighed.listed_first[1]);
        rank_line_end(results);
        rank_line_decimal(results, "  graph: answers in a tie run of more than one ", weighed.listed_tied);
        rank_line_decimal(results, "; the list with the weight inside each tie run, MRR@25 ppm ",
                          (weighed.listed != 0ULL) ? ((weighed.listed_reciprocal[2] / weighed.listed) / 1000000ULL)
                                                   : 0ULL);
        rank_line_decimal(results, ", first ", weighed.listed_first[2]);
        rank_line_end(results);
        rank_line_decimal(results, "  graph: answers out of the list ", weighed.unlisted);
        rank_line_decimal(results, ", MRR@25 ppm by the weight among the list ",
                          (weighed.unlisted != 0ULL) ? ((weighed.unlisted_reciprocal / weighed.unlisted) / 1000000ULL)
                                                     : 0ULL);
        rank_line_decimal(results, "; first ", weighed.unlisted_first);
        rank_line_decimal(results, ", in the first 25 ", weighed.unlisted_inside);
        rank_line_end(results);
        // each window's half width in steps of the bin's, and its MRR@25 by the weight over every query weighed. Then
        // its firsts and the queries whose L passed the width there
        rank_line_decimal(results, "  window: queries ", weighed.window_queries);
        rank_line_decimal(results, ", half widths in slots of ", RANK_GRAPH_OFFSET_SLOTS);
        mmgr_line_put(&results->line, ", MRR@25 ppm by the weight / firsts / past the width:");
        for (unsigned int window = 0u; window < RANK_SIFT_WINDOWS; window += 1u)
        {
            rank_line_decimal(results, " ", RANK_SIFT_WINDOW_SLOTS[window]);
            rank_line_decimal(results, " ",
                              (weighed.window_queries != 0ULL)
                                  ? ((weighed.window_reciprocal[window] / weighed.window_queries) / 1000000ULL)
                                  : 0ULL);
            rank_line_decimal(results, "/", weighed.window_first[window]);
            rank_line_decimal(results, "/", weighed.window_past[window]);
        }
        rank_line_end(results);
        rank_sift_line_slots(results, "  window: the answers' explained peaks by slots from the centre ",
                             weighed.offset_answer, weighed.offset_answer_below);
        rank_line_end(results);
        rank_sift_line_slots(results, "  window: the other documents' explained peaks by slots from the centre ",
                             weighed.offset_other, weighed.offset_other_below);
        rank_line_end(results);
        rank_line_decimal(results, "  graph: queries of no collision energy ", weighed.energies[0]);
        rank_line_decimal(results, ", of one ", weighed.energies[1]);
        rank_line_decimal(results, ", of more ", weighed.energies[2]);
        rank_line_end(results);
        // each measure of the cut, as the report names it
        static const char *const measure_name[RANK_GRAPH_CUT_MEASURES] = {
            "the least energy cut", "the fewest bonds cut", "the least energy per bond of the fewest bonds, times 12",
            "the energy of one bond, where one bond explains the peak"};
        for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
        {
            mmgr_line_put(&results->line, "  graph: the collision energy against the answer's mean of ");
            mmgr_line_put(&results->line, measure_name[measure]);
            rank_line_decimal(results, ": queries of one energy that it takes ", weighed.points[measure]);
            rank_line_decimal(results, ", past the bound ", weighed.points_past[measure]);
            rank_line_decimal(results, "; pairs concordant ", weighed.pairs[measure][0]);
            rank_line_decimal(results, ", discordant ", weighed.pairs[measure][1]);
            rank_line_decimal(results, ", of one collision energy ", weighed.pairs[measure][2]);
            rank_line_decimal(results, ", of one mean ", weighed.pairs[measure][3]);
            rank_line_end(results);
        }
        // each frame of the energy against each measure, over the pairs of one instrument
        static const char *const frame_name[RANK_SIFT_FRAMES] = {
            "the collision energy", "the centre-of-mass energy with nitrogen", "the centre-of-mass energy with argon",
            "the precursor's m/z"};
        for (unsigned int frame = 0u; frame < RANK_SIFT_FRAMES; frame += 1u)
        {
            for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
            {
                mmgr_line_put(&results->line, "  graph: inside one instrument, ");
                mmgr_line_put(&results->line, frame_name[frame]);
                mmgr_line_put(&results->line, " against the answer's mean of ");
                mmgr_line_put(&results->line, measure_name[measure]);
                rank_line_decimal(results, ": pairs concordant ", weighed.frame_pairs[frame][measure][0]);
                rank_line_decimal(results, ", discordant ", weighed.frame_pairs[frame][measure][1]);
                rank_line_decimal(results, ", of one value ", weighed.frame_pairs[frame][measure][2]);
                rank_line_decimal(results, ", of one mean ", weighed.frame_pairs[frame][measure][3]);
                rank_line_end(results);
            }
        }
        rank_line_decimal(results, "  graph: queries of one energy that pair with another of their answer's molecule ",
                          weighed.molecule_points);
        rank_line_end(results);
        for (unsigned int frame = 0u; frame < RANK_SIFT_FRAMES; frame += 1u)
        {
            for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
            {
                mmgr_line_put(&results->line, "  graph: inside one molecule, ");
                mmgr_line_put(&results->line, frame_name[frame]);
                mmgr_line_put(&results->line, " against the answer's mean of ");
                mmgr_line_put(&results->line, measure_name[measure]);
                rank_line_decimal(results, ": pairs concordant ", weighed.molecule_pairs[frame][measure][0]);
                rank_line_decimal(results, ", discordant ", weighed.molecule_pairs[frame][measure][1]);
                rank_line_decimal(results, ", of one value ", weighed.molecule_pairs[frame][measure][2]);
                rank_line_decimal(results, ", of one mean ", weighed.molecule_pairs[frame][measure][3]);
                rank_line_end(results);
            }
        }
        static const char *const shift_name[3] = {"; lost ", "; gained ", "; kept "};
        rank_line_decimal(results,
                          "  graph: pairs of one molecule as the energy rises, the bonds that alone explain a peak: "
                          "pairs ",
                          weighed.shift_pairs);
        rank_line_decimal(results, ", of two graphs ", weighed.shift_graphs_differ);
        for (unsigned int kind = 0u; kind < 3u; kind += 1u)
        {
            rank_line_decimal(results, shift_name[kind], weighed.shift_count[kind]);
            rank_line_decimal(results, " of energy summed ", weighed.shift_sum[kind]);
        }
        for (unsigned int kind = 0u; kind < 2u; kind += 1u)
        {
            rank_line_decimal(results,
                              (kind == 0u) ? "; lost against kept, stronger " : "; gained against kept, stronger ",
                              weighed.shift_against_kept[kind][0]);
            rank_line_decimal(results, ", weaker ", weighed.shift_against_kept[kind][1]);
            rank_line_decimal(results, ", equal ", weighed.shift_against_kept[kind][2]);
        }
        rank_line_end(results);
        rank_line_decimal(results,
                          "  graph: inside one instrument, the collision energy against the precursor's m/z: "
                          "pairs concordant ",
                          weighed.energy_against_mz[0]);
        rank_line_decimal(results, ", discordant ", weighed.energy_against_mz[1]);
        rank_line_decimal(results, ", of one energy ", weighed.energy_against_mz[2]);
        rank_line_decimal(results, ", of one m/z ", weighed.energy_against_mz[3]);
        rank_line_end(results);
        rank_line_decimal(results, "  graph: points out of the frames ", weighed.frame_points_out);
        rank_line_decimal(results, ", pairs whose products do not fit ", weighed.frame_pairs_out);
        rank_line_end(results);
        rank_line_decimal(results, "  graph: answers that explain more peaks than their first neighbor ",
                          weighed.against_neighbor[0]);
        rank_line_decimal(results, ", as many ", weighed.against_neighbor[1]);
        rank_line_decimal(results, ", fewer ", weighed.against_neighbor[2]);
        rank_line_end(results);
    }
    rank_cell_released(list_run);
    rank_cell_released(answer_list);
    rank_cell_released(change_room);
    rank_cell_released(changes);
    rank_cell_released(mass_room);
    rank_cell_released(voted);
    rank_cell_released(job_neighbor);
    return lists_whole && ((lists == EMBED_NULL) || weighed_whole);
}

// The first piece read again on the host. Each lane's ends come from the exact reader, then the lit test and the drop
// of an empty range, as the read kernel applies them. The count of spectra whose precursor's range, ranges or count of
// ranges differ from the device's. Room holds three masses
static unsigned long long rank_sift_piece_differing(const RankSet *set, const RankSiftStreamed *streamed,
                                                    unsigned int streamed_count, const unsigned int *out,
                                                    unsigned int record_limbs, RankField least_field,
                                                    RankField most_field, const unsigned int *ranges,
                                                    const unsigned int *precursors, unsigned long long intensity_base,
                                                    unsigned int *room, unsigned int limbs)
{
    const unsigned int range_words = RANK_SIFT_RANGE_WORDS(limbs);
    unsigned int *const low = room;
    unsigned int *const high = &room[limbs];
    unsigned int *const one_mass = &room[2u * limbs];
    unsigned long long differing = 0ULL;
    for (unsigned int each = 0u; each < streamed_count; each += 1u)
    {
        const RankSiftStreamed *const one = &streamed[each];
        unsigned int kept = 0u;
        int same = 1;
        int ranged = 0;
        for (unsigned int at = 0u; at <= one->peaks; at += 1u)
        {
            const unsigned int *const record = &out[((unsigned long long)one->first + at) * record_limbs];
            OriorExactInteger least;
            OriorExactInteger most;
            rank_field_read(record, least_field, &least);
            rank_field_read(record, most_field, &most);
            rank_mass_exact(&least, low, limbs);
            rank_mass_exact(&most, high, limbs);
            rank_mass_of(1LL, one_mass, limbs);
            rank_mass_larger(low, one_mass, low, limbs);
            if (at == 0u)
            {
                const unsigned int *const precursor = &precursors[(unsigned long long)each * range_words];
                ranged = rank_mass_compare(low, high, limbs) <= 0;
                same = (rank_mass_compare(low, precursor, limbs) == 0) &&
                       (rank_mass_compare(high, &precursor[limbs], limbs) == 0);
                continue;
            }
            const unsigned long long stored =
                rank_value(&set->intensity, intensity_base + one->intensity_first + (at - 1u));
            const int lit = (stored & ~(1ULL << RANK_SIGN_BIT)) != 0ULL;
            if (!ranged || !lit || (rank_mass_compare(low, high, limbs) > 0))
            {
                continue;
            }
            const unsigned int *const range = &ranges[((unsigned long long)one->first + kept) * range_words];
            same = same && (kept < one->count) && (rank_mass_compare(range, low, limbs) == 0) &&
                   (rank_mass_compare(&range[limbs], high, limbs) == 0);
            kept += 1u;
        }
        same = same && (kept == one->count);
        differing += same ? 0ULL : 1ULL;
    }
    return differing;
}

// The pairs of a piece that the host reads: `count` pairs, the piece's spectra, and the tables of the two passes. The
// first pass keeps each query and structure's best spectrum, its counts and its lit peaks. It also counts the
// structure's spectra that hold a query peak. The second puts each candidate's score at its query's next place
typedef struct
{
    const unsigned int *pairs;
    const RankSiftStreamed *streamed;
    unsigned long long count;
    unsigned int structures;
    unsigned int *top_count;
    unsigned int *top_lit;
    unsigned int *holding;
    const unsigned long long *score_first;
    unsigned long long *score_next;
    RankSiftScore *scores;
} RankSiftPairsRead;

// each pair of a piece read for pass `pass`; 0 where a query's scores pass their places
static int rank_sift_pairs_read(const RankSiftPairsRead *read, unsigned int pass)
{
    for (unsigned long long at = 0ULL; at < read->count; at += 1ULL)
    {
        const unsigned int *const pair = &read->pairs[at * RANK_SIFT_PAIR_WORDS];
        const unsigned int query = pair[RANK_SIFT_PAIR_QUERY];
        const unsigned int count = pair[RANK_SIFT_PAIR_COUNT];
        const RankSiftStreamed *const one = &read->streamed[pair[RANK_SIFT_PAIR_SPECTRUM]];
        const unsigned long long place = ((unsigned long long)query * read->structures) + one->structure;
        if (pass == 0u)
        {
            const int above =
                (read->top_count[place] == 0u) ||
                (rank_sift_score_order(count, one->count, read->top_count[place], read->top_lit[place]) < 0);
            read->top_count[place] = above ? count : read->top_count[place];
            read->top_lit[place] = above ? one->count : read->top_lit[place];
            read->holding[place] += 1u;
            continue;
        }
        if (read->score_next[query] >= read->score_first[query + 1ULL])
        {
            return 0;
        }
        const RankSiftScore score = {one->structure, count, one->count};
        read->scores[read->score_next[query]] = score;
        read->score_next[query] += 1ULL;
    }
    return 1;
}

// Each query's candidates, from its structures' best spectra. The score of the RANK_SIFT_NEIGHBORS-th best structure
// is the query's bar, and each structure at the bar or above it is a candidate. A query of fewer structures takes
// each of them. Each candidate's bit set, and each query's first place among the scores and its next place. There is
// a place for each spectrum of a candidate that holds a query peak. The count of the scores
static unsigned long long rank_sift_candidates_marked(const unsigned int *top_count, const unsigned int *top_lit,
                                                      const unsigned int *holding, unsigned long long query_count,
                                                      unsigned int structures, unsigned int *candidates,
                                                      unsigned long long *score_first, unsigned long long *score_next)
{
    unsigned long long total = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned long long row = each * structures;
        // the best scores of the query's structures, the highest first, at most RANK_SIFT_NEIGHBORS of them
        unsigned int bar_count[RANK_SIFT_NEIGHBORS];
        unsigned int bar_lit[RANK_SIFT_NEIGHBORS];
        unsigned int kept = 0u;
        for (unsigned int structure = 0u; structure < structures; structure += 1u)
        {
            const unsigned int count = top_count[row + structure];
            const unsigned int lit = top_lit[row + structure];
            if ((count == 0u) || ((kept == RANK_SIFT_NEIGHBORS) &&
                                  (rank_sift_score_order(count, lit, bar_count[kept - 1u], bar_lit[kept - 1u]) >= 0)))
            {
                continue;
            }
            unsigned int place = (kept < RANK_SIFT_NEIGHBORS) ? kept : (RANK_SIFT_NEIGHBORS - 1u);
            while ((place != 0u) && (rank_sift_score_order(count, lit, bar_count[place - 1u], bar_lit[place - 1u]) < 0))
            {
                bar_count[place] = bar_count[place - 1u];
                bar_lit[place] = bar_lit[place - 1u];
                place -= 1u;
            }
            bar_count[place] = count;
            bar_lit[place] = lit;
            kept += (kept < RANK_SIFT_NEIGHBORS) ? 1u : 0u;
        }
        score_first[each] = total;
        score_next[each] = total;
        for (unsigned int structure = 0u; structure < structures; structure += 1u)
        {
            const unsigned long long place = row + structure;
            const unsigned int count = top_count[place];
            if ((count == 0u) ||
                ((kept == RANK_SIFT_NEIGHBORS) &&
                 (rank_sift_score_order(count, top_lit[place], bar_count[kept - 1u], bar_lit[kept - 1u]) > 0)))
            {
                continue;
            }
            candidates[place >> 5u] |= 1u << (place & 31u);
            total += holding[place];
        }
    }
    score_first[query_count] = total;
    score_next[query_count] = total;
    return total;
}

// The overlap of each query with each reference spectrum, B3 of the cell tracker on the mass axis. A reference peak
// covers a query peak as stayed where its range overlaps the query peak's range. The fragment then does not hold the
// changed site. The reference covers it as moved where its loss from its precursor overlaps the query's loss. The
// fragment then holds the site and moves by Δ.
//
// Each reference spectrum streams once. The bound program gives its ranges, and the stream kernel holds the query's
// bins with them on the device. 0 where a cell, the program, a sweep or the kernel failed.
//
// The sift's bits: the call sets bit q * structures + s where structure s's train formula is inside query q's range.
// Its counts must also read, its set must be a set of the train, and it must pass valence. `passed` and `marked` hold
// a byte for each train formula. `wanted` gets 1 for each structure with a bit set, and 0 for each other structure.
// The count of the bits set
static unsigned long long rank_sift_sifted_marked(const RankSiftRun *run, const RankSiftOverlapRun *from,
                                                  unsigned int structures, unsigned int *bits, unsigned char *passed,
                                                  unsigned char *marked, unsigned char *wanted)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = wanted, .bytes = (embed_word)structures + 1u, .val = 0);
    RankSiftValences valences;
    rank_sift_valences_read(&valences);
    for (unsigned long long formula = 0ULL; formula < run->formula_count; formula += 1ULL)
    {
        long long count[RANK_SIFT_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
        RankSiftCounts counts;
        const int read = rank_sift_counts_added(from->table, &run->formula[formula], 1LL, count) &&
                         rank_sift_counts_of(count, &counts);
        passed[formula] = (unsigned char)(read && rank_sift_valence_passed(&counts, &valences) &&
                                          (rank_sift_set_of(from->set_count, counts.mask) != RANK_SIFT_SETS_MAX));
        marked[formula] = 0u;
    }
    unsigned long long set_bits = 0ULL;
    for (unsigned long long each = 0ULL; each < run->query_count; each += 1ULL)
    {
        const unsigned int *const inside = &run->inside[run->inside_first[each]];
        for (unsigned long long at = 0ULL; at < run->inside_count[each]; at += 1ULL)
        {
            marked[inside[at]] = passed[inside[at]];
        }
        const unsigned long long row = each * structures;
        for (unsigned int structure = 0u; structure < structures; structure += 1u)
        {
            const unsigned int formula = run->formula_of_structure[structure];
            if ((formula != RANK_ABSENT) && marked[formula])
            {
                const unsigned long long place = row + structure;
                bits[place >> 5u] |= 1u << (place & 31u);
                wanted[structure] = 1u;
                set_bits += 1ULL;
            }
        }
        for (unsigned long long at = 0ULL; at < run->inside_count[each]; at += 1ULL)
        {
            marked[inside[at]] = 0u;
        }
    }
    return set_bits;
}

static int rank_sift_overlap(SimResults *results, const RankSiftRun *run, const RankSiftOverlapRun *from)
{
    const unsigned long long started = engine_clock_microseconds();
    const RankSet *const set = run->set;
    const unsigned long long query_count = run->query_count;
    const unsigned long long peak_total = from->peak_first[query_count];
    const unsigned long long spectra = set->file_spectra[0];

    // the bins of each kind, the widest bin of each kind and three masses of room, and the query of each peak. Then
    // each peak's census of each kind, and each query's best spectrum and its row of neighbors
    const unsigned int limbs = from->limbs;
    const unsigned int bin_words = RANK_SIFT_BIN_WORDS(limbs);
    const unsigned int range_words = RANK_SIFT_RANGE_WORDS(limbs);
    unsigned int *const fragment_bins =
        (unsigned int *)rank_cell((peak_total + 1ULL) * bin_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const loss_bins =
        (unsigned int *)rank_cell((peak_total + 1ULL) * bin_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const bin_room =
        (unsigned int *)rank_cell((peak_total + 1ULL) * bin_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const widest =
        (unsigned int *)rank_cell((RANK_SIFT_KINDS + 3ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const query_of_peak = (unsigned int *)rank_cell(peak_total + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const stayed_census =
        (unsigned long long *)rank_cell(peak_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const moved_census =
        (unsigned long long *)rank_cell(peak_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const best = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const best_stayed = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const best_moved = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const best_lit = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    RankSiftNeighbor *const neighbors =
        (RankSiftNeighbor *)rank_cell((query_count * RANK_SIFT_NEIGHBORS) + 1ULL, EMBED_SIZEOF(RankSiftNeighbor), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = stayed_census,
               .bytes = (embed_word)((peak_total + 1ULL) * EMBED_SIZEOF(unsigned long long)), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = moved_census,
               .bytes = (embed_word)((peak_total + 1ULL) * EMBED_SIZEOF(unsigned long long)), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = neighbors,
               .bytes = (embed_word)(((query_count * RANK_SIFT_NEIGHBORS) + 1ULL) * EMBED_SIZEOF(RankSiftNeighbor)),
               .val = 0);
    unsigned long long bin_count = 0ULL;
    unsigned int *const host_room = &widest[RANK_SIFT_KINDS * limbs];
    rank_mass_of(0LL, &widest[RANK_SIFT_STAYED * limbs], limbs);
    rank_mass_of(0LL, &widest[RANK_SIFT_MOVED * limbs], limbs);
    unsigned long long query_peaks_most = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int query_mode = run->mode[run->query[each]];
        for (unsigned int place = 0u; place < RANK_SIFT_NEIGHBORS; place += 1u)
        {
            neighbors[(each * RANK_SIFT_NEIGHBORS) + place].spectrum = RANK_ABSENT;
        }
        const unsigned long long query_peaks = from->peak_first[each + 1ULL] - from->peak_first[each];
        query_peaks_most = (query_peaks > query_peaks_most) ? query_peaks : query_peaks_most;
        for (unsigned long long peak = from->peak_first[each]; peak < from->peak_first[each + 1ULL]; peak += 1ULL)
        {
            // each query's number is below 2^32, as the run's records count them
            query_of_peak[peak] = (unsigned int)each;
            const unsigned int *const precursor_low = &from->precursor_low[each * limbs];
            const unsigned int *const precursor_high = &from->precursor_high[each * limbs];
            const unsigned int *const peak_low = &from->peak_low[peak * limbs];
            const unsigned int *const peak_high = &from->peak_high[peak * limbs];
            if (!from->peak_lit[peak] || (rank_mass_compare(peak_low, peak_high, limbs) > 0) ||
                (rank_mass_compare(precursor_low, precursor_high, limbs) > 0))
            {
                continue;
            }
            // the peak's number among every query peak, below 2^32 as the run's records count them
            const unsigned int named = (unsigned int)peak;
            unsigned int *const fragment = &fragment_bins[bin_count * bin_words];
            unsigned int *const loss = &loss_bins[bin_count * bin_words];
            fragment[RANK_SIFT_BIN_MODE] = query_mode;
            fragment[RANK_SIFT_BIN_PEAK] = named;
            rank_mass_copy(peak_low, &fragment[RANK_SIFT_BIN_LOW], limbs);
            rank_mass_copy(peak_high, &fragment[RANK_SIFT_BIN_LOW + limbs], limbs);
            loss[RANK_SIFT_BIN_MODE] = query_mode;
            loss[RANK_SIFT_BIN_PEAK] = named;
            rank_mass_difference(precursor_low, peak_high, &loss[RANK_SIFT_BIN_LOW], limbs);
            rank_mass_difference(precursor_high, peak_low, &loss[RANK_SIFT_BIN_LOW + limbs], limbs);
            bin_count += 1ULL;
            for (unsigned int kind = 0u; kind < RANK_SIFT_KINDS; kind += 1u)
            {
                const unsigned int *const bin = (kind == RANK_SIFT_STAYED) ? fragment : loss;
                rank_mass_difference(&bin[RANK_SIFT_BIN_LOW + limbs], &bin[RANK_SIFT_BIN_LOW], host_room, limbs);
                rank_mass_larger(&widest[kind * limbs], host_room, &widest[kind * limbs], limbs);
            }
        }
    }
    const unsigned long long lit_count = bin_count;
    s_rank_sift_limbs = limbs;
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = fragment_bins, .bytes = bin_words * EMBED_SIZEOF(unsigned int),
               .scratch = bin_room, .count = bin_count, .order = rank_sift_bin_order);
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = loss_bins, .bytes = bin_words * EMBED_SIZEOF(unsigned int),
               .scratch = bin_room, .count = bin_count, .order = rank_sift_bin_order);
    // Each block counts each query's covered peaks in one word of shared memory, the stayed ones below the moved ones
    const unsigned long long shared_bytes = query_count * EMBED_SIZEOF(unsigned int);
    if ((query_peaks_most > RANK_SIFT_STAYED_MASK) || (shared_bytes > RANK_SIFT_SHARED_BYTES))
    {
        mmgr_line_put(&results->line,
                      "  overlap: a query's peaks pass 16 bits, or the queries pass a block's shared memory");
        rank_line_end(results);
        return 0;
    }

    // The stream: each reference spectrum of a mode, its precursor and its peaks one lane each. A piece holds at max
    // RANK_CHUNK_LANES lanes and RANK_CHUNK_LANES values of each column past the spectrum that opens it. The most
    // lanes of one spectrum sets the cells
    unsigned long long spectrum_lanes_most = 0ULL;
    for (unsigned long long spectrum = 0ULL; spectrum < spectra; spectrum += 1ULL)
    {
        const unsigned long long lanes = 1ULL + (set->mz.row_start[spectrum + 1ULL] - set->mz.row_start[spectrum]);
        spectrum_lanes_most = (lanes > spectrum_lanes_most) ? lanes : spectrum_lanes_most;
    }
    const unsigned long long piece_lanes = RANK_CHUNK_LANES + spectrum_lanes_most;

    const unsigned int structures = set->strings[RANK_KEY].count;
    RankMachine bound;
    if (!rank_sift_bound_position(results, run->envelope_layout, run->two_bits, &bound))
    {
        return 0;
    }
    const unsigned int bound_limbs = bound.layout.out_limbs;
    const unsigned int piece_record = run->adduct_count;
    const unsigned int envelope_limbs = run->envelope_layout->limbs;
    const RankField least_field = rank_output(&bound, 0u);
    const RankField most_field = rank_output(&bound, 1u);
    if (rank_mass_limbs(least_field, most_field) != limbs)
    {
        mmgr_line_put(&results->line, "  overlap: the bound program's range fields differ from the bound stage's");
        rank_line_end(results);
        rank_machine_release(&bound);
        return 0;
    }
    // the adducts of the piece, the spectra of a piece, and the first piece's records, ranges and precursors. The host
    // reads these again with the exact reader
    unsigned int *const adduct_records =
        (unsigned int *)rank_cell((piece_record + 2ULL) * RANK_SIFT_ADDUCT_LIMBS, EMBED_SIZEOF(unsigned int), 1);
    RankSiftStreamed *const streamed_host =
        (RankSiftStreamed *)rank_cell(piece_lanes + 1ULL, EMBED_SIZEOF(RankSiftStreamed), 1);
    unsigned int *const bound_out =
        (unsigned int *)rank_cell((piece_lanes + 1ULL) * bound_limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const ranges_host =
        (unsigned int *)rank_cell((piece_lanes + 1ULL) * range_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const precursors_host =
        (unsigned int *)rank_cell((piece_lanes + 1ULL) * range_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const query_mode = (unsigned int *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    // For each query and each structure, query after query, the counts and the lit peaks of the structure's best
    // spectrum. Then the count of its spectra that hold a query peak. The candidates' bits, each structure's first
    // spectrum, and the first of each query's scores in the second pass and its next place
    const unsigned long long sum_count = (query_count * structures) + 1ULL;
    const unsigned long long candidate_words = (sum_count >> 5u) + 1ULL;
    const embed_word candidate_bytes = (embed_word)(candidate_words * EMBED_SIZEOF(unsigned int));
    const embed_word first_bytes = (embed_word)((unsigned long long)structures + 1ULL) * EMBED_SIZEOF(unsigned int);
    unsigned int *const top_count = (unsigned int *)rank_cell(sum_count, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const top_lit = (unsigned int *)rank_cell(sum_count, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const holding = (unsigned int *)rank_cell(sum_count, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const candidates = (unsigned int *)rank_cell(candidate_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const first_spectrum = (unsigned int *)rank_cell(first_bytes, 1ULL, 1);
    unsigned char *const wanted = (unsigned char *)rank_cell((unsigned long long)structures + 1ULL, 1ULL, 1);
    unsigned long long *const score_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const score_next =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        rank_machine_release(&bound);
        return 0;
    }
    // The first pass reads the pairs of the sift alone: its bits are the candidates' bits of the first pass
    {
        unsigned char *const passed = (unsigned char *)rank_cell(run->formula_count + 1ULL, 1ULL, 1);
        unsigned char *const marked = (unsigned char *)rank_cell(run->formula_count + 1ULL, 1ULL, 1);
        if (rank_cells_refused(results))
        {
            rank_machine_release(&bound);
            return 0;
        }
        const unsigned long long sifted =
            rank_sift_sifted_marked(run, from, structures, candidates, passed, marked, wanted);
        rank_cell_released(marked);
        rank_cell_released(passed);
        rank_line_decimal(results, "  overlap: pairs of a query and a structure of its sift ", sifted);
        rank_line_decimal(results, " of ", query_count * structures);
        rank_line_end(results);
    }
    unsigned long long mode_queries[RANK_MODES] = {0ULL, 0ULL};
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        query_mode[each] = run->mode[run->query[each]];
        if (query_mode[each] < RANK_MODES)
        {
            mode_queries[query_mode[each]] += 1ULL;
        }
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = adduct_records,
               .bytes = (embed_word)((piece_record + 2ULL) * RANK_SIFT_ADDUCT_LIMBS * EMBED_SIZEOF(unsigned int)),
               .val = 0);
    rank_sift_adduct_put(1LL, 1LL, 0LL, &adduct_records[piece_record * RANK_SIFT_ADDUCT_LIMBS]);
    rank_sift_adduct_put(1LL, -1LL, 0LL, &adduct_records[(piece_record + 1u) * RANK_SIFT_ADDUCT_LIMBS]);
    unsigned long long tally[RANK_SIFT_TALLIES] = {0ULL, 0ULL, 0ULL};

    // the device's cells, each at its bound, and the adducts, the envelopes, the bins, the query peaks and the census
    // crossed into them
    RankSiftStreamDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    const embed_word value_bytes = (embed_word)(piece_lanes + 1ULL) * EMBED_SIZEOF(unsigned long long);
    const embed_word adduct_bytes =
        (embed_word)((piece_record + 2ULL) * RANK_SIFT_ADDUCT_LIMBS) * EMBED_SIZEOF(unsigned int);
    const embed_word envelope_bytes = (embed_word)(RANK_MODES * envelope_limbs) * EMBED_SIZEOF(unsigned int);
    const embed_word out_bytes = (embed_word)((piece_lanes + 1ULL) * bound_limbs) * EMBED_SIZEOF(unsigned int);
    const embed_word bin_bytes = (embed_word)((bin_count + 1ULL) * bin_words) * EMBED_SIZEOF(unsigned int);
    const embed_word census_bytes = (embed_word)(peak_total + 1ULL) * EMBED_SIZEOF(unsigned long long);
    const embed_word peak_bytes = (embed_word)((peak_total + 1ULL) * limbs) * EMBED_SIZEOF(unsigned int);
    const embed_word range_bytes = (embed_word)((piece_lanes + 1ULL) * range_words) * EMBED_SIZEOF(unsigned int);
    const embed_word widest_bytes = (embed_word)(RANK_SIFT_KINDS * limbs) * EMBED_SIZEOF(unsigned int);
    const embed_word room_bytes = (embed_word)((unsigned long long)RANK_SIFT_STREAM_BLOCKS * RANK_SIFT_STREAM_THREADS *
                                               RANK_SIFT_STREAM_MASSES * limbs) *
                                  EMBED_SIZEOF(unsigned int);
    int ok =
        rank_device_taken((void **)&device.mz, &device.mz_room, value_bytes) &&
        rank_device_taken((void **)&device.intensity, &device.intensity_room, value_bytes) &&
        rank_device_taken((void **)&device.targets, &device.targets_room,
                          (embed_word)((piece_lanes + 1ULL) * RANK_SIFT_TARGET_LIMBS) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device.index, &device.index_room,
                          (embed_word)(3ULL * (piece_lanes + 1ULL)) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device.adducts, &device.adducts_room, adduct_bytes) &&
        rank_device_taken((void **)&device.envelopes, &device.envelopes_room, envelope_bytes) &&
        rank_device_taken((void **)&device.out, &device.out_room, out_bytes) &&
        rank_device_taken((void **)&device.tally, &device.tally_room, EMBED_SIZEOF(tally)) &&
        rank_device_taken((void **)&device.streamed, &device.streamed_room,
                          (embed_word)(piece_lanes + 1ULL) * EMBED_SIZEOF(RankSiftStreamed)) &&
        rank_device_taken((void **)&device.ranges, &device.ranges_room, range_bytes) &&
        rank_device_taken((void **)&device.precursors, &device.precursors_room, range_bytes) &&
        rank_device_taken((void **)&device.stayed_bins, &device.stayed_bins_room, bin_bytes) &&
        rank_device_taken((void **)&device.moved_bins, &device.moved_bins_room, bin_bytes) &&
        rank_device_taken((void **)&device.widest, &device.widest_room, widest_bytes) &&
        rank_device_taken((void **)&device.query_of_peak, &device.query_of_peak_room,
                          (embed_word)(peak_total + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device.peak_low, &device.peak_low_room, peak_bytes) &&
        rank_device_taken((void **)&device.peak_high, &device.peak_high_room, peak_bytes) &&
        rank_device_taken((void **)&device.touched, &device.touched_room,
                          (embed_word)(RANK_SIFT_STREAM_BLOCKS * (query_count + 1ULL)) * EMBED_SIZEOF(unsigned int)) &&
        rank_device_taken((void **)&device.stayed_census, &device.stayed_census_room, census_bytes) &&
        rank_device_taken((void **)&device.moved_census, &device.moved_census_room, census_bytes) &&
        ((limbs <= RANK_SIFT_LOCAL_LIMBS) || rank_device_taken((void **)&device.room, &device.room_room, room_bytes)) &&
        rank_device_taken((void **)&device.candidates, &device.candidates_room, candidate_bytes) &&
        rank_device_taken((void **)&device.first_spectrum, &device.first_spectrum_room, first_bytes) &&
        rank_device_taken((void **)&device.pair_count, &device.pair_count_room, EMBED_SIZEOF(unsigned long long)) &&
        rank_device_taken((void **)&device.streamed_other, &device.streamed_other_room,
                          (embed_word)(piece_lanes + 1ULL) * EMBED_SIZEOF(RankSiftStreamed));
    // The pairs of a piece take half of the device's free bytes. A spectrum puts at most a pair for each query of its
    // mode, and a piece holds no more spectra than its pairs can take. The host takes the same bytes, and reads the
    // pairs of each piece
    unsigned long long free_bytes = 0ULL;
    ok = ok && platform_device_free_read(&free_bytes);
    const unsigned long long pair_bytes = RANK_SIFT_PAIR_WORDS * EMBED_SIZEOF(unsigned int);
    const unsigned long long pair_capacity = (free_bytes / 2ULL) / pair_bytes;
    ok = ok && (pair_capacity >= query_count) &&
         rank_device_taken((void **)&device.pairs, &device.pairs_room, (embed_word)(pair_capacity * pair_bytes));
    // The pairs and the spectra that the copy engines carry out, and two pieces on the host: the one on the device and
    // the next. They are the parts of one cell, each part at a page, and the call pins the pages of the parts once
    const unsigned long long page_bytes = 4096ULL;
    const unsigned long long spectra_bytes =
        (((piece_lanes + 1ULL) * EMBED_SIZEOF(RankSiftStreamed)) + (page_bytes - 1ULL)) & ~(page_bytes - 1ULL);
    const unsigned long long values_bytes = (value_bytes + (page_bytes - 1ULL)) & ~(page_bytes - 1ULL);
    const unsigned long long pairs_part = ((pair_capacity * pair_bytes) + (page_bytes - 1ULL)) & ~(page_bytes - 1ULL);
    const unsigned long long pinned_bytes = pairs_part + (3ULL * spectra_bytes) + (4ULL * values_bytes);
    unsigned char *const pinned_cell = (unsigned char *)rank_cell(pinned_bytes + page_bytes, 1ULL, 1);
    ok = ok && !rank_cells_refused(results);
    // Explicit casts take the address of the cell as an integer to round it up to a page, and back
    unsigned char *const pinned =
        (pinned_cell == EMBED_NULL)
            ? EMBED_NULL
            : (unsigned char *)(((unsigned long long)pinned_cell + (page_bytes - 1ULL)) & ~(page_bytes - 1ULL));
    ok = ok && platform_device_host_pinned(pinned, pinned_bytes);
    const int pinned_taken = ok;
    unsigned char *part = pinned;
    unsigned int *const pairs_host = (unsigned int *)(void *)part;
    part = (part == EMBED_NULL) ? EMBED_NULL : (part + pairs_part);
    RankSiftStreamed *const streamed_kept = (RankSiftStreamed *)(void *)part;
    part = (part == EMBED_NULL) ? EMBED_NULL : (part + spectra_bytes);
    RankSiftPiece piece[2];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = piece, .bytes = EMBED_SIZEOF(piece), .val = 0);
    for (unsigned int each = 0u; (part != EMBED_NULL) && (each < 2u); each += 1u)
    {
        piece[each].streamed = (RankSiftStreamed *)(void *)part;
        piece[each].mz = (unsigned long long *)(void *)(part + spectra_bytes);
        piece[each].intensity = (unsigned long long *)(void *)(part + spectra_bytes + values_bytes);
        part += spectra_bytes + (2ULL * values_bytes);
    }
    // The marks: the next piece carried in, the stream kernel ended, and the pairs carried out
    PlatformDeviceMark carried = {EMBED_NULL};
    PlatformDeviceMark streamed_done = {EMBED_NULL};
    PlatformDeviceMark pairs_out = {EMBED_NULL};
    ok = ok && platform_device_mark_begun(&carried) && platform_device_mark_begun(&streamed_done) &&
         platform_device_mark_begun(&pairs_out);
    RankSiftStreamed *const device_streamed[2] = {device.streamed, device.streamed_other};
    const RankSiftPieceFacts piece_facts = {set, run, mode_queries, pair_capacity, wanted};
    unsigned long long build_microseconds = 0ULL;
    ok = ok && platform_device_crossed_into(device.adducts, adduct_records, adduct_bytes) &&
         platform_device_crossed_into(device.envelopes, run->envelope_records, envelope_bytes) &&
         platform_device_crossed_into(device.tally, tally, EMBED_SIZEOF(tally)) &&
         platform_device_crossed_into(device.stayed_bins, fragment_bins, bin_bytes) &&
         platform_device_crossed_into(device.moved_bins, loss_bins, bin_bytes) &&
         platform_device_crossed_into(device.widest, widest, widest_bytes) &&
         platform_device_crossed_into(device.query_of_peak, query_of_peak,
                                      (embed_word)(peak_total + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
         platform_device_crossed_into(device.peak_low, from->peak_low,
                                      (embed_word)(peak_total * limbs) * EMBED_SIZEOF(unsigned int)) &&
         platform_device_crossed_into(device.peak_high, from->peak_high,
                                      (embed_word)(peak_total * limbs) * EMBED_SIZEOF(unsigned int)) &&
         platform_device_crossed_into(device.stayed_census, stayed_census, census_bytes) &&
         platform_device_crossed_into(device.moved_census, moved_census, census_bytes) &&
         platform_device_filled(device.first_spectrum, 0xFFu, first_bytes) &&
         platform_device_crossed_into(device.candidates, candidates, candidate_bytes);
    if (!ok)
    {
        mmgr_line_put(&results->line, "  overlap: the device refused a cell of the stream");
        rank_line_end(results);
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    unsigned long long read_checked = 0ULL;
    unsigned long long read_differing = 0ULL;
    unsigned long long rows_differing = 0ULL;
    unsigned long long lanes_microseconds = 0ULL;
    unsigned long long bound_microseconds = 0ULL;
    unsigned long long read_microseconds = 0ULL;
    unsigned long long stream_microseconds = 0ULL;
    unsigned long long sum_microseconds = 0ULL;
    unsigned long long pair_total = 0ULL;
    unsigned long long pieces = 0ULL;
    unsigned long long first_tally[RANK_SIFT_TALLIES] = {0ULL, 0ULL, 0ULL};
    unsigned long long score_total = 0ULL;
    RankSiftScore *scores = EMBED_NULL;
    RankSiftPairsRead pending = {pairs_host, streamed_kept, 0ULL,        structures, top_count,
                                 top_lit,    holding,       score_first, score_next, EMBED_NULL};
    for (unsigned int pass = 0u; ok && (pass < 2u); pass += 1u)
    {
        // The second pass: the first pass's tallies kept, each query's candidates marked, and its scores' places
        if (pass == 1u)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = first_tally, .src = tally, .bytes = EMBED_SIZEOF(tally));
            EMBED_CALL(memor.set, MemoriaCfg, .dst = tally, .bytes = EMBED_SIZEOF(tally), .val = 0);
            EMBED_CALL(memor.set, MemoriaCfg, .dst = candidates, .bytes = candidate_bytes, .val = 0);
            score_total = rank_sift_candidates_marked(top_count, top_lit, holding, query_count, structures, candidates,
                                                      score_first, score_next);
            scores = (RankSiftScore *)rank_cell(score_total + 1ULL, EMBED_SIZEOF(RankSiftScore), 1);
            pending.scores = scores;
            ok = !rank_cells_refused(results) &&
                 platform_device_crossed_into(device.tally, tally, EMBED_SIZEOF(tally)) &&
                 platform_device_crossed_into(device.candidates, candidates, candidate_bytes);
        }
        const RankSiftSums sums = {device.first_spectrum, device.pairs, device.pair_count,
                                   device.candidates,     structures,   (pass == 0u) ? 1u : 0u};
        // The first piece built and carried in. Each piece then runs on the device in turn: its lanes, the bound, the
        // read and the stream kernel.
        //
        // While the stream kernel runs, the host builds the next piece. The copy engines
        // carry it into the other cell of spectra and into the cells of values. The host reads the pairs of the piece
        // before. The stream kernel reads no values. Thus the next piece's values can go in
        unsigned long long rows_unread = 0ULL;
        unsigned long long *const rows_counted = (pass == 0u) ? &rows_differing : &rows_unread;
        unsigned int at = 0u;
        rank_sift_piece_built(&piece_facts, 0ULL, rows_counted, &piece[at]);
        ok = ok && rank_sift_piece_carried(&piece[at], device_streamed[at], device.mz, device.intensity, &carried);
        while (ok && (piece[at].count != 0u))
        {
            const RankSiftPiece *const now = &piece[at];
            RankSiftStreamed *const streamed_now = device_streamed[at];
            const unsigned int streamed_count = now->count;
            const unsigned long long lanes = now->lanes;
            const unsigned int blocks =
                (streamed_count < RANK_SIFT_STREAM_BLOCKS) ? streamed_count : RANK_SIFT_STREAM_BLOCKS;

            // the lanes kernel, after the piece is there: each lane's target record and index
            const unsigned long long lanes_started = engine_clock_microseconds();
            ok = platform_device_mark_ordered(&carried) &&
                 PLATFORM_DEVICE_LAUNCH(rank_sift_lanes_kernel, blocks, RANK_SIFT_STREAM_THREADS, 0u, streamed_now,
                                        streamed_count, device.mz, piece_record, device.targets, device.index) &&
                 platform_device_waited();
            lanes_microseconds += engine_clock_microseconds() - lanes_started;

            // the bound program over the piece's lanes, its records on the device
            const unsigned long long bound_started = engine_clock_microseconds();
            if (ok)
            {
                const CycleRecordRunRequest request = {bound.record,
                                                       {device.targets, device.adducts, device.envelopes},
                                                       {lanes, piece_record + 2ULL, RANK_MODES},
                                                       device.index,
                                                       lanes,
                                                       device.out,
                                                       &error};
                ok = (cycle_record_run(&request) != CYCLE_ERROR) && platform_device_waited();
                if (!ok)
                {
                    mmgr_line_put(&results->line, "  sweep overlap bound");
                    rank_error_line(results, "errored", &error);
                }
            }
            bound_microseconds += engine_clock_microseconds() - bound_started;

            // the read kernel: each spectrum's ranges and its precursor's range
            const unsigned long long read_started = engine_clock_microseconds();
            ok = ok &&
                 PLATFORM_DEVICE_LAUNCH(rank_sift_read_kernel, blocks, RANK_SIFT_STREAM_THREADS, 0u, streamed_now,
                                        streamed_count, device.intensity, device.out, bound_limbs, least_field,
                                        most_field, device.ranges, device.precursors, device.tally, device.room,
                                        limbs) &&
                 platform_device_waited();
            if (ok && (now->opened == 0ULL) && (pass == 0u))
            {
                // the first piece's records, ranges, precursors and spectra crossed out, and each lane read again by
                // the exact reader
                ok = platform_device_crossed_out(bound_out, device.out,
                                                 (embed_word)(lanes * bound_limbs) * EMBED_SIZEOF(unsigned int)) &&
                     platform_device_crossed_out(ranges_host, device.ranges,
                                                 (embed_word)(lanes * range_words) * EMBED_SIZEOF(unsigned int)) &&
                     platform_device_crossed_out(precursors_host, device.precursors,
                                                 (embed_word)((unsigned long long)streamed_count * range_words) *
                                                     EMBED_SIZEOF(unsigned int)) &&
                     platform_device_crossed_out(streamed_host, streamed_now,
                                                 (embed_word)streamed_count * EMBED_SIZEOF(RankSiftStreamed));
                read_checked = lanes;
                read_differing = ok ? rank_sift_piece_differing(set, streamed_host, streamed_count, bound_out,
                                                                bound_limbs, least_field, most_field, ranges_host,
                                                                precursors_host, now->intensity_base, host_room, limbs)
                                    : 0ULL;
            }
            read_microseconds += engine_clock_microseconds() - read_started;

            // the stream kernel over the piece's spectra; the shared bytes are below RANK_SIFT_SHARED_BYTES, as the
            // check before the stream holds
            const unsigned long long stream_started = engine_clock_microseconds();
            const RankSiftStreamLaunch launch = {streamed_now,
                                                 streamed_count,
                                                 (unsigned int)query_count,
                                                 device.ranges,
                                                 device.precursors,
                                                 device.stayed_bins,
                                                 bin_count,
                                                 device.moved_bins,
                                                 bin_count,
                                                 &device.widest[RANK_SIFT_STAYED * limbs],
                                                 &device.widest[RANK_SIFT_MOVED * limbs],
                                                 device.query_of_peak,
                                                 device.peak_low,
                                                 device.peak_high,
                                                 device.touched,
                                                 device.stayed_census,
                                                 device.moved_census,
                                                 sums,
                                                 device.room,
                                                 limbs};
            ok = ok && platform_device_filled(device.pair_count, 0u, EMBED_SIZEOF(unsigned long long)) &&
                 rank_sift_stream_launched(blocks, (unsigned int)shared_bytes, launch) &&
                 platform_device_marked(&streamed_done);

            // while the kernel runs: the next piece built and carried in, and the pairs of the piece before read
            const unsigned int other = 1u - at;
            const unsigned long long build_started = engine_clock_microseconds();
            rank_sift_piece_built(&piece_facts, now->next, rows_counted, &piece[other]);
            ok = ok &&
                 rank_sift_piece_carried(&piece[other], device_streamed[other], device.mz, device.intensity, &carried);
            build_microseconds += engine_clock_microseconds() - build_started;
            const unsigned long long sum_started = engine_clock_microseconds();
            ok = ok && rank_sift_pairs_read(&pending, pass);
            sum_microseconds += engine_clock_microseconds() - sum_started;
            pending.count = 0ULL;

            // The piece's pairs and spectra carried out once the kernel ends. The count and the tallies cross on the
            // stream of the launches, after the kernel
            unsigned long long pair_count = 0ULL;
            ok = ok && platform_device_crossed_out(&pair_count, device.pair_count, EMBED_SIZEOF(pair_count)) &&
                 platform_device_crossed_out(tally, device.tally, EMBED_SIZEOF(tally)) &&
                 (pair_count <= now->pair_bound) &&
                 platform_device_carried_out(pairs_host, device.pairs, pair_count * pair_bytes, &streamed_done,
                                             &pairs_out) &&
                 platform_device_carried_out(streamed_kept, streamed_now,
                                             (unsigned long long)streamed_count * EMBED_SIZEOF(RankSiftStreamed),
                                             &streamed_done, &pairs_out) &&
                 platform_device_mark_waited(&pairs_out);
            stream_microseconds += engine_clock_microseconds() - stream_started;
            pending.count = pair_count;
            pair_total += pair_count;
            pieces += 1ULL;
            at = other;
        }
        // the pass's last piece's pairs
        const unsigned long long sum_started = engine_clock_microseconds();
        ok = ok && rank_sift_pairs_read(&pending, pass);
        sum_microseconds += engine_clock_microseconds() - sum_started;
        pending.count = 0ULL;
    }
    // the census and each structure's first spectrum crossed out
    ok = ok && platform_device_crossed_out(stayed_census, device.stayed_census, census_bytes) &&
         platform_device_crossed_out(moved_census, device.moved_census, census_bytes) &&
         platform_device_crossed_out(first_spectrum, device.first_spectrum, first_bytes);
    rank_sift_stream_given(&device);
    platform_device_mark_ended(&pairs_out);
    platform_device_mark_ended(&streamed_done);
    platform_device_mark_ended(&carried);
    // The pin goes also where a step after it failed, as the cell goes back to the pool below. A cell that the driver
    // keeps pinned does not go back, because the device can still write it
    const int unpinned = !pinned_taken || platform_device_host_unpinned(pinned);
    ok = ok && unpinned;

    // Each query's scores sorted by structure, the highest first in a structure, and its row: the RANK_SIFT_NEIGHBORS
    // runs of the highest order. Each candidate's run holds each spectrum of its structure that holds a query peak
    const unsigned long long select_started = engine_clock_microseconds();
    unsigned long long segment_most = 0ULL;
    for (unsigned long long each = 0ULL; ok && (each < query_count); each += 1ULL)
    {
        const unsigned long long length = score_first[each + 1ULL] - score_first[each];
        ok = score_next[each] == score_first[each + 1ULL];
        segment_most = (length > segment_most) ? length : segment_most;
    }
    RankSiftScore *const score_room = (RankSiftScore *)rank_cell(segment_most + 1ULL, EMBED_SIZEOF(RankSiftScore), 1);
    ok = ok && !rank_cells_refused(results);
    for (unsigned long long each = 0ULL; ok && (each < query_count); each += 1ULL)
    {
        RankSiftScore *const segment = &scores[score_first[each]];
        const unsigned long long length = score_first[each + 1ULL] - score_first[each];
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = segment, .bytes = EMBED_SIZEOF(RankSiftScore), .scratch = score_room,
                   .count = length, .order = rank_sift_scored_order);
        RankSiftScoreRun kept[RANK_SIFT_NEIGHBORS];
        unsigned int kept_count = 0u;
        unsigned long long at = 0ULL;
        while (at < length)
        {
            unsigned long long end = at + 1ULL;
            while ((end < length) && (segment[end].structure == segment[at].structure))
            {
                end += 1ULL;
            }
            // a structure's run holds at most its spectra, below 2^32 as the set counts them
            const RankSiftScoreRun put = {&segment[at], (unsigned int)(end - at)};
            kept_count = rank_sift_run_kept(kept, kept_count, &put);
            at = end;
        }
        RankSiftNeighbor *const row = &neighbors[each * RANK_SIFT_NEIGHBORS];
        for (unsigned int place = 0u; place < kept_count; place += 1u)
        {
            const RankSiftScore *const top = kept[place].first;
            const RankSiftNeighbor put = {first_spectrum[top->structure],     top->structure,
                                          rank_sift_count_held(top->count),   top->lit,
                                          top->count & RANK_SIFT_STAYED_MASK, kept[place].count};
            row[place] = put;
        }
    }
    const unsigned long long select_microseconds = engine_clock_microseconds() - select_started;
    const unsigned long long streamed = first_tally[RANK_SIFT_TALLY_KEPT];
    const unsigned long long streamed_peaks = first_tally[RANK_SIFT_TALLY_RANGES];
    rank_line_decimal(results, "  overlap: first piece's lanes read again by the exact reader ", read_checked);
    rank_line_decimal(results, ", spectra differing ", read_differing);
    rank_line_decimal(results, "; spectra whose ranges do not rise ", first_tally[RANK_SIFT_TALLY_FALLING]);
    rank_line_decimal(results, "; spectra whose intensity row is not as long as their m/z row ", rows_differing);
    rank_line_end(results);
    sim_check(results, read_differing == 0ULL, "each range of the first piece equals the exact read");
    sim_check(results, first_tally[RANK_SIFT_TALLY_FALLING] == 0ULL,
              "each streamed spectrum's ranges rise at both ends");
    sim_check(results, rows_differing == 0ULL, "each spectrum's intensity row is as long as its m/z row");
    ok = ok && (read_differing == 0ULL) && (first_tally[RANK_SIFT_TALLY_FALLING] == 0ULL);
    unsigned char *const pinned_given = unpinned ? pinned_cell : EMBED_NULL;
    void *const stream_cells[] = {score_room,      scores,      pinned_given, score_next,    score_first,   wanted,
                                  first_spectrum,  candidates,  holding,      top_lit,       top_count,     query_mode,
                                  precursors_host, ranges_host, bound_out,    streamed_host, adduct_records};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(stream_cells) / EMBED_SIZEOF(stream_cells[0]));
         cell += 1u)
    {
        rank_cell_released(stream_cells[cell]);
    }
    rank_machine_release(&bound);
    if (!ok)
    {
        mmgr_line_put(&results->line, "  overlap: the stream failed on the device");
        rank_line_end(results);
        return 0;
    }
    // each query's best spectrum: the first of its row, which is in its order
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const RankSiftNeighbor *const row = &neighbors[each * RANK_SIFT_NEIGHBORS];
        const unsigned int top = 0u;
        best[each] = row[top].spectrum;
        best_stayed[each] = (row[top].spectrum != RANK_ABSENT) ? row[top].stayed : 0u;
        best_moved[each] = (row[top].spectrum != RANK_ABSENT) ? (row[top].held - row[top].stayed) : 0u;
        best_lit[each] = (row[top].spectrum != RANK_ABSENT) ? row[top].lit : 0u;
    }
    rank_line_decimal(results, "  overlap: query bins ", lit_count);
    rank_line_decimal(results, " a kind; reference spectra streamed ", streamed);
    rank_line_decimal(results, ", their lit peaks ", streamed_peaks);
    rank_line_decimal(results, "; lanes ", lanes_microseconds);
    rank_line_decimal(results, " us, bound ", bound_microseconds);
    rank_line_decimal(results, " us, read ", read_microseconds);
    rank_line_decimal(results, " us, stream kernel ", stream_microseconds);
    rank_line_decimal(results, " us, sums ", sum_microseconds);
    rank_line_decimal(results, " us, pieces built and carried ", build_microseconds);
    rank_line_decimal(results, " us, selection ", select_microseconds);
    rank_line_decimal(results, " us over two passes; pairs ", pair_total);
    rank_line_decimal(results, " over ", pieces);
    rank_line_decimal(results, " pieces, at most ", pair_capacity);
    rank_line_decimal(results, " a piece; candidates' scores ", score_total);
    rank_line_decimal(results, "; ended at ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us of the stage");
    rank_line_end(results);

    // The census: each lit query peak's count of spectra of its query's candidates that hold it, each kind, and the
    // peaks that none holds
    unsigned long long *const spread =
        (unsigned long long *)rank_cell(peak_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const spread_room =
        (unsigned long long *)rank_cell(peak_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    RankSiftDelta *const deltas = (RankSiftDelta *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(RankSiftDelta), 1);
    RankSiftDelta *const delta_room = (RankSiftDelta *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(RankSiftDelta), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    static const char *const kind_name[RANK_SIFT_KINDS] = {"overlap: spectra holding a query peak stayed",
                                                           "overlap: spectra holding a query peak moved"};
    const unsigned int *const kind_bins[RANK_SIFT_KINDS] = {fragment_bins, loss_bins};
    const unsigned long long *const kind_census[RANK_SIFT_KINDS] = {stayed_census, moved_census};
    unsigned long long held_by_none = 0ULL;
    for (unsigned int kind = 0u; kind < RANK_SIFT_KINDS; kind += 1u)
    {
        for (unsigned long long at = 0ULL; at < bin_count; at += 1ULL)
        {
            spread[at] = kind_census[kind][kind_bins[kind][(at * bin_words) + RANK_SIFT_BIN_PEAK]];
        }
        rank_sift_spread_line(results, kind_name[kind], spread, spread_room, bin_count);
    }
    for (unsigned long long at = 0ULL; at < bin_count; at += 1ULL)
    {
        const unsigned int peak = fragment_bins[(at * bin_words) + RANK_SIFT_BIN_PEAK];
        held_by_none += ((stayed_census[peak] == 0ULL) && (moved_census[peak] == 0ULL)) ? 1ULL : 0ULL;
    }
    rank_line_decimal(results, "  overlap: lit query peaks that no spectrum holds ", held_by_none);
    rank_line_decimal(results, " of ", lit_count);
    rank_line_end(results);

    // Each query's best spectrum: the share of its lit peaks that it holds, and the formula difference of the answer
    // less the best spectrum's structure
    unsigned long long with_best = 0ULL;
    unsigned long long delta_count = 0ULL;
    unsigned long long same_formula = 0ULL;
    unsigned long long spread_count = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        if (best[each] == RANK_ABSENT)
        {
            continue;
        }
        with_best += 1ULL;
        unsigned long long lit = 0ULL;
        for (unsigned long long peak = from->peak_first[each]; peak < from->peak_first[each + 1ULL]; peak += 1ULL)
        {
            lit += from->peak_lit[peak] ? 1ULL : 0ULL;
        }
        spread[spread_count] = (lit != 0ULL) ? ((1000ULL * (best_stayed[each] + best_moved[each])) / lit) : 0ULL;
        spread_count += 1ULL;
        RankSiftCounts neighbor;
        if (!from->answer_read[each] ||
            !rank_sift_structure_counts(run, from->table, set->text[RANK_KEY][best[each]], &neighbor))
        {
            continue;
        }
        RankSiftDelta *const delta = &deltas[delta_count];
        int zero = 1;
        for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
        {
            delta->count[element] = (long long)from->answer[each].count[element] - (long long)neighbor.count[element];
            zero = zero && (delta->count[element] == 0LL);
        }
        delta->queries = 1ULL;
        delta_count += 1ULL;
        same_formula += zero ? 1ULL : 0ULL;
    }
    rank_line_decimal(results, "  overlap: queries ", query_count);
    rank_line_decimal(results, ", with a best spectrum ", with_best);
    rank_line_decimal(results, "; its structure of the answer's formula ", same_formula);
    rank_line_decimal(results, " of ", delta_count);
    rank_line_end(results);
    rank_sift_spread_line(results, "overlap: best spectrum's share of the query's lit peaks, per mille", spread,
                          spread_room, spread_count);
    spread_count = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        if (best[each] != RANK_ABSENT)
        {
            spread[spread_count] =
                (best_lit[each] != 0u) ? ((1000ULL * (best_stayed[each] + best_moved[each])) / best_lit[each]) : 0ULL;
            spread_count += 1ULL;
        }
    }
    rank_sift_spread_line(results, "overlap: query peaks held over the best spectrum's lit peaks, per mille", spread,
                          spread_room, spread_count);
    // the differences grouped, then put in order of their queries, the most first
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = deltas, .bytes = EMBED_SIZEOF(RankSiftDelta), .scratch = delta_room,
               .count = delta_count, .order = rank_sift_delta_order);
    unsigned long long distinct = 0ULL;
    for (unsigned long long at = 0ULL; at < delta_count; at += 1ULL)
    {
        if ((distinct != 0ULL) && (rank_sift_delta_order(&deltas[distinct - 1ULL], &deltas[at]) == 0))
        {
            deltas[distinct - 1ULL].queries += 1ULL;
            continue;
        }
        deltas[distinct] = deltas[at];
        distinct += 1ULL;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = deltas, .bytes = EMBED_SIZEOF(RankSiftDelta), .scratch = delta_room,
               .count = distinct, .order = rank_sift_delta_queries_order);
    rank_line_decimal(results, "  overlap: formula differences, answer less best spectrum's structure: distinct ",
                      distinct);
    rank_line_end(results);
    for (unsigned long long at = 0ULL; (at < distinct) && (at < RANK_SIFT_DELTAS_SHOWN); at += 1ULL)
    {
        rank_line_decimal(results, "    queries ", deltas[at].queries);
        mmgr_line_put(&results->line, ":");
        rank_sift_delta_put(results, &deltas[at]);
        rank_line_end(results);
    }

    const int listed = rank_sift_graph(results, run, from, neighbors, spread, spread_room);

    // the stage's cells given back, the newest first
    void *const overlap_cells[] = {delta_room, deltas,      spread_room, spread,       neighbors,     best_lit,
                                   best_moved, best_stayed, best,        moved_census, stayed_census, query_of_peak,
                                   widest,     bin_room,    loss_bins,   fragment_bins};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(overlap_cells) / EMBED_SIZEOF(overlap_cells[0]));
         cell += 1u)
    {
        rank_cell_released(overlap_cells[cell]);
    }
    return listed;
}

// ---- the run ----

int rank_sift(SimResults *results, const RankSiftRun *run)
{
    const unsigned long long started = engine_clock_microseconds();
    const RankSet *const set = run->set;
    const unsigned long long query_count = run->query_count;
    RankSiftTable table;
    if (!rank_sift_table_built(&table))
    {
        mmgr_line_put(&results->line, "  sift: a symbol of the valence table names no monoisotope");
        rank_line_end(results);
        return 0;
    }
    // The ends of an envelope solve for the ion only where D + N is above 0 at each end
    for (unsigned int mode = 0u; mode < RANK_MODES; mode += 1u)
    {
        const unsigned int *const record = &run->envelope_records[mode * run->envelope_layout->limbs];
        OriorExactInteger part[RANK_ENVELOPE_FIELDS];
        for (unsigned int field = 0u; field < RANK_ENVELOPE_FIELDS; field += 1u)
        {
            const RankField place = {run->envelope_layout->offset[field], run->envelope_layout->bits[field]};
            rank_field_read(record, place, &part[field]);
        }
        OriorExactInteger low_sum;
        OriorExactInteger high_sum;
        const int summed = (orior_exact_add(&part[RANK_LOW_D], &part[RANK_LOW_N], &low_sum) == ORIOR_EXACT_OK) &&
                           (orior_exact_add(&part[RANK_HIGH_D], &part[RANK_HIGH_N], &high_sum) == ORIOR_EXACT_OK);
        if (!summed || (low_sum.sign <= 0) || (high_sum.sign <= 0))
        {
            mmgr_line_put(&results->line, "  sift: an envelope's D + N is not above 0");
            rank_line_end(results);
            return 0;
        }
    }

    // The element sets. Each train formula of carbon, hydrogen and the table's elements, sorted once by its set. Then
    // each set's most of each element
    unsigned long long readable = 0ULL;
    for (unsigned long long each = 0ULL; each < run->formula_count; each += 1ULL)
    {
        long long count[RANK_SIFT_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
        RankSiftCounts counts;
        const int read = rank_sift_counts_added(&table, &run->formula[each], 1LL, count) &&
                         rank_sift_counts_of(count, &counts) && ((counts.mask & 3u) == 3u);
        readable += read ? 1ULL : 0ULL;
    }
    RankSiftCounts *const keyed = (RankSiftCounts *)rank_cell(readable + 1ULL, EMBED_SIZEOF(RankSiftCounts), 1);
    RankSiftCounts *const keyed_room = (RankSiftCounts *)rank_cell(readable + 1ULL, EMBED_SIZEOF(RankSiftCounts), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned long long keyed_count = 0ULL;
    for (unsigned long long each = 0ULL; each < run->formula_count; each += 1ULL)
    {
        long long count[RANK_SIFT_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
        const int read = rank_sift_counts_added(&table, &run->formula[each], 1LL, count) &&
                         rank_sift_counts_of(count, &keyed[keyed_count]) && ((keyed[keyed_count].mask & 3u) == 3u);
        keyed_count += read ? 1ULL : 0ULL;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = keyed, .bytes = EMBED_SIZEOF(RankSiftCounts), .scratch = keyed_room,
               .count = keyed_count, .order = rank_sift_mask_order);
    unsigned int set_count = 0u;
    int sets_fit = 1;
    for (unsigned long long each = 0ULL; sets_fit && (each < keyed_count); each += 1ULL)
    {
        if ((each == 0ULL) || (keyed[each].mask != keyed[each - 1ULL].mask))
        {
            sets_fit = set_count < RANK_SIFT_SETS_MAX;
            if (!sets_fit)
            {
                break;
            }
            EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_rank_sift_sets[set_count], .bytes = EMBED_SIZEOF(RankSiftSet),
                       .val = 0);
            s_rank_sift_sets[set_count].mask = keyed[each].mask;
            set_count += 1u;
        }
        RankSiftSet *const current = &s_rank_sift_sets[set_count - 1u];
        for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
        {
            current->most[element] = (keyed[each].count[element] > current->most[element]) ? keyed[each].count[element]
                                                                                           : current->most[element];
        }
    }
    rank_cell_released(keyed_room);
    rank_cell_released(keyed);
    if (!sets_fit)
    {
        mmgr_line_put(&results->line, "  sift: the train's element sets pass RANK_SIFT_SETS_MAX");
        rank_line_end(results);
        return 0;
    }
    rank_line_decimal(results, "  sift: element sets ", set_count);
    rank_line_decimal(results, " from ", keyed_count);
    rank_line_decimal(results, " of ", run->formula_count);
    mmgr_line_put(&results->line, " train formulas");
    rank_line_end(results);

    // Each query's answer as counts, and 1 in answer_read where the sift reads its formula. Each query's first peak
    // among every query peak, and the two ends of each range. Then 1 in peak_lit for a peak of m/z and intensity above
    // 0
    RankSiftCounts *const answer = (RankSiftCounts *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(RankSiftCounts), 1);
    unsigned char *const answer_read = (unsigned char *)rank_cell(query_count + 1ULL, 1u, 1);
    unsigned long long *const peak_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int spectrum = run->query[each];
        peak_first[each + 1ULL] = peak_first[each] + (set->mz.row_start[spectrum + 1ULL] - set->mz.row_start[spectrum]);
        const unsigned int structure = set->text[RANK_KEY][spectrum];
        const unsigned int text = (structure != RANK_ABSENT) ? run->formula_text_of_structure[structure] : RANK_ABSENT;
        if (text == RANK_ABSENT)
        {
            continue;
        }
        CasmiFormula read;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &read, .bytes = EMBED_SIZEOF(read), .val = 0);
        const CasmiFormulaRead request = {rank_string(set, RANK_FORMULA, text),
                                          rank_string_length(set, RANK_FORMULA, text), &read};
        long long count[RANK_SIFT_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
        answer_read[each] =
            (unsigned char)((casmi_formula_read(&request) >= 0LL) &&
                            rank_sift_counts_added(&table, &read, 1LL, count) &&
                            rank_sift_counts_of(count, &answer[each]) && ((answer[each].mask & 3u) == 3u));
    }
    const unsigned long long peak_total = peak_first[query_count];

    // The limbs of the stage's masses, from the bound program's two range fields. The program goes back before the
    // cells of the masses come, and comes again for the sweep
    RankMachine bound;
    if (!rank_sift_bound_position(results, run->envelope_layout, run->two_bits, &bound))
    {
        return 0;
    }
    const RankField least_range = rank_output(&bound, 0u);
    const RankField most_range = rank_output(&bound, 1u);
    rank_machine_release(&bound);
    const unsigned int limbs = rank_mass_limbs(least_range, most_range);
    rank_line_decimal(results, "  sift: masses of ", limbs);
    rank_line_decimal(results, " limbs, from range fields of ", least_range.bits);
    rank_line_decimal(results, " and ", most_range.bits);
    mmgr_line_put(&results->line, " bits");
    rank_line_end(results);
    unsigned int *const query_low =
        (unsigned int *)rank_cell((query_count + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const query_high =
        (unsigned int *)rank_cell((query_count + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const peak_low =
        (unsigned int *)rank_cell((peak_total + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const peak_high =
        (unsigned int *)rank_cell((peak_total + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned char *const peak_lit = (unsigned char *)rank_cell(peak_total + 1ULL, 1u, 1);
    unsigned int *const precursor_low =
        (unsigned int *)rank_cell((query_count + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const precursor_high =
        (unsigned int *)rank_cell((query_count + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const mass_room =
        (unsigned int *)rank_cell((RANK_SIFT_WALK_MASSES + 4ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }

    // ---- bound ----
    // One lane for each query and one for each query peak. A query reads its adduct. A peak reads the piece record of
    // its mode, one molecule of charge 1 or -1 and no mass added
    if (!rank_sift_bound_position(results, run->envelope_layout, run->two_bits, &bound))
    {
        return 0;
    }
    // and one more for each query's precursor as a piece of charge 1, after the peaks
    const unsigned long long bound_lanes = query_count + peak_total + query_count;
    const unsigned int bound_limbs = bound.layout.out_limbs;
    const unsigned int piece_record = run->adduct_count;
    unsigned int *const targets =
        (unsigned int *)rank_cell((bound_lanes + 1ULL) * RANK_SIFT_TARGET_LIMBS, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const adduct_records =
        (unsigned int *)rank_cell((piece_record + 2ULL) * RANK_SIFT_ADDUCT_LIMBS, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const bound_index =
        (unsigned int *)rank_cell((3ULL * bound_lanes) + 3ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const bound_out =
        (unsigned int *)rank_cell((bound_lanes + 1ULL) * bound_limbs, EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        rank_machine_release(&bound);
        return 0;
    }
    for (unsigned int position = 0u; position < run->adduct_count; position += 1u)
    {
        const CasmiAdduct *const adduct = &run->adduct[position];
        const int fits = rank_sift_adduct_fits(adduct);
        rank_sift_adduct_put(fits ? adduct->molecules : 1LL, fits ? adduct->charge : 1LL, fits ? adduct->added : 0LL,
                             &adduct_records[position * RANK_SIFT_ADDUCT_LIMBS]);
    }
    rank_sift_adduct_put(1LL, 1LL, 0LL, &adduct_records[piece_record * RANK_SIFT_ADDUCT_LIMBS]);
    rank_sift_adduct_put(1LL, -1LL, 0LL, &adduct_records[(piece_record + 1u) * RANK_SIFT_ADDUCT_LIMBS]);
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int spectrum = run->query[each];
        const unsigned int query_mode = run->mode[spectrum];
        const unsigned int named = run->query_adduct[each];
        rank_sift_target_put(rank_value(&set->precursor, set->precursor.row_start[spectrum]),
                             &targets[each * RANK_SIFT_TARGET_LIMBS]);
        bound_index[3ULL * each] = (unsigned int)each;
        bound_index[(3ULL * each) + 1ULL] = (named != RANK_ABSENT) ? named : (piece_record + query_mode);
        bound_index[(3ULL * each) + 2ULL] = query_mode;
        const unsigned long long precursor_lane = query_count + peak_total + each;
        rank_sift_target_put(rank_value(&set->precursor, set->precursor.row_start[spectrum]),
                             &targets[precursor_lane * RANK_SIFT_TARGET_LIMBS]);
        // the lane, below 2^32 as the run's records count them, and the piece record of the query's mode
        bound_index[3ULL * precursor_lane] = (unsigned int)precursor_lane;
        bound_index[(3ULL * precursor_lane) + 1ULL] = piece_record + query_mode;
        bound_index[(3ULL * precursor_lane) + 2ULL] = query_mode;
        const unsigned long long mz_first = set->mz.row_start[spectrum];
        const unsigned long long intensity_first = set->intensity.row_start[spectrum];
        for (unsigned long long peak = peak_first[each]; peak < peak_first[each + 1ULL]; peak += 1ULL)
        {
            const unsigned long long lane = query_count + peak;
            const unsigned long long stored = rank_value(&set->mz, mz_first + (peak - peak_first[each]));
            rank_sift_target_put(stored, &targets[lane * RANK_SIFT_TARGET_LIMBS]);
            unsigned long long mantissa = 0ULL;
            unsigned int exponent = 0u;
            rank_double(rank_value(&set->intensity, intensity_first + (peak - peak_first[each])), &mantissa, &exponent);
            unsigned long long mz_mantissa = 0ULL;
            unsigned int mz_exponent = 0u;
            rank_double(stored, &mz_mantissa, &mz_exponent);
            peak_lit[peak] = (unsigned char)((mantissa != 0ULL) && (mz_mantissa != 0ULL));
            // the lane, the piece record of the query's mode and the mode, each below 2^32
            bound_index[3ULL * lane] = (unsigned int)lane;
            bound_index[(3ULL * lane) + 1ULL] = piece_record + query_mode;
            bound_index[(3ULL * lane) + 2ULL] = query_mode;
        }
    }
    unsigned long long bound_microseconds = 0ULL;
    const unsigned int *const bound_in[ENGINE_RECORD_MEMBERS_MAX] = {targets, adduct_records, run->envelope_records};
    const unsigned long long bound_bodies[ENGINE_RECORD_MEMBERS_MAX] = {bound_lanes, piece_record + 2ULL, RANK_MODES};
    int ok = rank_sweep(results, "bound", &bound, bound_in, bound_bodies, bound_index, bound_lanes, bound_out,
                        &bound_microseconds);
    const RankField least_field = rank_output(&bound, 0u);
    const RankField most_field = rank_output(&bound, 1u);
    for (unsigned long long lane = 0ULL; ok && (lane < bound_lanes); lane += 1ULL)
    {
        OriorExactInteger least;
        OriorExactInteger most;
        rank_field_read(&bound_out[lane * bound_limbs], least_field, &least);
        rank_field_read(&bound_out[lane * bound_limbs], most_field, &most);
        const unsigned long long precursor_first = query_count + peak_total;
        unsigned int *const low = (lane < query_count)       ? &query_low[lane * limbs]
                                  : (lane < precursor_first) ? &peak_low[(lane - query_count) * limbs]
                                                             : &precursor_low[(lane - precursor_first) * limbs];
        unsigned int *const high = (lane < query_count)       ? &query_high[lane * limbs]
                                   : (lane < precursor_first) ? &peak_high[(lane - query_count) * limbs]
                                                              : &precursor_high[(lane - precursor_first) * limbs];
        rank_mass_exact(&least, low, limbs);
        rank_mass_exact(&most, high, limbs);
        rank_mass_of(1LL, mass_room, limbs);
        rank_mass_larger(low, mass_room, low, limbs);
    }
    // a query whose adduct the sift does not read has an empty range
    for (unsigned long long each = 0ULL; ok && (each < query_count); each += 1ULL)
    {
        const unsigned int named = run->query_adduct[each];
        if ((named == RANK_ABSENT) || !rank_sift_adduct_fits(&run->adduct[named]))
        {
            rank_mass_of(1LL, &query_low[each * limbs], limbs);
            rank_mass_of(0LL, &query_high[each * limbs], limbs);
        }
    }
    void *const bound_cells[4] = {bound_out, bound_index, adduct_records, targets};
    for (unsigned int cell = 0u; cell < 4u; cell += 1u)
    {
        rank_cell_released(bound_cells[cell]);
    }
    rank_machine_release(&bound);
    if (!ok)
    {
        return 0;
    }
    rank_line_decimal(results, "  sift: bound ", bound_lanes);
    rank_line_decimal(results, " lanes, device ", bound_microseconds);
    rank_line_decimal(results, " us, ended at ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us of the stage");
    rank_line_end(results);

    // ---- check ----
    // Each train formula's mass inside its query's range exactly where the window stage puts it inside. A formula's
    // mass is the sum of each isotope's mass times its count
    unsigned int *const formula_mass =
        (unsigned int *)rank_cell((run->formula_count + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned char *const marked = (unsigned char *)rank_cell(run->formula_count + 1ULL, 1u, 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    unsigned int isotope_count = 0u;
    const CasmiIsotope *const isotope = casmi_isotope_table(&isotope_count);
    unsigned int *const zero = mass_room;
    unsigned int *const each_mass = &mass_room[limbs];
    unsigned int *const part = &mass_room[2u * limbs];
    rank_mass_of(0LL, zero, limbs);
    for (unsigned long long each = 0ULL; each < run->formula_count; each += 1ULL)
    {
        const CasmiFormula *const formula = &run->formula[each];
        unsigned int *const mass = &formula_mass[each * limbs];
        rank_mass_of(0LL, mass, limbs);
        for (unsigned int at = 0u; at < formula->element_count; at += 1u)
        {
            rank_mass_of(isotope[formula->isotope[at]].mass, each_mass, limbs);
            rank_mass_times(each_mass, formula->count[at], part, limbs);
            rank_mass_sum(mass, part, mass, limbs);
        }
    }
    unsigned long long checked = 0ULL;
    unsigned long long differing = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int named = run->query_adduct[each];
        if ((named == RANK_ABSENT) || !rank_sift_adduct_fits(&run->adduct[named]))
        {
            continue;
        }
        for (unsigned long long at = 0ULL; at < run->inside_count[each]; at += 1ULL)
        {
            marked[run->inside[run->inside_first[each] + at]] = 1u;
        }
        for (unsigned long long formula = 0ULL; formula < run->formula_count; formula += 1ULL)
        {
            const unsigned int *const mass = &formula_mass[formula * limbs];
            const int inside = (rank_mass_compare(mass, zero, limbs) > 0) &&
                               (rank_mass_compare(mass, &query_low[each * limbs], limbs) >= 0) &&
                               (rank_mass_compare(mass, &query_high[each * limbs], limbs) <= 0);
            differing += (inside != (marked[formula] != 0u)) ? 1ULL : 0ULL;
            checked += 1ULL;
        }
        for (unsigned long long at = 0ULL; at < run->inside_count[each]; at += 1ULL)
        {
            marked[run->inside[run->inside_first[each] + at]] = 0u;
        }
    }
    rank_cell_released(marked);
    rank_cell_released(formula_mass);
    rank_line_decimal(results, "  sift: bound against the window stage: (query, formula) pairs ", checked);
    rank_line_decimal(results, ", differing ", differing);
    rank_line_end(results);
    sim_check(results, differing == 0ULL, "each bound agrees with the window stage");

    // ---- overlap ----
    // each query against each reference spectrum, in place of the sift and the pick
    if (run->overlap)
    {
        const RankSiftOverlapRun from = {&table,        peak_first,     peak_low,  peak_high,  peak_lit,
                                         precursor_low, precursor_high, query_low, query_high, answer,
                                         answer_read,   limbs,          set_count};
        const int overlapped = rank_sift_overlap(results, run, &from);
        void *const bound_stage_cells[] = {mass_room,  precursor_high, precursor_low, peak_lit,    peak_high, peak_low,
                                           query_high, query_low,      peak_first,    answer_read, answer};
        for (unsigned int cell = 0u;
             cell < (unsigned int)(EMBED_SIZEOF(bound_stage_cells) / EMBED_SIZEOF(bound_stage_cells[0])); cell += 1u)
        {
            rank_cell_released(bound_stage_cells[cell]);
        }
        return overlapped;
    }

    // ---- sift ----
    // the formulas of each query's sift, counted, and 1 in kept where the answer is among them
    unsigned long long *const sift_count =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned char *const kept = (unsigned char *)rank_cell(query_count + 1ULL, 1u, 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    // The sift on the device. The facts, the sets, the queries' ranges and answers, and the peaks go in once, and the
    // pick reads them too. The walk counts each pair of a query and a set: the sift of every formula of the sets
    const unsigned long long walk_started = engine_clock_microseconds();
    const unsigned long long pairs = query_count * set_count;
    unsigned long long *const found =
        (unsigned long long *)rank_cell(pairs + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const answer_at =
        (unsigned long long *)rank_cell(pairs + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    RankSiftFacts facts;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &facts, .bytes = EMBED_SIZEOF(facts), .val = 0);
    for (unsigned int element = 0u; element < RANK_SIFT_ELEMENTS; element += 1u)
    {
        facts.mass[element] = table.mass[element];
    }
    rank_sift_valences_read(&facts.valence);
    RankSiftWalkDevice walk_device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &walk_device, .bytes = EMBED_SIZEOF(walk_device), .val = 0);
    const embed_word limb_bytes = (embed_word)limbs * EMBED_SIZEOF(unsigned int);
    const embed_word query_mass_bytes = (embed_word)(query_count + 1ULL) * limb_bytes;
    const embed_word peak_mass_bytes = (embed_word)(peak_total + 1ULL) * limb_bytes;
    const embed_word pair_bytes = (embed_word)(pairs + 1ULL) * EMBED_SIZEOF(unsigned long long);
    const embed_word walk_room_bytes =
        (embed_word)RANK_SIFT_WALK_BLOCKS * RANK_SIFT_WALK_THREADS * RANK_SIFT_WALK_MASSES * limb_bytes;
    int walked = rank_device_taken((void **)&walk_device.facts, &walk_device.facts_room, EMBED_SIZEOF(facts)) &&
                 rank_device_taken((void **)&walk_device.sets, &walk_device.sets_room,
                                   (embed_word)(set_count + 1u) * EMBED_SIZEOF(RankSiftSet)) &&
                 rank_device_taken((void **)&walk_device.query_low, &walk_device.query_low_room, query_mass_bytes) &&
                 rank_device_taken((void **)&walk_device.query_high, &walk_device.query_high_room, query_mass_bytes) &&
                 rank_device_taken((void **)&walk_device.answer, &walk_device.answer_room,
                                   (embed_word)(query_count + 1ULL) * EMBED_SIZEOF(RankSiftCounts)) &&
                 rank_device_taken((void **)&walk_device.answer_read, &walk_device.answer_read_room,
                                   (embed_word)(query_count + 1ULL)) &&
                 rank_device_taken((void **)&walk_device.lit, &walk_device.lit_room, (embed_word)(peak_total + 1ULL)) &&
                 rank_device_taken((void **)&walk_device.peak_low, &walk_device.peak_low_room, peak_mass_bytes) &&
                 rank_device_taken((void **)&walk_device.peak_high, &walk_device.peak_high_room, peak_mass_bytes) &&
                 rank_device_taken((void **)&walk_device.room, &walk_device.room_room, walk_room_bytes) &&
                 rank_device_taken((void **)&walk_device.found, &walk_device.found_room, pair_bytes) &&
                 rank_device_taken((void **)&walk_device.answer_at, &walk_device.answer_at_room, pair_bytes);
    walked = walked && platform_device_crossed_into(walk_device.facts, &facts, EMBED_SIZEOF(facts)) &&
             platform_device_crossed_into(walk_device.sets, s_rank_sift_sets,
                                          (embed_word)set_count * EMBED_SIZEOF(RankSiftSet)) &&
             platform_device_crossed_into(walk_device.query_low, query_low, (embed_word)query_count * limb_bytes) &&
             platform_device_crossed_into(walk_device.query_high, query_high, (embed_word)query_count * limb_bytes) &&
             platform_device_crossed_into(walk_device.answer, answer,
                                          (embed_word)query_count * EMBED_SIZEOF(RankSiftCounts)) &&
             platform_device_crossed_into(walk_device.answer_read, answer_read, (embed_word)query_count) &&
             platform_device_crossed_into(walk_device.lit, peak_lit, (embed_word)peak_total) &&
             platform_device_crossed_into(walk_device.peak_low, peak_low, (embed_word)peak_total * limb_bytes) &&
             platform_device_crossed_into(walk_device.peak_high, peak_high, (embed_word)peak_total * limb_bytes);
    RankSiftFormulaLaunch formula_launch = {walk_device.facts,
                                            walk_device.sets,
                                            set_count,
                                            walk_device.query_low,
                                            walk_device.query_high,
                                            walk_device.answer,
                                            walk_device.answer_read,
                                            pairs,
                                            limbs,
                                            walk_device.room,
                                            walk_device.found,
                                            walk_device.answer_at};
    walked =
        walked &&
        PLATFORM_DEVICE_LAUNCH(rank_sift_formula_kernel, RANK_SIFT_WALK_BLOCKS, RANK_SIFT_WALK_THREADS, 0u,
                               formula_launch) &&
        platform_device_waited() &&
        platform_device_crossed_out(found, walk_device.found, (embed_word)pairs * EMBED_SIZEOF(unsigned long long)) &&
        platform_device_crossed_out(answer_at, walk_device.answer_at,
                                    (embed_word)pairs * EMBED_SIZEOF(unsigned long long));
    // each query's count of formulas, and 1 where its answer is among them
    unsigned long long formula_total = 0ULL;
    for (unsigned long long each = 0ULL; walked && (each < query_count); each += 1ULL)
    {
        sift_count[each] = 0ULL;
        kept[each] = 0u;
        for (unsigned long long pair = each * set_count; pair < ((each + 1ULL) * set_count); pair += 1ULL)
        {
            formula_total += found[pair];
            sift_count[each] += found[pair];
            kept[each] = (unsigned char)(kept[each] | ((answer_at[pair] != ~0ULL) ? 1u : 0u));
        }
    }
    rank_cell_released(answer_at);
    rank_cell_released(found);
    const unsigned long long walk_microseconds = engine_clock_microseconds() - walk_started;
    if (!walked)
    {
        mmgr_line_put(&results->line, "  sift: the device refused a cell or a walk of the formulas");
        rank_line_end(results);
        rank_sift_walk_given(&walk_device);
        return 0;
    }
    rank_line_decimal(results, "  sift: pairs of a query and a set ", pairs);
    rank_line_decimal(results, ", formulas ", formula_total);
    rank_line_decimal(results, "; walked on the device in ", walk_microseconds);
    mmgr_line_put(&results->line, " us");
    rank_line_end(results);

    RankSiftLost lost;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lost, .bytes = EMBED_SIZEOF(lost), .val = 0);
    unsigned long long ranged = 0ULL;
    unsigned long long kept_count = 0ULL;
    unsigned int *const answer_mass = &mass_room[RANK_SIFT_WALK_MASSES * limbs];
    unsigned int *const answer_room = &answer_mass[limbs];
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int *const low = &query_low[each * limbs];
        const unsigned int *const high = &query_high[each * limbs];
        if (rank_mass_compare(low, high, limbs) > 0)
        {
            lost.outside += 1ULL;
            continue;
        }
        ranged += 1ULL;
        kept_count += kept[each] ? 1ULL : 0ULL;
        if (kept[each])
        {
            continue;
        }
        // the first reason that holds, in the sift's order
        const unsigned int found_set = answer_read[each] ? rank_sift_set_of(set_count, answer[each].mask) : 0u;
        int over = 0;
        for (unsigned int element = 0u;
             answer_read[each] && (found_set != RANK_SIFT_SETS_MAX) && (element < RANK_SIFT_ELEMENTS); element += 1u)
        {
            over = over || (answer[each].count[element] > s_rank_sift_sets[found_set].most[element]);
        }
        rank_mass_of(0LL, answer_mass, limbs);
        if (answer_read[each])
        {
            rank_sift_mass(&table, &answer[each], answer_mass, answer_room, limbs);
        }
        lost.unread += !answer_read[each] ? 1ULL : 0ULL;
        lost.no_set += (answer_read[each] && (found_set == RANK_SIFT_SETS_MAX)) ? 1ULL : 0ULL;
        lost.over_most += (answer_read[each] && (found_set != RANK_SIFT_SETS_MAX) && over) ? 1ULL : 0ULL;
        const int placed = answer_read[each] && (found_set != RANK_SIFT_SETS_MAX) && !over;
        const int inside =
            (rank_mass_compare(answer_mass, low, limbs) >= 0) && (rank_mass_compare(answer_mass, high, limbs) <= 0);
        lost.outside += (placed && !inside) ? 1ULL : 0ULL;
        lost.valence += (placed && inside) ? 1ULL : 0ULL;
    }
    rank_line_decimal(results, "  sift: queries ", query_count);
    rank_line_decimal(results, ", of a range ", ranged);
    rank_line_decimal(results, "; answer's formula kept ", kept_count);
    rank_line_decimal(results, "; lost: formula not read ", lost.unread);
    rank_line_decimal(results, ", no train set of its elements ", lost.no_set);
    rank_line_decimal(results, ", a count above its set's most ", lost.over_most);
    rank_line_decimal(results, ", outside the range ", lost.outside);
    rank_line_decimal(results, ", cut by valence ", lost.valence);
    rank_line_decimal(results, "; by ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us of the stage");
    rank_line_end(results);
    {
        // the counts of the queries of a range, and the room of their sort, cells that the block gives back
        unsigned long long *const spread =
            (unsigned long long *)rank_cell(ranged + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
        unsigned long long *const spread_room =
            (unsigned long long *)rank_cell(ranged + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
        if (rank_cells_refused(results))
        {
            return 0;
        }
        unsigned long long spread_count = 0ULL;
        for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
        {
            if (rank_mass_compare(&query_low[each * limbs], &query_high[each * limbs], limbs) <= 0)
            {
                spread[spread_count] = sift_count[each];
                spread_count += 1ULL;
            }
        }
        rank_sift_spread_line(results, "sift: formulas a query", spread, spread_room, spread_count);
        rank_cell_released(spread_room);
        rank_cell_released(spread);
    }

    // ---- candidates ----
    // The candidates of a query: each train formula inside its range whose counts the sift reads and that passes
    // valence. A train formula's set holds it within the set's most, and so these are the train formulas that the sift
    // holds. Each query's candidates go in the order of their sets, then of the train's formulas, each as its set times
    // 2^32 plus its number. From here a query's count is its candidates', and it is kept where its answer is one
    const unsigned long long formula_count = run->formula_count;
    unsigned long long inside_total = 0ULL;
    unsigned long long inside_most = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        inside_total += run->inside_count[each];
        inside_most = (run->inside_count[each] > inside_most) ? run->inside_count[each] : inside_most;
    }
    RankSiftCounts *const train_counts =
        (RankSiftCounts *)rank_cell(formula_count + 1ULL, EMBED_SIZEOF(RankSiftCounts), 1);
    unsigned int *const train_set = (unsigned int *)rank_cell(formula_count + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const candidate_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const candidate_key =
        (unsigned long long *)rank_cell(inside_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const candidate_room =
        (unsigned long long *)rank_cell(inside_most + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const candidate_answer =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    RankSiftValences valences;
    rank_sift_valences_read(&valences);
    for (unsigned long long formula = 0ULL; formula < formula_count; formula += 1ULL)
    {
        long long count[RANK_SIFT_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
        const int read = rank_sift_counts_added(&table, &run->formula[formula], 1LL, count) &&
                         rank_sift_counts_of(count, &train_counts[formula]);
        train_set[formula] = (read && rank_sift_valence_passed(&train_counts[formula], &valences))
                                 ? rank_sift_set_of(set_count, train_counts[formula].mask)
                                 : RANK_SIFT_SETS_MAX;
    }
    unsigned long long candidate_total = 0ULL;
    unsigned long long candidates_kept = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        candidate_first[each] = candidate_total;
        candidate_answer[each] = ~0ULL;
        unsigned long long *const key = &candidate_key[candidate_total];
        unsigned long long held = 0ULL;
        for (unsigned long long at = 0ULL; at < run->inside_count[each]; at += 1ULL)
        {
            const unsigned int formula = run->inside[run->inside_first[each] + at];
            if (train_set[formula] != RANK_SIFT_SETS_MAX)
            {
                key[held] = ((unsigned long long)train_set[formula] << 32u) | formula;
                held += 1ULL;
            }
        }
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = key, .bytes = EMBED_SIZEOF(unsigned long long),
                   .scratch = candidate_room, .count = held, .order = rank_sift_key_order);
        for (unsigned long long at = 0ULL; answer_read[each] && (at < held); at += 1ULL)
        {
            const unsigned long long formula = key[at] & 0xFFFFFFFFULL;
            candidate_answer[each] =
                rank_sift_counts_equal(&train_counts[formula], &answer[each]) ? at : candidate_answer[each];
        }
        sift_count[each] = held;
        kept[each] = (unsigned char)(candidate_answer[each] != ~0ULL);
        candidates_kept += kept[each] ? 1ULL : 0ULL;
        candidate_total += held;
    }
    candidate_first[query_count] = candidate_total;
    rank_line_decimal(results, "  candidates: train formulas inside a range ", inside_total);
    rank_line_decimal(results, ", of the sift ", candidate_total);
    rank_line_decimal(results, "; queries whose answer is a candidate ", candidates_kept);
    rank_line_end(results);

    // ---- pick ----
    // Each kept query's formulas, one group each, and the group of its explained peaks. The answer's group
    unsigned long long group_total = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        group_total += kept[each] ? sift_count[each] : 0ULL;
    }
    unsigned long long *const query_group_first =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const group_first =
        (unsigned long long *)rank_cell(group_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const group_count =
        (unsigned long long *)rank_cell(group_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const answer_group =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const tree_count =
        (unsigned long long *)rank_cell(group_total + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    // The explained peaks grow by the walk and outlast it: a text on the movable tier
    PlatformText entries;
    platform_text_begun(&entries, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    // The pick on the device, one query at a time. The most formulas and peaks of a kept query bound the cells of a
    // query. The fragments and the trees take what the device has free past them
    RankSiftCover cover;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cover, .bytes = EMBED_SIZEOF(cover), .val = 0);
    cover.ok = 1;
    unsigned long long formulas_most = 0ULL;
    unsigned long long peaks_most = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned long long peaks = peak_first[each + 1ULL] - peak_first[each];
        formulas_most = (kept[each] && (sift_count[each] > formulas_most)) ? sift_count[each] : formulas_most;
        peaks_most = (kept[each] && (peaks > peaks_most)) ? peaks : peaks_most;
    }
    const unsigned long long items_most = formulas_most * peaks_most;
    const unsigned long long formulas_room = formulas_most + 1ULL;
    unsigned long long *const fragment_count_host =
        (unsigned long long *)rank_cell(items_most + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const fragment_first_host =
        (unsigned long long *)rank_cell(items_most + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned int *const entries_host = (unsigned int *)rank_cell(items_most + 1ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const counts_host = (unsigned int *)rank_cell(4ULL * formulas_room, EMBED_SIZEOF(unsigned int), 1);
    RankSiftCounts *const formula_host = (RankSiftCounts *)rank_cell(formulas_room, EMBED_SIZEOF(RankSiftCounts), 1);
    if (rank_cells_refused(results))
    {
        rank_sift_walk_given(&walk_device);
        return 0;
    }
    const embed_word items_bytes = (embed_word)(items_most + 1ULL) * EMBED_SIZEOF(unsigned long long);
    const embed_word entry_bytes = (embed_word)(items_most + 1ULL) * EMBED_SIZEOF(unsigned int);
    const embed_word counts_bytes = (embed_word)(4ULL * formulas_room) * EMBED_SIZEOF(unsigned int);
    cover.ok = rank_device_taken((void **)&walk_device.formula, &walk_device.formula_room,
                                 (embed_word)formulas_room * EMBED_SIZEOF(RankSiftCounts)) &&
               rank_device_taken((void **)&walk_device.fragment_count, &walk_device.fragment_count_room, items_bytes) &&
               rank_device_taken((void **)&walk_device.fragment_first, &walk_device.fragment_first_room, items_bytes) &&
               rank_device_taken((void **)&walk_device.entries, &walk_device.entries_room, entry_bytes) &&
               rank_device_taken((void **)&walk_device.counts, &walk_device.counts_room, counts_bytes);
    // half of the free bytes to the fragments of a query, and a quarter to the trees of the blocks
    unsigned long long free_bytes = 0ULL;
    cover.ok = cover.ok && platform_device_free_read(&free_bytes);
    const unsigned long long fragment_capacity = (free_bytes / 2ULL) / EMBED_SIZEOF(RankSiftCounts);
    const unsigned long long tree_bytes = free_bytes / 4ULL;
    cover.ok = cover.ok &&
               rank_device_taken((void **)&walk_device.fragment, &walk_device.fragment_room,
                                 (embed_word)(fragment_capacity * EMBED_SIZEOF(RankSiftCounts))) &&
               rank_device_taken((void **)&walk_device.tree, &walk_device.tree_room, (embed_word)tree_bytes);
    if (!cover.ok)
    {
        mmgr_line_put(&results->line, "  pick: the device refused a cell of the cover");
        rank_line_end(results);
    }
    const unsigned int *const read_host = counts_host;
    const unsigned int *const explained_host = &counts_host[formulas_room];
    const unsigned int *const held_host = &counts_host[2ULL * formulas_room];
    const unsigned int *const chained_host = &counts_host[3ULL * formulas_room];
    unsigned long long fragments_most = 0ULL;
    unsigned long long cover_microseconds = 0ULL;
    long long term[RANK_SIFT_ELEMENTS];
    for (unsigned long long each = 0ULL; cover.ok && (each < query_count); each += 1ULL)
    {
        query_group_first[each] = cover.group_at;
        answer_group[each] = ~0ULL;
        if (!kept[each])
        {
            continue;
        }
        const unsigned long long started_query = engine_clock_microseconds();
        const CasmiAdduct *const adduct = &run->adduct[run->query_adduct[each]];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = term, .bytes = EMBED_SIZEOF(term), .val = 0);
        const int terms_read = rank_sift_counts_added(&table, &adduct->terms, 1LL, term);
        const unsigned long long peaks = peak_first[each + 1ULL] - peak_first[each];
        // the query's candidates, in the order of their keys
        const unsigned long long *const key = &candidate_key[candidate_first[each]];
        // the formulas of a query are at most formulas_most, below 2^32 as the window stage counts them
        const unsigned int formulas = (unsigned int)sift_count[each];
        for (unsigned int at = 0u; at < formulas; at += 1u)
        {
            formula_host[at] = train_counts[key[at] & 0xFFFFFFFFULL];
        }
        const unsigned long long items = (unsigned long long)formulas * peaks;

        // each pair of a formula and a peak counted, the places summed on the host, then each pair's fragments put
        RankSiftFragmentLaunch fragment_launch;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &fragment_launch, .bytes = EMBED_SIZEOF(fragment_launch), .val = 0);
        fragment_launch.facts = walk_device.facts;
        fragment_launch.formula = walk_device.formula;
        fragment_launch.formulas = formulas;
        fragment_launch.molecules = adduct->molecules;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = fragment_launch.term, .src = term, .bytes = EMBED_SIZEOF(term));
        fragment_launch.terms_read = terms_read;
        fragment_launch.lit = walk_device.lit;
        fragment_launch.peak_low = walk_device.peak_low;
        fragment_launch.peak_high = walk_device.peak_high;
        fragment_launch.peak_first = peak_first[each];
        fragment_launch.peaks = peaks;
        fragment_launch.limbs = limbs;
        fragment_launch.room = walk_device.room;
        fragment_launch.count = walk_device.fragment_count;
        fragment_launch.out = walk_device.fragment;
        const unsigned long long wanted = (items + (RANK_SIFT_WALK_THREADS - 1u)) / RANK_SIFT_WALK_THREADS;
        // the blocks are at most RANK_SIFT_WALK_BLOCKS, which an unsigned int holds
        const unsigned int walk_blocks =
            (unsigned int)((wanted < RANK_SIFT_WALK_BLOCKS) ? wanted : RANK_SIFT_WALK_BLOCKS);
        cover.ok =
            platform_device_crossed_into(walk_device.formula, formula_host,
                                         (embed_word)formulas * EMBED_SIZEOF(RankSiftCounts)) &&
            ((items == 0ULL) || (PLATFORM_DEVICE_LAUNCH(rank_sift_fragment_kernel, walk_blocks, RANK_SIFT_WALK_THREADS,
                                                        0u, fragment_launch) &&
                                 platform_device_waited() &&
                                 platform_device_crossed_out(fragment_count_host, walk_device.fragment_count,
                                                             (embed_word)items * EMBED_SIZEOF(unsigned long long))));
        unsigned long long fragment_total = 0ULL;
        for (unsigned long long item = 0ULL; cover.ok && (item < items); item += 1ULL)
        {
            fragment_first_host[item] = fragment_total;
            fragment_total += fragment_count_host[item];
        }
        fragment_first_host[items] = fragment_total;
        unsigned long long formula_most = 0ULL;
        for (unsigned int formula = 0u; formula < formulas; formula += 1u)
        {
            const unsigned long long held =
                fragment_first_host[(formula + 1ULL) * peaks] - fragment_first_host[formula * peaks];
            formula_most = (held > formula_most) ? held : formula_most;
        }
        fragments_most = (formula_most > fragments_most) ? formula_most : fragments_most;
        const unsigned long long tree_room = formula_most + 1ULL;
        const unsigned long long trees = tree_bytes / (tree_room * EMBED_SIZEOF(unsigned int));
        const unsigned int cover_blocks = (unsigned int)((trees < formulas) ? trees : formulas);
        const unsigned int blocks = (cover_blocks < RANK_SIFT_COVER_BLOCKS) ? cover_blocks : RANK_SIFT_COVER_BLOCKS;
        if (cover.ok && ((fragment_total > fragment_capacity) || (fragment_total >= (1ULL << 32u)) || (blocks == 0u)))
        {
            rank_line_decimal(results, "  pick: query ", each);
            rank_line_decimal(results, " has ", fragment_total);
            rank_line_decimal(results, " fragments, past the device's ", fragment_capacity);
            mmgr_line_put(&results->line, " or 2^32, or a tree passes the free bytes");
            rank_line_end(results);
            cover.ok = 0;
        }
        fragment_launch.first = walk_device.fragment_first;
        cover.ok = cover.ok &&
                   platform_device_crossed_into(walk_device.fragment_first, fragment_first_host,
                                                (embed_word)(items + 1ULL) * EMBED_SIZEOF(unsigned long long)) &&
                   ((items == 0ULL) || (PLATFORM_DEVICE_LAUNCH(rank_sift_fragment_kernel, walk_blocks,
                                                               RANK_SIFT_WALK_THREADS, 0u, fragment_launch) &&
                                        platform_device_waited()));

        // the cover of the query's formulas
        RankSiftCoverLaunch cover_launch;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &cover_launch, .bytes = EMBED_SIZEOF(cover_launch), .val = 0);
        cover_launch.facts = walk_device.facts;
        cover_launch.formula = walk_device.formula;
        cover_launch.formulas = formulas;
        cover_launch.molecules = adduct->molecules;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = cover_launch.term, .src = term, .bytes = EMBED_SIZEOF(term));
        cover_launch.terms_read = terms_read;
        cover_launch.fragment = walk_device.fragment;
        cover_launch.fragment_first = walk_device.fragment_first;
        cover_launch.peaks = peaks;
        cover_launch.peak_first = peak_first[each];
        cover_launch.tree = walk_device.tree;
        cover_launch.tree_room = tree_room;
        cover_launch.entries = walk_device.entries;
        cover_launch.read = walk_device.counts;
        cover_launch.explained = &walk_device.counts[formulas_room];
        cover_launch.held = &walk_device.counts[2ULL * formulas_room];
        cover_launch.chained = &walk_device.counts[3ULL * formulas_room];
        cover.ok = cover.ok &&
                   PLATFORM_DEVICE_LAUNCH(rank_sift_cover_kernel, blocks, RANK_SIFT_COVER_THREADS, 0u, cover_launch) &&
                   platform_device_waited() &&
                   platform_device_crossed_out(counts_host, walk_device.counts, counts_bytes) &&
                   platform_device_crossed_out(entries_host, walk_device.entries,
                                               (embed_word)items * EMBED_SIZEOF(unsigned int));
        cover_microseconds += engine_clock_microseconds() - started_query;

        // each formula's group, in the order of the candidates
        for (unsigned long long formula = 0ULL; cover.ok && (formula < formulas); formula += 1ULL)
        {
            const unsigned long long group = cover.group_at;
            group_first[group] = cover.entry_used;
            group_count[group] = 0ULL;
            answer_group[each] = (formula == candidate_answer[each]) ? group : answer_group[each];
            cover.group_at += 1ULL;
            if (read_host[formula] == 0u)
            {
                cover.parent_refused += 1ULL;
                continue;
            }
            tree_count[group] = held_host[formula];
            cover.tree_used += held_host[formula];
            cover.chained += chained_host[formula];
            const embed_word bytes = (embed_word)explained_host[formula] * EMBED_SIZEOF(unsigned int);
            // Explicit cast reads the peak numbers as the bytes of the text
            cover.ok = mmgr_line_put_n(&entries.line, (const char *)&entries_host[formula * peaks], bytes) == bytes;
            cover.entry_used += cover.ok ? explained_host[formula] : 0ULL;
            group_count[group] = cover.ok ? explained_host[formula] : 0ULL;
        }
    }
    rank_sift_walk_given(&walk_device);
    void *const cover_host[] = {formula_host,        counts_host,      entries_host,   fragment_first_host,
                                fragment_count_host, candidate_answer, candidate_room, candidate_key,
                                candidate_first,     train_set,        train_counts};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(cover_host) / EMBED_SIZEOF(cover_host[0]));
         cell += 1u)
    {
        rank_cell_released(cover_host[cell]);
    }
    query_group_first[query_count] = cover.group_at;
    ok = cover.ok && mmgr_line_ok(&entries.line) && (cover.group_at == group_total);
    // Explicit cast reads the bytes of the text's copy as the peak numbers that the walk put
    const unsigned int *const entry = ok ? (const unsigned int *)platform_text_bytes(&entries) : EMBED_NULL;
    if (!ok || (entry == EMBED_NULL))
    {
        mmgr_line_put(&results->line, "  pick: the explained peaks passed RANK_LIST_BYTES, the pool refused their "
                                      "text, or the walk gave another count of formulas");
        rank_line_end(results);
        return 0;
    }
    rank_line_decimal(results, "  pick: formulas ", group_total);
    rank_line_decimal(results, ", explained peaks ", cover.entry_used);
    rank_line_decimal(results, ", ions whose formula is below 0 or not read ", cover.parent_refused);
    rank_line_decimal(results, "; the most formulas of a query ", formulas_most);
    rank_line_decimal(results, ", fragments of a formula ", fragments_most);
    rank_line_decimal(results, "; fragments and cover on the device ", cover_microseconds);
    rank_line_decimal(results, " us; by ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us of the stage");
    rank_line_end(results);

    // The tree reads each query's peaks from the heaviest: the queries whose lit peaks' low ends do not rise
    unsigned long long falling = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        const unsigned int *last = EMBED_NULL;
        int rising = 1;
        for (unsigned long long named = peak_first[each]; named < peak_first[each + 1ULL]; named += 1ULL)
        {
            if (!peak_lit[named] || (rank_mass_compare(&peak_low[named * limbs], &peak_high[named * limbs], limbs) > 0))
            {
                continue;
            }
            rising = rising && ((last == EMBED_NULL) || (rank_mass_compare(last, &peak_low[named * limbs], limbs) < 0));
            last = &peak_low[named * limbs];
        }
        falling += rising ? 0ULL : 1ULL;
    }
    rank_line_decimal(results, "  tree: peaks of the trees ", cover.tree_used);
    rank_line_decimal(results, ", fragments joined through a heavier fragment and not from the ion ", cover.chained);
    rank_line_decimal(results, "; queries whose peaks do not rise ", falling);
    rank_line_end(results);
    sim_check(results, falling == 0ULL, "each query's lit peaks rise in mass");
    rank_sift_count_places(results, "pick by the count of explained peaks", query_count, kept, answer_group,
                           query_group_first, group_count);
    rank_sift_count_places(results, "tree by the count of its peaks", query_count, kept, answer_group,
                           query_group_first, tree_count);

    // each query peak's intensity on the device, then each formula's sum of its explained intensities
    unsigned long long pick_microseconds = 0ULL;
    RankField intensity_field = {0u, 0u};
    unsigned int intensity_out_limbs = 0u;
    unsigned int *const intensities =
        rank_sift_intensities(results, run, peak_first, &intensity_field, &intensity_out_limbs, &pick_microseconds);
    ok = intensities != EMBED_NULL;
    // The sums outlast the call that makes them, in a text on the movable tier, read through its copy.
    // Explicit cast reads the bytes of the copy as the records of the sums
    PlatformText sum_text;
    platform_text_begun(&sum_text, RANK_LIST_BYTES, platform_place_g_program_owner, PLATFORM_TIER_MOVABLE);
    RankField sum_field = {0u, 0u};
    unsigned int sum_limbs = 0u;
    const RankGroups groups = {group_first, group_count, entry, group_total};
    ok = ok && rank_group_sum(results, "explained", intensity_field, intensity_out_limbs, intensities, peak_total,
                              &groups, &sum_text, &sum_field, &sum_limbs, &pick_microseconds);
    const unsigned int *const sums = ok ? (const unsigned int *)platform_text_bytes(&sum_text) : EMBED_NULL;
    if (!ok || (sums == EMBED_NULL))
    {
        return 0;
    }

    // each formula's sum against its query's answer's sum: COMPARE(formula, answer)
    RankMachine order;
    if (!rank_value_order_position(results, sum_field, sum_limbs, &order))
    {
        return 0;
    }
    const unsigned int order_limbs = order.layout.out_limbs;
    unsigned int *const order_index =
        (unsigned int *)rank_cell((2ULL * group_total) + 2ULL, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const signs =
        (unsigned int *)rank_cell((group_total + 1ULL) * order_limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned long long *const places =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    unsigned long long *const places_room =
        (unsigned long long *)rank_cell(query_count + 1ULL, EMBED_SIZEOF(unsigned long long), 1);
    if (rank_cells_refused(results))
    {
        rank_machine_release(&order);
        return 0;
    }
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        for (unsigned long long group = query_group_first[each]; group < query_group_first[each + 1ULL]; group += 1ULL)
        {
            // group numbers are below the count of formulas, which the walk bounds below 2^32
            order_index[2ULL * group] = (unsigned int)group;
            order_index[(2ULL * group) + 1ULL] = (unsigned int)answer_group[each];
        }
    }
    const unsigned int *const order_in[ENGINE_RECORD_MEMBERS_MAX] = {sums, sums, EMBED_NULL};
    const unsigned long long order_bodies[ENGINE_RECORD_MEMBERS_MAX] = {group_total + 1ULL, group_total + 1ULL, 0ULL};
    ok = rank_sweep(results, "pick", &order, order_in, order_bodies, order_index, group_total, signs,
                    &pick_microseconds);
    const RankField sign_field = rank_output(&order, 0u);
    rank_machine_release(&order);
    if (!ok)
    {
        return 0;
    }
    // The answer's place: the formulas whose sum is not below its own, ties counted against it. The mean reciprocal
    // place and that of a random place among the same count, each in units of 10^-12, floored
    unsigned long long scored = 0ULL;
    unsigned long long first = 0ULL;
    unsigned long long listed = 0ULL;
    unsigned long long reciprocal = 0ULL;
    unsigned long long chance = 0ULL;
    for (unsigned long long each = 0ULL; each < query_count; each += 1ULL)
    {
        if (!kept[each] || (answer_group[each] == ~0ULL))
        {
            continue;
        }
        unsigned long long place = 0ULL;
        for (unsigned long long group = query_group_first[each]; group < query_group_first[each + 1ULL]; group += 1ULL)
        {
            place += (rank_field_sign(&signs[group * order_limbs], sign_field) >= 0) ? 1ULL : 0ULL;
        }
        const unsigned long long count = query_group_first[each + 1ULL] - query_group_first[each];
        unsigned long long harmonic = 0ULL;
        for (unsigned long long at = 1ULL; at <= count; at += 1ULL)
        {
            harmonic += RANK_SIFT_PICO / at;
        }
        places[scored] = place;
        scored += 1ULL;
        first += (place == 1ULL) ? 1ULL : 0ULL;
        listed += (place <= 25ULL) ? 1ULL : 0ULL;
        reciprocal += RANK_SIFT_PICO / place;
        chance += harmonic / count;
    }
    const unsigned long long per_million = RANK_SIFT_PICO / 1000000ULL;
    rank_line_decimal(results, "  pick: queries ", scored);
    rank_line_decimal(results, "; answer first ", first);
    rank_line_decimal(results, ", in the first 25 ", listed);
    rank_line_decimal(results, "; mean reciprocal place ",
                      (scored != 0ULL) ? (reciprocal / (scored * per_million)) : 0ULL);
    rank_line_decimal(results, " ppm, at a random place ", (scored != 0ULL) ? (chance / (scored * per_million)) : 0ULL);
    rank_line_decimal(results, " ppm; device ", pick_microseconds);
    rank_line_decimal(results, " us, ended at ", engine_clock_microseconds() - started);
    mmgr_line_put(&results->line, " us of the stage");
    rank_line_end(results);
    rank_sift_spread_line(results, "pick: answer's place", places, places_room, scored);

    // the stage's cells given back, the newest first; each text's copy goes back with its end
    rank_cell_released(places_room);
    rank_cell_released(places);
    rank_cell_released(signs);
    rank_cell_released(order_index);
    platform_text_ended(&sum_text);
    rank_cell_released(intensities);
    platform_text_ended(&entries);
    void *const stage_cells[] = {tree_count, answer_group, group_count,    group_first,   query_group_first, kept,
                                 sift_count, mass_room,    precursor_high, precursor_low, peak_lit,          peak_high,
                                 peak_low,   query_high,   query_low,      peak_first,    answer_read,       answer};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(stage_cells) / EMBED_SIZEOF(stage_cells[0]));
         cell += 1u)
    {
        rank_cell_released(stage_cells[cell]);
    }
    return 1;
}
