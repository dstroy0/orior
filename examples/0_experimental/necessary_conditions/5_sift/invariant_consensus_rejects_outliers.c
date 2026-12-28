// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: EXP-x-005
//
// Wrong pairs of points out of a set of pairs, by a distance that all of the right ones share. This is ROBIN
// (arXiv:2011.03659), and it is the theorem of the sift on a graph.
//
//   Usage:  examples/0_experimental/necessary_conditions/build_necessary_conditions.sh
//               invariant_consensus_rejects_outliers
//
// The program reads no corpus. A rigid motion takes one set of points to another, and a pair has a point of each set. A
// rigid motion keeps every distance. Two right pairs thus have the same distance on both sides, and an equality of
// whole numbers tests that with no motion in it.
//
// The right pairs all agree with each other, and they are a clique of the graph. A wrong pair is in it only by
// accident. The largest clique is the tight answer. The k-core has every clique of k + 1 pairs in it, and it costs
// less. Neither of them loses a right pair, and only the count of the wrong ones differs.
//
// The floor is a set of wrong pairs that agree with each other. Where it is larger than the right one, the largest
// clique is that set.
#include "platform/platform.h"

#include "../../exact_zeta/zeta_shuffle.h"

#define CONSENSUS_SEED 0x2B12u
#define CONSENSUS_NULL 0x55u
#define CONSENSUS_PAIRS 32u
#define CONSENSUS_RIGHT 12u
#define CONSENSUS_WRONG 8u
#define CONSENSUS_FLOOR_RIGHT 8u
#define CONSENSUS_FLOORS 3u
// how many values a coordinate of a drawn point has, on the first side and on the second
#define CONSENSUS_FROM 41u
#define CONSENSUS_TO 61u

static const unsigned int s_agreeing[CONSENSUS_FLOORS] = {4u, 10u, 14u};

typedef struct
{
    int x;
    int y;
} ConsensusPoint;

// The pairs in a drawn order, and one bit for each right one
typedef struct
{
    ConsensusPoint from[CONSENSUS_PAIRS];
    ConsensusPoint to[CONSENSUS_PAIRS];
    unsigned int count;
    unsigned int right;
} ConsensusPairs;

// one bit for each pair that agrees with a pair, by the number of that pair
typedef struct
{
    unsigned int agrees[CONSENSUS_PAIRS];
    unsigned int count;
} ConsensusGraph;

// each graph is on the stack, and the pool holds the lines of the output
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 20u;
}

static unsigned int consensus_size(unsigned int set)
{
    unsigned int count = 0u;
    for (unsigned int left = set; left != 0u; left &= left - 1u)
    {
        count += 1u;
    }
    return count;
}

static ConsensusPoint consensus_drawn(ZetaTwister *twister, unsigned int values)
{
    // Explicit casts of a coordinate below 64
    const int x = (int)twister_below(twister, values);
    const int y = (int)twister_below(twister, values);
    return (ConsensusPoint){x, y};
}

static void consensus_exchanged(ConsensusPoint *points, unsigned int one, unsigned int other)
{
    const ConsensusPoint held = points[one];
    points[one] = points[other];
    points[other] = held;
}

// Right pairs under one motion, pairs that agree under another one, and pairs with nothing in common, in a drawn order
static ConsensusPairs consensus_pairs(unsigned int right, unsigned int agreeing, unsigned int wrong, embed_u32 seed)
{
    ConsensusPairs pairs = {.count = right + agreeing + wrong};
    ZetaTwister twister;
    twister_seed(&twister, seed);
    for (unsigned int at = 0u; at < pairs.count; at += 1u)
    {
        const ConsensusPoint from = consensus_drawn(&twister, CONSENSUS_FROM);
        pairs.from[at] = from;
        if (at < right)
        {
            // a quarter of a turn and a step
            pairs.to[at] = (ConsensusPoint){10 - from.y, from.x + 5};
            pairs.right |= 1u << at;
        }
        else if (at < (right + agreeing))
        {
            // the other quarter of a turn and another step
            pairs.to[at] = (ConsensusPoint){from.y - 7, 3 - from.x};
        }
        else
        {
            pairs.to[at] = consensus_drawn(&twister, CONSENSUS_TO);
        }
    }
    for (unsigned int at = pairs.count; at > 1u; at -= 1u)
    {
        const unsigned int last = at - 1u;
        const unsigned int other = twister_below(&twister, at);
        const unsigned int differs = ((pairs.right >> last) ^ (pairs.right >> other)) & 1u;
        consensus_exchanged(pairs.from, last, other);
        consensus_exchanged(pairs.to, last, other);
        pairs.right ^= (differs << last) ^ (differs << other);
    }
    return pairs;
}

static int consensus_squared(const ConsensusPoint *one, const ConsensusPoint *other)
{
    return ((one->x - other->x) * (one->x - other->x)) + ((one->y - other->y) * (one->y - other->y));
}

// The graph of the pairs that keep their distance, or of all of them where `all` is 1
static ConsensusGraph consensus_graph(const ConsensusPairs *pairs, int all)
{
    ConsensusGraph graph = {.count = pairs->count};
    for (unsigned int one = 0u; one < pairs->count; one += 1u)
    {
        for (unsigned int other = one + 1u; other < pairs->count; other += 1u)
        {
            if (all || (consensus_squared(&pairs->from[one], &pairs->from[other]) ==
                        consensus_squared(&pairs->to[one], &pairs->to[other])))
            {
                graph.agrees[one] |= 1u << other;
                graph.agrees[other] |= 1u << one;
            }
        }
    }
    return graph;
}

// The search of Bron and Kerbosch (1973). `chosen` is a clique, `left` can go into it, and `done` was in one before.
// The pair with the most of `left` beside it cuts the branches
static void consensus_searched(const ConsensusGraph *graph, unsigned int chosen, unsigned int left, unsigned int done,
                               unsigned int *best)
{
    unsigned int pivot = 0u;
    int found = 0;
    if ((left | done) == 0u)
    {
        *best = (consensus_size(chosen) > consensus_size(*best)) ? chosen : *best;
        return;
    }
    for (unsigned int at = 0u; at < graph->count; at += 1u)
    {
        if ((((left | done) >> at) & 1u) != 0u)
        {
            const int more =
                !found || (consensus_size(graph->agrees[at] & left) > consensus_size(graph->agrees[pivot] & left));
            pivot = more ? at : pivot;
            found = 1;
        }
    }
    const unsigned int branches = left & ~graph->agrees[pivot];
    for (unsigned int at = 0u; at < graph->count; at += 1u)
    {
        const unsigned int bit = 1u << at;
        if ((branches & bit) != 0u)
        {
            consensus_searched(graph, chosen | bit, left & graph->agrees[at], done & graph->agrees[at], best);
            left &= ~bit;
            done |= bit;
        }
    }
}

static unsigned int consensus_clique(const ConsensusGraph *graph)
{
    unsigned int best = 0u;
    consensus_searched(graph, 0u, (1u << graph->count) - 1u, 0u, &best);
    return best;
}

// the largest set whose every pair agrees with at least `least` others of it
static unsigned int consensus_core(const ConsensusGraph *graph, unsigned int least)
{
    unsigned int core = (1u << graph->count) - 1u;
    int changes = 1;
    while (changes)
    {
        changes = 0;
        for (unsigned int at = 0u; at < graph->count; at += 1u)
        {
            if ((((core >> at) & 1u) != 0u) && (consensus_size(graph->agrees[at] & core) < least))
            {
                core &= ~(1u << at);
                changes = 1;
            }
        }
    }
    return core;
}

// 1 where every pair of `part` is in `whole`
static int consensus_inside(unsigned int part, unsigned int whole)
{
    return (part & ~whole) == 0u;
}

static void consensus_floor_put(VerbaLinea *line, unsigned int agreeing)
{
    const ConsensusPairs pairs =
        consensus_pairs(CONSENSUS_FLOOR_RIGHT, agreeing, 0u, CONSENSUS_SEED ^ (agreeing << 4u));
    const ConsensusGraph graph = consensus_graph(&pairs, 0);
    const unsigned int clique = consensus_clique(&graph);
    const unsigned int numbers[3] = {consensus_size(pairs.right), agreeing, consensus_size(clique)};
    static const unsigned int columns[3] = {15u, 15u, 17u};
    mmgr_line_put(line, "  ");
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char cell[16];
        VerbaLinea words = mmgr_line_over(cell, EMBED_SIZEOF(cell));
        mmgr_line_decimal(&words, numbers[at], 1u);
        (void)mmgr_line_finish(&words);
        mmgr_line_put_columns(line, cell, columns[at]);
    }
    mmgr_line_put(line, consensus_inside(pairs.right, clique) ? "True\n" : "False\n");
}

static void consensus_kept_put(VerbaLinea *line, unsigned int kept, int whole, const char *after)
{
    mmgr_line_put(line, ": retained ");
    mmgr_line_decimal(line, consensus_size(kept), 1u);
    mmgr_line_put(line, ", all inliers retained: ");
    mmgr_line_put(line, whole ? "True" : "False");
    mmgr_line_put(line, after);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    VerbaLinea *const line = platform_line_out();
    const ConsensusPairs pairs = consensus_pairs(CONSENSUS_RIGHT, 0u, CONSENSUS_WRONG, CONSENSUS_SEED);
    const ConsensusGraph graph = consensus_graph(&pairs, 0);
    const ConsensusGraph joined = consensus_graph(&pairs, 1);
    const unsigned int clique = consensus_clique(&graph);
    const unsigned int core = consensus_core(&graph, CONSENSUS_RIGHT - 1u);
    const unsigned int everything = consensus_clique(&joined);
    ConsensusPairs shuffled = pairs;
    ZetaTwister twister;
    twister_seed(&twister, CONSENSUS_SEED ^ CONSENSUS_NULL);
    for (unsigned int at = shuffled.count; at > 1u; at -= 1u)
    {
        consensus_exchanged(shuffled.to, at - 1u, twister_below(&twister, at));
    }
    const ConsensusGraph loose = consensus_graph(&shuffled, 0);
    const unsigned int accident = consensus_clique(&loose);
    const unsigned int wrong = consensus_size(clique & ~pairs.right);

    mmgr_line_put(line, "  invariant consensus: reject outlier correspondences by a distance invariant (ROBIN)\n"
                        "  seed=0x2B12; invariant: squared distance preserved under a rigid motion, exact integers\n\n"
                        "  positive control: ");
    mmgr_line_decimal(line, consensus_size(pairs.right), 1u);
    mmgr_line_put(line, " inliers, ");
    mmgr_line_decimal(line, pairs.count - consensus_size(pairs.right), 1u);
    mmgr_line_put(line, " outliers\n    max clique");
    consensus_kept_put(line, clique, consensus_inside(pairs.right, clique), ", outliers surviving: ");
    mmgr_line_decimal(line, wrong, 1u);
    mmgr_line_put(line, "\n    k-core(");
    mmgr_line_decimal(line, CONSENSUS_RIGHT - 1u, 1u);
    mmgr_line_ch(line, ')');
    consensus_kept_put(line, core, consensus_inside(pairs.right, core), ", contains the clique: ");
    mmgr_line_put(line, consensus_inside(clique, core) ? "True" : "False");
    mmgr_line_put(line, "\n    broken 'always compatible' route: retained ");
    mmgr_line_decimal(line, consensus_size(everything), 1u);
    mmgr_line_put(line, " (splits from the invariant clique: ");
    mmgr_line_put(line, (everything != clique) ? "True" : "False");
    mmgr_line_put(line, ")\n\n  drawn null: with the correspondences shuffled the rigidity is gone\n    live clique ");
    mmgr_line_decimal(line, consensus_size(clique), 1u);
    mmgr_line_put(line, " vs shuffled clique ");
    mmgr_line_decimal(line, consensus_size(accident), 1u);
    mmgr_line_put(line, " (a shuffle reaches only chance agreement)\n\n"
                        "  floor: when outliers conspire into a consistent set larger than the inliers\n"
                        "  inliers        conspirators   clique size      inliers retained\n");
    for (unsigned int at = 0u; at < CONSENSUS_FLOORS; at += 1u)
    {
        consensus_floor_put(line, s_agreeing[at]);
    }
    mmgr_line_put(line, "\n  the inliers are a clique because a rigid motion preserves every distance. The\n"
                        "  necessary condition never splits them out; an outlier is retained only by an accidental\n"
                        "  distance match, a false survivor and not a lost inlier. the floor is a large accident:\n"
                        "  the only thing a necessary condition cannot error is a conspiracy bigger than the truth.\n");
    const int ok = consensus_inside(pairs.right, clique) && (wrong == 0u) && consensus_inside(clique, core) &&
                   (consensus_size(accident) < consensus_size(clique));
    return ok ? 0 : 1;
}
