// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ladder_cases.c: the cases of the ladder and the relation that a question answers over them (ladder_cases.h)
#include "ladder_cases.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/platform/platform.h"


// The cases that the program reads a relation over, written once. They are every two-word case of every relation of
// the ladder that is no measure, in both orders, each once. Then come the candidates: each such relation, with its
// words read in order or swapped. Where a case of it reads two ways, the program reads it signed beside plain
static unsigned int s_union_word[GATE_CASES][2];

static unsigned int s_union_cases;

static KhwCandidate s_candidate[GATE_CANDIDATES];

static unsigned int s_candidates;

const unsigned int (*khw_union_word(void))[2]
{
    return s_union_word;
}

unsigned int khw_union_cases(void)
{
    return s_union_cases;
}

void khw_union_written(void)
{
    if (s_union_cases != 0u)
    {
        return;
    }
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        if ((question->words < 2u) || (s_ladder_measured[question->anchor] != 0))
        {
            continue;
        }
        for (unsigned int order = 0u; order < 2u; order += 1u)
        {
            const unsigned int first = (order == 0u) ? question->word[0] : question->word[1];
            const unsigned int second = (order == 0u) ? question->word[1] : question->word[0];
            int already_present = 0;
            for (unsigned int place = 0u; (place < s_union_cases) && !already_present; place += 1u)
            {
                already_present = (s_union_word[place][0] == first) && (s_union_word[place][1] == second);
            }
            if (!already_present && (s_union_cases < GATE_CASES))
            {
                s_union_word[s_union_cases][0] = first;
                s_union_word[s_union_cases][1] = second;
                s_union_cases += 1u;
            }
        }
    }
    for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        if (s_ladder_measured[anchor] != 0)
        {
            continue;
        }
        for (int swapped = 0; swapped < 2; swapped += 1)
        {
            const KhwCandidate plain = {anchor, swapped, 0};
            const KhwCandidate read_signed = {anchor, swapped, 1};
            int reads_two_ways = 0;
            for (unsigned int place = 0u; place < s_union_cases; place += 1u)
            {
                reads_two_ways = reads_two_ways || (khw_candidate_answer(&plain, s_union_word[place]) !=
                                                    khw_candidate_answer(&read_signed, s_union_word[place]));
            }
            if (s_candidates < GATE_CANDIDATES)
            {
                s_candidate[s_candidates] = plain;
                s_candidates += 1u;
            }
            if (reads_two_ways && (s_candidates < GATE_CANDIDATES))
            {
                s_candidate[s_candidates] = read_signed;
                s_candidates += 1u;
            }
        }
    }
}

// The relation that `question` answers, put over the cases that khw_union_written writes, and read by the gate (P2).
// The gate reads each case of each candidate as P11 reads it, against the answer of the host. A candidate fails a case
// that it does not read alike, and no cost enters S, and the survivors are the conjunction over every case. The call
// keeps in `form` the first survivor in the order of the ladder, in order before swapped and plain before signed. It
// keeps it with the count of survivors and its reading (Q11). The return is 1 where one survived, 0 where none did
int khw_relation_of(const RunQuestion *question, KhwAnswered *form, int guarded)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = 0u;
    for (unsigned int candidate = 0u; candidate < s_candidates; candidate += 1u)
    {
        // the call reads a question put plain against the register relations alone. It reads one put with the store
        // guarded against the predicate relations alone. Each kernel reads the relations of the other as nothing
        const int predicate = ladder_predicate(s_candidate[candidate].anchor);
        for (unsigned int place = 0u; place < s_union_cases; place += 1u)
        {
            const unsigned int host = khw_candidate_answer(&s_candidate[candidate], s_union_word[place]);
            const AnswerBracket bracket = {1, host, host};
            s_fails[candidate][place] =
                ((predicate != (guarded != 0)) ||
                 (answer_read(&bracket, question->outcome, question->answered[place]) != ANSWER_ALIKE))
                    ? 1u
                    : 0u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->survivors = gate_survivors(s_fails, s_candidates, s_union_cases, survives);
    for (unsigned int candidate = 0u; candidate < s_candidates; candidate += 1u)
    {
        if (survives[candidate] == 0u)
        {
            continue;
        }
        form->anchor = s_candidate[candidate].anchor;
        form->swapped = s_candidate[candidate].swapped;
        form->signed_read = s_candidate[candidate].signed_read;
        // a relation no case of which reads two ways leaves the part nothing to answer about signedness
        for (unsigned int other = 0u; other < s_candidates; other += 1u)
        {
            form->signedness_queried = form->signedness_queried || ((s_candidate[other].anchor == form->anchor) &&
                                                                    (s_candidate[other].swapped == form->swapped) &&
                                                                    s_candidate[other].signed_read);
        }
        return 1;
    }
    return 0;
}
