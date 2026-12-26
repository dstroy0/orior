// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// frame_read.c: the cases of the frame and the frame relation that a question answers over them (frame_read.h)
#include "frame_read.h"
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/platform/platform.h"
#include "frames_wide.h"
#include "ladder_cases.h"
#include "part_fields.h"

// the frame's cases: the union's cases taken round over FRAME_CASES threads, written once
static unsigned int s_frame_word[FRAME_CASES][2];

static unsigned int s_frame_cases;

void khw_frame_cases_written(void)
{
    if (s_frame_cases != 0u)
    {
        return;
    }
    khw_union_written();
    for (unsigned int at = 0u; at < FRAME_CASES; at += 1u)
    {
        s_frame_word[at][0] = khw_union_word()[at % khw_union_cases()][0];
        s_frame_word[at][1] = khw_union_word()[at % khw_union_cases()][1];
    }
    s_frame_cases = FRAME_CASES;
}

const unsigned int (*khw_frame_word(void))[2]
{
    return s_frame_word;
}

const unsigned int (*khw_frame_cases(unsigned int *count))[2]
{
    khw_frame_cases_written();
    *count = s_frame_cases;
    return s_frame_word;
}

// the answer of nothing: what the record shows with the unreached encoding at the probe place, over the frame cases.
// The call reads each case of the gate at its thread, after the frame round carried that question. The call does not
// read a candidate that is alike with it on every case. A place that does not change the stored register answers as
// nothing does
static unsigned long long s_nothing[GATE_CASES];

static int s_nothing_answered[GATE_CASES];

static int s_nothing_known;

void khw_frame_nothing_read(const RunQuestion *question)
{
    for (unsigned int read = 0u; read < GATE_CASES; read += 1u)
    {
        const unsigned int thread = khw_frame_thread(read);
        s_nothing_answered[read] = (question->outcome == RUN_ANSWERED);
        s_nothing[read] = question->answered[thread];
    }
    s_nothing_known = 1;
}

// the frame relations' candidates: each relation that the round asks once, and the load twice, of the case's first
// word and its second
#define KHW_FRAME_CANDIDATES (FRAME_ROUND_RELATIONS + 1u)

// The frame relation that `question` answered, read by the gate as it reads that of the ladder (khw_relation_of). The
// call compares the answer of each candidate to each case with that of the host (frame_answer). A candidate fails a
// case that it does not read alike. A candidate whose answers are those of nothing on every case fails every one. The
// call keeps the first survivor in `form`, with its reading and the count of survivors.
//
// The candidates, in their order:
//
// - lane, block, the load of the first word, the load of the second, the store of the second, and exit
// - number, where every case answers one constant, that of the first case, and the instruction `form` holds that
//   constant in its immediate field
// - dim, where every case answers the block size, and the immediate field does not hold it
// - parameter, where every case answers the count that the launch passes the kernel, read at the place of the count
//   among the parameters
//
// The return is 1 where one survived
int khw_frame_of(const RunQuestion *question, KhwAnswered *form)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    static const unsigned int s_relation[KHW_FRAME_CANDIDATES] = {FRAME_LANE,   FRAME_BLOCK, FRAME_LOAD,
                                                                  FRAME_LOAD,   FRAME_STORE, FRAME_EXIT,
                                                                  FRAME_NUMBER, FRAME_DIM,   FRAME_PARAMETER};
    const unsigned long long reading[KHW_FRAME_CANDIDATES] = {
        0ULL, 0ULL, 0ULL, 1ULL, 1ULL, 0ULL, question->answered[0], 0ULL, (unsigned long long)RUN_COUNT_PLACE};
    khw_frame_cases_written();
    // a number is in the field that the .ksc names `immediate`, where a number operand lies. A place that holds its
    // constant there is a number. One that holds the block size there is a number, and names no dim. A bit run anywhere
    // else reads one bit that is on over eight that are off as the block size. Nearly every encoding holds that, and it
    // shows nothing.
    //
    // Where the .ksc names no immediate field, the call reads a number as any bit run of the instruction. Nothing
    // stands for a constant of 0. Every field of a form that the number is not in holds 0, and the zero register is the
    // 0 of the part
    unsigned int immediate_first = 0u;
    unsigned int immediate_bits = 0u;
    const int immediate = khw_field_read("immediate", &immediate_first, &immediate_bits);
    const unsigned long long in_immediate =
        immediate ? khw_run_read(form->low, form->high, immediate_first, immediate_first + immediate_bits - 1u) : 0ULL;
    const int dim_in_immediate = immediate && (in_immediate == (unsigned long long)RUN_THREADS_A_BLOCK);
    const int number_matches = (question->answered[0] != 0ULL) &&
                               (immediate ? (in_immediate == question->answered[0])
                                          : khw_encoding_matches(form->low, form->high, question->answered[0]));
    for (unsigned int candidate = 0u; candidate < KHW_FRAME_CANDIDATES; candidate += 1u)
    {
        int as_nothing = s_nothing_known;
        // a number the instruction does not contain is a constant computed, and names no relation. The block size
        // represented in the immediate field is a number, and names no dim
        const int unmatched = ((s_relation[candidate] == FRAME_NUMBER) && !number_matches) ||
                              ((s_relation[candidate] == FRAME_DIM) && dim_in_immediate);
        for (unsigned int read = 0u; read < GATE_CASES; read += 1u)
        {
            const unsigned int thread = khw_frame_thread(read);
            unsigned long long host = 0ULL;
            frame_answer(s_relation[candidate], thread, s_frame_word[thread], reading[candidate], &host);
            const AnswerBracket bracket = {1, host, host};
            s_fails[candidate][read] =
                (answer_read(&bracket, question->outcome, question->answered[thread]) != ANSWER_ALIKE) ? 1u : 0u;
            as_nothing = as_nothing && s_nothing_answered[read] && (s_nothing[read] == host);
        }
        for (unsigned int read = 0u; (as_nothing || unmatched) && (read < GATE_CASES); read += 1u)
        {
            s_fails[candidate][read] = 1u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = gate_survivors(s_fails, KHW_FRAME_CANDIDATES, GATE_CASES, survives);
    for (unsigned int candidate = 0u; candidate < KHW_FRAME_CANDIDATES; candidate += 1u)
    {
        if (survives[candidate] != 0u)
        {
            form->frame = s_relation[candidate];
            form->reading = reading[candidate];
            return 1;
        }
    }
    return 0;
}
