// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_graph.cu: a train structure as a molecular graph, and the candidates that Δ makes of it (A8 of the problem
// table).
//
// - structure: a SMILES read into atoms and bonds, its implicit hydrogens by the valences of OpenSMILES.
// - fragments: the whole structure, and each piece that the cut of bonds gives, two steps deep. A step cuts one bond
//   that splits its fragment, or two ring bonds that split it together. A bond with no energy in the table does not
//   break. The cut runs on the device, one block a neighbor, and tests each fragment against the query peaks as it
//   puts it.
// - site: a fragment that explains a query peak at its own mass stays, and the changed site is outside it. A fragment
//   that explains the peak at its mass and Δ moves, and the site is inside it. Each atom takes one vote from each
//   peak that one of its explanations allows.
// - edit: each edit of the table whose formula difference is inside the query's range of Δ, at each atom or bond that
//   it fits. A candidate is the edited graph. The candidates of every neighbor of a query go in the order of the
//   neighbor's place, then of the site's votes. A candidate of the same graph as one before it does not enter.
// - same: two graphs are the same where a map of atoms keeps each atom's element, hydrogens, charge and aromatic
//   mark, and each bond's order. Only graphs of one shape and one certificate of refined colors go to the full test.

#include <limits.h>

#include "../../../../../includes/platform/platform.h"
#include "embed_types.h"
#include "rank_internal.h"
#include "rank_mass.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../includes/platform/platform_device.h"
#include "../../../../../src/cu/engine/engine.h"

// the elements of a structure, in the order of the sift's table, and the hydrogen among them
#define RANK_GRAPH_ELEMENTS 17u
#define RANK_GRAPH_HYDROGEN 1u
#define RANK_GRAPH_NONE 0xFFu

// the bounds of one structure: its bonds, the ring numbers of a SMILES, the depth of its branches, and the most bonds
// of one atom. Its atoms are RANK_GRAPH_ATOMS, which the voted record shares
#define RANK_GRAPH_BONDS 320u
#define RANK_GRAPH_RING_NUMBERS 100u
#define RANK_GRAPH_BRANCHES 64u
#define RANK_GRAPH_DEGREE 8u

// the 64-bit words of a set of atoms
#define RANK_GRAPH_WORDS (RANK_GRAPH_ATOMS / 64u)

// the steps of the cut, and the most fragments of one structure
#define RANK_GRAPH_DEPTH 2u
#define RANK_GRAPH_PIECES (1u << 20u)

// the aromatic order of a bond
#define RANK_GRAPH_AROMATIC 4u

// the most candidates of one query, from all of its neighbors, and the most entries of one molecule's pool
#define RANK_GRAPH_CANDIDATES RANK_GRAPH_POOL_MAX

// one element's symbol and the valences of OpenSMILES for an atom of the organic subset
typedef struct
{
    const char *symbol;
    unsigned int valence[3];
    unsigned int valences;
} RankGraphElement;

static const RankGraphElement s_rank_graph_element[RANK_GRAPH_ELEMENTS] = {
    {"C", {4u, 0u, 0u}, 1u},  {"H", {1u, 0u, 0u}, 1u},  {"N", {3u, 5u, 0u}, 2u},  {"O", {2u, 0u, 0u}, 1u},
    {"F", {1u, 0u, 0u}, 1u},  {"Cl", {1u, 0u, 0u}, 1u}, {"Br", {1u, 0u, 0u}, 1u}, {"I", {1u, 0u, 0u}, 1u},
    {"S", {2u, 4u, 6u}, 3u},  {"P", {3u, 5u, 0u}, 2u},  {"Si", {4u, 0u, 0u}, 1u}, {"B", {3u, 0u, 0u}, 1u},
    {"As", {3u, 5u, 0u}, 2u}, {"Se", {2u, 4u, 6u}, 3u}, {"Sn", {2u, 4u, 0u}, 2u}, {"Na", {1u, 0u, 0u}, 1u},
    {"K", {1u, 0u, 0u}, 1u}};

// The energy of a bond in kJ/mol, by its two elements in the order of the element table and its order. The values
// are Table 1, "Average Bond Energies (kJ/mol)", of the LibreTexts module "Bond Energies". An aromatic bond takes the
// floor of the mean of its single and its double bond, where the table gives both. The entries are in the order of
// (first, second, order), and the search is binary
typedef struct
{
    unsigned char first;
    unsigned char second;
    unsigned char order;
    unsigned int energy;
} RankGraphEnergy;

static const RankGraphEnergy s_rank_graph_energy[] = {
    {0u, 0u, 1u, 347u}, {0u, 0u, 2u, 614u},  {0u, 0u, 3u, 839u},  {0u, 0u, 4u, 480u},  {0u, 1u, 1u, 413u},
    {0u, 2u, 1u, 305u}, {0u, 2u, 2u, 615u},  {0u, 2u, 3u, 891u},  {0u, 2u, 4u, 460u},  {0u, 3u, 1u, 358u},
    {0u, 3u, 2u, 745u}, {0u, 3u, 3u, 1072u}, {0u, 3u, 4u, 551u},  {0u, 4u, 1u, 485u},  {0u, 5u, 1u, 339u},
    {0u, 6u, 1u, 276u}, {0u, 7u, 1u, 240u},  {0u, 8u, 1u, 259u},  {0u, 10u, 1u, 360u}, {1u, 1u, 1u, 432u},
    {1u, 2u, 1u, 391u}, {1u, 3u, 1u, 467u},  {1u, 4u, 1u, 565u},  {1u, 5u, 1u, 427u},  {1u, 6u, 1u, 363u},
    {1u, 7u, 1u, 295u}, {1u, 8u, 1u, 347u},  {1u, 10u, 1u, 393u}, {2u, 2u, 1u, 160u},  {2u, 2u, 2u, 418u},
    {2u, 2u, 3u, 941u}, {2u, 2u, 4u, 289u},  {2u, 3u, 1u, 201u},  {2u, 3u, 2u, 607u},  {2u, 3u, 4u, 404u},
    {2u, 4u, 1u, 272u}, {2u, 5u, 1u, 200u},  {2u, 6u, 1u, 243u},  {3u, 3u, 1u, 146u},  {3u, 3u, 2u, 495u},
    {3u, 3u, 4u, 320u}, {3u, 4u, 1u, 190u},  {3u, 5u, 1u, 203u},  {3u, 7u, 1u, 234u},  {3u, 10u, 1u, 452u},
    {4u, 4u, 1u, 154u}, {4u, 5u, 1u, 253u},  {4u, 6u, 1u, 237u},  {4u, 8u, 1u, 327u},  {5u, 5u, 1u, 239u},
    {5u, 6u, 1u, 218u}, {5u, 7u, 1u, 208u},  {5u, 8u, 1u, 253u},  {6u, 6u, 1u, 193u},  {6u, 7u, 1u, 175u},
    {6u, 8u, 1u, 218u}, {7u, 7u, 1u, 149u},  {8u, 8u, 1u, 266u},  {10u, 10u, 1u, 340u}};

#define RANK_GRAPH_ENERGIES ((unsigned int)(EMBED_SIZEOF(s_rank_graph_energy) / EMBED_SIZEOF(s_rank_graph_energy[0])))

// The kinds of edit. The first puts a group on an atom in place of a hydrogen. The second takes a terminal chain off an
// atom in place of a hydrogen. The third is a bond that takes two hydrogens and falls one order. The fourth is a bond
// that gives two hydrogens and rises one
#define RANK_GRAPH_ADD 0u
#define RANK_GRAPH_REMOVE 1u
#define RANK_GRAPH_SATURATE 2u
#define RANK_GRAPH_UNSATURATE 3u

// An edit, its group a SMILES whose first atom bonds to the site. The table holds the differences that the overlap
// measured between the answers and their neighbors. They are a methyl, an oxygen, a methoxy, a hydroxymethyl, H2 each
// way, an ethyl, an amine, an acetyl, a sulfate and a hexose
typedef struct
{
    unsigned int kind;
    const char *group;
} RankGraphEdit;

static const RankGraphEdit s_rank_graph_edit[] = {{RANK_GRAPH_ADD, "C"},
                                                  {RANK_GRAPH_ADD, "O"},
                                                  {RANK_GRAPH_ADD, "OC"},
                                                  {RANK_GRAPH_ADD, "CO"},
                                                  {RANK_GRAPH_ADD, "CC"},
                                                  {RANK_GRAPH_ADD, "N"},
                                                  {RANK_GRAPH_ADD, "C(C)=O"},
                                                  {RANK_GRAPH_ADD, "S(=O)(=O)O"},
                                                  {RANK_GRAPH_ADD, "C1OC(CO)C(O)C(O)C1O"},
                                                  {RANK_GRAPH_REMOVE, "C"},
                                                  {RANK_GRAPH_REMOVE, "O"},
                                                  {RANK_GRAPH_REMOVE, "OC"},
                                                  {RANK_GRAPH_SATURATE, EMBED_NULL},
                                                  {RANK_GRAPH_UNSATURATE, EMBED_NULL}};

#define RANK_GRAPH_EDITS ((unsigned int)(EMBED_SIZEOF(s_rank_graph_edit) / EMBED_SIZEOF(s_rank_graph_edit[0])))

// A structure as atoms and bonds. Each atom's element, hydrogens, charge, aromatic mark and its mass with its
// hydrogens. Each bond's two atoms, its order and its energy, 0 where it does not break. Each atom's bonds from
// neighbor_first[a] to neighbor_first[a + 1]
typedef struct
{
    unsigned int atoms;
    unsigned int bonds;
    unsigned char element[RANK_GRAPH_ATOMS];
    unsigned char hydrogens[RANK_GRAPH_ATOMS];
    signed char charge[RANK_GRAPH_ATOMS];
    unsigned char aromatic[RANK_GRAPH_ATOMS];
    unsigned char bracket[RANK_GRAPH_ATOMS];
    unsigned int end[RANK_GRAPH_BONDS][2];
    unsigned char order[RANK_GRAPH_BONDS];
    unsigned int energy[RANK_GRAPH_BONDS];
    unsigned int neighbor_first[RANK_GRAPH_ATOMS + 1u];
    unsigned int neighbor_bond[2u * RANK_GRAPH_BONDS];
} RankGraph;

// A graph's shape. It has a count for each element and each count of hydrogens to RANK_GRAPH_SHAPE_HYDROGENS - 1.
// Then the aromatic atoms, then the bonds of each order from 1 to 4. Then a count for each element and each count of
// bonds of an atom, its degree, to RANK_GRAPH_DEGREE. Then the cycle rank: the bonds less the atoms plus the parts.
// Then the bonds of each pair of elements, the lower first, and each order
#define RANK_GRAPH_SHAPE_HYDROGENS 8u
#define RANK_GRAPH_SHAPE_AROMATIC (RANK_GRAPH_ELEMENTS * RANK_GRAPH_SHAPE_HYDROGENS)
#define RANK_GRAPH_SHAPE_DEGREES (RANK_GRAPH_DEGREE + 1u)
#define RANK_GRAPH_SHAPE_DEGREE (RANK_GRAPH_SHAPE_AROMATIC + 1u + RANK_GRAPH_AROMATIC)
#define RANK_GRAPH_SHAPE_CYCLES (RANK_GRAPH_SHAPE_DEGREE + (RANK_GRAPH_ELEMENTS * RANK_GRAPH_SHAPE_DEGREES))
#define RANK_GRAPH_SHAPE_TYPES (RANK_GRAPH_SHAPE_CYCLES + 1u)
#define RANK_GRAPH_SHAPE (RANK_GRAPH_SHAPE_TYPES + (RANK_GRAPH_ELEMENTS * RANK_GRAPH_ELEMENTS * RANK_GRAPH_AROMATIC))

// One candidate: its graph, its neighbor's place, its site's votes, its edit and its count of edits. Then `made`, its
// place in the order that the stage made them, and its shape. The set of the neighbors that made its graph, bit p for
// the neighbor at place p. The count of makings: each neighbor, edit and site that made the graph adds 1. The count of
// the orbit of its sites under the automorphisms of its neighbor, 1 for the neighbor itself
typedef struct
{
    unsigned int votes;
    unsigned int made;
    unsigned int edit;
    unsigned int edits;
    unsigned int neighbors;
    unsigned int makings;
    unsigned int orbit;
    unsigned int neighbor;
    unsigned int graph;
    unsigned short shape[RANK_GRAPH_SHAPE];
} RankGraphCandidate;

// The graphs of the candidates, and the graphs in hand. The stage reads one neighbor at a time
static RankGraph s_rank_graph_made[RANK_GRAPH_CANDIDATES];
static RankGraphCandidate s_rank_graph_candidates[RANK_GRAPH_CANDIDATES];
static RankGraphCandidate s_rank_graph_candidate_room[RANK_GRAPH_CANDIDATES];
static RankGraph s_rank_graph_neighbor;
static RankGraph s_rank_graph_group;
static RankGraph s_rank_graph_group_other;
static RankGraph s_rank_graph_between;
static RankGraph s_rank_graph_answer;

// ---- the structure ----

// 1 where the `length` bytes of `text` are the whole of `name`
static int rank_graph_named(const char *text, unsigned int length, const char *name)
{
    const embed_word named = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = name, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    return (named == length) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = text, .other = name, .bytes = (embed_word)length) == 0);
}

// the element of a symbol of `length` bytes, its first byte upper case; RANK_GRAPH_NONE where the table has none
static unsigned int rank_graph_element_of(const char *symbol, unsigned int length)
{
    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
    {
        if (rank_graph_named(symbol, length, s_rank_graph_element[element].symbol))
        {
            return element;
        }
    }
    return RANK_GRAPH_NONE;
}

static int rank_graph_atom_added(RankGraph *graph, unsigned int element, int aromatic, int bracket,
                                 unsigned int hydrogens, int charge)
{
    if (graph->atoms >= RANK_GRAPH_ATOMS)
    {
        return 0;
    }
    const unsigned int atom = graph->atoms;
    // the element is below RANK_GRAPH_ELEMENTS, the hydrogens below 10 and the charge inside a byte
    graph->element[atom] = (unsigned char)element;
    graph->aromatic[atom] = (unsigned char)aromatic;
    graph->bracket[atom] = (unsigned char)bracket;
    graph->hydrogens[atom] = (unsigned char)hydrogens;
    graph->charge[atom] = (signed char)charge;
    graph->atoms += 1u;
    return 1;
}

static int rank_graph_bond_added(RankGraph *graph, unsigned int one, unsigned int other, unsigned int order)
{
    if ((graph->bonds >= RANK_GRAPH_BONDS) || (one == other))
    {
        return 0;
    }
    const unsigned int kind =
        (order != 0u) ? order : ((graph->aromatic[one] && graph->aromatic[other]) ? RANK_GRAPH_AROMATIC : 1u);
    graph->end[graph->bonds][0] = one;
    graph->end[graph->bonds][1] = other;
    // the order is 1 to 4, and so it fits a byte
    graph->order[graph->bonds] = (unsigned char)kind;
    graph->bonds += 1u;
    return 1;
}

// 1 where the byte is a decimal digit
static int rank_graph_digit(char token)
{
    return (token >= '0') && (token <= '9');
}

// the bytes from `position` that `held` holds, inside the `length` bytes of the SMILES
static unsigned int rank_graph_run(const char *smiles, unsigned int length, unsigned int position, const char *held)
{
    // the run is inside the SMILES, whose length fits unsigned int
    return (unsigned int)EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = &smiles[position],
                                    .cap = (embed_word)(length - position), .other = held);
}

#define RANK_GRAPH_DIGITS "0123456789"

// A bracket atom from the byte after its '[' to its ']': isotope, symbol, chirality, hydrogens, charge and class. The
// graph does not keep the isotope. The answer is a RANK_GRAPH_ answer, and *at goes past the ']'
#define RANK_GRAPH_READ 0
#define RANK_GRAPH_GRAMMAR 1
#define RANK_GRAPH_ELEMENT 2
#define RANK_GRAPH_BOUNDS 3

static int rank_graph_bracket(RankGraph *graph, const char *smiles, unsigned int length, unsigned int *at)
{
    unsigned int position = *at;
    position += rank_graph_run(smiles, length, position, RANK_GRAPH_DIGITS);
    if (position >= length)
    {
        return RANK_GRAPH_GRAMMAR;
    }
    char symbol[3] = {0, 0, 0};
    int aromatic = 0;
    unsigned int symbol_length = 0u;
    const char first = smiles[position];
    if ((first >= 'a') && (first <= 'z'))
    {
        aromatic = 1;
        // a lower case symbol of two letters: se, as and te
        const int two = ((position + 1u) < length) && (((first == 's') && (smiles[position + 1u] == 'e')) ||
                                                       ((first == 'a') && (smiles[position + 1u] == 's')) ||
                                                       ((first == 't') && (smiles[position + 1u] == 'e')));
        symbol[0] = (char)(first - ('a' - 'A'));
        symbol[1] = two ? smiles[position + 1u] : '\0';
        symbol_length = two ? 2u : 1u;
    }
    else if ((first >= 'A') && (first <= 'Z'))
    {
        const int two = ((position + 1u) < length) && (smiles[position + 1u] >= 'a') && (smiles[position + 1u] <= 'z');
        symbol[0] = first;
        symbol[1] = two ? smiles[position + 1u] : '\0';
        symbol_length = two ? 2u : 1u;
    }
    else
    {
        return RANK_GRAPH_GRAMMAR;
    }
    position += symbol_length;
    const unsigned int element = rank_graph_element_of(symbol, symbol_length);
    // chirality: one or two '@', and the letters and digits of a named class
    position += rank_graph_run(smiles, length, position, "@");
    position += rank_graph_run(smiles, length, position, "ABCDEFGIJKLMNOPQRSTUVWXYZ" RANK_GRAPH_DIGITS);
    unsigned int hydrogens = 0u;
    if ((position < length) && (smiles[position] == 'H'))
    {
        position += 1u;
        hydrogens = 1u;
        if ((position < length) && rank_graph_digit(smiles[position]))
        {
            // a digit is below 10
            hydrogens = (unsigned int)(smiles[position] - '0');
            position += 1u;
        }
    }
    // the charge: a run of one sign, or one sign and a count
    int charge = 0;
    if ((position < length) && ((smiles[position] == '+') || (smiles[position] == '-')))
    {
        const char sign = smiles[position];
        const int unit = (sign == '+') ? 1 : -1;
        position += 1u;
        charge = unit;
        if ((position < length) && rank_graph_digit(smiles[position]))
        {
            // a digit is below 10
            charge = unit * (int)(smiles[position] - '0');
            position += 1u;
        }
        const char signs[2] = {sign, '\0'};
        const unsigned int repeated = rank_graph_run(smiles, length, position, signs);
        // the run is a few bytes of the SMILES, and so it fits int
        charge += unit * (int)repeated;
        position += repeated;
    }
    if ((position < length) && (smiles[position] == ':'))
    {
        position += 1u;
        position += rank_graph_run(smiles, length, position, RANK_GRAPH_DIGITS);
    }
    if ((position >= length) || (smiles[position] != ']'))
    {
        return RANK_GRAPH_GRAMMAR;
    }
    *at = position + 1u;
    if (element == RANK_GRAPH_NONE)
    {
        return RANK_GRAPH_ELEMENT;
    }
    return rank_graph_atom_added(graph, element, aromatic, 1, hydrogens, charge) ? RANK_GRAPH_READ : RANK_GRAPH_BOUNDS;
}

// The implicit hydrogens of each atom of the organic subset. The bond orders sum to s, an aromatic bond as 1. An
// aromatic atom takes its least valence less s and 1, and 0 where that is below 0. Any other atom takes its least
// valence not below s, less s, and 0 where no valence reaches s
static void rank_graph_hydrogens_put(RankGraph *graph)
{
    unsigned int sum[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = sum, .bytes = EMBED_SIZEOF(sum), .val = 0);
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int counted = (graph->order[bond] == RANK_GRAPH_AROMATIC) ? 1u : graph->order[bond];
        sum[graph->end[bond][0]] += counted;
        sum[graph->end[bond][1]] += counted;
    }
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        if (graph->bracket[atom])
        {
            continue;
        }
        const RankGraphElement *const element = &s_rank_graph_element[graph->element[atom]];
        unsigned int hydrogens = 0u;
        if (graph->aromatic[atom])
        {
            hydrogens = (element->valence[0] > (sum[atom] + 1u)) ? (element->valence[0] - sum[atom] - 1u) : 0u;
        }
        else
        {
            for (unsigned int at = element->valences; at > 0u; at -= 1u)
            {
                hydrogens =
                    (element->valence[at - 1u] >= sum[atom]) ? (element->valence[at - 1u] - sum[atom]) : hydrogens;
            }
        }
        // a valence is at most 6, and so the hydrogens fit a byte
        graph->hydrogens[atom] = (unsigned char)hydrogens;
    }
}

// The energy of each bond from the table, 0 where the table has none. Then each atom's bonds and its mass. 0 where an
// atom has more than RANK_GRAPH_DEGREE bonds
static int rank_graph_settled(RankGraph *graph)
{
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int one = graph->element[graph->end[bond][0]];
        const unsigned int other = graph->element[graph->end[bond][1]];
        const unsigned int first = (one < other) ? one : other;
        const unsigned int second = (one < other) ? other : one;
        const unsigned int order = graph->order[bond];
        unsigned int low = 0u;
        unsigned int high = RANK_GRAPH_ENERGIES;
        while (low < high)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            const RankGraphEnergy *const entry = &s_rank_graph_energy[middle];
            const int below = (entry->first < first) || ((entry->first == first) && (entry->second < second)) ||
                              ((entry->first == first) && (entry->second == second) && (entry->order < order));
            low = below ? (middle + 1u) : low;
            high = below ? high : middle;
        }
        const RankGraphEnergy *const found = (low < RANK_GRAPH_ENERGIES) ? &s_rank_graph_energy[low] : EMBED_NULL;
        graph->energy[bond] =
            ((found != EMBED_NULL) && (found->first == first) && (found->second == second) && (found->order == order))
                ? found->energy
                : 0u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = graph->neighbor_first, .bytes = EMBED_SIZEOF(graph->neighbor_first),
               .val = 0);
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        graph->neighbor_first[graph->end[bond][0] + 1u] += 1u;
        graph->neighbor_first[graph->end[bond][1] + 1u] += 1u;
    }
    int fits = 1;
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        fits = fits && (graph->neighbor_first[atom + 1u] <= RANK_GRAPH_DEGREE);
        graph->neighbor_first[atom + 1u] += graph->neighbor_first[atom];
    }
    unsigned int filled[RANK_GRAPH_ATOMS + 1u];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = filled, .src = graph->neighbor_first, .bytes = EMBED_SIZEOF(filled));
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const unsigned int atom = graph->end[bond][side];
            graph->neighbor_bond[filled[atom]] = bond;
            filled[atom] += 1u;
        }
    }
    return fits;
}

// A SMILES read into the graph: its atoms, bonds, rings, branches and parts, then settled. The answer is a
// RANK_GRAPH_ answer
static int rank_graph_read(RankGraph *graph, const char *smiles, unsigned int length)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = graph, .bytes = EMBED_SIZEOF(*graph), .val = 0);
    unsigned int ring_atom[RANK_GRAPH_RING_NUMBERS];
    unsigned int ring_order[RANK_GRAPH_RING_NUMBERS];
    unsigned int branch[RANK_GRAPH_BRANCHES];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ring_atom, .bytes = EMBED_SIZEOF(ring_atom), .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = ring_order, .bytes = EMBED_SIZEOF(ring_order), .val = 0);
    unsigned int branches = 0u;
    unsigned int previous = RANK_ABSENT;
    unsigned int pending = 0u;
    unsigned int at = 0u;
    while (at < length)
    {
        const char token = smiles[at];
        if (token == '(')
        {
            if ((previous == RANK_ABSENT) || (branches >= RANK_GRAPH_BRANCHES))
            {
                return (previous == RANK_ABSENT) ? RANK_GRAPH_GRAMMAR : RANK_GRAPH_BOUNDS;
            }
            branch[branches] = previous;
            branches += 1u;
            at += 1u;
            continue;
        }
        if (token == ')')
        {
            if (branches == 0u)
            {
                return RANK_GRAPH_GRAMMAR;
            }
            branches -= 1u;
            previous = branch[branches];
            at += 1u;
            continue;
        }
        if (token == '.')
        {
            previous = RANK_ABSENT;
            pending = 0u;
            at += 1u;
            continue;
        }
        if ((token == '-') || (token == '/') || (token == '\\') || (token == '=') || (token == '#') || (token == ':'))
        {
            pending = (token == '=') ? 2u : ((token == '#') ? 3u : ((token == ':') ? RANK_GRAPH_AROMATIC : 1u));
            at += 1u;
            continue;
        }
        if (rank_graph_digit(token) || (token == '%'))
        {
            unsigned int number = 0u;
            if (token == '%')
            {
                if (((at + 2u) >= length) || !rank_graph_digit(smiles[at + 1u]) || !rank_graph_digit(smiles[at + 2u]))
                {
                    return RANK_GRAPH_GRAMMAR;
                }
                // two digits are below 100
                number = (10u * (unsigned int)(smiles[at + 1u] - '0')) + (unsigned int)(smiles[at + 2u] - '0');
                at += 3u;
            }
            else
            {
                number = (unsigned int)(token - '0');
                at += 1u;
            }
            if (previous == RANK_ABSENT)
            {
                return RANK_GRAPH_GRAMMAR;
            }
            if (ring_atom[number] == RANK_ABSENT)
            {
                ring_atom[number] = previous;
                ring_order[number] = pending;
            }
            else
            {
                const unsigned int order = (pending != 0u) ? pending : ring_order[number];
                if (!rank_graph_bond_added(graph, ring_atom[number], previous, order))
                {
                    return RANK_GRAPH_BOUNDS;
                }
                ring_atom[number] = RANK_ABSENT;
            }
            pending = 0u;
            continue;
        }
        int answer = RANK_GRAPH_READ;
        if (token == '[')
        {
            at += 1u;
            answer = rank_graph_bracket(graph, smiles, length, &at);
        }
        else
        {
            const int two = ((at + 1u) < length) && (((token == 'C') && (smiles[at + 1u] == 'l')) ||
                                                     ((token == 'B') && (smiles[at + 1u] == 'r')));
            const int aromatic = (token == 'b') || (token == 'c') || (token == 'n') || (token == 'o') ||
                                 (token == 'p') || (token == 's');
            const int organic = two || aromatic || (token == 'B') || (token == 'C') || (token == 'N') ||
                                (token == 'O') || (token == 'P') || (token == 'S') || (token == 'F') || (token == 'I');
            if (!organic)
            {
                return RANK_GRAPH_GRAMMAR;
            }
            const char symbol[2] = {aromatic ? (char)(token - ('a' - 'A')) : token, two ? smiles[at + 1u] : '\0'};
            const unsigned int element = rank_graph_element_of(symbol, two ? 2u : 1u);
            at += two ? 2u : 1u;
            answer = (element == RANK_GRAPH_NONE)                                ? RANK_GRAPH_ELEMENT
                     : rank_graph_atom_added(graph, element, aromatic, 0, 0u, 0) ? RANK_GRAPH_READ
                                                                                 : RANK_GRAPH_BOUNDS;
        }
        if (answer != RANK_GRAPH_READ)
        {
            return answer;
        }
        const unsigned int atom = graph->atoms - 1u;
        if ((previous != RANK_ABSENT) && !rank_graph_bond_added(graph, previous, atom, pending))
        {
            return RANK_GRAPH_BOUNDS;
        }
        previous = atom;
        pending = 0u;
    }
    for (unsigned int number = 0u; number < RANK_GRAPH_RING_NUMBERS; number += 1u)
    {
        if (ring_atom[number] != RANK_ABSENT)
        {
            return RANK_GRAPH_GRAMMAR;
        }
    }
    if ((branches != 0u) || (graph->atoms == 0u))
    {
        return RANK_GRAPH_GRAMMAR;
    }
    rank_graph_hydrogens_put(graph);
    return rank_graph_settled(graph) ? RANK_GRAPH_READ : RANK_GRAPH_BOUNDS;
}

// The mass of the whole graph with its hydrogens into `out`: each element's count of atoms times its mass, summed. The
// room holds two masses, and none of it is `out`
static void rank_graph_mass(const RankGraph *graph, const long long *element_mass, unsigned int *out,
                            unsigned int *room, unsigned int limbs)
{
    long long count[RANK_GRAPH_ELEMENTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        count[graph->element[atom]] += 1LL;
        count[RANK_GRAPH_HYDROGEN] += (long long)graph->hydrogens[atom];
    }
    unsigned int *const each = room;
    unsigned int *const part = &room[limbs];
    rank_mass_of(0LL, out, limbs);
    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
    {
        rank_mass_of(element_mass[element], each, limbs);
        rank_mass_times(each, count[element], part, limbs);
        rank_mass_sum(out, part, out, limbs);
    }
}

// The difference of mass that edit `entry` makes into `out`, its group read into s_rank_graph_group. A group puts its
// atoms less the hydrogen of its bond, and the site gives one hydrogen up. A bond that falls takes two hydrogens, and
// one that rises gives two up. 0 where the group does not read. The room holds three masses, and none of it is `out`
static int rank_graph_delta(const RankGraphEdit *entry, const long long *element_mass, unsigned int *out,
                            unsigned int *room, unsigned int limbs)
{
    unsigned int *const hydrogens = room;
    rank_mass_of(element_mass[RANK_GRAPH_HYDROGEN], &room[limbs], limbs);
    rank_mass_times(&room[limbs], 2LL, hydrogens, limbs);
    if (entry->group == EMBED_NULL)
    {
        if (entry->kind == RANK_GRAPH_SATURATE)
        {
            rank_mass_copy(hydrogens, out, limbs);
        }
        else
        {
            rank_mass_negated(hydrogens, out, limbs);
        }
        return 1;
    }
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = entry->group, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if (rank_graph_read(&s_rank_graph_group, entry->group, length) != RANK_GRAPH_READ)
    {
        return 0;
    }
    rank_graph_mass(&s_rank_graph_group, element_mass, out, &room[limbs], limbs);
    rank_mass_difference(out, hydrogens, out, limbs);
    if (entry->kind != RANK_GRAPH_ADD)
    {
        rank_mass_negated(out, out, limbs);
    }
    return 1;
}

// ---- the cut, on the device ----

// A neighbor's graph as the cut reads it. Each bond has its two atoms, 1 in `breaks` where its energy is in the table,
// and that energy in kJ/mol. The energy is at most 1072 and inside unsigned short. Each atom has its bonds from
// neighbor_first[a] to neighbor_first[a + 1], and its element and hydrogens. These name its mass in the table of atom
// masses. For the pairs of edits, each bond's order and each atom's charge and aromatic mark
typedef struct
{
    unsigned int atoms;
    unsigned int bonds;
    unsigned char end[RANK_GRAPH_BONDS][2];
    unsigned char breaks[RANK_GRAPH_BONDS];
    unsigned short energy[RANK_GRAPH_BONDS];
    unsigned char order[RANK_GRAPH_BONDS];
    unsigned char element[RANK_GRAPH_ATOMS];
    unsigned char hydrogens[RANK_GRAPH_ATOMS];
    signed char charge[RANK_GRAPH_ATOMS];
    unsigned char aromatic[RANK_GRAPH_ATOMS];
    unsigned short neighbor_first[RANK_GRAPH_ATOMS + 1u];
    unsigned short neighbor_bond[2u * RANK_GRAPH_BONDS];
} RankGraphCompact;

// The table of atom masses: an atom's element and its count of hydrogens, a byte, name its mass with its hydrogens.
// The mass of hydrogen comes first, then the table
#define RANK_GRAPH_HYDROGEN_KINDS 256u
#define RANK_GRAPH_ATOM_KINDS (RANK_GRAPH_ELEMENTS * RANK_GRAPH_HYDROGEN_KINDS)
#define RANK_GRAPH_MASSES (1u + RANK_GRAPH_ATOM_KINDS)

// The copies of the query's peaks that the cut tests. They are the peaks, then eight decoys, each the peaks moved up by
// a whole count of daltons. A decoy's peaks are not fragments of the query, and so the votes from them count what a
// site takes by chance. The shifts in daltons, each clear of the common neutral losses
#define RANK_GRAPH_COPIES 9u
#define RANK_GRAPH_DECOYS (RANK_GRAPH_COPIES - 1u)

// The score of 0. A query's peaks are below 2^16. Thus a score is inside 2^20 of 0 and above 0 in unsigned int
#define RANK_GRAPH_SCORE_ZERO 0x40000000u

static const long long s_rank_graph_shift_dalton[RANK_GRAPH_COPIES] = {0LL,  5LL,  7LL,  9LL, 11LL,
                                                                       21LL, 23LL, 25LL, 33LL};

// the carbon of the element table, whose mass is 12 daltons exactly
#define RANK_GRAPH_CARBON 0u
#define RANK_GRAPH_CARBON_DALTONS 12LL

// A bin: a query peak's range as a fragment explains it, stayed or moved, and the peak's number among the copies'
// peaks. A bin is RANK_GRAPH_BIN_WORDS words: the peak, a word of 0, then the low end and the high end, each a mass of
// `limbs` limbs
#define RANK_GRAPH_BIN_PEAK 0u
#define RANK_GRAPH_BIN_LOW 2u
#define RANK_GRAPH_BIN_WORDS(limbs_) (2u + (2u * (limbs_)))

// A query of the cut: its bins of each kind from bin_first, `bins` of each, in low order. Its charge, its peaks, and
// its rooms, a room for each peak of each copy of the peaks. The widest range of its bins of each kind is a mass of the
// cut's cell of widest ranges
typedef struct
{
    unsigned long long bin_first;
    unsigned int bins;
    unsigned int peaks;
    unsigned int rooms;
    unsigned int unused;
    long long charge;
} RankGraphQuery;

// the pairs of edits, one order of each, and the 64-bit words of a set of them
#define RANK_GRAPH_EDIT_PAIRS ((RANK_GRAPH_EDITS * (RANK_GRAPH_EDITS + 1u)) / 2u)
#define RANK_GRAPH_PAIR_WORDS ((RANK_GRAPH_EDIT_PAIRS + 63u) / 64u)

// A neighbor of the cut: its query, and 1 in `read` where its graph read. It has 1 in pair_inside for each pair of
// edits whose sum of mass with the whole graph is inside the query's range. The mass of its whole graph is a mass of
// the cut's cell of whole masses
typedef struct
{
    unsigned int query;
    unsigned int read;
    unsigned long long pair_inside[RANK_GRAPH_PAIR_WORDS];
} RankGraphJob;

// The most atoms of a chain that an edit takes off
#define RANK_GRAPH_CHAIN 2u

// An edit as the pairs read it. It has its kind, and the edit that undoes it at one site, RANK_GRAPH_EDITS where none.
// It has its group's atoms and bonds. For an edit that takes a chain off, each link's element and hydrogens, and 0 in
// group_atoms where the chain is longer than RANK_GRAPH_CHAIN
typedef struct
{
    unsigned int kind;
    unsigned int inverse;
    unsigned int group_atoms;
    unsigned int group_bonds;
    unsigned int link_element[RANK_GRAPH_CHAIN];
    unsigned int link_hydrogens[RANK_GRAPH_CHAIN];
} RankGraphStep;

// the threads of a block of the pairs
#define RANK_GRAPH_PAIR_THREADS 128u

// the two kinds of bin: a fragment that explains a peak at its own mass, and one that explains it at its mass and Δ
#define RANK_GRAPH_STAYED 0u
#define RANK_GRAPH_MOVED 1u

// the threads of a block of the cut, and its blocks, each of which takes neighbor after neighbor
#define RANK_GRAPH_CUT_THREADS 128u
#define RANK_GRAPH_CUT_BLOCKS 4096u

// The masses of a thread's room in the cut. The test of a fragment takes four, and the place of a fit four more. A
// split takes one more, and a fragment of the first step one more. The split of the whole graph takes one more, and the
// thread's own reached mass one more
#define RANK_GRAPH_TESTED_MASSES 8u
#define RANK_GRAPH_THREAD_MASSES (RANK_GRAPH_TESTED_MASSES + 4u)

// What one block of the cut reads for its neighbor. That is the graph, the query's bins of each kind and their widest
// range, and the charge. It reads the mass of hydrogen, the table of atom masses and the whole mass, each a mass of
// `limbs` limbs. It reads the neighbor's rooms of allowed atoms and explained peaks. It also reads the room of the
// least energy of the bonds cut to explain each peak, and its shallowest cut, as RANK_GRAPH_SHALLOW_BROKEN sets it.
// Last, it reads the room of each peak's fit nearest the center of its bin, as rank_graph_device_offset sets it
typedef struct
{
    const RankGraphCompact *graph;
    const unsigned int *bins[2];
    unsigned int bin_count;
    unsigned int limbs;
    const unsigned int *widest[2];
    const unsigned int *hydrogen;
    const unsigned int *atom_mass;
    const unsigned int *whole_mass;
    long long charge;
    unsigned long long *allowed;
    unsigned int *explained;
    unsigned int *least;
    unsigned int *shallow;
    unsigned int *offset;
} RankGraphCutBlock;

// the limbs of a block's masses in a device function built for LIMBS limbs: LIMBS, or the block's where LIMBS is 0
#define RANK_GRAPH_LIMBS(block_) ((LIMBS != 0u) ? LIMBS : (block_)->limbs)

#if defined(__CUDACC__)
// the first of `count` bins in low order whose low end is at least `low`; `count` where none is
__device__ static unsigned int rank_graph_device_bin_first(const unsigned int *bins, unsigned int count,
                                                           const unsigned int *low, unsigned int limbs)
{
    const unsigned int words = RANK_GRAPH_BIN_WORDS(limbs);
    unsigned int first = 0u;
    unsigned int last = count;
    while (first < last)
    {
        const unsigned int middle = first + ((last - first) / 2u);
        const int below = rank_mass_compare(&bins[(middle * words) + RANK_GRAPH_BIN_LOW], low, limbs) < 0;
        first = below ? (middle + 1u) : first;
        last = below ? last : middle;
    }
    return first;
}

// the mass of atom `atom` with its hydrogens, from the table of atom masses
template <unsigned int LIMBS>
__device__ static const unsigned int *rank_graph_device_atom_mass(const RankGraphCutBlock *block, unsigned int atom)
{
    const RankGraphCompact *const graph = block->graph;
    const unsigned int kind = (graph->element[atom] * RANK_GRAPH_HYDROGEN_KINDS) + graph->hydrogens[atom];
    return &block->atom_mass[kind * RANK_GRAPH_LIMBS(block)];
}

// The energy of a cut and the bond of its first step, in one word. The energy in kJ/mol is below bit 16, and the bond
// of the first step is above it. A cut breaks at most 4 bonds of at most 1072 kJ/mol, below 2^13. Thus a sum of
// energies never reaches the bond. A bond's number is below RANK_GRAPH_BONDS, below 2^9
#define RANK_GRAPH_SPENT_BOND 16u
#define RANK_GRAPH_SPENT_ENERGY 0xFFFFu

// A peak's shallowest cut, in one word. It orders by the fewest bonds, then by the least energy, then by the bond of
// the first step. The bonds are from bit 22, the energy from bit 9, and the bond below
#define RANK_GRAPH_SHALLOW_BROKEN 22u
#define RANK_GRAPH_SHALLOW_ENERGY 9u
#define RANK_GRAPH_SHALLOW_BOND_MASK 0x1FFu
#define RANK_GRAPH_SHALLOW_ENERGY_MASK 0x1FFFu
static_assert(RANK_GRAPH_BONDS <= (RANK_GRAPH_SHALLOW_BOND_MASK + 1u), "a bond's number passes the shallow key's bits");
static_assert(RANK_GRAPH_BONDS == RANK_GRAPH_VOTED_BONDS, "the voted record's bonds differ from the graph's");

// The place of `value` in the bin from `bin_low` to `bin_high`, in one key that orders by the distance from the bin's
// center. The distance is in whole steps, RANK_GRAPH_OFFSET_SLOTS of them a half width, from bit 1. Bit 0 is 1 where
// the value is below the center. The steps are the most k whose width times k is at most the scaled distance. Thus the
// key is exact with no division. The room holds four masses
template <unsigned int LIMBS>
__device__ static unsigned int rank_graph_device_offset(const RankGraphCutBlock *block, const unsigned int *value,
                                                        const unsigned int *bin_low, const unsigned int *bin_high,
                                                        unsigned int *room)
{
    const unsigned int limbs = RANK_GRAPH_LIMBS(block);
    unsigned int *const twice = room;
    unsigned int *const width = &room[limbs];
    unsigned int *const scaled = &room[2u * limbs];
    unsigned int *const trial = &room[3u * limbs];
    // twice the distance from the center: 2 (value - low) - width, as its size and its sign
    rank_mass_difference(bin_high, bin_low, width, limbs);
    rank_mass_difference(value, bin_low, twice, limbs);
    rank_mass_sum(twice, twice, twice, limbs);
    rank_mass_difference(twice, width, twice, limbs);
    const unsigned int below = rank_mass_negative(twice, limbs) ? 1u : 0u;
    if (below != 0u)
    {
        rank_mass_negated(twice, twice, limbs);
    }
    rank_mass_times(twice, (long long)RANK_GRAPH_OFFSET_SLOTS, scaled, limbs);
    unsigned int first = 0u;
    unsigned int last = RANK_GRAPH_OFFSET_SLOTS;
    while (first < last)
    {
        const unsigned int middle = first + ((last - first + 1u) / 2u);
        rank_mass_times(width, (long long)middle, trial, limbs);
        const int inside = rank_mass_compare(trial, scaled, limbs) <= 0;
        first = inside ? middle : first;
        last = inside ? last : (middle - 1u);
    }
    return (first << 1u) | below;
}

// The fragment of atoms `member`, mass `mass` and `broken` bonds cut, the energy and first bond `spent`, against each
// bin of each kind. Its mass with (c + h) hydrogens, |h| at most `broken`, inside a stayed bin allows the atoms outside
// it. Inside a moved bin less the whole mass, it allows its atoms. The fragment then explains the peak of the bin.
//
// The peak's least energy is at most the energy of `spent`, and its shallowest cut at most (`broken`, the energy, the
// bond). Its offset is at most the least place of a fit. The room holds RANK_GRAPH_TESTED_MASSES masses
template <unsigned int LIMBS>
__device__ static void rank_graph_device_tested(const RankGraphCutBlock *block, const unsigned long long *member,
                                                const unsigned int *mass, unsigned int broken, unsigned int spent,
                                                unsigned int *room)
{
    const unsigned int limbs = RANK_GRAPH_LIMBS(block);
    const unsigned int words = RANK_GRAPH_BIN_WORDS(limbs);
    const long long shift = (long long)broken;
    unsigned int *const base = room;
    unsigned int *const lowest = &room[limbs];
    unsigned int *const highest = &room[2u * limbs];
    unsigned int *const value = &room[3u * limbs];
    for (unsigned int kind = 0u; kind < 2u; kind += 1u)
    {
        if (kind == RANK_GRAPH_MOVED)
        {
            rank_mass_difference(mass, block->whole_mass, base, limbs);
        }
        else
        {
            rank_mass_copy(mass, base, limbs);
        }
        rank_mass_times(block->hydrogen, block->charge - shift, value, limbs);
        rank_mass_sum(base, value, lowest, limbs);
        rank_mass_times(block->hydrogen, block->charge + shift, value, limbs);
        rank_mass_sum(base, value, highest, limbs);
        rank_mass_difference(lowest, block->widest[kind], value, limbs);
        const unsigned int *const bins = block->bins[kind];
        for (unsigned int at = rank_graph_device_bin_first(bins, block->bin_count, value, limbs);
             (at < block->bin_count) &&
             (rank_mass_compare(&bins[(at * words) + RANK_GRAPH_BIN_LOW], highest, limbs) <= 0);
             at += 1u)
        {
            const unsigned int *const bin = &bins[at * words];
            const unsigned int *const bin_low = &bin[RANK_GRAPH_BIN_LOW];
            const unsigned int *const bin_high = &bin[RANK_GRAPH_BIN_LOW + limbs];
            // the mass with (c + h) hydrogens, h from -broken up, a hydrogen more at each step, and the place of each
            // that fits
            unsigned int offset = RANK_GRAPH_OFFSET_NONE;
            rank_mass_copy(lowest, value, limbs);
            for (long long moved = -shift; moved <= shift; moved += 1LL)
            {
                if ((rank_mass_compare(value, bin_low, limbs) >= 0) && (rank_mass_compare(value, bin_high, limbs) <= 0))
                {
                    const unsigned int place =
                        rank_graph_device_offset<LIMBS>(block, value, bin_low, bin_high, &room[4u * limbs]);
                    offset = (place < offset) ? place : offset;
                }
                rank_mass_sum(value, block->hydrogen, value, limbs);
            }
            if (offset == RANK_GRAPH_OFFSET_NONE)
            {
                continue;
            }
            const unsigned int peak = bin[RANK_GRAPH_BIN_PEAK];
            unsigned long long *const allowed = &block->allowed[(unsigned long long)peak * RANK_GRAPH_WORDS];
            for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
            {
                const unsigned long long bits = (kind == RANK_GRAPH_MOVED) ? member[word] : ~member[word];
                if ((allowed[word] & bits) != bits)
                {
                    atomicOr(&allowed[word], bits);
                }
            }
            const unsigned int mark = 1u << kind;
            if ((block->explained[peak] & mark) == 0u)
            {
                atomicOr(&block->explained[peak], mark);
            }
            const unsigned int energy = spent & RANK_GRAPH_SPENT_ENERGY;
            if (energy < block->least[peak])
            {
                atomicMin(&block->least[peak], energy);
            }
            const unsigned int shallow = (broken << RANK_GRAPH_SHALLOW_BROKEN) | (energy << RANK_GRAPH_SHALLOW_ENERGY) |
                                         (spent >> RANK_GRAPH_SPENT_BOND);
            if (shallow < block->shallow[peak])
            {
                atomicMin(&block->shallow[peak], shallow);
            }
            if (offset < block->offset[peak])
            {
                atomicMin(&block->offset[peak], offset);
            }
        }
    }
}

// The atoms of `member` that atom `from` reaches with no step over bond `one` or bond `other`, set in `reached`, a
// frontier at a time. The answer is their count, and their mass goes into `mass`
template <unsigned int LIMBS>
__device__ static unsigned int rank_graph_device_reached(const RankGraphCutBlock *block,
                                                         const unsigned long long *member, unsigned int from,
                                                         unsigned int one, unsigned int other,
                                                         unsigned long long *reached, unsigned int *mass)
{
    const RankGraphCompact *const graph = block->graph;
    const unsigned int limbs = RANK_GRAPH_LIMBS(block);
    unsigned long long frontier[RANK_GRAPH_WORDS];
    for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
    {
        reached[word] = 0ULL;
        frontier[word] = 0ULL;
    }
    reached[from / 64u] = 1ULL << (from % 64u);
    frontier[from / 64u] = reached[from / 64u];
    rank_mass_copy(rank_graph_device_atom_mass<LIMBS>(block, from), mass, limbs);
    unsigned int count = 1u;
    int growing = 1;
    while (growing)
    {
        unsigned long long next[RANK_GRAPH_WORDS] = {0ULL, 0ULL, 0ULL, 0ULL};
        for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
        {
            unsigned long long bits = frontier[word];
            while (bits != 0ULL)
            {
                const unsigned int atom = (word * 64u) + (unsigned int)(__ffsll((long long)bits) - 1);
                bits &= bits - 1ULL;
                for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
                {
                    const unsigned int bond = graph->neighbor_bond[at];
                    const unsigned int step = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
                    const unsigned long long bit = 1ULL << (step % 64u);
                    const int open = (bond != one) && (bond != other) && ((member[step / 64u] & bit) != 0ULL) &&
                                     ((reached[step / 64u] & bit) == 0ULL);
                    next[step / 64u] |= open ? bit : 0ULL;
                }
            }
        }
        growing = 0;
        for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
        {
            reached[word] |= next[word];
            frontier[word] = next[word];
            growing = growing || (next[word] != 0ULL);
            count += (unsigned int)__popcll(next[word]);
            unsigned long long bits = next[word];
            while (bits != 0ULL)
            {
                const unsigned int atom = (word * 64u) + (unsigned int)(__ffsll((long long)bits) - 1);
                rank_mass_sum(mass, rank_graph_device_atom_mass<LIMBS>(block, atom), mass, limbs);
                bits &= bits - 1ULL;
            }
        }
    }
    return count;
}

// The two parts of a split of the fragment `member`, `atoms` atoms of mass `mass`: the atoms reached, and the others.
// The call puts and tests each part, `broken` bonds cut of `spent` kJ/mol. The answer is the count of fragments put.
// The room holds RANK_GRAPH_TESTED_MASSES masses and one more
template <unsigned int LIMBS>
__device__ static unsigned long long rank_graph_device_split(const RankGraphCutBlock *block,
                                                             const unsigned long long *member, const unsigned int *mass,
                                                             const unsigned long long *reached,
                                                             const unsigned int *reached_mass, unsigned int broken,
                                                             unsigned int spent, unsigned int *room)
{
    unsigned long long rest[RANK_GRAPH_WORDS];
    for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
    {
        rest[word] = member[word] & ~reached[word];
    }
    unsigned int *const rest_mass = room;
    rank_mass_difference(mass, reached_mass, rest_mass, RANK_GRAPH_LIMBS(block));
    rank_graph_device_tested<LIMBS>(block, reached, reached_mass, broken, spent, &room[RANK_GRAPH_LIMBS(block)]);
    rank_graph_device_tested<LIMBS>(block, rest, rest_mass, broken, spent, &room[RANK_GRAPH_LIMBS(block)]);
    return 2ULL;
}

// A fragment of the first step, put and tested. Then each split of it by one bond or by two ring bonds, each part put
// and tested. Each cut adds the energy of its bonds to `spent`. The answer is the count of fragments put. The room
// holds RANK_GRAPH_TESTED_MASSES masses and two more
template <unsigned int LIMBS>
__device__ static unsigned long long rank_graph_device_stepped(const RankGraphCutBlock *block,
                                                               const unsigned long long *member, unsigned int atoms,
                                                               const unsigned int *mass, unsigned int broken,
                                                               unsigned int spent, unsigned int *room)
{
    const RankGraphCompact *const graph = block->graph;
    unsigned int *const reached_mass = room;
    unsigned int *const split_room = &room[RANK_GRAPH_LIMBS(block)];
    rank_graph_device_tested<LIMBS>(block, member, mass, broken, spent, room);
    unsigned long long put = 1ULL;
    unsigned short ring[RANK_GRAPH_BONDS];
    unsigned int rings = 0u;
    unsigned long long reached[RANK_GRAPH_WORDS];
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int from = graph->end[bond][0];
        const unsigned int to = graph->end[bond][1];
        if (!graph->breaks[bond] || ((member[from / 64u] >> (from % 64u)) & 1ULL) == 0ULL ||
            ((member[to / 64u] >> (to % 64u)) & 1ULL) == 0ULL)
        {
            continue;
        }
        (void)rank_graph_device_reached<LIMBS>(block, member, from, bond, bond, reached, reached_mass);
        if (((reached[to / 64u] >> (to % 64u)) & 1ULL) != 0ULL)
        {
            // the bond's number is below RANK_GRAPH_BONDS, inside unsigned short
            ring[rings] = (unsigned short)bond;
            rings += 1u;
            continue;
        }
        put += rank_graph_device_split<LIMBS>(block, member, mass, reached, reached_mass, broken + 1u,
                                              spent + graph->energy[bond], split_room);
    }
    for (unsigned int one = 0u; one < rings; one += 1u)
    {
        for (unsigned int other = one + 1u; other < rings; other += 1u)
        {
            const unsigned int count = rank_graph_device_reached<LIMBS>(block, member, graph->end[ring[one]][0],
                                                                        ring[one], ring[other], reached, reached_mass);
            if (count == atoms)
            {
                continue;
            }
            put += rank_graph_device_split<LIMBS>(block, member, mass, reached, reached_mass, broken + 2u,
                                                  spent + graph->energy[ring[one]] + graph->energy[ring[other]],
                                                  split_room);
        }
    }
    return put;
}

// A split of the whole graph: each of its two parts a fragment of the first step, with its own splits. The answer is
// the count of fragments put, `spent` the energy of the bonds that made the split. The room holds
// RANK_GRAPH_TESTED_MASSES masses and three more
template <unsigned int LIMBS>
__device__ static unsigned long long rank_graph_device_first_split(
    const RankGraphCutBlock *block, const unsigned long long *whole, unsigned int atoms, const unsigned int *mass,
    const unsigned long long *reached, unsigned int reached_atoms, const unsigned int *reached_mass,
    unsigned int broken, unsigned int spent, unsigned int *room)
{
    unsigned long long rest[RANK_GRAPH_WORDS];
    for (unsigned int word = 0u; word < RANK_GRAPH_WORDS; word += 1u)
    {
        rest[word] = whole[word] & ~reached[word];
    }
    unsigned int *const rest_mass = room;
    rank_mass_difference(mass, reached_mass, rest_mass, RANK_GRAPH_LIMBS(block));
    return rank_graph_device_stepped<LIMBS>(block, reached, reached_atoms, reached_mass, broken, spent,
                                            &room[RANK_GRAPH_LIMBS(block)]) +
           rank_graph_device_stepped<LIMBS>(block, rest, atoms - reached_atoms, rest_mass, broken, spent,
                                            &room[RANK_GRAPH_LIMBS(block)]);
}
#endif

// The cut of each neighbor, one block a neighbor, RANK_GRAPH_DEPTH steps deep. The whole graph is the first fragment.
// Each thread takes bonds of the whole graph. A bond that splits it gives two fragments of the first step, and the
// thread cuts each of them again. A ring bond goes to the block's list, and each thread then takes pairs of ring
// bonds. The cut tests each fragment as it puts it, and keeps none.
//
// Then each atom's votes: one from each explained peak whose explanations allow it. Each mass is of `limbs` limbs: the
// widest ranges two to a query, the whole masses one to a neighbor, and the masses of RANK_GRAPH_MASSES. The room of
// the device holds RANK_GRAPH_THREAD_MASSES masses for each thread, and only the kernel of the room reads it. Each
// block holds `rooms_most` rooms of allowed atoms, of explained peaks, of each peak's least energy cut, and of each
// peak's shallowest cut. That count is the most rooms of a query, and the block uses them again for each neighbor that
// it cuts. Each neighbor's measures of the cut over its explained peaks
typedef struct
{
    const RankGraphCompact *graphs;
    const RankGraphJob *jobs;
    unsigned int job_count;
    unsigned int limbs;
    unsigned int rooms_most;
    const RankGraphQuery *queries;
    const unsigned int *stayed_bins;
    const unsigned int *moved_bins;
    const unsigned int *widest;
    const unsigned int *whole_masses;
    const unsigned int *masses;
    unsigned int *room;
    unsigned long long *allowed;
    unsigned int *explained;
    unsigned int *least;
    unsigned int *shallow;
    unsigned int *offset;
    RankGraphVoted *voted;
} RankGraphCutLaunch;

#if defined(__CUDACC__)
// The cut of each neighbor of the launch, each thread's masses in `thread_room`. A cut built for LIMBS limbs takes
// that count, and one of LIMBS 0 takes the launch's count
template <unsigned int LIMBS>
__device__ static void rank_graph_device_cut(const RankGraphCutLaunch *launch, unsigned int *thread_room)
{
    const RankGraphCompact *const graphs = launch->graphs;
    const RankGraphJob *const jobs = launch->jobs;
    const unsigned int job_count = launch->job_count;
    const unsigned int limbs = (LIMBS != 0u) ? LIMBS : launch->limbs;
    const RankGraphQuery *const queries = launch->queries;
    const unsigned int *const stayed_bins = launch->stayed_bins;
    const unsigned int *const moved_bins = launch->moved_bins;
    const unsigned int *const widest = launch->widest;
    const unsigned int *const whole_masses = launch->whole_masses;
    const unsigned int *const masses = launch->masses;
    unsigned long long *const allowed = launch->allowed;
    unsigned int *const explained = launch->explained;
    unsigned int *const least = launch->least;
    unsigned int *const shallow = launch->shallow;
    unsigned int *const offset = launch->offset;
    RankGraphVoted *const voted = launch->voted;
    const unsigned int bin_words = RANK_GRAPH_BIN_WORDS(limbs);
    unsigned int *const reached_mass = thread_room;
    unsigned int *const split_room = &thread_room[limbs];
    __shared__ unsigned short ring[RANK_GRAPH_BONDS];
    __shared__ unsigned int rings;
    __shared__ unsigned long long fragments;
    __shared__ unsigned int stayed_peaks;
    __shared__ unsigned int moved_peaks;
    __shared__ unsigned long long cut_sum[RANK_GRAPH_CUT_MEASURES];
    __shared__ unsigned int cut_peaks[RANK_GRAPH_CUT_MEASURES];
    for (unsigned int each = blockIdx.x; each < job_count; each += gridDim.x)
    {
        const RankGraphJob job = jobs[each];
        if (!job.read)
        {
            continue;
        }
        const RankGraphQuery query = queries[job.query];
        const RankGraphCompact *const graph = &graphs[each];
        RankGraphCutBlock block;
        block.graph = graph;
        block.bins[RANK_GRAPH_STAYED] = &stayed_bins[query.bin_first * bin_words];
        block.bins[RANK_GRAPH_MOVED] = &moved_bins[query.bin_first * bin_words];
        block.bin_count = query.bins;
        block.limbs = limbs;
        block.widest[RANK_GRAPH_STAYED] = &widest[((2ULL * job.query) + RANK_GRAPH_STAYED) * limbs];
        block.widest[RANK_GRAPH_MOVED] = &widest[((2ULL * job.query) + RANK_GRAPH_MOVED) * limbs];
        block.hydrogen = masses;
        block.atom_mass = &masses[limbs];
        block.whole_mass = &whole_masses[(unsigned long long)each * limbs];
        block.charge = query.charge;
        const unsigned long long block_room = (unsigned long long)blockIdx.x * launch->rooms_most;
        block.allowed = &allowed[block_room * RANK_GRAPH_WORDS];
        block.explained = &explained[block_room];
        block.least = &least[block_room];
        block.shallow = &shallow[block_room];
        block.offset = &offset[block_room];
        for (unsigned int at = threadIdx.x; at < (query.rooms * RANK_GRAPH_WORDS); at += blockDim.x)
        {
            block.allowed[at] = 0ULL;
        }
        for (unsigned int at = threadIdx.x; at < query.rooms; at += blockDim.x)
        {
            block.explained[at] = 0u;
            block.least[at] = 0xFFFFFFFFu;
            block.shallow[at] = 0xFFFFFFFFu;
            block.offset[at] = 0xFFFFFFFFu;
        }
        if (threadIdx.x == 0u)
        {
            rings = 0u;
            fragments = 1ULL;
            stayed_peaks = 0u;
            moved_peaks = 0u;
            for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
            {
                cut_sum[measure] = 0ULL;
                cut_peaks[measure] = 0u;
            }
        }
        unsigned long long whole[RANK_GRAPH_WORDS] = {0ULL, 0ULL, 0ULL, 0ULL};
        for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
        {
            whole[atom / 64u] |= 1ULL << (atom % 64u);
        }
        __syncthreads();
        if (threadIdx.x == 0u)
        {
            rank_graph_device_tested<LIMBS>(&block, whole, block.whole_mass, 0u, 0u, thread_room);
        }
        unsigned long long put = 0ULL;
        unsigned long long reached[RANK_GRAPH_WORDS];
        for (unsigned int bond = threadIdx.x; bond < graph->bonds; bond += blockDim.x)
        {
            if (!graph->breaks[bond])
            {
                continue;
            }
            const unsigned int to = graph->end[bond][1];
            const unsigned int count =
                rank_graph_device_reached<LIMBS>(&block, whole, graph->end[bond][0], bond, bond, reached, reached_mass);
            if (((reached[to / 64u] >> (to % 64u)) & 1ULL) != 0ULL)
            {
                // the bond's number is below RANK_GRAPH_BONDS, inside unsigned short
                ring[atomicAdd(&rings, 1u)] = (unsigned short)bond;
                continue;
            }
            put += rank_graph_device_first_split<LIMBS>(
                &block, whole, graph->atoms, block.whole_mass, reached, count, reached_mass, 1u,
                (bond << RANK_GRAPH_SPENT_BOND) | graph->energy[bond], split_room);
        }
        __syncthreads();
        const unsigned int ring_count = rings;
        const unsigned int pairs = (ring_count * (ring_count - ((ring_count != 0u) ? 1u : 0u))) / 2u;
        for (unsigned int pair = threadIdx.x; pair < pairs; pair += blockDim.x)
        {
            // the pair's two places in the list: the first `one` whose pairs pass `pair`, then the place after it
            unsigned int one = 0u;
            unsigned int before = 0u;
            while ((before + (ring_count - 1u - one)) <= pair)
            {
                before += ring_count - 1u - one;
                one += 1u;
            }
            const unsigned int other = one + 1u + (pair - before);
            const unsigned int count = rank_graph_device_reached<LIMBS>(&block, whole, graph->end[ring[one]][0],
                                                                        ring[one], ring[other], reached, reached_mass);
            if (count == graph->atoms)
            {
                continue;
            }
            put += rank_graph_device_first_split<LIMBS>(&block, whole, graph->atoms, block.whole_mass, reached, count,
                                                        reached_mass, 2u,
                                                        ((unsigned int)ring[one] << RANK_GRAPH_SPENT_BOND) |
                                                            (graph->energy[ring[one]] + graph->energy[ring[other]]),
                                                        split_room);
        }
        atomicAdd(&fragments, put);
        __syncthreads();
        // each atom's votes from the peaks and from the decoys, and the peaks that a fragment explains each way
        for (unsigned int atom = threadIdx.x; atom < graph->atoms; atom += blockDim.x)
        {
            unsigned int votes = 0u;
            unsigned int decoy = 0u;
            for (unsigned int room = 0u; room < query.rooms; room += 1u)
            {
                const unsigned long long word =
                    block.allowed[((unsigned long long)room * RANK_GRAPH_WORDS) + (atom / 64u)];
                const unsigned int vote =
                    ((block.explained[room] != 0u) && (((word >> (atom % 64u)) & 1ULL) != 0ULL)) ? 1u : 0u;
                votes += (room < query.peaks) ? vote : 0u;
                decoy += (room < query.peaks) ? 0u : vote;
            }
            voted[each].votes[atom] = votes;
            voted[each].decoy[atom] = decoy;
        }
        // each explained peak's bit, where the query's peaks fit the bits
        const int peaks_fit = query.peaks <= RANK_GRAPH_PEAK_BITS;
        for (unsigned int peak = threadIdx.x; peak < query.peaks; peak += blockDim.x)
        {
            const unsigned int mark = block.explained[peak];
            if ((mark & (1u << RANK_GRAPH_STAYED)) != 0u)
            {
                atomicAdd(&stayed_peaks, 1u);
            }
            if ((mark & (1u << RANK_GRAPH_MOVED)) != 0u)
            {
                atomicAdd(&moved_peaks, 1u);
            }
            if (mark != 0u)
            {
                const unsigned int fewest = block.shallow[peak] >> RANK_GRAPH_SHALLOW_BROKEN;
                const unsigned int fewest_energy =
                    (block.shallow[peak] >> RANK_GRAPH_SHALLOW_ENERGY) & RANK_GRAPH_SHALLOW_ENERGY_MASK;
                const unsigned int fewest_bond = block.shallow[peak] & RANK_GRAPH_SHALLOW_BOND_MASK;
                atomicAdd(&cut_sum[RANK_GRAPH_CUT_LEAST], (unsigned long long)block.least[peak]);
                atomicAdd(&cut_peaks[RANK_GRAPH_CUT_LEAST], 1u);
                atomicAdd(&cut_sum[RANK_GRAPH_CUT_FEWEST], (unsigned long long)fewest);
                atomicAdd(&cut_peaks[RANK_GRAPH_CUT_FEWEST], 1u);
                if (fewest != 0u)
                {
                    // the scale divides by each count of bonds of a cut, and so the quotient is exact
                    atomicAdd(&cut_sum[RANK_GRAPH_CUT_PER_BOND],
                              (unsigned long long)((fewest_energy * RANK_GRAPH_CUT_SCALE) / fewest));
                    atomicAdd(&cut_peaks[RANK_GRAPH_CUT_PER_BOND], 1u);
                }
                if (fewest == 1u)
                {
                    atomicAdd(&cut_sum[RANK_GRAPH_CUT_ONE], (unsigned long long)fewest_energy);
                    atomicAdd(&cut_peaks[RANK_GRAPH_CUT_ONE], 1u);
                    atomicOr(&voted[each].single_bonds[fewest_bond / 32u], 1u << (fewest_bond % 32u));
                }
            }
            if (peaks_fit && (mark != 0u))
            {
                atomicOr(&voted[each].peak_bits[peak / 32u], 1u << (peak % 32u));
                // an explained peak's key is at most twice RANK_GRAPH_OFFSET_SLOTS and one, inside a byte
                voted[each].peak_offset[peak] = (unsigned char)block.offset[peak];
            }
        }
        if (threadIdx.x == 0u)
        {
            voted[each].peaks_past = peaks_fit ? 0u : 1u;
        }
        for (unsigned int bond = threadIdx.x; bond < graph->bonds; bond += blockDim.x)
        {
            voted[each].bond_energy[bond] = graph->energy[bond];
        }
        __syncthreads();
        if (threadIdx.x == 0u)
        {
            voted[each].fragments = fragments;
            voted[each].full = (fragments > RANK_GRAPH_PIECES) ? 1u : 0u;
            voted[each].stayed_peaks = stayed_peaks;
            voted[each].moved_peaks = moved_peaks;
            for (unsigned int measure = 0u; measure < RANK_GRAPH_CUT_MEASURES; measure += 1u)
            {
                voted[each].cut_sum[measure] = cut_sum[measure];
                voted[each].cut_peaks[measure] = cut_peaks[measure];
            }
        }
        __syncthreads();
    }
}
#endif

// the cut of a count read at run time, each thread's masses in its part of the room of the device
PLATFORM_DEVICE_KERNEL(rank_graph_cut_kernel_0, RankGraphCutLaunch launch)
#if defined(__CUDACC__)
{
    const unsigned long long thread = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x;
    rank_graph_device_cut<0u>(&launch, &launch.room[thread * RANK_GRAPH_THREAD_MASSES * launch.limbs]);
}
#endif

// the cut of each count of RANK_MASS_WIDTHS, each thread's masses in its own local array
#if defined(__CUDACC__)
#define RANK_GRAPH_CUT_KERNEL(limbs_)                                                                                  \
    PLATFORM_DEVICE_KERNEL(rank_graph_cut_kernel_##limbs_, RankGraphCutLaunch launch)                                  \
    {                                                                                                                  \
        unsigned int thread_room[RANK_GRAPH_THREAD_MASSES * limbs_##u];                                                \
        rank_graph_device_cut<limbs_##u>(&launch, thread_room);                                                        \
    }
#else
#define RANK_GRAPH_CUT_KERNEL(limbs_) PLATFORM_DEVICE_KERNEL(rank_graph_cut_kernel_##limbs_, RankGraphCutLaunch launch)
#endif
RANK_MASS_WIDTHS(RANK_GRAPH_CUT_KERNEL)

// the cut kernel of the launch's count of limbs over `blocks` blocks
#define RANK_GRAPH_CUT_CASE(limbs_)                                                                                    \
    case limbs_##u:                                                                                                    \
        return PLATFORM_DEVICE_LAUNCH(rank_graph_cut_kernel_##limbs_, blocks, RANK_GRAPH_CUT_THREADS, 0u, launch);
static int rank_graph_cut_launched(unsigned int blocks, RankGraphCutLaunch launch)
{
    switch (launch.limbs)
    {
        RANK_MASS_WIDTHS(RANK_GRAPH_CUT_CASE)
    default:
        return PLATFORM_DEVICE_LAUNCH(rank_graph_cut_kernel_0, blocks, RANK_GRAPH_CUT_THREADS, 0u, launch);
    }
}

#if defined(__CUDACC__)
// 1 where edit `step` fits site `site` of the graph, as the host's edit of its kind tests it before it settles
__device__ static int rank_graph_device_fits(const RankGraphCompact *graph, const RankGraphStep *step,
                                             unsigned int site)
{
    if (step->kind == RANK_GRAPH_ADD)
    {
        return (graph->hydrogens[site] != 0u) && ((graph->atoms + step->group_atoms) <= RANK_GRAPH_ATOMS) &&
               ((graph->bonds + step->group_bonds + 1u) <= RANK_GRAPH_BONDS);
    }
    if (step->kind == RANK_GRAPH_SATURATE)
    {
        return (graph->order[site] == 2u) || (graph->order[site] == 3u);
    }
    const unsigned int one = graph->end[site][0];
    const unsigned int other = graph->end[site][1];
    if (step->kind == RANK_GRAPH_UNSATURATE)
    {
        return (graph->order[site] == 1u) && (graph->hydrogens[one] != 0u) && (graph->hydrogens[other] != 0u) &&
               !graph->aromatic[one] && !graph->aromatic[other];
    }
    // a chain of the group's links that hangs on the site by a single bond and ends at an atom of one bond
    if ((step->group_atoms == 0u) || (step->group_atoms > RANK_GRAPH_CHAIN))
    {
        return 0;
    }
    for (unsigned int at = graph->neighbor_first[site]; at < graph->neighbor_first[site + 1u]; at += 1u)
    {
        const unsigned int first_bond = graph->neighbor_bond[at];
        unsigned int previous = site;
        unsigned int atom = (graph->end[first_bond][0] == site) ? graph->end[first_bond][1] : graph->end[first_bond][0];
        int matched = graph->order[first_bond] == 1u;
        for (unsigned int link = 0u; matched && (link < step->group_atoms); link += 1u)
        {
            const unsigned int degree = graph->neighbor_first[atom + 1u] - graph->neighbor_first[atom];
            const int last = (link + 1u) == step->group_atoms;
            matched = (graph->element[atom] == step->link_element[link]) &&
                      (graph->hydrogens[atom] == step->link_hydrogens[link]) && (graph->charge[atom] == 0) &&
                      !graph->aromatic[atom] && (degree == (last ? 1u : 2u));
            if (!matched || last)
            {
                continue;
            }
            unsigned int next = RANK_ABSENT;
            for (unsigned int walk = graph->neighbor_first[atom]; walk < graph->neighbor_first[atom + 1u]; walk += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[walk];
                const unsigned int far = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
                next = ((far != previous) && (graph->order[bond] == 1u)) ? far : next;
            }
            matched = next != RANK_ABSENT;
            previous = atom;
            atom = next;
        }
        if (matched)
        {
            return 1;
        }
    }
    return 0;
}

// The atoms whose hydrogen an edit takes: the site of a group put on, and both ends of a bond that rises. The count
// of them, 0 to 2
__device__ static unsigned int rank_graph_device_taking(const RankGraphCompact *graph, const RankGraphStep *step,
                                                        unsigned int site, unsigned int *atom)
{
    atom[0] = (step->kind == RANK_GRAPH_ADD) ? site : graph->end[site][0];
    atom[1] = graph->end[site][1];
    return (step->kind == RANK_GRAPH_ADD) ? 1u : ((step->kind == RANK_GRAPH_UNSATURATE) ? 2u : 0u);
}

// a site's score: an atom's own, and the greater of a bond's two ends
__device__ static int rank_graph_device_site_score(const RankGraphCompact *graph, const int *score,
                                                   const RankGraphStep *step, unsigned int site)
{
    if ((step->kind == RANK_GRAPH_ADD) || (step->kind == RANK_GRAPH_REMOVE))
    {
        return score[site];
    }
    const int one = score[graph->end[site][0]];
    const int other = score[graph->end[site][1]];
    return (one > other) ? one : other;
}

// 1 where pair `index` of the block's edit pairs fits, and the pair with its score into *pair. Both edits fit their
// sites, and the pair is in one order only. The second edit does not undo the first. Each atom that both take a
// hydrogen from has two
__device__ static int rank_graph_device_paired(const RankGraphCompact *graph, const RankGraphStep *steps,
                                               const unsigned char (*fit)[RANK_GRAPH_BONDS], const int *score,
                                               const unsigned char (*edit_pair)[2], const unsigned int *pair_first,
                                               unsigned int edit_pairs, unsigned int index, RankGraphPair *pair)
{
    unsigned int at = 0u;
    while (((at + 1u) < edit_pairs) && (pair_first[at + 1u] <= index))
    {
        at += 1u;
    }
    const unsigned int first = edit_pair[at][0];
    const unsigned int second = edit_pair[at][1];
    const RankGraphStep *const one = &steps[first];
    const RankGraphStep *const other = &steps[second];
    const unsigned int other_sites = (other->kind <= RANK_GRAPH_REMOVE) ? graph->atoms : graph->bonds;
    const unsigned int inside = index - pair_first[at];
    const unsigned int one_site = inside / other_sites;
    const unsigned int other_site = inside % other_sites;
    if (!fit[first][one_site] || !fit[second][other_site] || ((first == second) && (one_site > other_site)) ||
        ((one->inverse == second) && (one_site == other_site)))
    {
        return 0;
    }
    // the same edit twice at one site: a second group on an atom of two hydrogens, or a triple bond that falls twice
    if ((first == second) && (one_site == other_site) && (one->kind != RANK_GRAPH_ADD) &&
        !((one->kind == RANK_GRAPH_SATURATE) && (graph->order[one_site] == 3u)))
    {
        return 0;
    }
    unsigned int one_atom[2];
    unsigned int other_atom[2];
    const unsigned int one_count = rank_graph_device_taking(graph, one, one_site, one_atom);
    const unsigned int other_count = rank_graph_device_taking(graph, other, other_site, other_atom);
    for (unsigned int left = 0u; left < one_count; left += 1u)
    {
        for (unsigned int right = 0u; right < other_count; right += 1u)
        {
            if ((one_atom[left] == other_atom[right]) && (graph->hydrogens[one_atom[left]] < 2u))
            {
                return 0;
            }
        }
    }
    const int sum = rank_graph_device_site_score(graph, score, one, one_site) +
                    rank_graph_device_site_score(graph, score, other, other_site);
    // the edit numbers are below RANK_GRAPH_EDITS and the sites below RANK_GRAPH_BONDS, inside their fields
    pair->edit[0] = (unsigned char)first;
    pair->edit[1] = (unsigned char)second;
    pair->site[0] = (unsigned short)one_site;
    pair->site[1] = (unsigned short)other_site;
    pair->score = sum;
    return 1;
}

// The count of the block's pairs that fit with a score of at least `least`. Each thread of the block calls it
__device__ static unsigned int rank_graph_device_at_least(const RankGraphCompact *graph, const RankGraphStep *steps,
                                                          const unsigned char (*fit)[RANK_GRAPH_BONDS],
                                                          const int *score, const unsigned char (*edit_pair)[2],
                                                          const unsigned int *pair_first, unsigned int edit_pairs,
                                                          int least, unsigned int *counted)
{
    if (threadIdx.x == 0u)
    {
        *counted = 0u;
    }
    __syncthreads();
    const unsigned int total = pair_first[edit_pairs];
    RankGraphPair pair;
    for (unsigned int index = threadIdx.x; index < total; index += blockDim.x)
    {
        if (rank_graph_device_paired(graph, steps, fit, score, edit_pair, pair_first, edit_pairs, index, &pair) &&
            (pair.score >= least))
        {
            atomicAdd(counted, 1u);
        }
    }
    __syncthreads();
    const unsigned int count = *counted;
    __syncthreads();
    return count;
}

// The place of this thread's flag among the flags of the block before it, and the block's count of flags into
// *count. Each thread of the block calls it
__device__ static unsigned int rank_graph_device_place(int flag, unsigned int *warp_count, unsigned int *count)
{
    const unsigned int lane = threadIdx.x % 32u;
    const unsigned int warp = threadIdx.x / 32u;
    const unsigned int ballot = __ballot_sync(0xFFFFFFFFu, flag);
    if (lane == 0u)
    {
        warp_count[warp] = (unsigned int)__popc(ballot);
    }
    __syncthreads();
    unsigned int before = 0u;
    unsigned int total = 0u;
    for (unsigned int other = 0u; other < (blockDim.x / 32u); other += 1u)
    {
        before += (other < warp) ? warp_count[other] : 0u;
        total += warp_count[other];
    }
    __syncthreads();
    *count = total;
    return before + (unsigned int)__popc(ballot & ((1u << lane) - 1u));
}
#endif

// The pairs of edits of each neighbor, one block a neighbor. Each pair of edits whose two differences sum inside the
// query's range of Δ, at each two sites that they fit. Each takes the sum of its two sites' scores, a whole number.
// The threshold is the highest score that RANK_GRAPH_PAIRS pairs reach or pass. A search between the lowest and the
// highest score finds it, and halves the range at each step. The pairs above it go into the neighbor's record, then
// those of it, each in the order of the pairs, to RANK_GRAPH_PAIRS
PLATFORM_DEVICE_KERNEL(rank_graph_pair_kernel, const RankGraphCompact *graphs, const RankGraphJob *jobs,
                       unsigned int job_count, const RankGraphStep *step_table, RankGraphVoted *voted)
#if defined(__CUDACC__)
{
    __shared__ RankGraphStep steps[RANK_GRAPH_EDITS];
    __shared__ unsigned char fit[RANK_GRAPH_EDITS][RANK_GRAPH_BONDS];
    __shared__ int score[RANK_GRAPH_ATOMS];
    __shared__ unsigned char edit_pair[RANK_GRAPH_EDIT_PAIRS][2];
    __shared__ unsigned int pair_first[RANK_GRAPH_EDIT_PAIRS + 1u];
    __shared__ unsigned int edit_pairs;
    __shared__ int lowest;
    __shared__ int highest;
    __shared__ unsigned int counted;
    __shared__ unsigned int warp_count[RANK_GRAPH_PAIR_THREADS / 32u];
    for (unsigned int at = threadIdx.x; at < RANK_GRAPH_EDITS; at += blockDim.x)
    {
        steps[at] = step_table[at];
    }
    for (unsigned int each = blockIdx.x; each < job_count; each += gridDim.x)
    {
        const RankGraphJob job = jobs[each];
        RankGraphVoted *const out = &voted[each];
        __syncthreads();
        if (!job.read || out->full)
        {
            if (threadIdx.x == 0u)
            {
                out->pairs = 0u;
            }
            continue;
        }
        const RankGraphCompact *const graph = &graphs[each];
        for (unsigned int atom = threadIdx.x; atom < graph->atoms; atom += blockDim.x)
        {
            score[atom] = ((int)RANK_GRAPH_DECOYS * (int)out->votes[atom]) - (int)out->decoy[atom];
        }
        for (unsigned int at = threadIdx.x; at < (RANK_GRAPH_EDITS * RANK_GRAPH_BONDS); at += blockDim.x)
        {
            const unsigned int edit = at / RANK_GRAPH_BONDS;
            const unsigned int site = at % RANK_GRAPH_BONDS;
            const unsigned int sites = (steps[edit].kind <= RANK_GRAPH_REMOVE) ? graph->atoms : graph->bonds;
            fit[edit][site] = (site < sites) ? (unsigned char)rank_graph_device_fits(graph, &steps[edit], site) : 0u;
        }
        if (threadIdx.x == 0u)
        {
            lowest = INT_MAX;
            highest = INT_MIN;
            // the pairs of edits, at most one of them a chain taken off, whose sum is inside the range
            unsigned int count = 0u;
            unsigned int total = 0u;
            unsigned int pair_number = 0u;
            for (unsigned int first = 0u; first < RANK_GRAPH_EDITS; first += 1u)
            {
                for (unsigned int second = first; second < RANK_GRAPH_EDITS; second += 1u)
                {
                    const int inside = ((job.pair_inside[pair_number / 64u] >> (pair_number % 64u)) & 1ULL) != 0ULL;
                    pair_number += 1u;
                    const int fits = inside && !((steps[first].kind == RANK_GRAPH_REMOVE) &&
                                                 (steps[second].kind == RANK_GRAPH_REMOVE));
                    if (!fits)
                    {
                        continue;
                    }
                    const unsigned int first_sites =
                        (steps[first].kind <= RANK_GRAPH_REMOVE) ? graph->atoms : graph->bonds;
                    const unsigned int second_sites =
                        (steps[second].kind <= RANK_GRAPH_REMOVE) ? graph->atoms : graph->bonds;
                    // the edit numbers are below RANK_GRAPH_EDITS, inside a byte
                    edit_pair[count][0] = (unsigned char)first;
                    edit_pair[count][1] = (unsigned char)second;
                    pair_first[count] = total;
                    total += first_sites * second_sites;
                    count += 1u;
                }
            }
            pair_first[count] = total;
            edit_pairs = count;
        }
        __syncthreads();
        const unsigned int total = pair_first[edit_pairs];
        RankGraphPair pair;
        for (unsigned int index = threadIdx.x; index < total; index += blockDim.x)
        {
            if (rank_graph_device_paired(graph, steps, fit, score, edit_pair, pair_first, edit_pairs, index, &pair))
            {
                atomicMin(&lowest, pair.score);
                atomicMax(&highest, pair.score);
            }
        }
        __syncthreads();
        // The highest threshold that RANK_GRAPH_PAIRS pairs reach, or the lowest score where fewer pairs fit. Each
        // thread runs the same search on the same counts
        int low = lowest;
        int high = (highest >= lowest) ? highest : lowest;
        while (low < high)
        {
            const int middle = low + ((high - low + 1) / 2);
            const unsigned int reach = rank_graph_device_at_least(graph, steps, fit, score, edit_pair, pair_first,
                                                                  edit_pairs, middle, &counted);
            low = (reach >= RANK_GRAPH_PAIRS) ? middle : low;
            high = (reach >= RANK_GRAPH_PAIRS) ? high : (middle - 1);
        }
        const int threshold = low;
        // the pairs above the threshold, then those of it, each in the order of the pairs
        unsigned int kept = 0u;
        for (unsigned int pass = 0u; pass < 2u; pass += 1u)
        {
            for (unsigned int base = 0u; base < total; base += blockDim.x)
            {
                const unsigned int index = base + threadIdx.x;
                const int fits = (index < total) && rank_graph_device_paired(graph, steps, fit, score, edit_pair,
                                                                             pair_first, edit_pairs, index, &pair);
                const int flag = fits && ((pass == 0u) ? (pair.score > threshold) : (pair.score == threshold));
                unsigned int count = 0u;
                const unsigned int place = kept + rank_graph_device_place(flag, warp_count, &count);
                if (flag && (place < RANK_GRAPH_PAIRS))
                {
                    out->pair[place] = pair;
                }
                kept += count;
            }
        }
        if (threadIdx.x == 0u)
        {
            out->pairs = (kept < RANK_GRAPH_PAIRS) ? kept : RANK_GRAPH_PAIRS;
        }
    }
}
#endif

// the limbs of the masses of the bins that rank_graph_bin_order reads
static unsigned int s_rank_graph_limbs;

// the order of two bins by their low end, then by their peak, for memor.sort
static int rank_graph_bin_order(const void *left, const void *right)
{
    const unsigned int *const one = (const unsigned int *)left;
    const unsigned int *const other = (const unsigned int *)right;
    const int low = rank_mass_compare(&one[RANK_GRAPH_BIN_LOW], &other[RANK_GRAPH_BIN_LOW], s_rank_graph_limbs);
    if (low != 0)
    {
        return low;
    }
    const unsigned int one_peak = one[RANK_GRAPH_BIN_PEAK];
    const unsigned int other_peak = other[RANK_GRAPH_BIN_PEAK];
    return (one_peak < other_peak) ? -1 : ((one_peak > other_peak) ? 1 : 0);
}

// a neighbor's graph as the cut reads it
static void rank_graph_compacted(const RankGraph *graph, RankGraphCompact *compact)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = compact, .bytes = EMBED_SIZEOF(*compact), .val = 0);
    compact->atoms = graph->atoms;
    compact->bonds = graph->bonds;
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        // an atom's number is below RANK_GRAPH_ATOMS, 256, inside a byte
        compact->end[bond][0] = (unsigned char)graph->end[bond][0];
        compact->end[bond][1] = (unsigned char)graph->end[bond][1];
        compact->breaks[bond] = (graph->energy[bond] != 0u) ? 1u : 0u;
        // the energies of the table are at most 1072, inside unsigned short
        compact->energy[bond] = (unsigned short)graph->energy[bond];
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = compact->order, .src = graph->order, .bytes = graph->bonds);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = compact->element, .src = graph->element, .bytes = graph->atoms);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = compact->hydrogens, .src = graph->hydrogens, .bytes = graph->atoms);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = compact->charge, .src = graph->charge, .bytes = graph->atoms);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = compact->aromatic, .src = graph->aromatic, .bytes = graph->atoms);
    for (unsigned int at = 0u; at <= graph->atoms; at += 1u)
    {
        // a place of the bond list is below 2 RANK_GRAPH_BONDS, inside unsigned short
        compact->neighbor_first[at] = (unsigned short)graph->neighbor_first[at];
    }
    for (unsigned int at = 0u; at < (2u * graph->bonds); at += 1u)
    {
        // a bond's number is below RANK_GRAPH_BONDS, inside unsigned short
        compact->neighbor_bond[at] = (unsigned short)graph->neighbor_bond[at];
    }
}

// Each edit of the table as the pairs read it. An edit that puts a group on and the edit that takes the same group off
// undo each other. A bond that falls and one that rises do the same
static void rank_graph_steps_built(RankGraphStep *steps)
{
    for (unsigned int edit = 0u; edit < RANK_GRAPH_EDITS; edit += 1u)
    {
        const RankGraphEdit *const entry = &s_rank_graph_edit[edit];
        RankGraphStep *const step = &steps[edit];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = step, .bytes = EMBED_SIZEOF(*step), .val = 0);
        step->kind = entry->kind;
        step->inverse = RANK_GRAPH_EDITS;
        for (unsigned int other = 0u; other < RANK_GRAPH_EDITS; other += 1u)
        {
            const RankGraphEdit *const pair = &s_rank_graph_edit[other];
            const int groups = (entry->group != EMBED_NULL) && (pair->group != EMBED_NULL) &&
                               EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = entry->group,
                                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = pair->group);
            const int opposite = (entry->kind == (pair->kind ^ 1u)) && ((entry->group == EMBED_NULL) || groups);
            step->inverse = opposite ? other : step->inverse;
        }
        if (entry->group == EMBED_NULL)
        {
            continue;
        }
        const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = entry->group,
                                                             .cap = PLATFORM_TEXT_TO_TERMINATOR);
        if (rank_graph_read(&s_rank_graph_group, entry->group, length) != RANK_GRAPH_READ)
        {
            step->kind = RANK_GRAPH_REMOVE;
            continue;
        }
        step->group_atoms = s_rank_graph_group.atoms;
        step->group_bonds = s_rank_graph_group.bonds;
        const int chain = (entry->kind == RANK_GRAPH_REMOVE) && (s_rank_graph_group.atoms <= RANK_GRAPH_CHAIN);
        step->group_atoms = ((entry->kind == RANK_GRAPH_REMOVE) && !chain) ? 0u : step->group_atoms;
        for (unsigned int link = 0u; chain && (link < s_rank_graph_group.atoms); link += 1u)
        {
            step->link_element[link] = s_rank_graph_group.element[link];
            step->link_hydrogens[link] = s_rank_graph_group.hydrogens[link] - ((link == 0u) ? 1u : 0u);
        }
    }
}

// The masses that the cut reads, each of `limbs` limbs. First the mass of hydrogen, then each atom's mass with its
// hydrogens, by its element and its count of hydrogens. The room holds one mass
static void rank_graph_masses_built(const long long *element_mass, unsigned int *masses, unsigned int *room,
                                    unsigned int limbs)
{
    rank_mass_of(element_mass[RANK_GRAPH_HYDROGEN], masses, limbs);
    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
    {
        rank_mass_of(element_mass[element], room, limbs);
        for (unsigned int hydrogens = 0u; hydrogens < RANK_GRAPH_HYDROGEN_KINDS; hydrogens += 1u)
        {
            unsigned int *const out = &masses[(1u + (element * RANK_GRAPH_HYDROGEN_KINDS) + hydrogens) * limbs];
            rank_mass_times(masses, (long long)hydrogens, out, limbs);
            rank_mass_sum(out, room, out, limbs);
        }
    }
}

// The shift of each copy of the peaks, its count of daltons times the mass of carbon over 12, each of `limbs` limbs.
// 0 where the mass of carbon is not a whole count of twelfths. The room holds three masses
static int rank_graph_shifts_built(const long long *element_mass, unsigned int *shifts, unsigned int *room,
                                   unsigned int limbs)
{
    unsigned int *const carbon = room;
    unsigned int *const dalton = &room[limbs];
    unsigned int *const back = &room[2u * limbs];
    rank_mass_of(element_mass[RANK_GRAPH_CARBON], carbon, limbs);
    rank_mass_quotient(carbon, RANK_GRAPH_CARBON_DALTONS, 0, dalton, limbs);
    for (unsigned int copy = 0u; copy < RANK_GRAPH_COPIES; copy += 1u)
    {
        rank_mass_times(dalton, s_rank_graph_shift_dalton[copy], &shifts[copy * limbs], limbs);
    }
    rank_mass_times(dalton, RANK_GRAPH_CARBON_DALTONS, back, limbs);
    return rank_mass_compare(carbon, back, limbs) == 0;
}

// the device's cells of the cut, each taken once at its bound
typedef struct
{
    RankGraphCompact *graphs;
    embed_word graphs_room;
    RankGraphJob *jobs;
    embed_word jobs_room;
    RankGraphQuery *queries;
    embed_word queries_room;
    unsigned int *stayed_bins;
    embed_word stayed_bins_room;
    unsigned int *moved_bins;
    embed_word moved_bins_room;
    unsigned int *widest;
    embed_word widest_room;
    unsigned int *whole_masses;
    embed_word whole_masses_room;
    unsigned int *masses;
    embed_word masses_room;
    unsigned int *thread_masses;
    embed_word thread_masses_room;
    unsigned long long *allowed;
    embed_word allowed_room;
    unsigned int *explained;
    embed_word explained_room;
    unsigned int *least;
    embed_word least_room;
    unsigned int *shallow;
    embed_word shallow_room;
    unsigned int *offset;
    embed_word offset_room;
    RankGraphVoted *voted;
    embed_word voted_room;
    RankGraphStep *steps;
    embed_word steps_room;
} RankGraphCutDevice;

// The bins of one query, from bin_first of the two cells of bins, and its widest range of each kind. A bin of each lit
// peak of each copy. The stayed bin is the peak's range and the copy's shift. The moved bin is that less the query's
// mass range. Each kind's bins then in low order
static void rank_graph_query_binned(const RankGraphNeighbor *one, const unsigned int *shifts, RankGraphQuery *record,
                                    unsigned int *stayed_bins, unsigned int *moved_bins, unsigned int *widest,
                                    unsigned int *bin_room, unsigned int *room)
{
    const unsigned int limbs = one->mass_limbs;
    const unsigned int bin_words = RANK_GRAPH_BIN_WORDS(limbs);
    unsigned int *const kind_bins[2] = {stayed_bins, moved_bins};
    rank_mass_of(0LL, &widest[RANK_GRAPH_STAYED * limbs], limbs);
    rank_mass_of(0LL, &widest[RANK_GRAPH_MOVED * limbs], limbs);
    for (unsigned int room_at = 0u; room_at < record->rooms; room_at += 1u)
    {
        const unsigned int peak = room_at % one->peaks;
        const unsigned int *const peak_low = &one->peak_low[peak * limbs];
        const unsigned int *const peak_high = &one->peak_high[peak * limbs];
        if (!one->peak_lit[peak] || (rank_mass_compare(peak_low, peak_high, limbs) > 0))
        {
            continue;
        }
        const unsigned int *const shift = &shifts[(room_at / one->peaks) * limbs];
        unsigned int *const stayed = &stayed_bins[record->bins * bin_words];
        unsigned int *const moved = &moved_bins[record->bins * bin_words];
        stayed[RANK_GRAPH_BIN_PEAK] = room_at;
        moved[RANK_GRAPH_BIN_PEAK] = room_at;
        rank_mass_sum(peak_low, shift, &stayed[RANK_GRAPH_BIN_LOW], limbs);
        rank_mass_sum(peak_high, shift, &stayed[RANK_GRAPH_BIN_LOW + limbs], limbs);
        rank_mass_difference(&stayed[RANK_GRAPH_BIN_LOW], one->mass_high, &moved[RANK_GRAPH_BIN_LOW], limbs);
        rank_mass_difference(&stayed[RANK_GRAPH_BIN_LOW + limbs], one->mass_low, &moved[RANK_GRAPH_BIN_LOW + limbs],
                             limbs);
        record->bins += 1u;
        for (unsigned int kind = 0u; kind < 2u; kind += 1u)
        {
            const unsigned int *const bin = (kind == RANK_GRAPH_MOVED) ? moved : stayed;
            unsigned int *const kind_widest = &widest[kind * limbs];
            rank_mass_difference(&bin[RANK_GRAPH_BIN_LOW + limbs], &bin[RANK_GRAPH_BIN_LOW], room, limbs);
            rank_mass_larger(kind_widest, room, kind_widest, limbs);
        }
    }
    s_rank_graph_limbs = limbs;
    for (unsigned int kind = 0u; kind < 2u; kind += 1u)
    {
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = kind_bins[kind], .bytes = bin_words * EMBED_SIZEOF(unsigned int),
                   .scratch = bin_room, .count = record->bins, .order = rank_graph_bin_order);
    }
}

// 1 in the job's pair_inside for each pair of edits, one order of each, where the sum is inside the query's range. The
// sum is the pair's two differences of mass and the whole mass. The room holds one mass
static void rank_graph_pairs_inside(const RankGraphNeighbor *one, const unsigned int *whole, const unsigned int *deltas,
                                    const unsigned char *delta_read, RankGraphJob *record, unsigned int *room)
{
    const unsigned int limbs = one->mass_limbs;
    unsigned int pair_number = 0u;
    for (unsigned int first = 0u; first < RANK_GRAPH_EDITS; first += 1u)
    {
        for (unsigned int second = first; second < RANK_GRAPH_EDITS; second += 1u)
        {
            rank_mass_sum(whole, &deltas[first * limbs], room, limbs);
            rank_mass_sum(room, &deltas[second * limbs], room, limbs);
            const int inside = delta_read[first] && delta_read[second] &&
                               (rank_mass_compare(room, one->mass_low, limbs) >= 0) &&
                               (rank_mass_compare(room, one->mass_high, limbs) <= 0);
            record->pair_inside[pair_number / 64u] |= inside ? (1ULL << (pair_number % 64u)) : 0ULL;
            pair_number += 1u;
        }
    }
}

int rank_graph_cut(SimResults *results, const RankGraphNeighbor *neighbor, RankGraphVoted *voted, unsigned int jobs,
                   unsigned long long *microseconds, unsigned long long *pair_microseconds)
{
    const unsigned long long started = engine_clock_microseconds();
    if (jobs == 0u)
    {
        return 1;
    }
    const unsigned int limbs = neighbor[0].mass_limbs;
    const unsigned int bin_words = RANK_GRAPH_BIN_WORDS(limbs);
    const long long *const element_mass = neighbor[0].element_mass;
    unsigned int *const host_room = neighbor[0].mass_room;
    // the queries, their bins, and the rooms of allowed atoms of each block: the most rooms of a query
    unsigned int query_count = 0u;
    unsigned long long bin_total = 0ULL;
    unsigned int peaks_most = 0u;
    for (unsigned int job = 0u; job < jobs; job += 1u)
    {
        const int opens = (job == 0u) || (voted[job].query != voted[job - 1u].query);
        query_count += opens ? 1u : 0u;
        bin_total += opens ? ((unsigned long long)neighbor[job].peaks * RANK_GRAPH_COPIES) : 0ULL;
        peaks_most = (neighbor[job].peaks > peaks_most) ? neighbor[job].peaks : peaks_most;
    }
    const unsigned int blocks_most = (jobs < RANK_GRAPH_CUT_BLOCKS) ? jobs : RANK_GRAPH_CUT_BLOCKS;
    const unsigned int rooms_most = peaks_most * RANK_GRAPH_COPIES;
    const unsigned long long bin_cell_words = (bin_total + 1ULL) * bin_words;
    const unsigned long long widest_words = ((2ULL * query_count) + 1ULL) * limbs;
    const unsigned long long whole_words = ((unsigned long long)jobs + 1ULL) * limbs;
    const unsigned long long mass_words = (unsigned long long)RANK_GRAPH_MASSES * limbs;
    RankGraphCompact *const graphs = (RankGraphCompact *)rank_cell(jobs, EMBED_SIZEOF(RankGraphCompact), 1);
    RankGraphJob *const job_records = (RankGraphJob *)rank_cell(jobs, EMBED_SIZEOF(RankGraphJob), 1);
    RankGraphQuery *const queries = (RankGraphQuery *)rank_cell(query_count, EMBED_SIZEOF(RankGraphQuery), 1);
    unsigned int *const stayed_bins = (unsigned int *)rank_cell(bin_cell_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const moved_bins = (unsigned int *)rank_cell(bin_cell_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const bin_room = (unsigned int *)rank_cell(
        (((unsigned long long)peaks_most * RANK_GRAPH_COPIES) + 1ULL) * bin_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const widest = (unsigned int *)rank_cell(widest_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const whole_masses = (unsigned int *)rank_cell(whole_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const masses = (unsigned int *)rank_cell(mass_words, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const deltas =
        (unsigned int *)rank_cell(((unsigned long long)RANK_GRAPH_EDITS + 1ULL) * limbs, EMBED_SIZEOF(unsigned int), 1);
    unsigned int *const shifts = (unsigned int *)rank_cell(((unsigned long long)RANK_GRAPH_COPIES + 1ULL) * limbs,
                                                           EMBED_SIZEOF(unsigned int), 1);
    if (rank_cells_refused(results))
    {
        return 0;
    }
    // the cells given back as the cut ends, the newest first
    void *const host_cells[] = {shifts,     deltas,      masses,  whole_masses, widest, bin_room,
                                moved_bins, stayed_bins, queries, job_records,  graphs};
    // the masses of the atoms, the differences of the edits, and the shifts of the copies of the peaks
    rank_graph_masses_built(element_mass, masses, host_room, limbs);
    unsigned char delta_read[RANK_GRAPH_EDITS];
    for (unsigned int edit = 0u; edit < RANK_GRAPH_EDITS; edit += 1u)
    {
        delta_read[edit] = (unsigned char)rank_graph_delta(&s_rank_graph_edit[edit], element_mass,
                                                           &deltas[edit * limbs], host_room, limbs);
    }
    int ok = rank_graph_shifts_built(element_mass, shifts, host_room, limbs);
    if (!ok)
    {
        mmgr_line_put(&results->line, "  graph: the mass of carbon is not a whole count of twelfths");
        rank_line_end(results);
    }
    // each neighbor's graph read, and each query's bins in low order
    unsigned int query = 0u;
    unsigned long long bin_first = 0ULL;
    for (unsigned int job = 0u; ok && (job < jobs); job += 1u)
    {
        const RankGraphNeighbor *const one = &neighbor[job];
        if ((job == 0u) || (voted[job].query != voted[job - 1u].query))
        {
            query = (job == 0u) ? 0u : (query + 1u);
            RankGraphQuery *const record = &queries[query];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
            record->bin_first = bin_first;
            record->peaks = one->peaks;
            record->rooms = one->peaks * RANK_GRAPH_COPIES;
            record->charge = one->charge;
            rank_graph_query_binned(one, shifts, record, &stayed_bins[bin_first * bin_words],
                                    &moved_bins[bin_first * bin_words], &widest[2ULL * query * limbs], bin_room,
                                    host_room);
            bin_first += record->bins;
        }
        RankGraphJob *const record = &job_records[job];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = EMBED_SIZEOF(*record), .val = 0);
        record->query = query;
        record->read = rank_graph_read(&s_rank_graph_neighbor, one->smiles, one->smiles_length) == RANK_GRAPH_READ;
        voted[job].read = (unsigned int)record->read;
        if (record->read)
        {
            unsigned int *const whole = &whole_masses[(unsigned long long)job * limbs];
            rank_graph_compacted(&s_rank_graph_neighbor, &graphs[job]);
            rank_graph_mass(&s_rank_graph_neighbor, element_mass, whole, host_room, limbs);
            rank_graph_pairs_inside(one, whole, deltas, delta_read, record, host_room);
        }
    }
    // the device's cells, the records crossed in, the cut and the pairs, and the votes and pairs crossed out
    RankGraphStep steps[RANK_GRAPH_EDITS];
    rank_graph_steps_built(steps);
    RankGraphCutDevice device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    const embed_word bin_bytes = (embed_word)bin_cell_words * EMBED_SIZEOF(unsigned int);
    const embed_word widest_bytes = (embed_word)widest_words * EMBED_SIZEOF(unsigned int);
    const embed_word whole_bytes = (embed_word)whole_words * EMBED_SIZEOF(unsigned int);
    const embed_word mass_bytes = (embed_word)mass_words * EMBED_SIZEOF(unsigned int);
    const embed_word voted_bytes = (embed_word)jobs * EMBED_SIZEOF(RankGraphVoted);
    ok = ok &&
         rank_device_taken((void **)&device.graphs, &device.graphs_room,
                           (embed_word)jobs * EMBED_SIZEOF(RankGraphCompact)) &&
         rank_device_taken((void **)&device.jobs, &device.jobs_room, (embed_word)jobs * EMBED_SIZEOF(RankGraphJob)) &&
         rank_device_taken((void **)&device.queries, &device.queries_room,
                           (embed_word)query_count * EMBED_SIZEOF(RankGraphQuery)) &&
         rank_device_taken((void **)&device.stayed_bins, &device.stayed_bins_room, bin_bytes) &&
         rank_device_taken((void **)&device.moved_bins, &device.moved_bins_room, bin_bytes) &&
         rank_device_taken((void **)&device.widest, &device.widest_room, widest_bytes) &&
         rank_device_taken((void **)&device.whole_masses, &device.whole_masses_room, whole_bytes) &&
         rank_device_taken((void **)&device.masses, &device.masses_room, mass_bytes) &&
         rank_device_taken((void **)&device.voted, &device.voted_room, voted_bytes) &&
         rank_device_taken((void **)&device.steps, &device.steps_room, EMBED_SIZEOF(steps));
    // The blocks of the cut: as many as the free bytes hold, each with its rooms and its threads' masses, and at most
    // blocks_most. Half of the free bytes go to the blocks, and the rest stays for the cells' alignment
    const unsigned long long thread_block_bytes = (limbs <= RANK_MASS_WIDTH_MOST)
                                                      ? 0ULL
                                                      : ((unsigned long long)RANK_GRAPH_CUT_THREADS *
                                                         RANK_GRAPH_THREAD_MASSES * limbs * EMBED_SIZEOF(unsigned int));
    const unsigned long long block_bytes =
        ((unsigned long long)rooms_most *
         ((RANK_GRAPH_WORDS * EMBED_SIZEOF(unsigned long long)) + (4u * EMBED_SIZEOF(unsigned int)))) +
        thread_block_bytes + 1ULL;
    unsigned long long free_bytes = 0ULL;
    ok = ok && platform_device_free_read(&free_bytes);
    const unsigned long long blocks_held = (free_bytes / 2ULL) / block_bytes;
    // the blocks are at most blocks_most, which an unsigned int holds
    const unsigned int blocks = (unsigned int)((blocks_held < blocks_most) ? blocks_held : blocks_most);
    if (ok && (blocks == 0u))
    {
        rank_line_decimal(results, "  graph: a block of the cut needs ", block_bytes);
        rank_line_decimal(results, " bytes, past half of the device's free ", free_bytes);
        rank_line_end(results);
        ok = 0;
    }
    const unsigned long long room_total = (unsigned long long)blocks * rooms_most;
    const embed_word thread_bytes = (embed_word)(blocks * thread_block_bytes);
    ok = ok &&
         ((limbs <= RANK_MASS_WIDTH_MOST) ||
          rank_device_taken((void **)&device.thread_masses, &device.thread_masses_room, thread_bytes)) &&
         rank_device_taken((void **)&device.allowed, &device.allowed_room,
                           (embed_word)(room_total + 1ULL) * RANK_GRAPH_WORDS * EMBED_SIZEOF(unsigned long long)) &&
         rank_device_taken((void **)&device.explained, &device.explained_room,
                           (embed_word)(room_total + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
         rank_device_taken((void **)&device.offset, &device.offset_room,
                           (embed_word)(room_total + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
         rank_device_taken((void **)&device.shallow, &device.shallow_room,
                           (embed_word)(room_total + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
         rank_device_taken((void **)&device.least, &device.least_room,
                           (embed_word)(room_total + 1ULL) * EMBED_SIZEOF(unsigned int));
    ok =
        ok && platform_device_crossed_into(device.steps, steps, EMBED_SIZEOF(steps)) &&
        platform_device_crossed_into(device.graphs, graphs, (embed_word)jobs * EMBED_SIZEOF(RankGraphCompact)) &&
        platform_device_crossed_into(device.jobs, job_records, (embed_word)jobs * EMBED_SIZEOF(RankGraphJob)) &&
        platform_device_crossed_into(device.queries, queries, (embed_word)query_count * EMBED_SIZEOF(RankGraphQuery)) &&
        platform_device_crossed_into(device.stayed_bins, stayed_bins, bin_bytes) &&
        platform_device_crossed_into(device.moved_bins, moved_bins, bin_bytes) &&
        platform_device_crossed_into(device.widest, widest, widest_bytes) &&
        platform_device_crossed_into(device.whole_masses, whole_masses, whole_bytes) &&
        platform_device_crossed_into(device.masses, masses, mass_bytes) &&
        platform_device_crossed_into(device.voted, voted, voted_bytes);
    const RankGraphCutLaunch launch = {device.graphs,
                                       device.jobs,
                                       jobs,
                                       limbs,
                                       rooms_most,
                                       device.queries,
                                       device.stayed_bins,
                                       device.moved_bins,
                                       device.widest,
                                       device.whole_masses,
                                       device.masses,
                                       device.thread_masses,
                                       device.allowed,
                                       device.explained,
                                       device.least,
                                       device.shallow,
                                       device.offset,
                                       device.voted};
    ok = ok && rank_graph_cut_launched(blocks, launch);
    ok = ok && platform_device_waited();
    const unsigned long long pair_started = engine_clock_microseconds();
    ok = ok &&
         PLATFORM_DEVICE_LAUNCH(rank_graph_pair_kernel, blocks_most, RANK_GRAPH_PAIR_THREADS, 0u, device.graphs,
                                device.jobs, jobs, device.steps, device.voted) &&
         platform_device_waited() && platform_device_crossed_out(voted, device.voted, voted_bytes);
    *pair_microseconds += engine_clock_microseconds() - pair_started;
    void *const device_cells[] = {device.offset,      device.shallow,      device.least,   device.steps,
                                  device.voted,       device.explained,    device.allowed, device.thread_masses,
                                  device.masses,      device.whole_masses, device.widest,  device.moved_bins,
                                  device.stayed_bins, device.queries,      device.jobs,    device.graphs};
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(device_cells) / EMBED_SIZEOF(device_cells[0]));
         cell += 1u)
    {
        platform_device_given(device_cells[cell], platform_place_g_program_owner);
    }
    for (unsigned int cell = 0u; cell < (unsigned int)(EMBED_SIZEOF(host_cells) / EMBED_SIZEOF(host_cells[0]));
         cell += 1u)
    {
        rank_cell_released(host_cells[cell]);
    }
    if (!ok)
    {
        mmgr_line_put(&results->line, "  graph: the cut failed on the device");
        rank_line_end(results);
    }
    *microseconds += engine_clock_microseconds() - started;
    return ok;
}

// ---- the edits ----

// the bond between two atoms, RANK_ABSENT where none is
static unsigned int rank_graph_bond_between(const RankGraph *graph, unsigned int one, unsigned int other)
{
    for (unsigned int at = graph->neighbor_first[one]; at < graph->neighbor_first[one + 1u]; at += 1u)
    {
        const unsigned int bond = graph->neighbor_bond[at];
        if ((graph->end[bond][0] == other) || (graph->end[bond][1] == other))
        {
            return bond;
        }
    }
    return RANK_ABSENT;
}

// The graph with a group put on atom `site` in place of one of its hydrogens. 0 where the site has no hydrogen or the
// bounds do not hold
static int rank_graph_added(const RankGraph *graph, unsigned int site, const RankGraph *group, RankGraph *out)
{
    if ((graph->hydrogens[site] == 0u) || ((graph->atoms + group->atoms) > RANK_GRAPH_ATOMS) ||
        ((graph->bonds + group->bonds + 1u) > RANK_GRAPH_BONDS))
    {
        return 0;
    }
    *out = *graph;
    out->hydrogens[site] -= 1u;
    for (unsigned int atom = 0u; atom < group->atoms; atom += 1u)
    {
        // the group's hydrogens are its implicit ones: its first atom gives one to the bond to the site
        const unsigned int hydrogens = group->hydrogens[atom] - ((atom == 0u) ? 1u : 0u);
        (void)rank_graph_atom_added(out, group->element[atom], group->aromatic[atom], 1, hydrogens,
                                    group->charge[atom]);
    }
    for (unsigned int bond = 0u; bond < group->bonds; bond += 1u)
    {
        (void)rank_graph_bond_added(out, graph->atoms + group->end[bond][0], graph->atoms + group->end[bond][1],
                                    group->order[bond]);
    }
    (void)rank_graph_bond_added(out, site, graph->atoms, 1u);
    out->bracket[site] = 1u;
    return rank_graph_settled(out);
}

// The graph with the chain of `group` taken off atom `site`, a hydrogen in its place. The chain starts at a neighbor
// of the site by a single bond. Each atom of it matches the group's element and hydrogens, and it ends at an atom of
// one bond. 0 where no such chain hangs on the site
static int rank_graph_removed(const RankGraph *graph, unsigned int site, const RankGraph *group, RankGraph *out)
{
    for (unsigned int at = graph->neighbor_first[site]; at < graph->neighbor_first[site + 1u]; at += 1u)
    {
        const unsigned int first_bond = graph->neighbor_bond[at];
        unsigned int previous = site;
        unsigned int atom = (graph->end[first_bond][0] == site) ? graph->end[first_bond][1] : graph->end[first_bond][0];
        unsigned char taken[RANK_GRAPH_ATOMS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = taken, .bytes = EMBED_SIZEOF(taken), .val = 0);
        int matched = graph->order[first_bond] == 1u;
        for (unsigned int link = 0u; matched && (link < group->atoms); link += 1u)
        {
            const unsigned int degree = graph->neighbor_first[atom + 1u] - graph->neighbor_first[atom];
            const unsigned int hydrogens = group->hydrogens[link] - ((link == 0u) ? 1u : 0u);
            const int last = (link + 1u) == group->atoms;
            matched = (graph->element[atom] == group->element[link]) && (graph->hydrogens[atom] == hydrogens) &&
                      (graph->charge[atom] == 0) && !graph->aromatic[atom] && (degree == (last ? 1u : 2u));
            taken[atom] = 1u;
            if (!matched || last)
            {
                continue;
            }
            // the chain's next atom: the neighbor that is not the one before
            unsigned int next = RANK_ABSENT;
            for (unsigned int step = graph->neighbor_first[atom]; step < graph->neighbor_first[atom + 1u]; step += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[step];
                const unsigned int other = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
                next = ((other != previous) && (graph->order[bond] == 1u)) ? other : next;
            }
            matched = next != RANK_ABSENT;
            previous = atom;
            atom = next;
        }
        if (!matched)
        {
            continue;
        }
        // the graph again without the chain's atoms, the site with one more hydrogen
        unsigned int renamed[RANK_GRAPH_ATOMS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
        for (unsigned int kept = 0u; kept < graph->atoms; kept += 1u)
        {
            renamed[kept] = RANK_ABSENT;
            if (taken[kept])
            {
                continue;
            }
            renamed[kept] = out->atoms;
            const unsigned int hydrogens = graph->hydrogens[kept] + ((kept == site) ? 1u : 0u);
            (void)rank_graph_atom_added(out, graph->element[kept], graph->aromatic[kept], 1, hydrogens,
                                        graph->charge[kept]);
        }
        for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
        {
            const unsigned int one = renamed[graph->end[bond][0]];
            const unsigned int other = renamed[graph->end[bond][1]];
            if ((one != RANK_ABSENT) && (other != RANK_ABSENT))
            {
                (void)rank_graph_bond_added(out, one, other, graph->order[bond]);
            }
        }
        return rank_graph_settled(out);
    }
    return 0;
}

// The graph with bond `bond` one order lower and a hydrogen more on each end (`rise` 0), or one order higher and a
// hydrogen less on each end (`rise` 1). Aromatic bonds do not change. 0 where the bond does not allow it
static int rank_graph_reordered(const RankGraph *graph, unsigned int bond, int rise, RankGraph *out)
{
    const unsigned int one = graph->end[bond][0];
    const unsigned int other = graph->end[bond][1];
    const unsigned int order = graph->order[bond];
    const int fits = rise ? ((order == 1u) && (graph->hydrogens[one] != 0u) && (graph->hydrogens[other] != 0u) &&
                             !graph->aromatic[one] && !graph->aromatic[other])
                          : ((order == 2u) || (order == 3u));
    if (!fits)
    {
        return 0;
    }
    *out = *graph;
    // the order is 1 to 3, and so it fits a byte
    out->order[bond] = (unsigned char)(rise ? (order + 1u) : (order - 1u));
    out->hydrogens[one] = (unsigned char)(rise ? (graph->hydrogens[one] - 1u) : (graph->hydrogens[one] + 1u));
    out->hydrogens[other] = (unsigned char)(rise ? (graph->hydrogens[other] - 1u) : (graph->hydrogens[other] + 1u));
    out->bracket[one] = 1u;
    out->bracket[other] = 1u;
    return rank_graph_settled(out);
}

// the graph with edit `edit` of the table at `site`, its group read into `group`. 0 where the edit does not fit
static int rank_graph_edited(const RankGraph *graph, unsigned int edit, unsigned int site, const RankGraph *group,
                             RankGraph *out)
{
    const unsigned int kind = s_rank_graph_edit[edit].kind;
    if (kind == RANK_GRAPH_ADD)
    {
        return rank_graph_added(graph, site, group, out);
    }
    if (kind == RANK_GRAPH_REMOVE)
    {
        return rank_graph_removed(graph, site, group, out);
    }
    return rank_graph_reordered(graph, site, kind == RANK_GRAPH_UNSATURATE, out);
}

// ---- the same graph ----

// Each atom's color, refined over the joint field of two graphs until the count of colors does not rise. A color
// starts as the atom's element, hydrogens, charge and aromatic mark. A step makes a new color of the old color and
// the sorted (order, color) of the atom's bonds
#define RANK_GRAPH_SIGNATURE (1u + RANK_GRAPH_DEGREE)

static int rank_graph_pair_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

typedef struct
{
    unsigned int value[RANK_GRAPH_SIGNATURE];
    unsigned int atom;
} RankGraphSignature;

static RankGraphSignature s_rank_graph_signature[2u * RANK_GRAPH_ATOMS];
static RankGraphSignature s_rank_graph_signature_room[2u * RANK_GRAPH_ATOMS];

static int rank_graph_signature_order(const void *left, const void *right)
{
    const RankGraphSignature *const one = (const RankGraphSignature *)left;
    const RankGraphSignature *const other = (const RankGraphSignature *)right;
    for (unsigned int at = 0u; at < RANK_GRAPH_SIGNATURE; at += 1u)
    {
        if (one->value[at] != other->value[at])
        {
            return (one->value[at] < other->value[at]) ? -1 : 1;
        }
    }
    return (one->atom < other->atom) ? -1 : ((one->atom > other->atom) ? 1 : 0);
}

static int rank_graph_signature_same(const RankGraphSignature *one, const RankGraphSignature *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->value, .other = other->value,
                      .bytes = EMBED_SIZEOF(one->value)) == 0;
}

// the graph of joint atom `atom`, and its atom there
static const RankGraph *rank_graph_side(const RankGraph *one, const RankGraph *other, unsigned int atom,
                                        unsigned int *local)
{
    *local = (atom < one->atoms) ? atom : (atom - one->atoms);
    return (atom < one->atoms) ? one : other;
}

// The joint colors of two graphs, refined. The answer is the count of colors
static unsigned int rank_graph_colored(const RankGraph *one, const RankGraph *other, unsigned int *color)
{
    const unsigned int joint = one->atoms + other->atoms;
    unsigned int colors = 0u;
    for (unsigned int round = 0u; round <= joint; round += 1u)
    {
        for (unsigned int atom = 0u; atom < joint; atom += 1u)
        {
            unsigned int local = 0u;
            const RankGraph *const graph = rank_graph_side(one, other, atom, &local);
            RankGraphSignature *const signature = &s_rank_graph_signature[atom];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = signature->value, .bytes = EMBED_SIZEOF(signature->value),
                       .val = 0);
            signature->atom = atom;
            // the first round's color: element, hydrogens, charge and mark, each inside a byte
            signature->value[0] = (round == 0u) ? ((unsigned int)graph->element[local] << 24u) |
                                                      ((unsigned int)graph->hydrogens[local] << 16u) |
                                                      ((unsigned int)(unsigned char)graph->charge[local] << 8u) |
                                                      graph->aromatic[local]
                                                : color[atom];
            unsigned int pair[RANK_GRAPH_DEGREE];
            unsigned int pairs = 0u;
            for (unsigned int at = graph->neighbor_first[local];
                 (round != 0u) && (at < graph->neighbor_first[local + 1u]); at += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[at];
                const unsigned int next = (graph->end[bond][0] == local) ? graph->end[bond][1] : graph->end[bond][0];
                const unsigned int joint_next = (graph == one) ? next : (one->atoms + next);
                pair[pairs] = (color[joint_next] << 3u) | graph->order[bond];
                pairs += 1u;
            }
            unsigned int pair_room[RANK_GRAPH_DEGREE];
            EMBED_CALL(memor.sort, MemoriaCfg, .dst = pair, .bytes = EMBED_SIZEOF(unsigned int), .scratch = pair_room,
                       .count = pairs, .order = rank_graph_pair_order);
            for (unsigned int at = 0u; at < pairs; at += 1u)
            {
                signature->value[1u + at] = pair[at] + 1u;
            }
        }
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_signature, .bytes = EMBED_SIZEOF(RankGraphSignature),
                   .scratch = s_rank_graph_signature_room, .count = joint, .order = rank_graph_signature_order);
        unsigned int count = 0u;
        for (unsigned int at = 0u; at < joint; at += 1u)
        {
            count += ((at == 0u) ||
                      !rank_graph_signature_same(&s_rank_graph_signature[at - 1u], &s_rank_graph_signature[at]))
                         ? 1u
                         : 0u;
            color[s_rank_graph_signature[at].atom] = count;
        }
        if ((round != 0u) && (count == colors))
        {
            break;
        }
        colors = count;
    }
    return colors;
}

// The map of the first graph's atoms onto the second's, one atom a level. It maps each atom by color and by the bonds
// to the atoms already mapped. 1 where a whole map exists
static int rank_graph_mapped(const RankGraph *one, const RankGraph *other, const unsigned int *color, unsigned int *map,
                             unsigned char *used, unsigned int level)
{
    if (level == one->atoms)
    {
        return 1;
    }
    const unsigned int atom = level;
    for (unsigned int target = 0u; target < other->atoms; target += 1u)
    {
        if (used[target] || (color[atom] != color[one->atoms + target]))
        {
            continue;
        }
        int fits = 1;
        for (unsigned int at = one->neighbor_first[atom]; fits && (at < one->neighbor_first[atom + 1u]); at += 1u)
        {
            const unsigned int bond = one->neighbor_bond[at];
            const unsigned int next = (one->end[bond][0] == atom) ? one->end[bond][1] : one->end[bond][0];
            if (next >= atom)
            {
                continue;
            }
            const unsigned int image = rank_graph_bond_between(other, target, map[next]);
            fits = (image != RANK_ABSENT) && (other->order[image] == one->order[bond]);
        }
        if (!fits)
        {
            continue;
        }
        map[atom] = target;
        used[target] = 1u;
        if (rank_graph_mapped(one, other, color, map, used, level + 1u))
        {
            return 1;
        }
        used[target] = 0u;
    }
    return 0;
}

// 1 where the two graphs are the same graph
static int rank_graph_same(const RankGraph *one, const RankGraph *other)
{
    if ((one->atoms != other->atoms) || (one->bonds != other->bonds))
    {
        return 0;
    }
    unsigned int color[2u * RANK_GRAPH_ATOMS];
    (void)rank_graph_colored(one, other, color);
    // each color as many times in each graph
    unsigned int count[2u * RANK_GRAPH_ATOMS + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = count, .bytes = EMBED_SIZEOF(count), .val = 0);
    for (unsigned int atom = 0u; atom < one->atoms; atom += 1u)
    {
        count[color[atom]] += 1u;
    }
    for (unsigned int atom = 0u; atom < other->atoms; atom += 1u)
    {
        if (count[color[one->atoms + atom]] == 0u)
        {
            return 0;
        }
        count[color[one->atoms + atom]] -= 1u;
    }
    unsigned int map[RANK_GRAPH_ATOMS];
    unsigned char used[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = used, .bytes = EMBED_SIZEOF(used), .val = 0);
    return rank_graph_mapped(one, other, color, map, used, 0u);
}

// ---- the canonical form ----

// The canonical form of a graph by individualization and refinement. A color is a place: the count of atoms whose
// signature is below the atom's own. A refinement splits a cell inside its own places. Thus an atom alone in its cell
// keeps its place. The search individualizes each atom of the first smallest cell of more than one atom. Then it
// refines again, down to a partition of one atom a cell.
//
// Each such leaf is a labeling, and the canonical labeling is the leaf of the greatest certificate. Two leaves of one
// certificate give an automorphism. A child that an automorphism of the prefix maps onto a child before it does not
// open. The order of the group is a product over the first path. Each factor is the orbit of an atom that the path
// fixes, under the automorphisms that fix the atoms before it
#define RANK_GRAPH_CANON_GENERATORS 512u
#define RANK_GRAPH_CANON_NODES (1u << 20u)

// The certificate: each place's first color, then three planes of rows of bits, a row a place. Bit j of row i of
// plane p is bit p of the code of the bond between the atoms at places i and j. The code is 1, 2 and 3 for the
// orders, and 4 for an aromatic bond
#define RANK_GRAPH_CANON_PLANES 3u
#define RANK_GRAPH_CANON_ROW_WORDS (RANK_GRAPH_ATOMS / 64u)
#define RANK_GRAPH_CANON_CERTIFICATE                                                                                   \
    (RANK_GRAPH_ATOMS + (RANK_GRAPH_CANON_PLANES * RANK_GRAPH_ATOMS * RANK_GRAPH_CANON_ROW_WORDS))
#define RANK_GRAPH_CANON_NO_UNWIND 0xFFFFFFFFu

// a site of the orbits: an atom below RANK_GRAPH_ATOMS, and RANK_GRAPH_ATOMS plus a bond above it
#define RANK_GRAPH_SITES (RANK_GRAPH_ATOMS + RANK_GRAPH_BONDS)

EMBED_STATIC_ASSERT((RANK_GRAPH_ATOMS % 64u) == 0u, "RANK_GRAPH_ATOMS must be a whole count of 64-bit words");
EMBED_STATIC_ASSERT(RANK_GRAPH_ATOMS <= 256u, "an atom of the canonical search must fit in a byte");

static const RankGraph *s_rank_graph_canon_graph;
static unsigned short s_rank_graph_canon_color[RANK_GRAPH_ATOMS + 1u][RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_canon_cells[RANK_GRAPH_ATOMS + 1u];
static unsigned char s_rank_graph_canon_cell[RANK_GRAPH_ATOMS + 1u][RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_canon_cell_count[RANK_GRAPH_ATOMS + 1u];
static unsigned char s_rank_graph_canon_explored[RANK_GRAPH_ATOMS + 1u][RANK_GRAPH_ATOMS];
static unsigned char s_rank_graph_canon_parent[RANK_GRAPH_ATOMS + 1u][RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_canon_parent_generators[RANK_GRAPH_ATOMS + 1u];
static unsigned char s_rank_graph_canon_prefix[RANK_GRAPH_ATOMS];
static unsigned char s_rank_graph_canon_first_path[RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_canon_first_depth;
static int s_rank_graph_canon_first_found;
static unsigned char s_rank_graph_canon_first_label[RANK_GRAPH_ATOMS];
static unsigned char s_rank_graph_canon_best_label[RANK_GRAPH_ATOMS];
static unsigned long long s_rank_graph_canon_now[RANK_GRAPH_CANON_CERTIFICATE];
static unsigned long long s_rank_graph_canon_first[RANK_GRAPH_CANON_CERTIFICATE];
static unsigned long long s_rank_graph_canon_best[RANK_GRAPH_CANON_CERTIFICATE];
static unsigned int s_rank_graph_canon_words;
static unsigned char s_rank_graph_canon_generator[RANK_GRAPH_CANON_GENERATORS][RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_canon_generator_count;
static unsigned int s_rank_graph_canon_nodes;
static int s_rank_graph_canon_refused;
static OriorExactInteger s_rank_graph_canon_order;
static RankGraphSignature s_rank_graph_canon_signature[RANK_GRAPH_ATOMS];
static RankGraphSignature s_rank_graph_canon_signature_room[RANK_GRAPH_ATOMS];

// an atom's first color: its element, hydrogens, charge and aromatic mark, each inside a byte
static unsigned int rank_graph_canon_label(const RankGraph *graph, unsigned int atom)
{
    return ((unsigned int)graph->element[atom] << 24u) | ((unsigned int)graph->hydrogens[atom] << 16u) |
           ((unsigned int)(unsigned char)graph->charge[atom] << 8u) | graph->aromatic[atom];
}

// The colors of the signatures in their order, each the place of the first of its run, and the count of runs
static unsigned int rank_graph_canon_ranked(unsigned short *color, unsigned int atoms)
{
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_canon_signature, .bytes = EMBED_SIZEOF(RankGraphSignature),
               .scratch = s_rank_graph_canon_signature_room, .count = atoms, .order = rank_graph_signature_order);
    unsigned int runs = 0u;
    unsigned int run_first = 0u;
    for (unsigned int at = 0u; at < atoms; at += 1u)
    {
        const int begins = (at == 0u) || !rank_graph_signature_same(&s_rank_graph_canon_signature[at - 1u],
                                                                    &s_rank_graph_canon_signature[at]);
        run_first = begins ? at : run_first;
        runs += begins ? 1u : 0u;
        // a place is below RANK_GRAPH_ATOMS, which an unsigned short holds
        color[s_rank_graph_canon_signature[at].atom] = (unsigned short)run_first;
    }
    return runs;
}

// The refinement of the colors of depth `depth` in place, until the count of cells does not rise. The answer is the
// count of cells
// Each atom's signature of a round: its color, then the sorted (color, order) of its bonds
static void rank_graph_canon_signed(const RankGraph *graph, const unsigned short *color)
{
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        RankGraphSignature *const signature = &s_rank_graph_canon_signature[atom];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = signature->value, .bytes = EMBED_SIZEOF(signature->value), .val = 0);
        signature->atom = atom;
        signature->value[0] = color[atom];
        unsigned int pair[RANK_GRAPH_DEGREE];
        unsigned int pairs = 0u;
        for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
        {
            const unsigned int bond = graph->neighbor_bond[at];
            const unsigned int next = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
            pair[pairs] = ((unsigned int)color[next] << 3u) | graph->order[bond];
            pairs += 1u;
        }
        unsigned int pair_room[RANK_GRAPH_DEGREE];
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = pair, .bytes = EMBED_SIZEOF(unsigned int), .scratch = pair_room,
                   .count = pairs, .order = rank_graph_pair_order);
        for (unsigned int at = 0u; at < pairs; at += 1u)
        {
            signature->value[1u + at] = pair[at] + 1u;
        }
    }
}

static unsigned int rank_graph_canon_refined(unsigned int depth, unsigned int cells)
{
    const RankGraph *const graph = s_rank_graph_canon_graph;
    unsigned short *const color = s_rank_graph_canon_color[depth];
    for (unsigned int round = 0u; round < graph->atoms; round += 1u)
    {
        rank_graph_canon_signed(graph, color);
        const unsigned int runs = rank_graph_canon_ranked(color, graph->atoms);
        if (runs == cells)
        {
            return runs;
        }
        cells = runs;
    }
    return cells;
}

// The certificate of the graph under the labeling `label`, label[i] the atom at place i, into `out`. The answer is its
// count of words
static unsigned int rank_graph_canon_certificate(const RankGraph *graph, const unsigned char *label,
                                                 unsigned long long *out)
{
    const unsigned int atoms = graph->atoms;
    const unsigned int row_words = (atoms + 63u) / 64u;
    const unsigned int words = atoms + (RANK_GRAPH_CANON_PLANES * atoms * row_words);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = (embed_word)words * EMBED_SIZEOF(unsigned long long),
               .val = 0);
    unsigned char place[RANK_GRAPH_ATOMS];
    for (unsigned int at = 0u; at < atoms; at += 1u)
    {
        place[label[at]] = (unsigned char)at;
        out[at] = rank_graph_canon_label(graph, label[at]);
    }
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int one = place[graph->end[bond][0]];
        const unsigned int other = place[graph->end[bond][1]];
        const unsigned int code = graph->order[bond];
        for (unsigned int plane = 0u; plane < RANK_GRAPH_CANON_PLANES; plane += 1u)
        {
            const unsigned long long bit = (unsigned long long)((code >> plane) & 1u);
            unsigned long long *const rows = &out[atoms + (plane * atoms * row_words)];
            rows[(one * row_words) + (other / 64u)] |= bit << (other % 64u);
            rows[(other * row_words) + (one / 64u)] |= bit << (one % 64u);
        }
    }
    return words;
}

// the root of an atom's set of a union of orbits, and each step halves the path
static unsigned int rank_graph_canon_root(unsigned char *parent, unsigned int atom)
{
    while (parent[atom] != atom)
    {
        parent[atom] = parent[parent[atom]];
        atom = parent[atom];
    }
    return atom;
}

// The orbits of the generators that fix the prefix of depth `depth` atom for atom, into the parents of depth `depth`
static unsigned char *rank_graph_canon_orbits(unsigned int depth)
{
    unsigned char *const parent = s_rank_graph_canon_parent[depth];
    if (s_rank_graph_canon_parent_generators[depth] == s_rank_graph_canon_generator_count)
    {
        return parent;
    }
    const unsigned int atoms = s_rank_graph_canon_graph->atoms;
    for (unsigned int atom = 0u; atom < atoms; atom += 1u)
    {
        parent[atom] = (unsigned char)atom;
    }
    for (unsigned int at = 0u; at < s_rank_graph_canon_generator_count; at += 1u)
    {
        const unsigned char *const generator = s_rank_graph_canon_generator[at];
        int fixes = 1;
        for (unsigned int step = 0u; fixes && (step < depth); step += 1u)
        {
            fixes = generator[s_rank_graph_canon_prefix[step]] == s_rank_graph_canon_prefix[step];
        }
        for (unsigned int atom = 0u; fixes && (atom < atoms); atom += 1u)
        {
            const unsigned int one = rank_graph_canon_root(parent, atom);
            const unsigned int other = rank_graph_canon_root(parent, generator[atom]);
            // the lesser root stays the root, and each root is an atom, below 256
            parent[(one > other) ? one : other] = (unsigned char)((one < other) ? one : other);
        }
    }
    s_rank_graph_canon_parent_generators[depth] = s_rank_graph_canon_generator_count;
    return parent;
}

// the generator that maps the atom at each place of `from` onto the atom at that place of `to`, where it moves one
static void rank_graph_canon_generator_put(const unsigned char *from, const unsigned char *to)
{
    const unsigned int atoms = s_rank_graph_canon_graph->atoms;
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = from, .other = to, .bytes = atoms) == 0)
    {
        return;
    }
    if (s_rank_graph_canon_generator_count >= RANK_GRAPH_CANON_GENERATORS)
    {
        s_rank_graph_canon_refused = 1;
        return;
    }
    unsigned char *const generator = s_rank_graph_canon_generator[s_rank_graph_canon_generator_count];
    for (unsigned int at = 0u; at < atoms; at += 1u)
    {
        generator[from[at]] = to[at];
    }
    s_rank_graph_canon_generator_count += 1u;
}

// A leaf of depth `depth`. The answer is the depth of the node to go back to, RANK_GRAPH_CANON_NO_UNWIND for none
static unsigned int rank_graph_canon_leaf(unsigned int depth)
{
    const RankGraph *const graph = s_rank_graph_canon_graph;
    const unsigned short *const color = s_rank_graph_canon_color[depth];
    unsigned char label[RANK_GRAPH_ATOMS];
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        // a place is below 256
        label[color[atom]] = (unsigned char)atom;
    }
    const unsigned int words = rank_graph_canon_certificate(graph, label, s_rank_graph_canon_now);
    const embed_word bytes = (embed_word)words * EMBED_SIZEOF(unsigned long long);
    if (!s_rank_graph_canon_first_found)
    {
        s_rank_graph_canon_first_found = 1;
        s_rank_graph_canon_words = words;
        s_rank_graph_canon_first_depth = depth;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_first, .src = s_rank_graph_canon_now,
                   .bytes = bytes);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_best, .src = s_rank_graph_canon_now,
                   .bytes = bytes);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_first_label, .src = label, .bytes = graph->atoms);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_best_label, .src = label, .bytes = graph->atoms);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_first_path, .src = s_rank_graph_canon_prefix,
                   .bytes = depth);
        return RANK_GRAPH_CANON_NO_UNWIND;
    }
    if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_canon_now, .other = s_rank_graph_canon_first,
                   .bytes = bytes) == 0)
    {
        // An automorphism onto the first leaf. It fixes the prefix that the two paths share, and maps the first path's
        // next atom onto this one's. Thus the rest of this child is an image of the first path's child
        rank_graph_canon_generator_put(s_rank_graph_canon_first_label, label);
        unsigned int shared = 0u;
        while ((shared < depth) && (s_rank_graph_canon_prefix[shared] == s_rank_graph_canon_first_path[shared]))
        {
            shared += 1u;
        }
        return shared;
    }
    const int against = EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_canon_now,
                                   .other = s_rank_graph_canon_best, .bytes = bytes);
    if (against == 0)
    {
        rank_graph_canon_generator_put(s_rank_graph_canon_best_label, label);
    }
    else if (against > 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_best, .src = s_rank_graph_canon_now,
                   .bytes = bytes);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_canon_best_label, .src = label, .bytes = graph->atoms);
    }
    return RANK_GRAPH_CANON_NO_UNWIND;
}

// The node of depth `depth`, its colors refined. The answer is the depth of the node to go back to,
// RANK_GRAPH_CANON_NO_UNWIND for none
static unsigned int rank_graph_canon_searched(unsigned int depth)
{
    const RankGraph *const graph = s_rank_graph_canon_graph;
    const unsigned int atoms = graph->atoms;
    s_rank_graph_canon_nodes += 1u;
    s_rank_graph_canon_refused = s_rank_graph_canon_refused || (s_rank_graph_canon_nodes > RANK_GRAPH_CANON_NODES);
    if (s_rank_graph_canon_refused)
    {
        return 0u;
    }
    if (s_rank_graph_canon_cells[depth] == atoms)
    {
        return rank_graph_canon_leaf(depth);
    }
    // the target cell: the first of the least size above 1. A cell's size is the count of atoms of its color
    const unsigned short *const color = s_rank_graph_canon_color[depth];
    unsigned int size[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = size, .bytes = atoms * EMBED_SIZEOF(unsigned int), .val = 0);
    for (unsigned int atom = 0u; atom < atoms; atom += 1u)
    {
        size[color[atom]] += 1u;
    }
    unsigned int target = RANK_ABSENT;
    for (unsigned int place = 0u; place < atoms; place += 1u)
    {
        const int smaller = (size[place] > 1u) && ((target == RANK_ABSENT) || (size[place] < size[target]));
        target = smaller ? place : target;
    }
    unsigned char *const cell = s_rank_graph_canon_cell[depth];
    unsigned int count = 0u;
    for (unsigned int atom = 0u; atom < atoms; atom += 1u)
    {
        if (color[atom] == target)
        {
            cell[count] = (unsigned char)atom;
            count += 1u;
        }
    }
    s_rank_graph_canon_cell_count[depth] = count;
    unsigned char *const explored = s_rank_graph_canon_explored[depth];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = explored, .bytes = atoms, .val = 0);
    s_rank_graph_canon_parent_generators[depth] = RANK_ABSENT;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int child = cell[at];
        // a child in the orbit of a child before it, under the automorphisms that fix the prefix, does not open
        unsigned char *const parent = rank_graph_canon_orbits(depth);
        const unsigned int root = rank_graph_canon_root(parent, child);
        int pruned = 0;
        for (unsigned int before = 0u; !pruned && (before < at); before += 1u)
        {
            pruned = explored[cell[before]] && (rank_graph_canon_root(parent, cell[before]) == root);
        }
        if (pruned)
        {
            continue;
        }
        s_rank_graph_canon_prefix[depth] = (unsigned char)child;
        const unsigned short *const before_color = s_rank_graph_canon_color[depth];
        unsigned short *const after = s_rank_graph_canon_color[depth + 1u];
        for (unsigned int atom = 0u; atom < atoms; atom += 1u)
        {
            // the child keeps the cell's first place, and the rest of its cell moves one place on
            after[atom] =
                (unsigned short)(before_color[atom] + (((before_color[atom] == target) && (atom != child)) ? 1u : 0u));
        }
        s_rank_graph_canon_cells[depth + 1u] =
            rank_graph_canon_refined(depth + 1u, s_rank_graph_canon_cells[depth] + 1u);
        const unsigned int unwind = rank_graph_canon_searched(depth + 1u);
        explored[child] = 1u;
        if (s_rank_graph_canon_refused || (unwind < depth))
        {
            return unwind;
        }
    }
    // a node of the first path: the orbit of the first path's next atom under the automorphisms that fix the prefix
    if (s_rank_graph_canon_first_found && (depth < s_rank_graph_canon_first_depth) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_canon_prefix, .other = s_rank_graph_canon_first_path,
                    .bytes = depth) == 0))
    {
        unsigned char *const parent = rank_graph_canon_orbits(depth);
        const unsigned int root = rank_graph_canon_root(parent, s_rank_graph_canon_first_path[depth]);
        long long orbit = 0LL;
        for (unsigned int atom = 0u; atom < atoms; atom += 1u)
        {
            orbit += (rank_graph_canon_root(parent, atom) == root) ? 1LL : 0LL;
        }
        OriorExactInteger factor;
        orior_exact_from_i64(orbit, &factor);
        s_rank_graph_canon_refused =
            s_rank_graph_canon_refused ||
            (orior_exact_multiply(&s_rank_graph_canon_order, &factor, &s_rank_graph_canon_order) != ORIOR_EXACT_OK);
    }
    return RANK_GRAPH_CANON_NO_UNWIND;
}

// The canonical labeling of `graph` into `label`, label[i] the atom at place i, and the order of its group of
// automorphisms into `order`. The generators stay for rank_graph_site_orbit. 0 where the search passes its bound of
// nodes or of generators, or the order its width
static int rank_graph_canonical(const RankGraph *graph, unsigned char *label, OriorExactInteger *order)
{
    s_rank_graph_canon_graph = graph;
    s_rank_graph_canon_generator_count = 0u;
    s_rank_graph_canon_nodes = 0u;
    s_rank_graph_canon_refused = 0;
    s_rank_graph_canon_first_found = 0;
    orior_exact_from_i64(1LL, &s_rank_graph_canon_order);
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        RankGraphSignature *const signature = &s_rank_graph_canon_signature[atom];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = signature->value, .bytes = EMBED_SIZEOF(signature->value), .val = 0);
        signature->atom = atom;
        signature->value[0] = rank_graph_canon_label(graph, atom);
    }
    const unsigned int cells = rank_graph_canon_ranked(s_rank_graph_canon_color[0], graph->atoms);
    s_rank_graph_canon_cells[0] = rank_graph_canon_refined(0u, cells);
    if (graph->atoms != 0u)
    {
        (void)rank_graph_canon_searched(0u);
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = label, .src = s_rank_graph_canon_best_label, .bytes = graph->atoms);
    *order = s_rank_graph_canon_order;
    return !s_rank_graph_canon_refused && (graph->atoms != 0u);
}

// The rounds of the answer's refinement alone that the test of a graph against the answer compares. They are the
// sorted signatures of each round, at most RANK_GRAPH_ANSWER_ROUNDS of them. A color is a place. Thus each round's
// sorted signatures are the same for two graphs that are one graph, whatever numbers their atoms have
#define RANK_GRAPH_ANSWER_ROUNDS 16u

static unsigned int s_rank_graph_answer_rounds[RANK_GRAPH_ANSWER_ROUNDS][RANK_GRAPH_ATOMS][RANK_GRAPH_SIGNATURE];

// The sorted signatures of round `round` kept as the answer's where `record` is 1, or set against the answer's where
// it is 0. 0 where they differ. A round past the rounds kept passes
static int rank_graph_round_kept(unsigned int atoms, unsigned int round, int record)
{
    if (round >= RANK_GRAPH_ANSWER_ROUNDS)
    {
        return 1;
    }
    for (unsigned int at = 0u; at < atoms; at += 1u)
    {
        const unsigned int *const value = s_rank_graph_canon_signature[at].value;
        if (record)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_rank_graph_answer_rounds[round][at], .src = value,
                       .bytes = EMBED_SIZEOF(s_rank_graph_answer_rounds[round][at]));
        }
        else if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = value, .other = s_rank_graph_answer_rounds[round][at],
                            .bytes = EMBED_SIZEOF(s_rank_graph_answer_rounds[round][at])) != 0)
        {
            return 0;
        }
    }
    return 1;
}

// The refinement of `graph` alone, round by round until the count of cells does not rise. With `record` 1 the call
// keeps each round's sorted signatures as the answer's. With `record` 0 the refinement stops at the first round whose
// sorted signatures differ from the answer's. The answer is then 0, as the two graphs are not one graph. The graph must
// have the answer's count of atoms
static int rank_graph_rounds_against(const RankGraph *graph, int record)
{
    s_rank_graph_canon_graph = graph;
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        RankGraphSignature *const signature = &s_rank_graph_canon_signature[atom];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = signature->value, .bytes = EMBED_SIZEOF(signature->value), .val = 0);
        signature->atom = atom;
        signature->value[0] = rank_graph_canon_label(graph, atom);
    }
    unsigned short *const color = s_rank_graph_canon_color[0];
    unsigned int cells = rank_graph_canon_ranked(color, graph->atoms);
    if (!rank_graph_round_kept(graph->atoms, 0u, record))
    {
        return 0;
    }
    for (unsigned int round = 1u; round <= graph->atoms; round += 1u)
    {
        rank_graph_canon_signed(graph, color);
        const unsigned int runs = rank_graph_canon_ranked(color, graph->atoms);
        if (!rank_graph_round_kept(graph->atoms, round, record))
        {
            return 0;
        }
        if (runs == cells)
        {
            break;
        }
        cells = runs;
    }
    return 1;
}

// the tuples of sites that an orbit's search met, and their queue
static unsigned char s_rank_graph_orbit_seen[RANK_GRAPH_SITES * RANK_GRAPH_SITES];
static unsigned int s_rank_graph_orbit_queue[RANK_GRAPH_SITES * RANK_GRAPH_SITES];

// the image of site `site` of `graph` under a generator
static unsigned int rank_graph_site_image(const RankGraph *graph, const unsigned char *generator, unsigned int site)
{
    if (site < RANK_GRAPH_ATOMS)
    {
        return generator[site];
    }
    const unsigned int bond = site - RANK_GRAPH_ATOMS;
    return RANK_GRAPH_ATOMS +
           rank_graph_bond_between(graph, generator[graph->end[bond][0]], generator[graph->end[bond][1]]);
}

// The count of the orbit of a tuple of one or two sites of `graph`. The orbit is under the generators of the last
// canonical search of `graph`, a frontier at a time
static unsigned int rank_graph_site_orbit(const RankGraph *graph, const unsigned int *site, unsigned int sites)
{
    const unsigned int start = (sites == 2u) ? ((site[0] * RANK_GRAPH_SITES) + site[1]) : site[0];
    s_rank_graph_orbit_queue[0] = start;
    s_rank_graph_orbit_seen[start] = 1u;
    unsigned int count = 1u;
    unsigned int taken = 0u;
    while (taken < count)
    {
        const unsigned int tuple = s_rank_graph_orbit_queue[taken];
        taken += 1u;
        for (unsigned int at = 0u; at < s_rank_graph_canon_generator_count; at += 1u)
        {
            const unsigned char *const generator = s_rank_graph_canon_generator[at];
            const unsigned int image =
                (sites == 2u)
                    ? ((rank_graph_site_image(graph, generator, tuple / RANK_GRAPH_SITES) * RANK_GRAPH_SITES) +
                       rank_graph_site_image(graph, generator, tuple % RANK_GRAPH_SITES))
                    : rank_graph_site_image(graph, generator, tuple);
            if (!s_rank_graph_orbit_seen[image])
            {
                s_rank_graph_orbit_seen[image] = 1u;
                s_rank_graph_orbit_queue[count] = image;
                count += 1u;
            }
        }
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_rank_graph_orbit_seen[s_rank_graph_orbit_queue[at]] = 0u;
    }
    return count;
}

// ---- the SMILES ----

// what the writer keeps: the visit order, each atom's parent bond, the ring numbers open, and the bytes so far
typedef struct
{
    const RankGraph *graph;
    unsigned int visited[RANK_GRAPH_ATOMS];
    unsigned int parent_bond[RANK_GRAPH_ATOMS];
    unsigned int ring_number[RANK_GRAPH_BONDS];
    unsigned char number_used[RANK_GRAPH_RING_NUMBERS];
    unsigned int order_at;
    char *bytes;
    unsigned int length;
    int fits;
} RankGraphWriter;

static void rank_graph_put(RankGraphWriter *writer, const char *text)
{
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    if ((writer->length + length + 1u) > RANK_GRAPH_SMILES_BYTES)
    {
        writer->fits = 0;
        return;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &writer->bytes[writer->length], .src = text, .bytes = length);
    // the length is below RANK_GRAPH_SMILES_BYTES
    writer->length += (unsigned int)length;
}

// the visit order of a depth first walk from `atom`: each atom's visit and the bond it came by
static void rank_graph_visited(RankGraphWriter *writer, unsigned int atom, unsigned int from_bond)
{
    const RankGraph *const graph = writer->graph;
    writer->visited[atom] = writer->order_at;
    writer->order_at += 1u;
    writer->parent_bond[atom] = from_bond;
    for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
    {
        const unsigned int bond = graph->neighbor_bond[at];
        const unsigned int next = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
        if (writer->visited[next] == RANK_ABSENT)
        {
            rank_graph_visited(writer, next, bond);
        }
    }
}

// a bond's symbol: '=' and '#' for 2 and 3, nothing for an aromatic bond, and '-' for a single bond between two
// aromatic atoms
static const char *rank_graph_bond_symbol(const RankGraph *graph, unsigned int bond)
{
    const unsigned int order = graph->order[bond];
    const int aromatic_ends = graph->aromatic[graph->end[bond][0]] && graph->aromatic[graph->end[bond][1]];
    return (order == 2u) ? "=" : ((order == 3u) ? "#" : (((order == 1u) && aromatic_ends) ? "-" : ""));
}

// an atom in brackets: its symbol, lower case where aromatic, its hydrogens and its charge
static void rank_graph_atom_put(RankGraphWriter *writer, unsigned int atom)
{
    const RankGraph *const graph = writer->graph;
    char text[16];
    unsigned int at = 0u;
    const char *const symbol = s_rank_graph_element[graph->element[atom]].symbol;
    text[at] = '[';
    at += 1u;
    text[at] = graph->aromatic[atom] ? (char)(symbol[0] + ('a' - 'A')) : symbol[0];
    at += 1u;
    if (symbol[1] != '\0')
    {
        text[at] = symbol[1];
        at += 1u;
    }
    if (graph->hydrogens[atom] != 0u)
    {
        text[at] = 'H';
        at += 1u;
        if (graph->hydrogens[atom] > 1u)
        {
            // the hydrogens are below 10
            text[at] = (char)('0' + graph->hydrogens[atom]);
            at += 1u;
        }
    }
    const int charge = graph->charge[atom];
    if (charge != 0)
    {
        text[at] = (charge > 0) ? '+' : '-';
        at += 1u;
        const int size = (charge > 0) ? charge : -charge;
        if (size > 1)
        {
            // a charge is below 10 in size
            text[at] = (char)('0' + size);
            at += 1u;
        }
    }
    text[at] = ']';
    at += 1u;
    text[at] = '\0';
    rank_graph_put(writer, text);
}

// a ring number written: one digit below 10, '%' and two digits above
static void rank_graph_number_put(RankGraphWriter *writer, unsigned int number)
{
    char text[4];
    if (number < 10u)
    {
        text[0] = (char)('0' + number);
        text[1] = '\0';
    }
    else
    {
        text[0] = '%';
        text[1] = (char)('0' + (number / 10u));
        text[2] = (char)('0' + (number % 10u));
        text[3] = '\0';
    }
    rank_graph_put(writer, text);
}

// The atom written, then its ring bonds, opened where the other end comes later and closed where it came before. Then
// its children, each but the last in a branch
static void rank_graph_written(RankGraphWriter *writer, unsigned int atom)
{
    const RankGraph *const graph = writer->graph;
    rank_graph_atom_put(writer, atom);
    for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
    {
        const unsigned int bond = graph->neighbor_bond[at];
        const unsigned int next = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
        if ((bond == writer->parent_bond[atom]) || (bond == writer->parent_bond[next]))
        {
            continue;
        }
        if (writer->ring_number[bond] == RANK_ABSENT)
        {
            unsigned int number = 1u;
            while ((number < RANK_GRAPH_RING_NUMBERS) && writer->number_used[number])
            {
                number += 1u;
            }
            if (number >= RANK_GRAPH_RING_NUMBERS)
            {
                writer->fits = 0;
                return;
            }
            writer->number_used[number] = 1u;
            writer->ring_number[bond] = number;
            rank_graph_put(writer, rank_graph_bond_symbol(graph, bond));
            rank_graph_number_put(writer, number);
        }
        else
        {
            rank_graph_number_put(writer, writer->ring_number[bond]);
            writer->number_used[writer->ring_number[bond]] = 0u;
        }
    }
    unsigned int children[RANK_GRAPH_DEGREE];
    unsigned int child_count = 0u;
    for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
    {
        const unsigned int bond = graph->neighbor_bond[at];
        const unsigned int next = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
        if (writer->parent_bond[next] == bond)
        {
            children[child_count] = next;
            child_count += 1u;
        }
    }
    for (unsigned int at = 0u; writer->fits && (at < child_count); at += 1u)
    {
        const int branched = (at + 1u) < child_count;
        rank_graph_put(writer, branched ? "(" : "");
        rank_graph_put(writer, rank_graph_bond_symbol(graph, writer->parent_bond[children[at]]));
        rank_graph_written(writer, children[at]);
        rank_graph_put(writer, branched ? ")" : "");
    }
}

// The graph written as a SMILES into `bytes`, ended by '\0'. The answer is its length, 0 where it did not fit
static unsigned int rank_graph_smiles(const RankGraph *graph, char *bytes)
{
    static RankGraphWriter writer;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &writer, .bytes = EMBED_SIZEOF(writer), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer.visited, .bytes = EMBED_SIZEOF(writer.visited), .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer.parent_bond, .bytes = EMBED_SIZEOF(writer.parent_bond),
               .val = 0xFF);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = writer.ring_number, .bytes = EMBED_SIZEOF(writer.ring_number),
               .val = 0xFF);
    writer.graph = graph;
    writer.bytes = bytes;
    writer.fits = 1;
    for (unsigned int atom = 0u; writer.fits && (atom < graph->atoms); atom += 1u)
    {
        if (writer.visited[atom] != RANK_ABSENT)
        {
            continue;
        }
        rank_graph_put(&writer, (writer.length != 0u) ? "." : "");
        rank_graph_visited(&writer, atom, RANK_ABSENT);
        rank_graph_written(&writer, atom);
    }
    bytes[writer.fits ? writer.length : 0u] = '\0';
    return writer.fits ? writer.length : 0u;
}

// ---- the candidates ----

// The parts of the graph: the sets of atoms that reach each other, a frontier at a time
static unsigned int rank_graph_parts(const RankGraph *graph)
{
    unsigned char reached[RANK_GRAPH_ATOMS];
    unsigned int frontier[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = reached, .bytes = EMBED_SIZEOF(reached), .val = 0);
    unsigned int parts = 0u;
    for (unsigned int start = 0u; start < graph->atoms; start += 1u)
    {
        if (reached[start])
        {
            continue;
        }
        parts += 1u;
        reached[start] = 1u;
        frontier[0] = start;
        unsigned int count = 1u;
        unsigned int taken = 0u;
        while (taken < count)
        {
            const unsigned int atom = frontier[taken];
            taken += 1u;
            for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[at];
                const unsigned int other = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
                if (!reached[other])
                {
                    reached[other] = 1u;
                    frontier[count] = other;
                    count += 1u;
                }
            }
        }
    }
    return parts;
}

// the shape count of an atom of element `element` with `hydrogens` hydrogens
static unsigned int rank_graph_hydrogen_class(unsigned int element, unsigned int hydrogens)
{
    const unsigned int capped =
        (hydrogens < RANK_GRAPH_SHAPE_HYDROGENS) ? hydrogens : (RANK_GRAPH_SHAPE_HYDROGENS - 1u);
    return (element * RANK_GRAPH_SHAPE_HYDROGENS) + capped;
}

// the shape count of an atom of element `element` of `degree` bonds, at most RANK_GRAPH_DEGREE
static unsigned int rank_graph_degree_class(unsigned int element, unsigned int degree)
{
    return RANK_GRAPH_SHAPE_DEGREE + (element * RANK_GRAPH_SHAPE_DEGREES) + degree;
}

// the shape count of a bond of order `order`, 1 to RANK_GRAPH_AROMATIC, between elements `one` and `other`
static unsigned int rank_graph_type_class(unsigned int one, unsigned int other, unsigned int order)
{
    const unsigned int first = (one < other) ? one : other;
    const unsigned int second = (one < other) ? other : one;
    return RANK_GRAPH_SHAPE_TYPES + (((first * RANK_GRAPH_ELEMENTS) + second) * RANK_GRAPH_AROMATIC) + (order - 1u);
}

// A graph's shape: its atoms counted by element and hydrogens, its aromatic atoms, and its bonds counted by order.
// Then its atoms counted by element and degree, its cycle rank, and its bonds counted by their elements and order. Two
// graphs
// of one shape go to the full test of rank_graph_same, and two of different shapes are not the same
static void rank_graph_shape(const RankGraph *graph, unsigned short *shape)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = shape, .bytes = RANK_GRAPH_SHAPE * EMBED_SIZEOF(unsigned short), .val = 0);
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        shape[rank_graph_hydrogen_class(graph->element[atom], graph->hydrogens[atom])] += 1u;
        shape[RANK_GRAPH_SHAPE_AROMATIC] += graph->aromatic[atom] ? 1u : 0u;
        shape[rank_graph_degree_class(graph->element[atom],
                                      graph->neighbor_first[atom + 1u] - graph->neighbor_first[atom])] += 1u;
    }
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        shape[RANK_GRAPH_SHAPE_AROMATIC + graph->order[bond]] += 1u;
        shape[rank_graph_type_class(graph->element[graph->end[bond][0]], graph->element[graph->end[bond][1]],
                                    graph->order[bond])] += 1u;
    }
    // the cycle rank is below the bonds, which a shape count holds
    shape[RANK_GRAPH_SHAPE_CYCLES] = (unsigned short)((graph->bonds + rank_graph_parts(graph)) - graph->atoms);
}

static int rank_graph_shape_same(const unsigned short *one, const unsigned short *other)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other,
                      .bytes = RANK_GRAPH_SHAPE * EMBED_SIZEOF(unsigned short)) == 0;
}

// The order of the candidates: those of at most one edit before those of two, then the neighbor's place. Then the
// site's votes, the most first, then the order made
static int rank_graph_candidate_order(const void *left, const void *right)
{
    const RankGraphCandidate *const one = (const RankGraphCandidate *)left;
    const RankGraphCandidate *const other = (const RankGraphCandidate *)right;
    if ((one->edits == 2u) != (other->edits == 2u))
    {
        return (one->edits == 2u) ? 1 : -1;
    }
    if (one->neighbor != other->neighbor)
    {
        return (one->neighbor < other->neighbor) ? -1 : 1;
    }
    if (one->votes != other->votes)
    {
        return (one->votes > other->votes) ? -1 : 1;
    }
    return (one->made < other->made) ? -1 : ((one->made > other->made) ? 1 : 0);
}

// the candidates made since the last open, the neighbors read, and the candidates kept by the last close
static unsigned int s_rank_graph_made_count;
static unsigned int s_rank_graph_neighbor_count;
static unsigned int s_rank_graph_kept;

// the formulas of the neighbors read since the last open, each element's count with the hydrogens, and their count
#define RANK_GRAPH_FORMULAS 8u
static long long s_rank_graph_formula[RANK_GRAPH_FORMULAS][RANK_GRAPH_ELEMENTS];
static unsigned int s_rank_graph_formula_count;

// the graph, the shape and the place of each neighbor of s_rank_graph_formula, and 1 where the last close read its
// answer
static RankGraph s_rank_graph_neighbor_kept[RANK_GRAPH_FORMULAS];
static unsigned short s_rank_graph_neighbor_shape[RANK_GRAPH_FORMULAS][RANK_GRAPH_SHAPE];
static unsigned int s_rank_graph_formula_place[RANK_GRAPH_FORMULAS];
static int s_rank_graph_answer_read;

// the neighbor that the last read of a change found nearest, and 1 where it shares the answer's formula
static unsigned int s_rank_graph_change_nearest;
static int s_rank_graph_change_same_formula;

EMBED_STATIC_ASSERT(RANK_GRAPH_CHANGE_WORDS == (RANK_GRAPH_ELEMENTS + RANK_GRAPH_SHAPE),
                    "RANK_GRAPH_CHANGE_WORDS must hold the elements and the shape");

void rank_graph_opened(void)
{
    s_rank_graph_answer_read = 0;
    s_rank_graph_formula_count = 0u;
    s_rank_graph_made_count = 0u;
    s_rank_graph_neighbor_count = 0u;
    s_rank_graph_kept = 0u;
}

int rank_graph_candidates(const RankGraphNeighbor *neighbor, const RankGraphVoted *voted, RankGraphFound *found)
{
    const unsigned int neighbor_place = s_rank_graph_neighbor_count;
    s_rank_graph_neighbor_count += 1u;
    const long long *const element_mass = neighbor->element_mass;
    if (!voted->read ||
        (rank_graph_read(&s_rank_graph_neighbor, neighbor->smiles, neighbor->smiles_length) != RANK_GRAPH_READ))
    {
        found->unread += 1u;
        return 1;
    }
    if (s_rank_graph_formula_count < RANK_GRAPH_FORMULAS)
    {
        long long *const formula = s_rank_graph_formula[s_rank_graph_formula_count];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = formula, .bytes = RANK_GRAPH_ELEMENTS * EMBED_SIZEOF(long long),
                   .val = 0);
        for (unsigned int atom = 0u; atom < s_rank_graph_neighbor.atoms; atom += 1u)
        {
            formula[s_rank_graph_neighbor.element[atom]] += 1LL;
            formula[RANK_GRAPH_HYDROGEN] += (long long)s_rank_graph_neighbor.hydrogens[atom];
        }
        s_rank_graph_neighbor_kept[s_rank_graph_formula_count] = s_rank_graph_neighbor;
        rank_graph_shape(&s_rank_graph_neighbor, s_rank_graph_neighbor_shape[s_rank_graph_formula_count]);
        s_rank_graph_formula_place[s_rank_graph_formula_count] = neighbor_place;
        s_rank_graph_formula_count += 1u;
    }
    if (voted->full)
    {
        found->full += 1u;
        return 1;
    }
    const RankGraph *const graph = &s_rank_graph_neighbor;
    // The automorphisms of the neighbor, for the orbit of each making's sites. A search that passes its bound leaves
    // each orbit 1, and the query counts it
    OriorExactInteger neighbor_order;
    unsigned char neighbor_label[RANK_GRAPH_ATOMS];
    const int neighbor_canonical = rank_graph_canonical(graph, neighbor_label, &neighbor_order);
    found->canon_refused += neighbor_canonical ? 0u : 1u;
    // Each atom's votes from the query's peaks, as the cut gave them. A fragment that explains a peak at its own mass
    // stays, and the changed site is outside it. A fragment that explains the peak at its mass and Δ moves, and the
    // site is inside it. A peak gives one vote to each atom that one of its explanations allows
    found->fragments += voted->fragments;
    found->stayed_peaks += voted->stayed_peaks;
    found->moved_peaks += voted->moved_peaks;
    // Each atom's score: its votes from the peaks less what the decoys give it by chance, the decoys' votes over their
    // count. Both sides times the decoys stay whole, above RANK_GRAPH_SCORE_ZERO for a score above 0
    unsigned int votes[RANK_GRAPH_ATOMS];
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        votes[atom] = RANK_GRAPH_SCORE_ZERO + (RANK_GRAPH_DECOYS * voted->votes[atom]) - voted->decoy[atom];
    }
    const unsigned int limbs = neighbor->mass_limbs;
    unsigned int *const whole_mass = neighbor->mass_room;
    unsigned int *const delta = &neighbor->mass_room[limbs];
    unsigned int *const mass = &neighbor->mass_room[2u * limbs];
    unsigned int *const mass_room = &neighbor->mass_room[3u * limbs];
    rank_graph_mass(graph, element_mass, whole_mass, mass_room, limbs);
    const unsigned long long edit_started = engine_clock_microseconds();
    // The neighbor itself where its mass is inside the query's range, the first of its candidates: the query's
    // molecule can be in the oracle
    if ((rank_mass_compare(whole_mass, neighbor->mass_low, limbs) >= 0) &&
        (rank_mass_compare(whole_mass, neighbor->mass_high, limbs) <= 0))
    {
        const unsigned int made = s_rank_graph_made_count;
        if (made < RANK_GRAPH_CANDIDATES)
        {
            s_rank_graph_made[made] = *graph;
            RankGraphCandidate *const candidate = &s_rank_graph_candidates[made];
            candidate->votes = RANK_ABSENT;
            candidate->made = made;
            candidate->edit = RANK_GRAPH_EDITS;
            candidate->edits = 0u;
            candidate->neighbors = 1u << neighbor_place;
            candidate->makings = 1u;
            candidate->orbit = 1u;
            candidate->neighbor = neighbor_place;
            candidate->graph = made;
            rank_graph_shape(graph, candidate->shape);
            s_rank_graph_made_count += 1u;
        }
        found->candidates_full = (made < RANK_GRAPH_CANDIDATES) ? found->candidates_full : 1u;
    }
    // each edit whose difference is inside the range of Δ, at each atom or bond that it fits
    for (unsigned int edit = 0u; edit < RANK_GRAPH_EDITS; edit += 1u)
    {
        const RankGraphEdit *const entry = &s_rank_graph_edit[edit];
        // the edit's difference, its group read into s_rank_graph_group for the edits below
        if (!rank_graph_delta(entry, element_mass, delta, mass_room, limbs))
        {
            continue;
        }
        rank_mass_sum(whole_mass, delta, mass, limbs);
        if ((rank_mass_compare(mass, neighbor->mass_low, limbs) < 0) ||
            (rank_mass_compare(mass, neighbor->mass_high, limbs) > 0))
        {
            continue;
        }
        const unsigned int sites = (entry->group != EMBED_NULL) ? graph->atoms : graph->bonds;
        for (unsigned int site = 0u; site < sites; site += 1u)
        {
            const unsigned int made = s_rank_graph_made_count;
            if (made >= RANK_GRAPH_CANDIDATES)
            {
                found->candidates_full = 1u;
                break;
            }
            RankGraph *const out = &s_rank_graph_made[made];
            int fits = 0;
            unsigned int site_votes = 0u;
            if (entry->kind == RANK_GRAPH_ADD)
            {
                fits = rank_graph_added(graph, site, &s_rank_graph_group, out);
                site_votes = votes[site];
            }
            else if (entry->kind == RANK_GRAPH_REMOVE)
            {
                fits = rank_graph_removed(graph, site, &s_rank_graph_group, out);
                site_votes = votes[site];
            }
            else
            {
                fits = rank_graph_reordered(graph, site, entry->kind == RANK_GRAPH_UNSATURATE, out);
                const unsigned int one = votes[graph->end[site][0]];
                const unsigned int other = votes[graph->end[site][1]];
                site_votes = (one > other) ? one : other;
            }
            if (!fits)
            {
                continue;
            }
            RankGraphCandidate *const candidate = &s_rank_graph_candidates[made];
            candidate->votes = site_votes;
            candidate->made = made;
            candidate->edit = edit;
            candidate->edits = 1u;
            candidate->neighbors = 1u << neighbor_place;
            candidate->makings = 1u;
            const unsigned int site_id = (entry->group != EMBED_NULL) ? site : (RANK_GRAPH_ATOMS + site);
            candidate->orbit = neighbor_canonical ? rank_graph_site_orbit(graph, &site_id, 1u) : 1u;
            candidate->neighbor = neighbor_place;
            candidate->graph = made;
            rank_graph_shape(out, candidate->shape);
            s_rank_graph_made_count += 1u;
        }
    }
    // Each pair of edits that the device chose. The edit that takes a chain off goes last, as it numbers the atoms
    // again. Each other edit keeps the numbers of the atoms and bonds before it
    for (unsigned int at = 0u; at < voted->pairs; at += 1u)
    {
        const RankGraphPair *const pair = &voted->pair[at];
        const unsigned int last = (s_rank_graph_edit[pair->edit[0]].kind == RANK_GRAPH_REMOVE) ? 0u : 1u;
        const unsigned int edit[2] = {pair->edit[1u - last], pair->edit[last]};
        const unsigned int site[2] = {pair->site[1u - last], pair->site[last]};
        RankGraph *const group[2] = {&s_rank_graph_group, &s_rank_graph_group_other};
        int read = 1;
        for (unsigned int side = 0u; side < 2u; side += 1u)
        {
            const char *const text = s_rank_graph_edit[edit[side]].group;
            const unsigned int length = (text != EMBED_NULL)
                                            ? (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text,
                                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR)
                                            : 0u;
            read = read && ((text == EMBED_NULL) || (rank_graph_read(group[side], text, length) == RANK_GRAPH_READ));
        }
        const unsigned int made = s_rank_graph_made_count;
        if (made >= RANK_GRAPH_CANDIDATES)
        {
            found->candidates_full = 1u;
            break;
        }
        RankGraph *const out = &s_rank_graph_made[made];
        const int fits = read && rank_graph_edited(graph, edit[0], site[0], group[0], &s_rank_graph_between) &&
                         rank_graph_edited(&s_rank_graph_between, edit[1], site[1], group[1], out);
        if (!fits)
        {
            continue;
        }
        RankGraphCandidate *const candidate = &s_rank_graph_candidates[made];
        // a score is inside 2^21 of 0, and RANK_GRAPH_SCORE_ZERO keeps it above 0
        candidate->votes = (unsigned int)((int)RANK_GRAPH_SCORE_ZERO + pair->score);
        candidate->made = made;
        candidate->edit = edit[0];
        candidate->edits = 2u;
        candidate->neighbors = 1u << neighbor_place;
        candidate->makings = 1u;
        // each site of the pair an atom where its edit takes a group, and a bond where it does not
        const unsigned int pair_site[2] = {
            (s_rank_graph_edit[edit[0]].group != EMBED_NULL) ? site[0] : (RANK_GRAPH_ATOMS + site[0]),
            (s_rank_graph_edit[edit[1]].group != EMBED_NULL) ? site[1] : (RANK_GRAPH_ATOMS + site[1])};
        // a site past the neighbor's own atoms or bonds has no orbit of the neighbor, and takes 1
        const int inside = (pair_site[0] < RANK_GRAPH_ATOMS) ? (pair_site[0] < graph->atoms)
                                                             : ((pair_site[0] - RANK_GRAPH_ATOMS) < graph->bonds);
        const int other_inside = (pair_site[1] < RANK_GRAPH_ATOMS) ? (pair_site[1] < graph->atoms)
                                                                   : ((pair_site[1] - RANK_GRAPH_ATOMS) < graph->bonds);
        candidate->orbit =
            (neighbor_canonical && inside && other_inside) ? rank_graph_site_orbit(graph, pair_site, 2u) : 1u;
        candidate->neighbor = neighbor_place;
        candidate->graph = made;
        rank_graph_shape(out, candidate->shape);
        s_rank_graph_made_count += 1u;
        found->paired += 1u;
    }
    found->edit_microseconds += engine_clock_microseconds() - edit_started;
    return 1;
}

// The certificate of a graph: the signatures of its atoms in their order after the refinement of its own colors. A
// color is the place of its signature among the distinct signatures. Thus a map of two graphs keeps each color, and
// two graphs of one graph have one certificate. Two graphs of different certificates are not the same graph. Each
// value is below 2^16, and a graph whose value passes it takes the certificate of all ones, as each graph of its
// graph does
#define RANK_GRAPH_CERTIFICATE (RANK_GRAPH_ATOMS * RANK_GRAPH_SIGNATURE)
#define RANK_GRAPH_CERTIFICATE_PAST 0xFFFFu

static unsigned short s_rank_graph_certificate[RANK_GRAPH_CANDIDATES][RANK_GRAPH_CERTIFICATE];
static unsigned int s_rank_graph_certificate_atoms[RANK_GRAPH_CANDIDATES];
static unsigned int s_rank_graph_place[RANK_GRAPH_CANDIDATES];
static unsigned int s_rank_graph_place_room[RANK_GRAPH_CANDIDATES];
static unsigned char s_rank_graph_dropped[RANK_GRAPH_CANDIDATES];
static const RankGraph s_rank_graph_empty = {0u};

// the certificate of the graph of candidate `graph`
static void rank_graph_certified(unsigned int graph)
{
    const RankGraph *const one = &s_rank_graph_made[graph];
    unsigned int color[2u * RANK_GRAPH_ATOMS];
    (void)rank_graph_colored(one, &s_rank_graph_empty, color);
    unsigned short *const certificate = s_rank_graph_certificate[graph];
    int past = 0;
    for (unsigned int atom = 0u; atom < one->atoms; atom += 1u)
    {
        for (unsigned int at = 0u; at < RANK_GRAPH_SIGNATURE; at += 1u)
        {
            const unsigned int value = s_rank_graph_signature[atom].value[at];
            past = past || (value >= RANK_GRAPH_CERTIFICATE_PAST);
            // the value is below 2^16 where `past` stays 0
            certificate[(atom * RANK_GRAPH_SIGNATURE) + at] = (unsigned short)value;
        }
    }
    const unsigned int values = one->atoms * RANK_GRAPH_SIGNATURE;
    for (unsigned int at = 0u; past && (at < values); at += 1u)
    {
        certificate[at] = RANK_GRAPH_CERTIFICATE_PAST;
    }
    s_rank_graph_certificate_atoms[graph] = one->atoms;
}

// The order of two places of the list: the candidate's shape, then its certificate, then the place. The sort,
// memor.sort, reads the candidates in their order and their certificates
static int rank_graph_place_order(const void *left, const void *right)
{
    const unsigned int one = *(const unsigned int *)left;
    const unsigned int other = *(const unsigned int *)right;
    const RankGraphCandidate *const first = &s_rank_graph_candidates[one];
    const RankGraphCandidate *const second = &s_rank_graph_candidates[other];
    const int shape = EMBED_CALL(memor.cmp, MemoriaCfg, .src = first->shape, .other = second->shape,
                                 .bytes = RANK_GRAPH_SHAPE * EMBED_SIZEOF(unsigned short));
    if (shape != 0)
    {
        return shape;
    }
    const unsigned int atoms = s_rank_graph_certificate_atoms[first->graph];
    if (atoms != s_rank_graph_certificate_atoms[second->graph])
    {
        return (atoms < s_rank_graph_certificate_atoms[second->graph]) ? -1 : 1;
    }
    const int certified = EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_certificate[first->graph],
                                     .other = s_rank_graph_certificate[second->graph],
                                     .bytes = (embed_word)atoms * RANK_GRAPH_SIGNATURE * EMBED_SIZEOF(unsigned short));
    if (certified != 0)
    {
        return certified;
    }
    return (one < other) ? -1 : ((one > other) ? 1 : 0);
}

// 1 where the places `one` and `other` hold candidates of one shape and one certificate
static int rank_graph_place_near(unsigned int one, unsigned int other)
{
    const unsigned int first = s_rank_graph_candidates[one].graph;
    const unsigned int second = s_rank_graph_candidates[other].graph;
    const unsigned int atoms = s_rank_graph_certificate_atoms[first];
    return rank_graph_shape_same(s_rank_graph_candidates[one].shape, s_rank_graph_candidates[other].shape) &&
           (atoms == s_rank_graph_certificate_atoms[second]) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_certificate[first],
                       .other = s_rank_graph_certificate[second],
                       .bytes = (embed_word)atoms * RANK_GRAPH_SIGNATURE * EMBED_SIZEOF(unsigned short)) == 0);
}

// the count of neighbors in a set of them, each a bit
static unsigned int rank_graph_neighbors_counted(unsigned int neighbors)
{
    unsigned int count = 0u;
    for (unsigned int rest = neighbors; rest != 0u; rest &= rest - 1u)
    {
        count += 1u;
    }
    return count;
}

// The candidates of `made` in their order, each graph once. A candidate of the same graph as one before it drops, and
// the one that stays takes its neighbors. Two candidates of one graph have one shape and one certificate. Thus the
// places go in the order of both.
//
// The full test runs only inside a run of one shape and one certificate. Inside a run the places rise, and each one
// meets the places before it that stayed. The answer is the candidates kept
//
// Each candidate graph's canonical labeling, 1 where its search passed a bound, its group order, and its weight. The
// weight is the sum over its makings of 1 over each making's orbit, an exact fraction
static unsigned char s_rank_graph_candidate_label[RANK_GRAPH_CANDIDATES][RANK_GRAPH_ATOMS];
static unsigned char s_rank_graph_candidate_refused[RANK_GRAPH_CANDIDATES];
static OriorExactInteger s_rank_graph_candidate_group[RANK_GRAPH_CANDIDATES];
static OriorExactInteger s_rank_graph_weight_top[RANK_GRAPH_CANDIDATES];
static OriorExactInteger s_rank_graph_weight_bottom[RANK_GRAPH_CANDIDATES];
static unsigned long long s_rank_graph_certificate_one[RANK_GRAPH_CANON_CERTIFICATE];
static unsigned long long s_rank_graph_certificate_other[RANK_GRAPH_CANON_CERTIFICATE];

// the closes' counts: the searches that passed a bound, and the sums of fractions that passed the width
static unsigned int s_rank_graph_canon_refusals;
static unsigned int s_rank_graph_weight_past;

// 1 where the canonical certificates of candidate graphs `one` and `other` are equal
static int rank_graph_canon_same(unsigned int one, unsigned int other)
{
    const RankGraph *const first = &s_rank_graph_made[one];
    const RankGraph *const second = &s_rank_graph_made[other];
    if ((first->atoms != second->atoms) || (first->bonds != second->bonds))
    {
        return 0;
    }
    const unsigned int words =
        rank_graph_canon_certificate(first, s_rank_graph_candidate_label[one], s_rank_graph_certificate_one);
    (void)rank_graph_canon_certificate(second, s_rank_graph_candidate_label[other], s_rank_graph_certificate_other);
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_certificate_one,
                      .other = s_rank_graph_certificate_other,
                      .bytes = (embed_word)words * EMBED_SIZEOF(unsigned long long)) == 0;
}

// The fraction top / bottom plus other_top / other_bottom into top / bottom, in lowest terms. 0 where a step passes
// the width, and the fraction then stays as it was
static int rank_graph_fraction_added(OriorExactInteger *top, OriorExactInteger *bottom,
                                     const OriorExactInteger *other_top, const OriorExactInteger *other_bottom)
{
    OriorExactInteger left;
    OriorExactInteger right;
    OriorExactInteger sum;
    OriorExactInteger under;
    OriorExactInteger common;
    if ((orior_exact_multiply(top, other_bottom, &left) != ORIOR_EXACT_OK) ||
        (orior_exact_multiply(other_top, bottom, &right) != ORIOR_EXACT_OK) ||
        (orior_exact_add(&left, &right, &sum) != ORIOR_EXACT_OK) ||
        (orior_exact_multiply(bottom, other_bottom, &under) != ORIOR_EXACT_OK) ||
        (orior_exact_gcd(&sum, &under, &common) != ORIOR_EXACT_OK) ||
        (orior_exact_divide_exact(&sum, &common, &sum) != ORIOR_EXACT_OK) ||
        (orior_exact_divide_exact(&under, &common, &under) != ORIOR_EXACT_OK))
    {
        return 0;
    }
    *top = sum;
    *bottom = under;
    return 1;
}

static unsigned int rank_graph_deduplicated(unsigned int made)
{
    for (unsigned int at = 0u; at < made; at += 1u)
    {
        const unsigned int graph = s_rank_graph_candidates[at].graph;
        rank_graph_certified(graph);
        const int canonical = rank_graph_canonical(&s_rank_graph_made[graph], s_rank_graph_candidate_label[graph],
                                                   &s_rank_graph_candidate_group[graph]);
        s_rank_graph_candidate_refused[graph] = canonical ? 0u : 1u;
        s_rank_graph_canon_refusals += canonical ? 0u : 1u;
        orior_exact_from_i64(1LL, &s_rank_graph_weight_top[graph]);
        orior_exact_from_i64((long long)s_rank_graph_candidates[at].orbit, &s_rank_graph_weight_bottom[graph]);
        s_rank_graph_place[at] = at;
        s_rank_graph_dropped[at] = 0u;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_place, .bytes = EMBED_SIZEOF(unsigned int),
               .scratch = s_rank_graph_place_room, .count = made, .order = rank_graph_place_order);
    unsigned int run_first = 0u;
    for (unsigned int at = 0u; at < made; at += 1u)
    {
        const unsigned int place = s_rank_graph_place[at];
        run_first = ((at == 0u) || !rank_graph_place_near(s_rank_graph_place[at - 1u], place)) ? at : run_first;
        int seen = 0;
        for (unsigned int before = run_first; !seen && (before < at); before += 1u)
        {
            const unsigned int earlier = s_rank_graph_place[before];
            if (s_rank_graph_dropped[earlier])
            {
                continue;
            }
            // The canonical certificates decide where both searches kept inside their bounds, and the full test of
            // rank_graph_same where either did not
            const unsigned int earlier_graph = s_rank_graph_candidates[earlier].graph;
            const unsigned int place_graph = s_rank_graph_candidates[place].graph;
            const int both =
                !s_rank_graph_candidate_refused[earlier_graph] && !s_rank_graph_candidate_refused[place_graph];
            seen = both ? rank_graph_canon_same(earlier_graph, place_graph)
                        : rank_graph_same(&s_rank_graph_made[earlier_graph], &s_rank_graph_made[place_graph]);
            // the candidate that stays takes the neighbors, the makings and the weight of the one that drops
            s_rank_graph_candidates[earlier].neighbors |= seen ? s_rank_graph_candidates[place].neighbors : 0u;
            s_rank_graph_candidates[earlier].makings += seen ? s_rank_graph_candidates[place].makings : 0u;
            if (seen && !rank_graph_fraction_added(
                            &s_rank_graph_weight_top[earlier_graph], &s_rank_graph_weight_bottom[earlier_graph],
                            &s_rank_graph_weight_top[place_graph], &s_rank_graph_weight_bottom[place_graph]))
            {
                s_rank_graph_weight_past += 1u;
            }
        }
        s_rank_graph_dropped[place] = seen ? 1u : 0u;
    }
    unsigned int kept = 0u;
    for (unsigned int at = 0u; at < made; at += 1u)
    {
        if (!s_rank_graph_dropped[at])
        {
            s_rank_graph_candidates[kept] = s_rank_graph_candidates[at];
            kept += 1u;
        }
    }
    return kept;
}

static int rank_graph_weight_against(const RankGraphCandidate *one, const RankGraphCandidate *other, unsigned int kind,
                                     int *past);

// The order of the kept candidates: those of at most one edit before those of two. Then the count of neighbors that
// made the graph, the most first. Then the orbit makings, the most first, then the place before, in `made`. The orbit
// makings count once each neighbor and edit that make the graph, however many automorphic sites of its neighbor make
// it. A product past
// the width leaves the order to the place made
static int rank_graph_agreed_order(const void *left, const void *right)
{
    const RankGraphCandidate *const one = (const RankGraphCandidate *)left;
    const RankGraphCandidate *const other = (const RankGraphCandidate *)right;
    if ((one->edits == 2u) != (other->edits == 2u))
    {
        return (one->edits == 2u) ? 1 : -1;
    }
    const unsigned int one_count = rank_graph_neighbors_counted(one->neighbors);
    const unsigned int other_count = rank_graph_neighbors_counted(other->neighbors);
    if (one_count != other_count)
    {
        return (one_count > other_count) ? -1 : 1;
    }
    int past = 0;
    const int against = rank_graph_weight_against(one, other, 1u, &past);
    if (against != 0)
    {
        return (against > 0) ? -1 : 1;
    }
    return (one->made < other->made) ? -1 : ((one->made > other->made) ? 1 : 0);
}

// 1 where two kept candidates tie in the agreed order before the place made: one class of edits, as many neighbors
// and as many orbit makings
int rank_graph_candidates_tied(unsigned int one_place, unsigned int other_place)
{
    if ((one_place >= s_rank_graph_kept) || (other_place >= s_rank_graph_kept))
    {
        return 0;
    }
    const RankGraphCandidate *const one = &s_rank_graph_candidates[one_place];
    const RankGraphCandidate *const other = &s_rank_graph_candidates[other_place];
    int past = 0;
    return ((one->edits == 2u) == (other->edits == 2u)) &&
           (rank_graph_neighbors_counted(one->neighbors) == rank_graph_neighbors_counted(other->neighbors)) &&
           (rank_graph_weight_against(one, other, 1u, &past) == 0);
}

// The weightings of a candidate's makings that the close measures the answer's place by
#define RANK_GRAPH_WEIGHTINGS 4u

// The sign of one candidate's key less another's under the weight `kind`. The weight 0 is the makings, and 1 the sum
// of 1 over each making's orbit. The weight 2 is the makings over the group order, and 3 that sum over the group
// order. Each fraction goes against the other by the products of its top with the other's bottom, exact. *past is 1
// where a product passes the width
static int rank_graph_weight_against(const RankGraphCandidate *one, const RankGraphCandidate *other, unsigned int kind,
                                     int *past)
{
    if (kind == 0u)
    {
        return (one->makings > other->makings) ? 1 : ((one->makings < other->makings) ? -1 : 0);
    }
    OriorExactInteger top[2];
    OriorExactInteger bottom[2];
    const RankGraphCandidate *const side[2] = {one, other};
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int graph = side[at]->graph;
        if (kind == 2u)
        {
            orior_exact_from_i64((long long)side[at]->makings, &top[at]);
            bottom[at] = s_rank_graph_candidate_group[graph];
        }
        else
        {
            top[at] = s_rank_graph_weight_top[graph];
            bottom[at] = s_rank_graph_weight_bottom[graph];
            *past = *past || ((kind == 3u) && (orior_exact_multiply(&bottom[at], &s_rank_graph_candidate_group[graph],
                                                                    &bottom[at]) != ORIOR_EXACT_OK));
        }
    }
    OriorExactInteger left;
    OriorExactInteger right;
    *past = *past || (orior_exact_multiply(&top[0], &bottom[1], &left) != ORIOR_EXACT_OK) ||
            (orior_exact_multiply(&top[1], &bottom[0], &right) != ORIOR_EXACT_OK);
    return *past ? 0 : orior_exact_compare(&left, &right);
}

// 1 where candidate `one` goes before candidate `other` under weighting `kind`: the order of rank_graph_agreed_order
// with the makings' key of that weighting
static int rank_graph_weighted_before(const RankGraphCandidate *one, const RankGraphCandidate *other, unsigned int kind,
                                      int *past)
{
    if ((one->edits == 2u) != (other->edits == 2u))
    {
        return other->edits == 2u;
    }
    const unsigned int one_count = rank_graph_neighbors_counted(one->neighbors);
    const unsigned int other_count = rank_graph_neighbors_counted(other->neighbors);
    if (one_count != other_count)
    {
        return one_count > other_count;
    }
    const int against = rank_graph_weight_against(one, other, kind, past);
    if (against != 0)
    {
        return against > 0;
    }
    return one->made < other->made;
}

unsigned int rank_graph_closed(const RankGraphNeighbor *query, const char *answer, unsigned int answer_length,
                               RankGraphFound *found)
{
    const unsigned long long close_started = engine_clock_microseconds();
    const unsigned int made = s_rank_graph_made_count;
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_candidates, .bytes = EMBED_SIZEOF(RankGraphCandidate),
               .scratch = s_rank_graph_candidate_room, .count = made, .order = rank_graph_candidate_order);
    // a candidate of the same graph as one before it does not enter
    s_rank_graph_canon_refusals = 0u;
    s_rank_graph_weight_past = 0u;
    const unsigned int kept = rank_graph_deduplicated(made);
    found->canon_refused += s_rank_graph_canon_refusals;
    found->weight_past += s_rank_graph_weight_past;
    // Then the graphs that the most neighbors made first. Each neighbor that makes a graph by its own edit is a test of
    // it apart from the others. Those of two edits stay after the rest, and the order before stays inside a count
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        s_rank_graph_candidates[at].made = at;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_candidates, .bytes = EMBED_SIZEOF(RankGraphCandidate),
               .scratch = s_rank_graph_candidate_room, .count = kept, .order = rank_graph_agreed_order);
    s_rank_graph_kept = kept;
    found->candidates = kept;
    // the answer's place among them, where the run has the answer
    if ((answer != EMBED_NULL) && (rank_graph_read(&s_rank_graph_answer, answer, answer_length) == RANK_GRAPH_READ))
    {
        found->answer_read = 1u;
        s_rank_graph_answer_read = 1;
        // The reach of the formula: the least count of the table's edits, 0, 1 or 2, whose formulas sum to the
        // answer's formula less some neighbor's. RANK_GRAPH_REACH_NONE where no neighbor's difference is such a sum
        long long change[RANK_GRAPH_EDITS][RANK_GRAPH_ELEMENTS];
        for (unsigned int edit = 0u; edit < RANK_GRAPH_EDITS; edit += 1u)
        {
            const RankGraphEdit *const entry = &s_rank_graph_edit[edit];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = change[edit], .bytes = EMBED_SIZEOF(change[edit]), .val = 0);
            const long long sign =
                ((entry->kind == RANK_GRAPH_REMOVE) || (entry->kind == RANK_GRAPH_UNSATURATE)) ? -1LL : 1LL;
            change[edit][RANK_GRAPH_HYDROGEN] = (entry->group != EMBED_NULL) ? (-2LL * sign) : (2LL * sign);
            const unsigned int length = (entry->group != EMBED_NULL)
                                            ? (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = entry->group,
                                                                       .cap = PLATFORM_TEXT_TO_TERMINATOR)
                                            : 0u;
            if ((entry->group != EMBED_NULL) &&
                (rank_graph_read(&s_rank_graph_group, entry->group, length) == RANK_GRAPH_READ))
            {
                for (unsigned int atom = 0u; atom < s_rank_graph_group.atoms; atom += 1u)
                {
                    change[edit][s_rank_graph_group.element[atom]] += sign;
                    change[edit][RANK_GRAPH_HYDROGEN] += sign * (long long)s_rank_graph_group.hydrogens[atom];
                }
            }
        }
        long long answer_formula[RANK_GRAPH_ELEMENTS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = answer_formula, .bytes = EMBED_SIZEOF(answer_formula), .val = 0);
        for (unsigned int atom = 0u; atom < s_rank_graph_answer.atoms; atom += 1u)
        {
            answer_formula[s_rank_graph_answer.element[atom]] += 1LL;
            answer_formula[RANK_GRAPH_HYDROGEN] += (long long)s_rank_graph_answer.hydrogens[atom];
        }
        found->answer_reach = RANK_GRAPH_REACH_NONE;
        for (unsigned int formula = 0u; formula < s_rank_graph_formula_count; formula += 1u)
        {
            for (unsigned int one = 0u; one <= RANK_GRAPH_EDITS; one += 1u)
            {
                for (unsigned int other = one; other <= RANK_GRAPH_EDITS; other += 1u)
                {
                    // edit RANK_GRAPH_EDITS is no edit
                    int same = 1;
                    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
                    {
                        const long long sum = s_rank_graph_formula[formula][element] +
                                              ((one < RANK_GRAPH_EDITS) ? change[one][element] : 0LL) +
                                              ((other < RANK_GRAPH_EDITS) ? change[other][element] : 0LL);
                        same = same && (sum == answer_formula[element]);
                    }
                    const unsigned int edits =
                        ((one < RANK_GRAPH_EDITS) ? 1u : 0u) + ((other < RANK_GRAPH_EDITS) ? 1u : 0u);
                    const int nearer = same && (edits < found->answer_reach);
                    found->answer_reach = nearer ? edits : found->answer_reach;
                }
            }
        }
        unsigned short shape[RANK_GRAPH_SHAPE];
        rank_graph_shape(&s_rank_graph_answer, shape);
        for (unsigned int at = 0u; (found->answer_place == 0u) && (at < kept); at += 1u)
        {
            const RankGraphCandidate *const candidate = &s_rank_graph_candidates[at];
            const int same = rank_graph_shape_same(candidate->shape, shape) &&
                             rank_graph_same(&s_rank_graph_made[candidate->graph], &s_rank_graph_answer);
            found->answer_place = same ? (at + 1u) : 0u;
        }
        // the answer's neighbor, its place among that neighbor's candidates, and the candidates ahead of it there of
        // as many votes
        const unsigned int place = found->answer_place;
        const RankGraphCandidate *const named = (place != 0u) ? &s_rank_graph_candidates[place - 1u] : EMBED_NULL;
        // the answer's place under each weighting of the makings: 1 and the candidates that go before it
        for (unsigned int kind = 0u; (named != EMBED_NULL) && (kind < RANK_GRAPH_WEIGHTINGS); kind += 1u)
        {
            int past = 0;
            unsigned int before = 0u;
            for (unsigned int at = 0u; at < kept; at += 1u)
            {
                before +=
                    ((at + 1u) != place) && rank_graph_weighted_before(&s_rank_graph_candidates[at], named, kind, &past)
                        ? 1u
                        : 0u;
            }
            found->answer_weighted[kind] = 1u + before;
            found->weight_past += past ? 1u : 0u;
        }
        found->answer_neighbor = (named != EMBED_NULL) ? named->neighbor : RANK_ABSENT;
        found->answer_paired = ((named != EMBED_NULL) && (named->edits == 2u)) ? 1u : 0u;
        for (unsigned int at = 0u; (named != EMBED_NULL) && (at < place); at += 1u)
        {
            const RankGraphCandidate *const ahead = &s_rank_graph_candidates[at];
            found->answer_inside += (ahead->neighbor == named->neighbor) ? 1u : 0u;
            found->answer_tied +=
                ((at + 1u) < place) && (ahead->neighbor == named->neighbor) && (ahead->votes == named->votes) ? 1u : 0u;
        }
    }
    found->close_microseconds += engine_clock_microseconds() - close_started;
    return kept;
}

int rank_graph_change_read(RankGraphChange *change)
{
    if (!s_rank_graph_answer_read || (s_rank_graph_formula_count == 0u))
    {
        return 0;
    }
    long long answer_formula[RANK_GRAPH_ELEMENTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer_formula, .bytes = EMBED_SIZEOF(answer_formula), .val = 0);
    for (unsigned int atom = 0u; atom < s_rank_graph_answer.atoms; atom += 1u)
    {
        answer_formula[s_rank_graph_answer.element[atom]] += 1LL;
        answer_formula[RANK_GRAPH_HYDROGEN] += (long long)s_rank_graph_answer.hydrogens[atom];
    }
    unsigned short answer_shape[RANK_GRAPH_SHAPE];
    rank_graph_shape(&s_rank_graph_answer, answer_shape);
    unsigned int nearest = 0u;
    unsigned long long nearest_formula = ~0ULL;
    unsigned long long nearest_shape = ~0ULL;
    for (unsigned int formula = 0u; formula < s_rank_graph_formula_count; formula += 1u)
    {
        unsigned long long formula_sum = 0ULL;
        for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
        {
            const long long change_count = answer_formula[element] - s_rank_graph_formula[formula][element];
            // the absolute count, below 2^63 as each count is below 2^32
            formula_sum += (unsigned long long)((change_count < 0LL) ? -change_count : change_count);
        }
        unsigned long long shape_sum = 0ULL;
        for (unsigned int count = 0u; count < RANK_GRAPH_SHAPE; count += 1u)
        {
            const int change_count = (int)answer_shape[count] - (int)s_rank_graph_neighbor_shape[formula][count];
            // the absolute count, below 2^16 as each shape count is
            shape_sum += (unsigned long long)((change_count < 0) ? -change_count : change_count);
        }
        const int nearer =
            (formula_sum < nearest_formula) || ((formula_sum == nearest_formula) && (shape_sum < nearest_shape));
        nearest = nearer ? formula : nearest;
        nearest_formula = nearer ? formula_sum : nearest_formula;
        nearest_shape = nearer ? shape_sum : nearest_shape;
    }
    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
    {
        // a formula's count is below 2^31, as a graph's atoms and hydrogens are
        change->count[element] = (int)(answer_formula[element] - s_rank_graph_formula[nearest][element]);
    }
    for (unsigned int count = 0u; count < RANK_GRAPH_SHAPE; count += 1u)
    {
        change->count[RANK_GRAPH_ELEMENTS + count] =
            (int)answer_shape[count] - (int)s_rank_graph_neighbor_shape[nearest][count];
    }
    change->neighbor = s_rank_graph_formula_place[nearest];
    change->queries = 1u;
    s_rank_graph_change_nearest = nearest;
    s_rank_graph_change_same_formula = (nearest_formula == 0ULL) ? 1 : 0;
    return 1;
}

// ---- the invariants ----

// The invariants of a graph of heavy atoms that the measurement sets the answer against its nearest neighbor by. Each
// is an exact integer or a table of them.
//
// The polynomials are det(xI - M) of four matrices. They are the adjacency,
// the Laplacian, the adjacency of twice each bond's order with an aromatic bond 3, and the signless Laplacian. The test
// sets the residues of their coefficients against each other, modulo primes below 2^31. The product of the primes
// passes twice the bound of Hadamard. Thus the verdict is exact
static const char *const s_rank_graph_invariant_name[RANK_GRAPH_INVARIANTS] = {"degrees",
                                                                               "Zagreb M1 and M2",
                                                                               "distances",
                                                                               "eccentricities",
                                                                               "distance degrees",
                                                                               "shortest cycles",
                                                                               "blocks",
                                                                               "adjacency polynomial",
                                                                               "Laplacian polynomial",
                                                                               "spanning trees",
                                                                               "Kirchhoff index",
                                                                               "bond order polynomial",
                                                                               "element distances",
                                                                               "colour refinement",
                                                                               "signless Laplacian polynomial",
                                                                               "canonical certificate",
                                                                               "canonical search past its bound"};

const char *rank_graph_invariant_name(unsigned int invariant)
{
    return s_rank_graph_invariant_name[invariant];
}

// the distances of each side's atoms, 255 where an atom does not reach another
static unsigned char s_rank_graph_distance[2][RANK_GRAPH_ATOMS][RANK_GRAPH_ATOMS];

// each atom's distances from atom `from`, a frontier at a time, with no step over bond `skipped`
static void rank_graph_distances_from(const RankGraph *graph, unsigned int from, unsigned int skipped,
                                      unsigned char *distance)
{
    unsigned int frontier[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = distance, .bytes = RANK_GRAPH_ATOMS, .val = 0xFF);
    distance[from] = 0u;
    frontier[0] = from;
    unsigned int count = 1u;
    unsigned int taken = 0u;
    while (taken < count)
    {
        const unsigned int atom = frontier[taken];
        taken += 1u;
        for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
        {
            const unsigned int bond = graph->neighbor_bond[at];
            const unsigned int other = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
            if ((bond != skipped) && (distance[other] == 0xFFu))
            {
                // a distance is below the atoms, RANK_GRAPH_ATOMS, and so below 255 save the last
                distance[other] = (unsigned char)(distance[atom] + 1u);
                frontier[count] = other;
                count += 1u;
            }
        }
    }
}

// the tables that each side fills and the two sides then compare
typedef struct
{
    unsigned int degrees[RANK_GRAPH_SHAPE_DEGREES];
    unsigned long long zagreb[2];
    unsigned int distances[256];
    unsigned int eccentricities[256];
    unsigned short distance_degree[RANK_GRAPH_ATOMS][RANK_GRAPH_ATOMS];
    unsigned int cycles[257];
    unsigned int blocks[RANK_GRAPH_ATOMS + 3u];
    unsigned int element_distance[RANK_GRAPH_ELEMENTS][RANK_GRAPH_ELEMENTS][256];
} RankGraphInvariantTables;

static RankGraphInvariantTables s_rank_graph_tables[2];
static unsigned short s_rank_graph_row_room[RANK_GRAPH_ATOMS][RANK_GRAPH_ATOMS];

static int rank_graph_row_order(const void *left, const void *right)
{
    return EMBED_CALL(memor.cmp, MemoriaCfg, .src = left, .other = right,
                      .bytes = RANK_GRAPH_ATOMS * EMBED_SIZEOF(unsigned short));
}

// The tables of one side: degrees, Zagreb sums, distances, eccentricities, and each atom's distance degrees sorted as
// rows. Then the shortest cycle through each bond, 0 for a bridge, the blocks, and the element pairs' distances
static void rank_graph_tables_built(const RankGraph *graph, unsigned int side, RankGraphInvariantTables *tables)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = tables, .bytes = EMBED_SIZEOF(*tables), .val = 0);
    unsigned char (*const distance)[RANK_GRAPH_ATOMS] = s_rank_graph_distance[side];
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        const unsigned int degree = graph->neighbor_first[atom + 1u] - graph->neighbor_first[atom];
        tables->degrees[degree] += 1u;
        tables->zagreb[0] += (unsigned long long)degree * degree;
        rank_graph_distances_from(graph, atom, RANK_ABSENT, distance[atom]);
    }
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int one = graph->end[bond][0];
        const unsigned int other = graph->end[bond][1];
        tables->zagreb[1] += (unsigned long long)(graph->neighbor_first[one + 1u] - graph->neighbor_first[one]) *
                             (graph->neighbor_first[other + 1u] - graph->neighbor_first[other]);
        unsigned char without[RANK_GRAPH_ATOMS];
        rank_graph_distances_from(graph, one, bond, without);
        tables->cycles[(without[other] == 0xFFu) ? 0u : (without[other] + 1u)] += 1u;
    }
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        unsigned int eccentricity = 0u;
        for (unsigned int other = 0u; other < graph->atoms; other += 1u)
        {
            const unsigned int step = distance[atom][other];
            eccentricity = ((step != 0xFFu) && (step > eccentricity)) ? step : eccentricity;
            tables->distance_degree[atom][step] += 1u;
            if (other > atom)
            {
                tables->distances[step] += 1u;
                const unsigned int first = graph->element[atom];
                const unsigned int second = graph->element[other];
                tables->element_distance[(first < second) ? first : second][(first < second) ? second : first][step] +=
                    1u;
            }
        }
        tables->eccentricities[eccentricity] += 1u;
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = tables->distance_degree,
               .bytes = RANK_GRAPH_ATOMS * EMBED_SIZEOF(unsigned short), .scratch = s_rank_graph_row_room,
               .count = graph->atoms, .order = rank_graph_row_order);
    // the blocks: the bridges, the cut atoms, and the sizes of the parts that the bridges leave. An atom cuts where
    // the graph without it has more parts than the graph
    RankGraph *const work = &s_rank_graph_group_other;
    const unsigned int parts = rank_graph_parts(graph);
    tables->blocks[0] = tables->cycles[0];
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        *work = *graph;
        unsigned int kept = 0u;
        for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
        {
            if ((graph->end[bond][0] != atom) && (graph->end[bond][1] != atom))
            {
                work->end[kept][0] = graph->end[bond][0];
                work->end[kept][1] = graph->end[bond][1];
                work->order[kept] = graph->order[bond];
                kept += 1u;
            }
        }
        work->bonds = kept;
        (void)rank_graph_settled(work);
        // the atom alone is one part more, which the count takes off
        tables->blocks[1] += ((rank_graph_parts(work) - 1u) > parts) ? 1u : 0u;
    }
    unsigned char reached[RANK_GRAPH_ATOMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = reached, .bytes = EMBED_SIZEOF(reached), .val = 0);
    for (unsigned int start = 0u; start < graph->atoms; start += 1u)
    {
        if (reached[start])
        {
            continue;
        }
        unsigned int frontier[RANK_GRAPH_ATOMS];
        frontier[0] = start;
        reached[start] = 1u;
        unsigned int count = 1u;
        unsigned int taken = 0u;
        while (taken < count)
        {
            const unsigned int atom = frontier[taken];
            taken += 1u;
            for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[at];
                const unsigned int other = (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
                unsigned char without[RANK_GRAPH_ATOMS];
                rank_graph_distances_from(graph, atom, bond, without);
                if (!reached[other] && (without[other] != 0xFFu))
                {
                    reached[other] = 1u;
                    frontier[count] = other;
                    count += 1u;
                }
            }
        }
        tables->blocks[2u + count] += 1u;
    }
}

// ---- the polynomials modulo a prime ----

// the most primes: twice the bound of the products of the Kirchhoff test, 12 bits an atom, over 30 bits a prime
#define RANK_GRAPH_PRIMES (((12u * RANK_GRAPH_ATOMS) + 4u) / 30u + 1u)

static unsigned int s_rank_graph_prime[RANK_GRAPH_PRIMES];
static unsigned int s_rank_graph_prime_count;

static unsigned int rank_graph_power(unsigned int base, unsigned int exponent, unsigned int modulus)
{
    unsigned long long result = 1ULL;
    unsigned long long square = base % modulus;
    while (exponent != 0u)
    {
        result = ((exponent & 1u) != 0u) ? ((result * square) % modulus) : result;
        square = (square * square) % modulus;
        exponent >>= 1u;
    }
    // the result is below the modulus, below 2^31
    return (unsigned int)result;
}

// 1 where `number`, below 2^31, is prime: the test of Miller and Rabin on the bases 2, 7 and 61, which decides every
// number below 4,759,123,141
static int rank_graph_prime_is(unsigned int number)
{
    static const unsigned int s_bases[3] = {2u, 7u, 61u};
    if ((number < 2u) || ((number % 2u) == 0u))
    {
        return number == 2u;
    }
    unsigned int odd = number - 1u;
    unsigned int twos = 0u;
    while ((odd % 2u) == 0u)
    {
        odd /= 2u;
        twos += 1u;
    }
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if ((s_bases[at] % number) == 0u)
        {
            continue;
        }
        unsigned long long value = rank_graph_power(s_bases[at], odd, number);
        int passed = (value == 1ULL) || (value == (number - 1u));
        for (unsigned int step = 1u; !passed && (step < twos); step += 1u)
        {
            value = (value * value) % number;
            passed = value == (number - 1u);
        }
        if (!passed)
        {
            return 0;
        }
    }
    return 1;
}

// the primes, the greatest below 2^31 first, put once
static void rank_graph_primes_put(void)
{
    for (unsigned int number = 0x7FFFFFFFu; s_rank_graph_prime_count < RANK_GRAPH_PRIMES; number -= 2u)
    {
        if (rank_graph_prime_is(number))
        {
            s_rank_graph_prime[s_rank_graph_prime_count] = number;
            s_rank_graph_prime_count += 1u;
        }
    }
}

// the matrix and the polynomials of the reduction, modulo one prime
static unsigned int s_rank_graph_matrix[RANK_GRAPH_ATOMS][RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_polynomial[RANK_GRAPH_ATOMS + 1u][RANK_GRAPH_ATOMS + 1u];

// The kinds of matrix of a graph: the adjacency, the Laplacian D - A, and the adjacency of twice each bond's order.
// Then the signless Laplacian D + A. Q and L have one spectrum on a graph with no odd cycle, and differ only where one
// is
#define RANK_GRAPH_MATRICES 4u

// each coefficient of det(xI - M) modulo each prime, for each side and each kind of matrix
static unsigned int s_rank_graph_coefficient[2][RANK_GRAPH_MATRICES][RANK_GRAPH_PRIMES][RANK_GRAPH_ATOMS + 1u];

// the matrix of kind `kind` of the graph modulo `prime`
static void rank_graph_matrix_put(const RankGraph *graph, unsigned int kind, unsigned int prime)
{
    const unsigned int atoms = graph->atoms;
    for (unsigned int row = 0u; row < atoms; row += 1u)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_rank_graph_matrix[row], .bytes = atoms * EMBED_SIZEOF(unsigned int),
                   .val = 0);
    }
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int one = graph->end[bond][0];
        const unsigned int other = graph->end[bond][1];
        const unsigned int order = graph->order[bond];
        const unsigned int weight = (kind == 2u) ? ((order == RANK_GRAPH_AROMATIC) ? 3u : (2u * order)) : 1u;
        // The Laplacian takes -1 off the diagonal, which is prime - 1. The signless Laplacian takes 1 there. Each puts
        // 1 onto each end's diagonal
        const unsigned int entry = (kind == 1u) ? (prime - 1u) : weight;
        s_rank_graph_matrix[one][other] = entry;
        s_rank_graph_matrix[other][one] = entry;
        s_rank_graph_matrix[one][one] += ((kind == 1u) || (kind == 3u)) ? 1u : 0u;
        s_rank_graph_matrix[other][other] += ((kind == 1u) || (kind == 3u)) ? 1u : 0u;
    }
}

// The coefficients of det(xI - M) modulo `prime` into `out`, x^0 first. The matrix goes to upper Hessenberg form by
// steps of a row taken off and its column put back, which keep the polynomial. Then the recurrence over its leading
// minors gives the coefficients
static void rank_graph_polynomial_put(unsigned int atoms, unsigned int prime, unsigned int *out)
{
    unsigned int (*const matrix)[RANK_GRAPH_ATOMS] = s_rank_graph_matrix;
    for (unsigned int column = 0u; (column + 2u) < atoms; column += 1u)
    {
        unsigned int pivot = column + 1u;
        while ((pivot < atoms) && (matrix[pivot][column] == 0u))
        {
            pivot += 1u;
        }
        if (pivot == atoms)
        {
            continue;
        }
        if (pivot != (column + 1u))
        {
            for (unsigned int at = 0u; at < atoms; at += 1u)
            {
                const unsigned int row_value = matrix[pivot][at];
                matrix[pivot][at] = matrix[column + 1u][at];
                matrix[column + 1u][at] = row_value;
            }
            for (unsigned int at = 0u; at < atoms; at += 1u)
            {
                const unsigned int column_value = matrix[at][pivot];
                matrix[at][pivot] = matrix[at][column + 1u];
                matrix[at][column + 1u] = column_value;
            }
        }
        const unsigned int inverse = rank_graph_power(matrix[column + 1u][column], prime - 2u, prime);
        for (unsigned int row = column + 2u; row < atoms; row += 1u)
        {
            const unsigned long long factor = ((unsigned long long)matrix[row][column] * inverse) % prime;
            if (factor == 0ULL)
            {
                continue;
            }
            for (unsigned int at = 0u; at < atoms; at += 1u)
            {
                const unsigned long long taken = (factor * matrix[column + 1u][at]) % prime;
                // the difference is below the prime, below 2^31
                matrix[row][at] = (unsigned int)((matrix[row][at] + prime - taken) % prime);
            }
            for (unsigned int at = 0u; at < atoms; at += 1u)
            {
                const unsigned long long put = (factor * matrix[at][row]) % prime;
                matrix[at][column + 1u] = (unsigned int)((matrix[at][column + 1u] + put) % prime);
            }
        }
    }
    unsigned int (*const polynomial)[RANK_GRAPH_ATOMS + 1u] = s_rank_graph_polynomial;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = polynomial[0], .bytes = EMBED_SIZEOF(polynomial[0]), .val = 0);
    polynomial[0][0] = 1u;
    for (unsigned int size = 1u; size <= atoms; size += 1u)
    {
        unsigned int *const now = polynomial[size];
        const unsigned int *const before = polynomial[size - 1u];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = now, .bytes = EMBED_SIZEOF(polynomial[0]), .val = 0);
        const unsigned int diagonal = matrix[size - 1u][size - 1u];
        for (unsigned int power = 0u; power < size; power += 1u)
        {
            const unsigned long long shifted = before[power];
            const unsigned long long scaled = (shifted * diagonal) % prime;
            now[power + 1u] = (unsigned int)((now[power + 1u] + shifted) % prime);
            now[power] = (unsigned int)((now[power] + prime - scaled) % prime);
        }
        unsigned long long chain = 1ULL;
        for (unsigned int row = size - 1u; row >= 1u; row -= 1u)
        {
            chain = (chain * matrix[row][row - 1u]) % prime;
            const unsigned long long factor = (chain * matrix[row - 1u][size - 1u]) % prime;
            const unsigned int *const lower = polynomial[row - 1u];
            for (unsigned int power = 0u; (factor != 0ULL) && (power < row); power += 1u)
            {
                const unsigned long long taken = (factor * lower[power]) % prime;
                now[power] = (unsigned int)((now[power] + prime - taken) % prime);
            }
        }
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = polynomial[atoms],
               .bytes = (atoms + 1u) * EMBED_SIZEOF(unsigned int));
}

// the primes that the comparison of two graphs of `atoms` atoms needs: 12 bits an atom and 4 more, 30 a prime
static unsigned int rank_graph_primes_needed(unsigned int atoms)
{
    return ((12u * atoms) + 4u) / 30u + 1u;
}

// ---- the color refinement, round by round ----

// The first round at which the joint refinement of two graphs gives one of them a count of a color. The other graph
// lacks that count. Rounds count from 1, and 0 where the refinement settles with each count equal
static unsigned int rank_graph_colour_round(const RankGraph *one, const RankGraph *other)
{
    static unsigned int s_color[2u * RANK_GRAPH_ATOMS];
    static unsigned int s_count[2][(2u * RANK_GRAPH_ATOMS) + 1u];
    const unsigned int joint = one->atoms + other->atoms;
    unsigned int colors = 0u;
    for (unsigned int round = 0u; round <= joint; round += 1u)
    {
        for (unsigned int atom = 0u; atom < joint; atom += 1u)
        {
            unsigned int local = 0u;
            const RankGraph *const graph = rank_graph_side(one, other, atom, &local);
            RankGraphSignature *const signature = &s_rank_graph_signature[atom];
            EMBED_CALL(memor.set, MemoriaCfg, .dst = signature->value, .bytes = EMBED_SIZEOF(signature->value),
                       .val = 0);
            signature->atom = atom;
            // the first round's color: element, hydrogens, charge and mark, each inside a byte
            signature->value[0] = (round == 0u) ? ((unsigned int)graph->element[local] << 24u) |
                                                      ((unsigned int)graph->hydrogens[local] << 16u) |
                                                      ((unsigned int)(unsigned char)graph->charge[local] << 8u) |
                                                      graph->aromatic[local]
                                                : s_color[atom];
            unsigned int pair[RANK_GRAPH_DEGREE];
            unsigned int pairs = 0u;
            for (unsigned int at = graph->neighbor_first[local];
                 (round != 0u) && (at < graph->neighbor_first[local + 1u]); at += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[at];
                const unsigned int next = (graph->end[bond][0] == local) ? graph->end[bond][1] : graph->end[bond][0];
                const unsigned int joint_next = (graph == one) ? next : (one->atoms + next);
                pair[pairs] = (s_color[joint_next] << 3u) | graph->order[bond];
                pairs += 1u;
            }
            unsigned int pair_room[RANK_GRAPH_DEGREE];
            EMBED_CALL(memor.sort, MemoriaCfg, .dst = pair, .bytes = EMBED_SIZEOF(unsigned int), .scratch = pair_room,
                       .count = pairs, .order = rank_graph_pair_order);
            for (unsigned int at = 0u; at < pairs; at += 1u)
            {
                signature->value[1u + at] = pair[at] + 1u;
            }
        }
        EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_signature, .bytes = EMBED_SIZEOF(RankGraphSignature),
                   .scratch = s_rank_graph_signature_room, .count = joint, .order = rank_graph_signature_order);
        unsigned int count = 0u;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = s_count, .bytes = EMBED_SIZEOF(s_count), .val = 0);
        for (unsigned int at = 0u; at < joint; at += 1u)
        {
            count += ((at == 0u) ||
                      !rank_graph_signature_same(&s_rank_graph_signature[at - 1u], &s_rank_graph_signature[at]))
                         ? 1u
                         : 0u;
            const unsigned int atom = s_rank_graph_signature[at].atom;
            s_color[atom] = count;
            s_count[(atom < one->atoms) ? 0u : 1u][count] += 1u;
        }
        if (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_count[0], .other = s_count[1],
                       .bytes = (count + 1u) * EMBED_SIZEOF(unsigned int)) != 0)
        {
            return round + 1u;
        }
        if ((round != 0u) && (count == colors))
        {
            return 0u;
        }
        colors = count;
    }
    return 0u;
}

// the time of each part of the invariants over the run: the tables, the polynomials, the color round and the
// canonical certificates
static unsigned long long s_rank_graph_invariant_microseconds[4];

int rank_graph_invariants_compared(unsigned int *differing, unsigned int *round)
{
    *differing = 0u;
    *round = 0u;
    if (!s_rank_graph_answer_read || !s_rank_graph_change_same_formula)
    {
        return 0;
    }
    if (s_rank_graph_prime_count == 0u)
    {
        rank_graph_primes_put();
    }
    const RankGraph *const side[2] = {&s_rank_graph_answer, &s_rank_graph_neighbor_kept[s_rank_graph_change_nearest]};
    const unsigned long long tables_started = engine_clock_microseconds();
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        rank_graph_tables_built(side[at], at, &s_rank_graph_tables[at]);
    }
    const unsigned long long polynomials_started = engine_clock_microseconds();
    s_rank_graph_invariant_microseconds[0] += polynomials_started - tables_started;
    const RankGraphInvariantTables *const one = &s_rank_graph_tables[0];
    const RankGraphInvariantTables *const other = &s_rank_graph_tables[1];
    // the tables, each against its other side's, a bit each in the order of the names
    const void *const table_one[] = {one->degrees,         one->zagreb, one->distances, one->eccentricities,
                                     one->distance_degree, one->cycles, one->blocks};
    const void *const table_other[] = {other->degrees,         other->zagreb, other->distances, other->eccentricities,
                                       other->distance_degree, other->cycles, other->blocks};
    const embed_word table_bytes[] = {EMBED_SIZEOF(one->degrees),         EMBED_SIZEOF(one->zagreb),
                                      EMBED_SIZEOF(one->distances),       EMBED_SIZEOF(one->eccentricities),
                                      EMBED_SIZEOF(one->distance_degree), EMBED_SIZEOF(one->cycles),
                                      EMBED_SIZEOF(one->blocks)};
    for (unsigned int at = 0u; at < (unsigned int)(EMBED_SIZEOF(table_bytes) / EMBED_SIZEOF(table_bytes[0])); at += 1u)
    {
        *differing |= (EMBED_CALL(memor.cmp, MemoriaCfg, .src = table_one[at], .other = table_other[at],
                                  .bytes = table_bytes[at]) != 0)
                          ? (1u << at)
                          : 0u;
    }
    *differing |= (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->element_distance, .other = other->element_distance,
                              .bytes = EMBED_SIZEOF(one->element_distance)) != 0)
                      ? (1u << 12u)
                      : 0u;
    // the polynomials, modulo each prime that the bound needs. The two sides have one count of atoms, as they share a
    // formula.
    //
    // A kind goes prime by prime and stops at the first prime where each of its bits differs. One residue that differs
    // proves that the integers differ. Only a kind whose residues agree takes every prime that the bound needs, and
    // that proves them equal. The bits are adjacency 7, Laplacian 8, bond order 11 and signless Laplacian 14. The
    // Laplacian also gives the spanning trees 9 by the coefficient of x. It gives the Kirchhoff index 10 by the cross
    // products of the coefficients of x^2 and x
    const unsigned int atoms = side[0]->atoms;
    const unsigned int primes = rank_graph_primes_needed(atoms);
    static const unsigned int s_kind_bit[RANK_GRAPH_MATRICES] = {7u, 8u, 11u, 14u};
    for (unsigned int kind = 0u; kind < RANK_GRAPH_MATRICES; kind += 1u)
    {
        const unsigned int bits =
            (1u << s_kind_bit[kind]) |
            ((kind == 1u) ? (((atoms > 1u) ? (1u << 9u) : 0u) | ((atoms > 2u) ? (1u << 10u) : 0u)) : 0u);
        for (unsigned int prime_at = 0u; ((*differing & bits) != bits) && (prime_at < primes); prime_at += 1u)
        {
            const unsigned long long prime = s_rank_graph_prime[prime_at];
            for (unsigned int at = 0u; at < 2u; at += 1u)
            {
                rank_graph_matrix_put(side[at], kind, s_rank_graph_prime[prime_at]);
                rank_graph_polynomial_put(atoms, s_rank_graph_prime[prime_at],
                                          s_rank_graph_coefficient[at][kind][prime_at]);
            }
            const unsigned int *const one = s_rank_graph_coefficient[0][kind][prime_at];
            const unsigned int *const other = s_rank_graph_coefficient[1][kind][prime_at];
            *differing |= (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other,
                                      .bytes = (atoms + 1u) * EMBED_SIZEOF(unsigned int)) != 0)
                              ? (1u << s_kind_bit[kind])
                              : 0u;
            if (kind == 1u)
            {
                *differing |= ((atoms > 1u) && (one[1] != other[1])) ? (1u << 9u) : 0u;
                const unsigned long long left = ((unsigned long long)one[2] * other[1]) % prime;
                const unsigned long long right = ((unsigned long long)other[2] * one[1]) % prime;
                *differing |= ((atoms > 2u) && (left != right)) ? (1u << 10u) : 0u;
            }
        }
    }
    const unsigned long long colour_started = engine_clock_microseconds();
    s_rank_graph_invariant_microseconds[1] += colour_started - polynomials_started;
    *round = rank_graph_colour_round(side[0], side[1]);
    *differing |= (*round != 0u) ? (1u << 13u) : 0u;
    const unsigned long long canonical_started = engine_clock_microseconds();
    s_rank_graph_invariant_microseconds[2] += canonical_started - colour_started;
    // The canonical certificates, bit 15. Two graphs of one certificate are one graph. Thus a pair that no
    // invariant separates differs only in what the graph does not hold. A search past its bound sets the bit of 16
    unsigned char label[2][RANK_GRAPH_ATOMS];
    OriorExactInteger order[2];
    const int canonical =
        rank_graph_canonical(side[0], label[0], &order[0]) && rank_graph_canonical(side[1], label[1], &order[1]);
    const unsigned int words = rank_graph_canon_certificate(side[0], label[0], s_rank_graph_certificate_one);
    (void)rank_graph_canon_certificate(side[1], label[1], s_rank_graph_certificate_other);
    *differing |= (canonical && (side[0]->bonds == side[1]->bonds) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_rank_graph_certificate_one,
                               .other = s_rank_graph_certificate_other,
                               .bytes = (embed_word)words * EMBED_SIZEOF(unsigned long long)) == 0))
                      ? 0u
                      : (1u << 15u);
    *differing |= canonical ? 0u : (1u << 16u);
    s_rank_graph_invariant_microseconds[3] += engine_clock_microseconds() - canonical_started;
    return 1;
}

void rank_graph_invariant_microseconds_read(unsigned long long *microseconds)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = microseconds, .src = s_rank_graph_invariant_microseconds,
               .bytes = EMBED_SIZEOF(s_rank_graph_invariant_microseconds));
}

// a signed count written with its sign, then its name
static void rank_graph_count_put(VerbaLinea *line, int count)
{
    mmgr_line_put(line, (count > 0) ? " +" : " -");
    // the absolute count, below 2^31
    mmgr_line_decimal(line, (unsigned long long)((count > 0) ? count : -count), 1u);
    mmgr_line_put(line, " ");
}

void rank_graph_change_put(VerbaLinea *line, const RankGraphChange *change)
{
    // the symbols of a bond of each order, from 1 to RANK_GRAPH_AROMATIC, as a SMILES writes them
    static const char *const s_bond_symbol[RANK_GRAPH_AROMATIC] = {"-", "=", "#", ":"};
    int written = 0;
    for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
    {
        const int count = change->count[element];
        if (count != 0)
        {
            mmgr_line_put(line, (count > 0) ? " +" : " -");
            mmgr_line_put(line, s_rank_graph_element[element].symbol);
            // the absolute count, below 2^31
            mmgr_line_decimal(line, (unsigned long long)((count > 0) ? count : -count), 1u);
            written = 1;
        }
    }
    mmgr_line_put(line, written ? " |" : " 0 |");
    written = 0;
    for (unsigned int at = 0u; at < RANK_GRAPH_SHAPE; at += 1u)
    {
        const int count = change->count[RANK_GRAPH_ELEMENTS + at];
        if (count == 0)
        {
            continue;
        }
        rank_graph_count_put(line, count);
        if (at < RANK_GRAPH_SHAPE_AROMATIC)
        {
            const unsigned int hydrogens = at % RANK_GRAPH_SHAPE_HYDROGENS;
            mmgr_line_put(line, s_rank_graph_element[at / RANK_GRAPH_SHAPE_HYDROGENS].symbol);
            mmgr_line_put(line, (hydrogens != 0u) ? "H" : "");
            if (hydrogens > 1u)
            {
                mmgr_line_decimal(line, hydrogens, 1u);
            }
        }
        else if (at == RANK_GRAPH_SHAPE_AROMATIC)
        {
            mmgr_line_put(line, "aromatic");
        }
        else if (at < RANK_GRAPH_SHAPE_DEGREE)
        {
            mmgr_line_put(line, s_bond_symbol[at - RANK_GRAPH_SHAPE_AROMATIC - 1u]);
        }
        else if (at < RANK_GRAPH_SHAPE_CYCLES)
        {
            const unsigned int degree_at = at - RANK_GRAPH_SHAPE_DEGREE;
            mmgr_line_put(line, s_rank_graph_element[degree_at / RANK_GRAPH_SHAPE_DEGREES].symbol);
            mmgr_line_put(line, "d");
            mmgr_line_decimal(line, degree_at % RANK_GRAPH_SHAPE_DEGREES, 1u);
        }
        else if (at == RANK_GRAPH_SHAPE_CYCLES)
        {
            mmgr_line_put(line, "rings");
        }
        else
        {
            const unsigned int type_at = at - RANK_GRAPH_SHAPE_TYPES;
            const unsigned int pair = type_at / RANK_GRAPH_AROMATIC;
            mmgr_line_put(line, s_rank_graph_element[pair / RANK_GRAPH_ELEMENTS].symbol);
            mmgr_line_put(line, s_bond_symbol[type_at % RANK_GRAPH_AROMATIC]);
            mmgr_line_put(line, s_rank_graph_element[pair % RANK_GRAPH_ELEMENTS].symbol);
        }
        written = 1;
    }
    mmgr_line_put(line, written ? "" : " 0");
}

// ---- the moves ----

// The moves that keep each atom's valence. M1 moves bond a-g to b-g, and a hydrogen of b goes to a. M2 moves a
// hydrogen of a to c over a-b=c, and the bonds become a=b-c. M3 closes a=b-c=d into a ring of the new bond a-d with
// b=c, and opens such a ring again. M4 bonds two atoms, each of which gives a hydrogen. M5 breaks a single bond, and
// each end takes a hydrogen.
//
// M6 puts another element at an atom, its hydrogens moved by the two least valences.
//
// The sift: the residual is a move's change of formula and shape less the target change. It starts at the target
// with the sign turned, and each count that a move touches steps it. The move passes where the residual has no count
// left, and only then does the sift build its graph. The sift undoes each step before the next move
#define RANK_GRAPH_MOVE_TOUCHED 64u

// The search of two moves. The first move of M1 or M2 passes where the L1 of its residual is at most a bound. The
// bound is the most that one move of M1 or M2 changes, as no second move can close more.
//
// M1 changes 2 counts of hydrogens at each of its two atoms, 2 of degree at each, and 2 of bond types: 10. M2 changes
// 2 counts of hydrogens at each of its two atoms and 4 of bond types: 8. The bound is exact and admissible. A first
// move opens only at the least atom of its orbit under
// the neighbor's automorphisms. Each other atom of the orbit makes the same graphs
#define RANK_GRAPH_MOVE_REACH 10u

typedef struct
{
    int residual[RANK_GRAPH_CHANGE_WORDS];
    unsigned int nonzero;
    unsigned long long magnitude;
    unsigned int touched[RANK_GRAPH_MOVE_TOUCHED];
    int step[RANK_GRAPH_MOVE_TOUCHED];
    unsigned int count;
    unsigned int base;
    int full;
} RankGraphMoveSift;

static RankGraphMoveSift s_rank_graph_move_sift;

// 1 while the moves make the first move of two, and the least atom of each atom's orbit. Then the kind of the second
// move that made the answer, the first moves that passed the bound, and the graph of the second move
static int s_rank_graph_move_first;
static unsigned char s_rank_graph_move_root[RANK_GRAPH_ATOMS];
static unsigned int s_rank_graph_second_kind;
static unsigned long long s_rank_graph_two_opened;
static RankGraph s_rank_graph_second;

static int rank_graph_move_finished(RankGraph *out, RankGraphMoveSift *sift);

// 1 where the first move of two does not open at atom `atom`, as a lesser atom of its orbit opens
static int rank_graph_move_skipped(unsigned int atom)
{
    return s_rank_graph_move_first && (s_rank_graph_move_root[atom] != atom);
}

// the sift begun at the target change
static void rank_graph_sift_begun(RankGraphMoveSift *sift, const int *target)
{
    sift->nonzero = 0u;
    sift->magnitude = 0ULL;
    sift->count = 0u;
    sift->base = 0u;
    sift->full = 0;
    for (unsigned int at = 0u; at < RANK_GRAPH_CHANGE_WORDS; at += 1u)
    {
        sift->residual[at] = -target[at];
        sift->nonzero += (target[at] != 0) ? 1u : 0u;
        sift->magnitude += (unsigned long long)((target[at] < 0) ? -target[at] : target[at]);
    }
}

// one count of the change stepped. A move that touches more counts than the sift holds does not pass
static void rank_graph_sift_stepped(RankGraphMoveSift *sift, unsigned int at, int step)
{
    if (sift->count >= RANK_GRAPH_MOVE_TOUCHED)
    {
        sift->full = 1;
        return;
    }
    const int old = sift->residual[at];
    const int before = old != 0;
    sift->residual[at] += step;
    const int now = sift->residual[at];
    const int after = now != 0;
    // the count of counts not 0 moves by at most 1 a step
    sift->nonzero = (unsigned int)((int)sift->nonzero + (after - before));
    // the L1 stays at least 0, as it is a sum of the residual's magnitudes
    sift->magnitude = (unsigned long long)((long long)sift->magnitude + (long long)((now < 0) ? -now : now) -
                                           (long long)((old < 0) ? -old : old));
    sift->touched[sift->count] = at;
    sift->step[sift->count] = step;
    sift->count += 1u;
}

// 1 where the move passes: its change is the target, and the residual has no count left. The first move of two
// passes where a second move can close the residual it leaves
static int rank_graph_sift_passed(const RankGraphMoveSift *sift)
{
    return !sift->full &&
           (s_rank_graph_move_first ? (sift->magnitude <= RANK_GRAPH_MOVE_REACH) : (sift->nonzero == 0u));
}

// each step of the move undone, the last first, down to the steps of the move before it
static void rank_graph_sift_undone(RankGraphMoveSift *sift)
{
    while (sift->count > sift->base)
    {
        sift->count -= 1u;
        const unsigned int at = sift->touched[sift->count];
        const int old = sift->residual[at];
        const int before = old != 0;
        sift->residual[at] -= sift->step[sift->count];
        const int now = sift->residual[at];
        const int after = now != 0;
        sift->nonzero = (unsigned int)((int)sift->nonzero + (after - before));
        sift->magnitude = (unsigned long long)((long long)sift->magnitude + (long long)((now < 0) ? -now : now) -
                                               (long long)((old < 0) ? -old : old));
    }
    sift->full = 0;
}

// the degree of an atom: its count of bonds
static unsigned int rank_graph_degree(const RankGraph *graph, unsigned int atom)
{
    return graph->neighbor_first[atom + 1u] - graph->neighbor_first[atom];
}

// an atom's hydrogens moved by `step`, -1 or 1: its formula's hydrogens and its count of element and hydrogens
static void rank_graph_sift_hydrogens(RankGraphMoveSift *sift, const RankGraph *graph, unsigned int atom, int step)
{
    const unsigned int hydrogens = graph->hydrogens[atom];
    // an atom that gives a hydrogen has one
    const unsigned int after = (step > 0) ? (hydrogens + 1u) : (hydrogens - 1u);
    rank_graph_sift_stepped(sift, RANK_GRAPH_HYDROGEN, step);
    rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_hydrogen_class(graph->element[atom], hydrogens), -1);
    rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_hydrogen_class(graph->element[atom], after), 1);
}

// an atom's degree moved by `step`, -1 or 1
static void rank_graph_sift_degree(RankGraphMoveSift *sift, const RankGraph *graph, unsigned int atom, int step)
{
    const unsigned int degree = rank_graph_degree(graph, atom);
    const unsigned int after = (step > 0) ? (degree + 1u) : (degree - 1u);
    rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_degree_class(graph->element[atom], degree), -1);
    rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_degree_class(graph->element[atom], after), 1);
}

// a bond of order `order` between two atoms put (`step` 1) or taken (`step` -1)
static void rank_graph_sift_bond(RankGraphMoveSift *sift, const RankGraph *graph, unsigned int one, unsigned int other,
                                 unsigned int order, int step)
{
    rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + RANK_GRAPH_SHAPE_AROMATIC + order, step);
    rank_graph_sift_stepped(
        sift, RANK_GRAPH_ELEMENTS + rank_graph_type_class(graph->element[one], graph->element[other], order), step);
}

// 1 where each atom of the graph reaches each other atom
static int rank_graph_connected(const RankGraph *graph)
{
    return rank_graph_parts(graph) == 1u;
}

// over the run, the second moves of two that pass the sift and their time in the test against the answer
static unsigned long long s_rank_graph_two_tested;
static unsigned long long s_rank_graph_two_test_microseconds;

// 1 where the built graph settles, is whole and is the answer's graph
static int rank_graph_move_answer(RankGraph *out)
{
    return rank_graph_settled(out) && rank_graph_connected(out) && rank_graph_same(out, &s_rank_graph_answer);
}

void rank_graph_two_tests_read(unsigned long long *tested, unsigned long long *microseconds)
{
    *tested = s_rank_graph_two_tested;
    *microseconds = s_rank_graph_two_test_microseconds;
}

// the atom of bond `bond` that is not `atom`
static unsigned int rank_graph_other_end(const RankGraph *graph, unsigned int bond, unsigned int atom)
{
    return (graph->end[bond][0] == atom) ? graph->end[bond][1] : graph->end[bond][0];
}

// the graph without bond `bond`, the bonds after it one place down
static void rank_graph_bond_taken(RankGraph *graph, unsigned int bond)
{
    for (unsigned int at = bond; (at + 1u) < graph->bonds; at += 1u)
    {
        graph->end[at][0] = graph->end[at + 1u][0];
        graph->end[at][1] = graph->end[at + 1u][1];
        graph->order[at] = graph->order[at + 1u];
    }
    graph->bonds -= 1u;
}

// 1 where an M1 of the graph passes the sift and makes the answer
static int rank_graph_migrated(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        for (unsigned int side = 0u; (graph->order[bond] == 1u) && (side < 2u); side += 1u)
        {
            const unsigned int moved = graph->end[bond][side];
            const unsigned int from = graph->end[bond][1u - side];
            for (unsigned int to = 0u; !rank_graph_move_skipped(moved) && (to < graph->atoms); to += 1u)
            {
                if ((to == from) || (to == moved) || (graph->hydrogens[to] == 0u) ||
                    (rank_graph_bond_between(graph, to, moved) != RANK_ABSENT))
                {
                    continue;
                }
                rank_graph_sift_hydrogens(sift, graph, from, 1);
                rank_graph_sift_hydrogens(sift, graph, to, -1);
                rank_graph_sift_degree(sift, graph, from, -1);
                rank_graph_sift_degree(sift, graph, to, 1);
                rank_graph_sift_bond(sift, graph, from, moved, 1u, -1);
                rank_graph_sift_bond(sift, graph, to, moved, 1u, 1);
                if (!rank_graph_sift_passed(sift))
                {
                    rank_graph_sift_undone(sift);
                    continue;
                }
                *out = *graph;
                out->end[bond][1u - side] = to;
                out->hydrogens[from] += 1u;
                out->hydrogens[to] -= 1u;
                out->bracket[from] = 1u;
                out->bracket[to] = 1u;
                // the steps stay through the second move of two, and are undone after it
                const int made = rank_graph_move_finished(out, sift);
                rank_graph_sift_undone(sift);
                if (made)
                {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// 1 where an M2 of the graph passes the sift and makes the answer
static int rank_graph_shifted(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int middle = 0u; middle < graph->atoms; middle += 1u)
    {
        for (unsigned int first = graph->neighbor_first[middle];
             !rank_graph_move_skipped(middle) && (first < graph->neighbor_first[middle + 1u]); first += 1u)
        {
            const unsigned int single = graph->neighbor_bond[first];
            const unsigned int giver = rank_graph_other_end(graph, single, middle);
            if ((graph->order[single] != 1u) || (graph->hydrogens[giver] == 0u))
            {
                continue;
            }
            for (unsigned int second = graph->neighbor_first[middle]; second < graph->neighbor_first[middle + 1u];
                 second += 1u)
            {
                const unsigned int double_bond = graph->neighbor_bond[second];
                const unsigned int taker = rank_graph_other_end(graph, double_bond, middle);
                if ((double_bond == single) || (graph->order[double_bond] != 2u))
                {
                    continue;
                }
                rank_graph_sift_hydrogens(sift, graph, giver, -1);
                rank_graph_sift_hydrogens(sift, graph, taker, 1);
                rank_graph_sift_bond(sift, graph, giver, middle, 1u, -1);
                rank_graph_sift_bond(sift, graph, giver, middle, 2u, 1);
                rank_graph_sift_bond(sift, graph, middle, taker, 2u, -1);
                rank_graph_sift_bond(sift, graph, middle, taker, 1u, 1);
                if (!rank_graph_sift_passed(sift))
                {
                    rank_graph_sift_undone(sift);
                    continue;
                }
                *out = *graph;
                out->order[single] = 2u;
                out->order[double_bond] = 1u;
                out->hydrogens[giver] -= 1u;
                out->hydrogens[taker] += 1u;
                out->bracket[giver] = 1u;
                out->bracket[taker] = 1u;
                // the steps stay through the second move of two, and are undone after it
                const int made = rank_graph_move_finished(out, sift);
                rank_graph_sift_undone(sift);
                if (made)
                {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// The end of a move that passed. A move alone, or the second of two, makes the answer where its graph is the answer's.
// The first of two opens each second move of M1 and M2 on its graph, with its own steps kept under the mark
static int rank_graph_move_finished(RankGraph *out, RankGraphMoveSift *sift)
{
    if (!s_rank_graph_move_first)
    {
        // a second move of two is a move whose sift has a mark of a first move under it
        if (sift->base == 0u)
        {
            return rank_graph_move_answer(out);
        }
        // the answer's rounds, kept at the start of the search, reject most graphs before the full test
        const unsigned long long started = engine_clock_microseconds();
        const int answer = rank_graph_settled(out) && (out->atoms == s_rank_graph_answer.atoms) &&
                           (out->bonds == s_rank_graph_answer.bonds) && rank_graph_rounds_against(out, 0) &&
                           rank_graph_connected(out) && rank_graph_same(out, &s_rank_graph_answer);
        s_rank_graph_two_tested += 1ULL;
        s_rank_graph_two_test_microseconds += engine_clock_microseconds() - started;
        return answer;
    }
    if (!rank_graph_settled(out))
    {
        return 0;
    }
    s_rank_graph_two_opened += 1ULL;
    const unsigned int base = sift->base;
    sift->base = sift->count;
    s_rank_graph_move_first = 0;
    int made = 0;
    if (rank_graph_migrated(out, sift, &s_rank_graph_second))
    {
        made = 1;
        s_rank_graph_second_kind = 0u;
    }
    else if (rank_graph_shifted(out, sift, &s_rank_graph_second))
    {
        made = 1;
        s_rank_graph_second_kind = 1u;
    }
    s_rank_graph_move_first = 1;
    sift->base = base;
    return made;
}

// 1 where an M3 of the graph passes the sift and makes the answer. The close takes a=b-c=d over the single middle
// bond b-c. The open takes a ring a-b=c-d-a over the double middle bond b=c
static int rank_graph_ring_moved(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int middle = 0u; middle < graph->bonds; middle += 1u)
    {
        const unsigned int middle_order = graph->order[middle];
        const unsigned int left = graph->end[middle][0];
        const unsigned int right = graph->end[middle][1];
        if ((middle_order != 1u) && (middle_order != 2u))
        {
            continue;
        }
        const int close = middle_order == 1u;
        const unsigned int side_order = 3u - middle_order;
        for (unsigned int first = graph->neighbor_first[left]; first < graph->neighbor_first[left + 1u]; first += 1u)
        {
            const unsigned int left_bond = graph->neighbor_bond[first];
            const unsigned int outer_left = rank_graph_other_end(graph, left_bond, left);
            if ((left_bond == middle) || (graph->order[left_bond] != side_order))
            {
                continue;
            }
            for (unsigned int second = graph->neighbor_first[right]; second < graph->neighbor_first[right + 1u];
                 second += 1u)
            {
                const unsigned int right_bond = graph->neighbor_bond[second];
                const unsigned int outer_right = rank_graph_other_end(graph, right_bond, right);
                if ((right_bond == middle) || (outer_right == outer_left) || (graph->order[right_bond] != side_order))
                {
                    continue;
                }
                const unsigned int closing = rank_graph_bond_between(graph, outer_left, outer_right);
                if ((close && (closing != RANK_ABSENT)) ||
                    (!close && ((closing == RANK_ABSENT) || (graph->order[closing] != 1u))))
                {
                    continue;
                }
                const int ring_step = close ? 1 : -1;
                rank_graph_sift_bond(sift, graph, left, right, middle_order, -1);
                rank_graph_sift_bond(sift, graph, left, right, side_order, 1);
                rank_graph_sift_bond(sift, graph, outer_left, left, side_order, -1);
                rank_graph_sift_bond(sift, graph, outer_left, left, middle_order, 1);
                rank_graph_sift_bond(sift, graph, right, outer_right, side_order, -1);
                rank_graph_sift_bond(sift, graph, right, outer_right, middle_order, 1);
                rank_graph_sift_bond(sift, graph, outer_left, outer_right, 1u, ring_step);
                rank_graph_sift_degree(sift, graph, outer_left, ring_step);
                rank_graph_sift_degree(sift, graph, outer_right, ring_step);
                rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + RANK_GRAPH_SHAPE_CYCLES, ring_step);
                const int passed = rank_graph_sift_passed(sift);
                rank_graph_sift_undone(sift);
                if (!passed)
                {
                    continue;
                }
                *out = *graph;
                // the orders are 1 and 2, and so they fit a byte
                out->order[middle] = (unsigned char)side_order;
                out->order[left_bond] = (unsigned char)middle_order;
                out->order[right_bond] = (unsigned char)middle_order;
                if (close && !rank_graph_bond_added(out, outer_left, outer_right, 1u))
                {
                    continue;
                }
                if (!close)
                {
                    rank_graph_bond_taken(out, closing);
                }
                if (rank_graph_move_answer(out))
                {
                    return 1;
                }
            }
        }
    }
    return 0;
}

// 1 where an M4 of the graph passes the sift and makes the answer
static int rank_graph_connected_move(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int one = 0u; one < graph->atoms; one += 1u)
    {
        for (unsigned int other = one + 1u; (graph->hydrogens[one] != 0u) && (other < graph->atoms); other += 1u)
        {
            if ((graph->hydrogens[other] == 0u) || (rank_graph_bond_between(graph, one, other) != RANK_ABSENT))
            {
                continue;
            }
            rank_graph_sift_hydrogens(sift, graph, one, -1);
            rank_graph_sift_hydrogens(sift, graph, other, -1);
            rank_graph_sift_degree(sift, graph, one, 1);
            rank_graph_sift_degree(sift, graph, other, 1);
            rank_graph_sift_bond(sift, graph, one, other, 1u, 1);
            rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + RANK_GRAPH_SHAPE_CYCLES, 1);
            const int passed = rank_graph_sift_passed(sift);
            rank_graph_sift_undone(sift);
            if (!passed)
            {
                continue;
            }
            *out = *graph;
            out->hydrogens[one] -= 1u;
            out->hydrogens[other] -= 1u;
            out->bracket[one] = 1u;
            out->bracket[other] = 1u;
            if (rank_graph_bond_added(out, one, other, 1u) && rank_graph_move_answer(out))
            {
                return 1;
            }
        }
    }
    return 0;
}

// 1 where an M5 of the graph passes the sift and makes the answer
static int rank_graph_disconnected_move(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int bond = 0u; bond < graph->bonds; bond += 1u)
    {
        const unsigned int one = graph->end[bond][0];
        const unsigned int other = graph->end[bond][1];
        if (graph->order[bond] != 1u)
        {
            continue;
        }
        rank_graph_sift_hydrogens(sift, graph, one, 1);
        rank_graph_sift_hydrogens(sift, graph, other, 1);
        rank_graph_sift_degree(sift, graph, one, -1);
        rank_graph_sift_degree(sift, graph, other, -1);
        rank_graph_sift_bond(sift, graph, one, other, 1u, -1);
        rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + RANK_GRAPH_SHAPE_CYCLES, -1);
        const int passed = rank_graph_sift_passed(sift);
        rank_graph_sift_undone(sift);
        if (!passed)
        {
            continue;
        }
        *out = *graph;
        out->hydrogens[one] += 1u;
        out->hydrogens[other] += 1u;
        out->bracket[one] = 1u;
        out->bracket[other] = 1u;
        rank_graph_bond_taken(out, bond);
        if (rank_graph_move_answer(out))
        {
            return 1;
        }
    }
    return 0;
}

// 1 where an M6 of the graph passes the sift and makes the answer. The new element's hydrogens are the old ones
// moved by its least valence less the old element's, and not below 0
static int rank_graph_substituted(const RankGraph *graph, RankGraphMoveSift *sift, RankGraph *out)
{
    for (unsigned int atom = 0u; atom < graph->atoms; atom += 1u)
    {
        const unsigned int element = graph->element[atom];
        const int hydrogens = (int)graph->hydrogens[atom];
        const unsigned int degree = rank_graph_degree(graph, atom);
        for (unsigned int put = 0u; (graph->charge[atom] == 0) && (put < RANK_GRAPH_ELEMENTS); put += 1u)
        {
            // valences are below 8, and so their difference fits an int
            const int after =
                hydrogens + ((int)s_rank_graph_element[put].valence[0] - (int)s_rank_graph_element[element].valence[0]);
            if ((put == element) || (put == RANK_GRAPH_HYDROGEN) || (after < 0) ||
                (after >= (int)RANK_GRAPH_SHAPE_HYDROGENS))
            {
                continue;
            }
            rank_graph_sift_stepped(sift, element, -1);
            rank_graph_sift_stepped(sift, put, 1);
            rank_graph_sift_stepped(sift, RANK_GRAPH_HYDROGEN, after - hydrogens);
            // the hydrogens are at least 0 and below RANK_GRAPH_SHAPE_HYDROGENS
            rank_graph_sift_stepped(
                sift, RANK_GRAPH_ELEMENTS + rank_graph_hydrogen_class(element, (unsigned int)hydrogens), -1);
            rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_hydrogen_class(put, (unsigned int)after), 1);
            rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_degree_class(element, degree), -1);
            rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_degree_class(put, degree), 1);
            for (unsigned int at = graph->neighbor_first[atom]; at < graph->neighbor_first[atom + 1u]; at += 1u)
            {
                const unsigned int bond = graph->neighbor_bond[at];
                const unsigned int other_element = graph->element[rank_graph_other_end(graph, bond, atom)];
                const unsigned int order = graph->order[bond];
                rank_graph_sift_stepped(sift,
                                        RANK_GRAPH_ELEMENTS + rank_graph_type_class(element, other_element, order), -1);
                rank_graph_sift_stepped(sift, RANK_GRAPH_ELEMENTS + rank_graph_type_class(put, other_element, order),
                                        1);
            }
            const int passed = rank_graph_sift_passed(sift);
            rank_graph_sift_undone(sift);
            if (!passed)
            {
                continue;
            }
            *out = *graph;
            // the element is below RANK_GRAPH_ELEMENTS and the hydrogens below RANK_GRAPH_SHAPE_HYDROGENS, each a byte
            out->element[atom] = (unsigned char)put;
            out->hydrogens[atom] = (unsigned char)after;
            out->bracket[atom] = 1u;
            if (rank_graph_move_answer(out))
            {
                return 1;
            }
        }
    }
    return 0;
}

unsigned int rank_graph_moves_reached(void)
{
    if (!s_rank_graph_answer_read)
    {
        return 0u;
    }
    long long answer_formula[RANK_GRAPH_ELEMENTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer_formula, .bytes = EMBED_SIZEOF(answer_formula), .val = 0);
    for (unsigned int atom = 0u; atom < s_rank_graph_answer.atoms; atom += 1u)
    {
        answer_formula[s_rank_graph_answer.element[atom]] += 1LL;
        answer_formula[RANK_GRAPH_HYDROGEN] += (long long)s_rank_graph_answer.hydrogens[atom];
    }
    unsigned short answer_shape[RANK_GRAPH_SHAPE];
    rank_graph_shape(&s_rank_graph_answer, answer_shape);
    // the kinds of move, each a bit of the answer in turn
    typedef int (*RankGraphMove)(const RankGraph *, RankGraphMoveSift *, RankGraph *);
    static const RankGraphMove s_moves[RANK_GRAPH_MOVE_KINDS] = {
        rank_graph_migrated,       rank_graph_shifted,           rank_graph_ring_moved,
        rank_graph_connected_move, rank_graph_disconnected_move, rank_graph_substituted};
    static int s_target[RANK_GRAPH_CHANGE_WORDS];
    unsigned int reached = 0u;
    for (unsigned int formula = 0u; formula < s_rank_graph_formula_count; formula += 1u)
    {
        for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
        {
            // a formula's count is below 2^31
            s_target[element] = (int)(answer_formula[element] - s_rank_graph_formula[formula][element]);
        }
        for (unsigned int count = 0u; count < RANK_GRAPH_SHAPE; count += 1u)
        {
            s_target[RANK_GRAPH_ELEMENTS + count] =
                (int)answer_shape[count] - (int)s_rank_graph_neighbor_shape[formula][count];
        }
        rank_graph_sift_begun(&s_rank_graph_move_sift, s_target);
        for (unsigned int kind = 0u; kind < RANK_GRAPH_MOVE_KINDS; kind += 1u)
        {
            if (((reached >> kind) & 1u) == 0u)
            {
                reached |=
                    s_moves[kind](&s_rank_graph_neighbor_kept[formula], &s_rank_graph_move_sift, &s_rank_graph_between)
                        ? (1u << kind)
                        : 0u;
            }
        }
    }
    return reached;
}

unsigned int rank_graph_two_moves_reached(unsigned long long *opened)
{
    *opened = 0ULL;
    if (!s_rank_graph_answer_read)
    {
        return 0u;
    }
    long long answer_formula[RANK_GRAPH_ELEMENTS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = answer_formula, .bytes = EMBED_SIZEOF(answer_formula), .val = 0);
    for (unsigned int atom = 0u; atom < s_rank_graph_answer.atoms; atom += 1u)
    {
        answer_formula[s_rank_graph_answer.element[atom]] += 1LL;
        answer_formula[RANK_GRAPH_HYDROGEN] += (long long)s_rank_graph_answer.hydrogens[atom];
    }
    unsigned short answer_shape[RANK_GRAPH_SHAPE];
    rank_graph_shape(&s_rank_graph_answer, answer_shape);
    typedef int (*RankGraphMove)(const RankGraph *, RankGraphMoveSift *, RankGraph *);
    static const RankGraphMove s_first_moves[2] = {rank_graph_migrated, rank_graph_shifted};
    static int s_target[RANK_GRAPH_CHANGE_WORDS];
    unsigned int reached = 0u;
    s_rank_graph_two_opened = 0ULL;
    // the answer's rounds, for the test of each second move
    (void)rank_graph_rounds_against(&s_rank_graph_answer, 1);
    for (unsigned int formula = 0u; (reached == 0u) && (formula < s_rank_graph_formula_count); formula += 1u)
    {
        const RankGraph *const neighbor = &s_rank_graph_neighbor_kept[formula];
        for (unsigned int element = 0u; element < RANK_GRAPH_ELEMENTS; element += 1u)
        {
            // a formula's count is below 2^31
            s_target[element] = (int)(answer_formula[element] - s_rank_graph_formula[formula][element]);
        }
        for (unsigned int count = 0u; count < RANK_GRAPH_SHAPE; count += 1u)
        {
            s_target[RANK_GRAPH_ELEMENTS + count] =
                (int)answer_shape[count] - (int)s_rank_graph_neighbor_shape[formula][count];
        }
        rank_graph_sift_begun(&s_rank_graph_move_sift, s_target);
        // two moves change at most twice what one does. Thus a target past that is out of reach
        if (s_rank_graph_move_sift.magnitude > (2ULL * RANK_GRAPH_MOVE_REACH))
        {
            continue;
        }
        // The least atom of each orbit of the neighbor's automorphisms. A search past its bound leaves each atom its
        // own root, and each first move then opens
        unsigned char label[RANK_GRAPH_ATOMS];
        OriorExactInteger order;
        const int canonical = rank_graph_canonical(neighbor, label, &order);
        s_rank_graph_canon_parent_generators[0] = RANK_ABSENT;
        unsigned char *const parent = rank_graph_canon_orbits(0u);
        for (unsigned int atom = 0u; atom < neighbor->atoms; atom += 1u)
        {
            // a root is an atom, below 256
            s_rank_graph_move_root[atom] =
                canonical ? (unsigned char)rank_graph_canon_root(parent, atom) : (unsigned char)atom;
        }
        s_rank_graph_move_first = 1;
        for (unsigned int kind = 0u; (reached == 0u) && (kind < 2u); kind += 1u)
        {
            if (s_first_moves[kind](neighbor, &s_rank_graph_move_sift, &s_rank_graph_between))
            {
                reached = 1u << ((kind * 2u) + s_rank_graph_second_kind);
            }
        }
        s_rank_graph_move_first = 0;
    }
    *opened = s_rank_graph_two_opened;
    return reached;
}

int rank_graph_candidate_smiles(unsigned int place, char *bytes, unsigned int *length)
{
    *length = (place < s_rank_graph_kept)
                  ? rank_graph_smiles(&s_rank_graph_made[s_rank_graph_candidates[place].graph], bytes)
                  : 0u;
    return *length != 0u;
}

unsigned int rank_graph_candidate_edits(unsigned int place)
{
    return (place < s_rank_graph_kept) ? s_rank_graph_candidates[place].edits : 0u;
}

// ---- the pool of a molecule ----

// One entry of the pool: its queries from the graph stage, and its best place in one of their lists. Then its place in
// the order that the pool took them, and 1 in `matched` where the matching list holds it. Then its SMILES where it
// lies, and its shape. Its graph is
// s_rank_graph_made[entry]
typedef struct
{
    unsigned int queries;
    unsigned int place;
    unsigned int first;
    int matched;
    const char *text;
    unsigned int length;
    unsigned short shape[RANK_GRAPH_SHAPE];
} RankGraphPoolEntry;

// an entry of the graph stage, for the order of the pool
typedef struct
{
    unsigned int queries;
    unsigned int place;
    unsigned int entry;
} RankGraphPoolRank;

static RankGraphPoolEntry s_rank_graph_pool[RANK_GRAPH_CANDIDATES];
static RankGraphPoolRank s_rank_graph_pool_rank[RANK_GRAPH_CANDIDATES];
static RankGraphPoolRank s_rank_graph_pool_rank_room[RANK_GRAPH_CANDIDATES];
static unsigned int s_rank_graph_pool_count;

void rank_graph_pool_opened(void)
{
    s_rank_graph_pool_count = 0u;
}

// the entry of the same graph as `graph` of shape `shape`, RANK_ABSENT where the pool has none
static unsigned int rank_graph_pool_same(const RankGraph *graph, const unsigned short *shape)
{
    for (unsigned int entry = 0u; entry < s_rank_graph_pool_count; entry += 1u)
    {
        if (rank_graph_shape_same(s_rank_graph_pool[entry].shape, shape) &&
            rank_graph_same(&s_rank_graph_made[entry], graph))
        {
            return entry;
        }
    }
    return RANK_ABSENT;
}

unsigned int rank_graph_pool_put(const char *smiles, unsigned int length, int matched, unsigned int place)
{
    const unsigned int next = s_rank_graph_pool_count;
    if ((next >= RANK_GRAPH_CANDIDATES) ||
        (rank_graph_read(&s_rank_graph_made[next], smiles, length) != RANK_GRAPH_READ))
    {
        return RANK_ABSENT;
    }
    unsigned short shape[RANK_GRAPH_SHAPE];
    rank_graph_shape(&s_rank_graph_made[next], shape);
    const unsigned int same = rank_graph_pool_same(&s_rank_graph_made[next], shape);
    const unsigned int entry = (same != RANK_ABSENT) ? same : next;
    RankGraphPoolEntry *const pooled = &s_rank_graph_pool[entry];
    if (same == RANK_ABSENT)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = pooled, .bytes = EMBED_SIZEOF(*pooled), .val = 0);
        pooled->place = RANK_ABSENT;
        pooled->first = next;
        pooled->text = smiles;
        pooled->length = length;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pooled->shape, .src = shape, .bytes = EMBED_SIZEOF(shape));
        s_rank_graph_pool_count += 1u;
    }
    pooled->matched = pooled->matched || matched;
    pooled->queries += matched ? 0u : 1u;
    pooled->place = (!matched && (place < pooled->place)) ? place : pooled->place;
    return entry;
}

unsigned int rank_graph_pool_found(const char *smiles, unsigned int length)
{
    if (rank_graph_read(&s_rank_graph_answer, smiles, length) != RANK_GRAPH_READ)
    {
        return RANK_ABSENT;
    }
    unsigned short shape[RANK_GRAPH_SHAPE];
    rank_graph_shape(&s_rank_graph_answer, shape);
    return rank_graph_pool_same(&s_rank_graph_answer, shape);
}

// the order of the pool: the most queries first, then the best place, then the order put
static int rank_graph_pool_order(const void *left, const void *right)
{
    const RankGraphPoolRank *const one = (const RankGraphPoolRank *)left;
    const RankGraphPoolRank *const other = (const RankGraphPoolRank *)right;
    if (one->queries != other->queries)
    {
        return (one->queries > other->queries) ? -1 : 1;
    }
    if (one->place != other->place)
    {
        return (one->place < other->place) ? -1 : 1;
    }
    return (one->entry < other->entry) ? -1 : ((one->entry > other->entry) ? 1 : 0);
}

unsigned int rank_graph_pool_ranked(unsigned int *order)
{
    unsigned int count = 0u;
    for (unsigned int entry = 0u; entry < s_rank_graph_pool_count; entry += 1u)
    {
        const RankGraphPoolEntry *const pooled = &s_rank_graph_pool[entry];
        if (pooled->queries != 0u)
        {
            const RankGraphPoolRank ranked = {pooled->queries, pooled->place, entry};
            s_rank_graph_pool_rank[count] = ranked;
            count += 1u;
        }
    }
    EMBED_CALL(memor.sort, MemoriaCfg, .dst = s_rank_graph_pool_rank, .bytes = EMBED_SIZEOF(RankGraphPoolRank),
               .scratch = s_rank_graph_pool_rank_room, .count = count, .order = rank_graph_pool_order);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = s_rank_graph_pool_rank[at].entry;
    }
    return count;
}

const char *rank_graph_pool_smiles(unsigned int entry, unsigned int *length)
{
    *length = s_rank_graph_pool[entry].length;
    return s_rank_graph_pool[entry].text;
}
