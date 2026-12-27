// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chain_build.c: every arrangement of primitives that produces a relation
#include "chain_build.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

// The precepts that the call builds a chain from: the ones that carry a word and take a child. NOP carries no child,
// and ERR reports a thing that the program cannot do. The two branches go nowhere that a word comes back from
static const unsigned char s_chain_precepts[] = {
    PRECEPT_NOT, PRECEPT_BITAND, PRECEPT_BITOR, PRECEPT_BITXOR, PRECEPT_NAND, PRECEPT_NOR, PRECEPT_MOV, PRECEPT_SHL,
    PRECEPT_SHR, PRECEPT_ASR,    PRECEPT_ROL,   PRECEPT_ROR,    PRECEPT_ADD,  PRECEPT_SUB, PRECEPT_MUL};

#define CHAIN_PRECEPT_COUNT (EMBED_SIZEOF(s_chain_precepts) / EMBED_SIZEOF(s_chain_precepts[0]))

#define PRECEPT_TEXT(name_, text_, arity_) text_,
static const char *const s_precept_text[] = {PRECEPTS(PRECEPT_TEXT)};
#undef PRECEPT_TEXT

#define PRECEPT_ARITY(name_, text_, arity_) arity_,
static const unsigned int s_precept_arity[] = {PRECEPTS(PRECEPT_ARITY)};
#undef PRECEPT_ARITY

// what a node's children may be: the operands the cases carry, a word of zeroes, a word of ones, and the nodes
// before it. The two words are here because a rewrite reaches a complement and a mask through them and through
// nothing else the cases supply
#define CHAIN_SOURCES (PRECEPT_OPERANDS + 2u + CHAIN_NODES)

// what the call builds, and what it builds it against. The walk carries one pointer
typedef struct
{
    ChainSet *set;
    const LadderQuestion *cases;
    unsigned int count;
    PreceptCase given[LADDER_CASE_COUNT];
    unsigned char source[CHAIN_SOURCES];
    unsigned int leaves;
    int swept;
    Chain building;
} ChainWork;

// the word that the subtree rooted at node `at` makes for case `which`, through `answered`. A chain has every node
// written before its parent. The nodes from the first to `at` are a tree on their own. The walk that reads a whole
// chain reads a node of one when it gets a shorter count
static int chain_node_value(const ChainWork *work, unsigned int at, unsigned int which, unsigned int *answered)
{
    return precept_value(work->building.node, at + 1u, &work->given[which], answered);
}

// the word child `child` is for in case `which`, through `answered`. 1, or 0 where it is a node whose own walk
// refused
static int chain_child_value(const ChainWork *work, unsigned char child, unsigned int which, unsigned int *answered)
{
    if (child >= PRECEPT_ARG)
    {
        *answered = (child == PRECEPT_NONE) ? 0u : precept_leaf(child, &work->given[which]);
        return 1;
    }
    return chain_node_value(work, child, which, answered);
}

// Whether node `at` changes anything. A node that answers what one of its children already answered, in every case of
// the relation, is the chain without it at greater length. The search found that shorter chain first. Without this
// test, a set fills with one arrangement that works, wrapped in moves
static int chain_node_idle(const ChainWork *work, unsigned int at)
{
    const unsigned char child[2] = {work->building.node[at].left, work->building.node[at].right};
    for (unsigned int which = 0u; which < 2u; which += 1u)
    {
        if (child[which] == PRECEPT_NONE)
        {
            continue;
        }
        unsigned int idle = 1u;
        for (unsigned int at_case = 0u; (at_case < work->count) && (idle != 0u); at_case += 1u)
        {
            unsigned int node_value = 0u;
            unsigned int was = 0u;
            if ((chain_node_value(work, at, at_case, &node_value) == 0) ||
                (chain_child_value(work, child[which], at_case, &was) == 0))
            {
                return 1;
            }
            idle = (node_value == was) ? 1u : 0u;
        }
        if (idle != 0u)
        {
            return 1;
        }
    }
    return 0;
}

// whether a node after it reads every node before the root. A node that nothing reads is not part of the chain, and
// the search found the chain without it at a shorter length
static int chain_whole(const Chain *chain)
{
    for (unsigned int at = 0u; (at + 1u) < chain->nodes; at += 1u)
    {
        unsigned int read = 0u;
        for (unsigned int later = at + 1u; later < chain->nodes; later += 1u)
        {
            read += ((chain->node[later].left == (unsigned char)at) || (chain->node[later].right == (unsigned char)at))
                        ? 1u
                        : 0u;
        }
        if (read == 0u)
        {
            return 0;
        }
    }
    return 1;
}

// whether the chain as it is answers every case
static int chain_answers(const ChainWork *work)
{
    for (unsigned int at = 0u; at < work->count; at += 1u)
    {
        unsigned int answered = 0u;
        if (precept_value(work->building.node, work->building.nodes, &work->given[at], &answered) == 0)
        {
            return 0;
        }
        if (answered != work->cases[at].expected)
        {
            return 0;
        }
    }
    return 1;
}

// Whether the chain answers the relation on words that the cases do not carry. The cases of a ladder are its climb
// order, and they are few and small. An arrangement that is right about those words and wrong about the rest passes
// them, and comes back as if it were a finding. The relation is true for every word that exists. The call queries it
// for words that the search never fitted the arrangement to
static int chain_swept(const ChainWork *work)
{
    unsigned int state = 0x9e3779b9u + work->cases[0].anchor;
    for (unsigned int at = 0u; at < CHAIN_SWEEP; at += 1u)
    {
        PreceptCase given;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &given, .bytes = EMBED_SIZEOF(given), .val = 0);
        given.operands = 2u;
        given.operand[0] = ladder_swept(&state);
        given.operand[1] = ladder_swept(&state);
        unsigned int wanted = 0u;
        unsigned int answered = 0u;
        if (ladder_answer(work->cases[0].anchor, given.operand, given.operands, &wanted) == 0)
        {
            return 0;
        }
        if (precept_value(work->building.node, work->building.nodes, &given, &answered) == 0)
        {
            return 0;
        }
        if (answered != wanted)
        {
            return 0;
        }
    }
    return 1;
}

// the chain as the call puts it into the set, where it fits together and answers, and there is room
static void chain_retain(ChainWork *work)
{
    work->set->tried += 1u;
    if (chain_whole(&work->building) == 0)
    {
        return;
    }
    if (chain_answers(work) == 0)
    {
        return;
    }
    for (unsigned int at = 0u; at < work->building.nodes; at += 1u)
    {
        if (chain_node_idle(work, at) != 0)
        {
            return;
        }
    }
    work->set->fitted += 1u;
    if ((work->swept != 0) && (chain_swept(work) == 0))
    {
        return;
    }
    if (work->set->chains == CHAIN_MAX)
    {
        work->set->over += 1u;
        return;
    }
    work->set->chain[work->set->chains] = work->building;
    work->set->chains += 1u;
}

// every arrangement of `nodes` nodes, with node `at` and those after it filled
static void chain_walk(ChainWork *work, unsigned int nodes, unsigned int at)
{
    if (at == nodes)
    {
        chain_retain(work);
        return;
    }
    // the nodes before this one join the leaves as things it may read
    const unsigned int sources = work->leaves + at;
    for (unsigned int which = 0u; which < CHAIN_PRECEPT_COUNT; which += 1u)
    {
        const unsigned char precept = s_chain_precepts[which];
        work->building.node[at].precept = precept;
        for (unsigned int left = 0u; left < sources; left += 1u)
        {
            work->building.node[at].left =
                (left < work->leaves) ? work->source[left] : (unsigned char)(left - work->leaves);
            if (s_precept_arity[precept] == 1u)
            {
                work->building.node[at].right = PRECEPT_NONE;
                chain_walk(work, nodes, at + 1u);
                continue;
            }
            for (unsigned int right = 0u; right < sources; right += 1u)
            {
                work->building.node[at].right =
                    (right < work->leaves) ? work->source[right] : (unsigned char)(right - work->leaves);
                chain_walk(work, nodes, at + 1u);
            }
        }
    }
}

unsigned int chain_build(ChainSet *set, const LadderQuestion *cases, unsigned int count)
{
    return chain_build_cases(set, cases, count, 1);
}

unsigned int chain_build_cases(ChainSet *set, const LadderQuestion *cases, unsigned int count, int swept)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = set, .bytes = EMBED_SIZEOF(*set), .val = 0);
    if ((count == 0u) || (count > LADDER_CASE_COUNT))
    {
        return 0u;
    }
    // the answer of a measure is a property of the system, and follows from no arrangement of its words. Where the call
    // builds for it all the same, each arrangement that lands on the one answer by accident looks like a finding
    if (s_ladder_measured[cases[0].anchor] != 0)
    {
        return 0u;
    }
    static ChainWork work;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &work, .bytes = EMBED_SIZEOF(work), .val = 0);
    work.set = set;
    work.cases = cases;
    work.count = count;
    work.swept = swept;
    unsigned int words = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        words = (cases[at].words > words) ? cases[at].words : words;
        work.given[at].operands = cases[at].words;
        for (unsigned int word = 0u; word < cases[at].words; word += 1u)
        {
            work.given[at].operand[word] = cases[at].word[word];
        }
    }
    for (unsigned int word = 0u; word < words; word += 1u)
    {
        work.source[work.leaves] = PRECEPT_ARG_AT(word);
        work.leaves += 1u;
    }
    work.source[work.leaves] = PRECEPT_ZERO;
    work.leaves += 1u;
    work.source[work.leaves] = PRECEPT_ONES;
    work.leaves += 1u;
    // shortest first: a set that fills contains the shortest arrangements there are
    for (unsigned int nodes = 1u; nodes <= CHAIN_NODES; nodes += 1u)
    {
        work.building.nodes = nodes;
        chain_walk(&work, nodes, 0u);
    }
    return set->chains;
}

void chain_shuffle(ChainSet *set, unsigned int seed)
{
    // a zero state never leaves zero, and a seed is free to be one
    unsigned int state = (seed != 0u) ? seed : 0x9e3779b9u;
    for (unsigned int at = set->chains; at > 1u; at -= 1u)
    {
        const unsigned int with = ladder_swept(&state) % at;
        const Chain swapped = set->chain[at - 1u];
        set->chain[at - 1u] = set->chain[with];
        set->chain[with] = swapped;
    }
}

// the subtree rooted at `child` written into `line`
static void chain_child_text(const Chain *chain, unsigned char child, VerbaLinea *line)
{
    if (child == PRECEPT_ZERO)
    {
        mmgr_line_put(line, "zero");
        return;
    }
    if (child == PRECEPT_ONES)
    {
        mmgr_line_put(line, "ones");
        return;
    }
    if (child >= PRECEPT_ARG)
    {
        mmgr_line_ch(line, 'w');
        mmgr_line_decimal(line, (unsigned int)(child - PRECEPT_ARG), 0u);
        return;
    }
    const PreceptNode *const node = &chain->node[child];
    mmgr_line_put(line, s_precept_text[node->precept]);
    mmgr_line_ch(line, '(');
    chain_child_text(chain, node->left, line);
    if (node->right != PRECEPT_NONE)
    {
        mmgr_line_put(line, ", ");
        chain_child_text(chain, node->right, line);
    }
    mmgr_line_ch(line, ')');
}

unsigned int chain_text(const Chain *chain, char *text, unsigned int room)
{
    text[0] = '\0';
    if ((chain->nodes == 0u) || (room < 2u))
    {
        return 0u;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    chain_child_text(chain, (unsigned char)(chain->nodes - 1u), &line);
    // a text is at max its room, which an unsigned int represents
    return (unsigned int)mmgr_line_finish(&line);
}
