// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Proves the reversible lookup edges sandwiched between tower floors: a lift that applies permutation
// edges between its floors and a lower that replays their inverses in reverse rebuilds the lanes
// exactly, the edges actually change the crystal, and a table that is not a permutation errors.

#include "platform/platform.h"
#include "../../../../../../../src/cu/engine/analysis/tower/tower.h"

#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

#define EDGE_BITS 8u
#define EDGE_SIZE 256u

// A Bennett edge splits its low bits into an x field (the argument) and a y field above it (the carrier).
#define BENNETT_X_BITS 8u
#define BENNETT_Y_BITS 8u
#define BENNETT_BITS (BENNETT_X_BITS + BENNETT_Y_BITS)
#define BENNETT_SIZE (1u << BENNETT_BITS)
#define BENNETT_FIELD 0xFFu
#define BENNETT_TRIALS 64u

// 1 x 8 x 8 x 8 halves three times to a single coefficient, the collapsed floor
#define TOWER_TEST_COLLAPSED 3u

static int s_checks = 0;
static int s_failed = 0;

static void check(const char *name, int ok)
{
    s_checks += 1;
    if (ok == 0)
    {
        s_failed += 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL ");
            mmgr_line_put(output_line, name);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ok   ");
        mmgr_line_put(output_line, name);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// an affine map on the byte alphabet is a permutation when the multiplier is odd (coprime to 256)
static void tower_test_affine(unsigned int *table, unsigned int multiplier, unsigned int addend)
{
    for (unsigned int index = 0u; index < EDGE_SIZE; index += 1u)
    {
        table[index] = ((multiplier * index) + addend) & 0xFFu;
    }
}

static void tower_test_lanes(unsigned short *lanes, unsigned long long count, unsigned long long seed)
{
    unsigned long long state = seed;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        state = (state * 6364136223846793005ULL) + 1442695040888963407ULL;
        lanes[index] = (unsigned short)((state >> 33) & 0xFFFFu);
    }
}

// |x| of the 8-bit two's complement field; |-128| is 128, which the 8-bit carrier still represents
static unsigned int tower_test_absolute(unsigned int x)
{
    return (x < 128u) ? x : (256u - x);
}

static unsigned int tower_test_compare(unsigned int x)
{
    return (x >= 100u) ? 1u : 0u;
}

// The Bennett embedding of f: (x, y) -> (x, y xor f(x)). It is a permutation of the pair for any f, lossy or
// not, since y comes back as the carrier xor f(x). The price is the carrier's width.
static void tower_test_bennett(unsigned int *table, unsigned int (*function)(unsigned int))
{
    for (unsigned int carrier = 0u; carrier <= BENNETT_FIELD; carrier += 1u)
    {
        for (unsigned int argument = 0u; argument <= BENNETT_FIELD; argument += 1u)
        {
            const unsigned int image = carrier ^ (function(argument) & BENNETT_FIELD);
            table[(carrier << BENNETT_X_BITS) | argument] = (image << BENNETT_X_BITS) | argument;
        }
    }
}

// f(x) reads out of the edged word: x is preserved, the carrier moved by exactly f(x), the high bits passed through
static int tower_test_readout(int plain, int edged, unsigned int (*function)(unsigned int))
{
    // a coefficient's two's complement bits, read as a word
    const unsigned int before = (unsigned int)plain;
    const unsigned int after = (unsigned int)edged;
    const unsigned int argument = before & BENNETT_FIELD;
    const int argument_preserved = (after & BENNETT_FIELD) == argument;
    const int carrier_moved =
        (((after ^ before) >> BENNETT_X_BITS) & BENNETT_FIELD) == (function(argument) & BENNETT_FIELD);
    const int high_preserved = (after >> BENNETT_BITS) == (before >> BENNETT_BITS);
    return argument_preserved && carrier_moved && high_preserved;
}

struct TowerRig
{
    unsigned short *device_lanes;
    unsigned short *host;
    unsigned long long extent[4];
    unsigned long long lanes;
};

// lift with the given edges, optionally copy the collapsed crystal, then lower with the same edges
static long tower_test_trip(const TowerRig *rig, const TowerEdge *edges, unsigned int edge_count,
                            unsigned long long *mismatches, int *rebuilt_ok, int *crystal)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int *coefficients = EMBED_NULL;
    unsigned int *scratch = EMBED_NULL;
    unsigned int floors = 0u;
    TowerLiftRequest lift;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = EMBED_SIZEOF(lift), .val = 0);
    lift.device_lanes = rig->device_lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = rig->extent, .bytes = EMBED_SIZEOF(lift.extent));
    lift.coefficients = &coefficients;
    lift.scratch = &scratch;
    lift.floors = &floors;
    lift.edges = edges;
    lift.edge_count = edge_count;
    lift.error = &error;
    const long lifted = tower_lift(&lift);
    if (lifted != 0L)
    {
        return lifted;
    }
    if (crystal != EMBED_NULL)
    {
        (void)platform_device_crossed_out(crystal, coefficients, (embed_word)rig->lanes * EMBED_SIZEOF(int));
    }
    unsigned short *const rebuilt = (unsigned short *)platform_cell_taken(
        (embed_word)rig->lanes * EMBED_SIZEOF(unsigned short), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const unsigned short *device_rebuilt = EMBED_NULL;
    unsigned long long miss = 1ULL;
    TowerLowerRequest lower;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = EMBED_SIZEOF(lower), .val = 0);
    lower.device_lanes = rig->device_lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = rig->extent, .bytes = EMBED_SIZEOF(lower.extent));
    lower.mismatches = &miss;
    lower.device_rebuilt = &device_rebuilt;
    lower.rebuilt = rebuilt;
    lower.edges = edges;
    lower.edge_count = edge_count;
    lower.error = &error;
    const long lowered = tower_lower(&lower);
    if (lowered != 0L)
    {
        platform_cell_released(rebuilt, platform_place_g_program_owner);
        return lowered;
    }
    *mismatches = miss;
    int same = 1;
    for (unsigned long long index = 0ULL; index < rig->lanes; index += 1ULL)
    {
        if (rebuilt[index] != rig->host[index])
        {
            same = 0;
        }
    }
    *rebuilt_ok = same;
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    return 0L;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    TowerRig rig;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &rig, .bytes = EMBED_SIZEOF(rig), .val = 0);
    rig.extent[0] = 1ULL;
    rig.extent[1] = 8ULL;
    rig.extent[2] = 8ULL;
    rig.extent[3] = 8ULL;
    rig.lanes = rig.extent[0] * rig.extent[1] * rig.extent[2] * rig.extent[3];
    rig.host = (unsigned short *)platform_cell_taken((embed_word)rig.lanes * EMBED_SIZEOF(unsigned short),
                                                     platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    tower_test_lanes(rig.host, rig.lanes, 0x0123456789ABCDEFULL);
    int devices = 0;
    if ((!platform_device_counted(&devices)) || (devices < 1))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  FAIL a device answers\n");
        platform_line_out_ended();
        return 1;
    }
    if (!platform_device_room_taken((embed_word)rig.lanes * EMBED_SIZEOF(unsigned short),
                                    platform_place_g_program_owner, 1, (void **)&rig.device_lanes))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL could not allocate the device lanes");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    (void)platform_device_crossed_into(rig.device_lanes, rig.host,
                                       (embed_word)rig.lanes * EMBED_SIZEOF(unsigned short));
    // the tower's pool and edge table, taken once for the lattice and the widest edge before the trips run
    EngineError reserve_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reserve_error, .bytes = EMBED_SIZEOF(reserve_error), .val = 0);
    const unsigned int widest_edge = (EDGE_BITS > BENNETT_BITS) ? (1u << EDGE_BITS) : (1u << BENNETT_BITS);
    check("the tower reserves its cells once, for the widest edge",
          tower_reserve(rig.lanes, widest_edge, &reserve_error));

    unsigned int affine_a[EDGE_SIZE];
    unsigned int affine_b[EDGE_SIZE];
    unsigned int affine_c[EDGE_SIZE];
    tower_test_affine(affine_a, 7u, 3u);
    tower_test_affine(affine_b, 11u, 5u);
    tower_test_affine(affine_c, 5u, 1u);

    unsigned long long mismatches = 1ULL;
    int rebuilt_ok = 0;

    // the plain tower still round-trips with no edges at all
    long trip = tower_test_trip(&rig, EMBED_NULL, 0u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("baseline lift/lower returns", trip == 0L);
    check("baseline no mismatches", mismatches == 0ULL);
    check("baseline rebuilt matches lanes", rebuilt_ok != 0);

    // one non-involution edge on the second floor round-trips only if lower replays its inverse
    TowerEdge one;
    one.floor = 1u;
    one.index_bits = EDGE_BITS;
    one.forward = affine_a;
    trip = tower_test_trip(&rig, &one, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("single edge lift/lower returns", trip == 0L);
    check("single edge no mismatches", mismatches == 0ULL);
    check("single edge rebuilt matches lanes", rebuilt_ok != 0);

    // the edge must actually change the collapsed crystal, or it is doing nothing
    int *const plain = (int *)platform_cell_taken((embed_word)rig.lanes * EMBED_SIZEOF(int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const edged = (int *)platform_cell_taken((embed_word)rig.lanes * EMBED_SIZEOF(int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    tower_test_trip(&rig, EMBED_NULL, 0u, &mismatches, &rebuilt_ok, plain);
    tower_test_trip(&rig, &one, 1u, &mismatches, &rebuilt_ok, edged);
    int differ = 0;
    for (unsigned long long index = 0ULL; index < rig.lanes; index += 1ULL)
    {
        if (plain[index] != edged[index])
        {
            differ += 1;
        }
    }
    check("edge changes the crystal", differ > 0);
    platform_cell_released(plain, platform_place_g_program_owner);
    platform_cell_released(edged, platform_place_g_program_owner);

    // two edges stacked on one floor plus one on another: the reverse-order inverse must unwind the stack
    TowerEdge stack[3];
    stack[0].floor = 0u;
    stack[0].index_bits = EDGE_BITS;
    stack[0].forward = affine_c;
    stack[1].floor = 2u;
    stack[1].index_bits = EDGE_BITS;
    stack[1].forward = affine_a;
    stack[2].floor = 2u;
    stack[2].index_bits = EDGE_BITS;
    stack[2].forward = affine_b;
    trip = tower_test_trip(&rig, stack, 3u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("stacked edges lift/lower returns", trip == 0L);
    check("stacked edges no mismatches", mismatches == 0ULL);
    check("stacked edges rebuilt matches lanes", rebuilt_ok != 0);

    // edges on every floor, including the fully collapsed floor place
    TowerEdge spread[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        spread[at].floor = at;
        spread[at].index_bits = EDGE_BITS;
        spread[at].forward = (at & 1u) ? affine_b : affine_a;
    }
    trip = tower_test_trip(&rig, spread, 4u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("every floor lift/lower returns", trip == 0L);
    check("every floor no mismatches", mismatches == 0ULL);
    check("every floor rebuilt matches lanes", rebuilt_ok != 0);

    // a table that repeats a value is not a permutation and errors, changing no state
    unsigned int broken[EDGE_SIZE];
    tower_test_affine(broken, 7u, 0u);
    broken[1] = broken[0];
    TowerEdge bad;
    bad.floor = 1u;
    bad.index_bits = EDGE_BITS;
    bad.forward = broken;
    trip = tower_test_trip(&rig, &bad, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("non-permutation errored", trip != 0L);

    // index_bits out of range errors on both ends
    TowerEdge zero_bits;
    zero_bits.floor = 1u;
    zero_bits.index_bits = 0u;
    zero_bits.forward = affine_a;
    trip = tower_test_trip(&rig, &zero_bits, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("zero index_bits errored", trip != 0L);

    TowerEdge wide_bits;
    wide_bits.floor = 1u;
    wide_bits.index_bits = TOWER_EDGE_INDEX_BITS_MAX + 1u;
    wide_bits.forward = affine_a;
    trip = tower_test_trip(&rig, &wide_bits, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("oversize index_bits errored", trip != 0L);

    // a floor place past the collapsed floor errors
    TowerEdge far;
    far.floor = 50u;
    far.index_bits = EDGE_BITS;
    far.forward = affine_a;
    trip = tower_test_trip(&rig, &far, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("out-of-range floor errored", trip != 0L);

    // after all the errors, a clean edge still round-trips: the errors left no state behind
    trip = tower_test_trip(&rig, &one, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("clean edge after errors returns", trip == 0L);
    check("clean edge after errors no mismatches", mismatches == 0ULL);
    check("clean edge after errors rebuilt matches lanes", rebuilt_ok != 0);

    // Bennett edges: a lossy function carried as a permutation of the widened pair (x, y) -> (x, y xor f(x))
    unsigned int *const absolute = (unsigned int *)platform_cell_taken(
        (embed_word)BENNETT_SIZE * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const compare = (unsigned int *)platform_cell_taken(
        (embed_word)BENNETT_SIZE * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const bare = (unsigned int *)platform_cell_taken(
        (embed_word)BENNETT_SIZE * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const plain_crystal = (int *)platform_cell_taken((embed_word)rig.lanes * EMBED_SIZEOF(int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int *const edged_crystal = (int *)platform_cell_taken((embed_word)rig.lanes * EMBED_SIZEOF(int),
                                                          platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    tower_test_bennett(absolute, tower_test_absolute);
    tower_test_bennett(compare, tower_test_compare);
    unsigned int exact_trips = 0u;
    unsigned int readouts = 0u;
    unsigned int untouched = 0u;
    for (unsigned int trial = 0u; trial < BENNETT_TRIALS; trial += 1u)
    {
        tower_test_lanes(rig.host, rig.lanes, 0x0123456789ABCDEFULL + (0x9E3779B97F4A7C15ULL * (trial + 1u)));
        (void)platform_device_crossed_into(rig.device_lanes, rig.host,
                                           (embed_word)rig.lanes * EMBED_SIZEOF(unsigned short));
        unsigned int (*const function)(unsigned int) = ((trial & 1u) != 0u) ? tower_test_compare : tower_test_absolute;
        TowerEdge top;
        top.floor = TOWER_TEST_COLLAPSED;
        top.index_bits = BENNETT_BITS;
        top.forward = ((trial & 1u) != 0u) ? compare : absolute;
        const long plain_trip = tower_test_trip(&rig, EMBED_NULL, 0u, &mismatches, &rebuilt_ok, plain_crystal);
        const long edged_trip = tower_test_trip(&rig, &top, 1u, &mismatches, &rebuilt_ok, edged_crystal);
        exact_trips +=
            ((plain_trip == 0L) && (edged_trip == 0L) && (mismatches == 0ULL) && (rebuilt_ok != 0)) ? 1u : 0u;
        readouts += tower_test_readout(plain_crystal[0], edged_crystal[0], function) ? 1u : 0u;
        // the collapsed floor is one coefficient: every other coefficient is the plain crystal's
        untouched += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &plain_crystal[1], .other = &edged_crystal[1],
                                 .bytes = (embed_word)(rig.lanes - 1ULL) * EMBED_SIZEOF(int)) == 0)
                         ? 1u
                         : 0u;
    }
    check("bennett |x| and compare edges round-trip on every lattice", exact_trips == BENNETT_TRIALS);
    check("f(x) reads out of the carrier field on the collapsed floor", readouts == BENNETT_TRIALS);
    check("a collapsed-floor edge touches only its one coefficient", untouched == BENNETT_TRIALS);

    // the same two Bennett edges arranged mid-tower, where lifting mixes their outputs, still round-trip
    TowerEdge inside[2];
    inside[0].floor = 1u;
    inside[0].index_bits = BENNETT_BITS;
    inside[0].forward = absolute;
    inside[1].floor = 2u;
    inside[1].index_bits = BENNETT_BITS;
    inside[1].forward = compare;
    trip = tower_test_trip(&rig, inside, 2u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("bennett edges mid-tower round-trip", (trip == 0L) && (mismatches == 0ULL) && (rebuilt_ok != 0));

    // |x| applied bare on the 16-bit field without embedding: x and -x collide. It is no permutation and errors
    for (unsigned int index = 0u; index < BENNETT_SIZE; index += 1u)
    {
        bare[index] = (index < (BENNETT_SIZE / 2u)) ? index : (BENNETT_SIZE - index);
    }
    TowerEdge lossy;
    lossy.floor = 1u;
    lossy.index_bits = BENNETT_BITS;
    lossy.forward = bare;
    trip = tower_test_trip(&rig, &lossy, 1u, &mismatches, &rebuilt_ok, EMBED_NULL);
    check("|x| applied bare, not embedded, errors", trip != 0L);
    platform_cell_released(absolute, platform_place_g_program_owner);
    platform_cell_released(compare, platform_place_g_program_owner);
    platform_cell_released(bare, platform_place_g_program_owner);
    platform_cell_released(plain_crystal, platform_place_g_program_owner);
    platform_cell_released(edged_crystal, platform_place_g_program_owner);

    platform_device_given(rig.device_lanes, platform_place_g_program_owner);
    platform_cell_released(rig.host, platform_place_g_program_owner);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  tower edge test: ");
        mmgr_line_decimal_signed(output_line, s_checks);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal_signed(output_line, s_failed);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0) ? 0 : 1;
}
