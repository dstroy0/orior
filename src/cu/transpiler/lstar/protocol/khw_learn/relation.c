// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// relation.c: the relation: the union of the candidates written, a form's relation found, read and queried, and the
// first round
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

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

// The gate reads each case of each wide relation against the 64-bit answer of the host, the low word in `low` and the
// high word in `high`. A relation fails a case where either half does not leave the record of the host
// (wide_recorded). The host reads the parameter at the cases' address of each half. The survivors are the conjunction
// over every case.
//
// Where `frame` is 0, a relation of the frame fails every case, because the wide frame round reads it. Where `frame`
// is 1, a product fails every case. Also a relation fails every case where both halves of nothing (`nothing_low` and
// `nothing_high`) leave its record on every case
static int khw_wide_read(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                         const RunQuestion *nothing_high, int frame, KhwAnswered *form)
{
    static unsigned char s_fails[GATE_CANDIDATES][GATE_CASES];
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->swapped = 0;
    form->signed_read = 0;
    form->signedness_queried = 0;
    form->survivors = 0u;
    const unsigned int cases = (low->cases < GATE_CASES) ? low->cases : GATE_CASES;
    if ((cases == 0u) || (high->cases != low->cases))
    {
        return 0;
    }
    const RunQuestion *const half_question[2] = {low, high};
    const RunQuestion *const half_nothing[2] = {nothing_low, nothing_high};
    const int nothing_read = (nothing_low != NULL) && (nothing_high != NULL) && (nothing_low->cases >= cases) &&
                             (nothing_high->cases >= cases);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        int as_nothing = nothing_read;
        for (unsigned int place = 0u; place < cases; place += 1u)
        {
            unsigned char fails = (wide_frame(relation) != (frame != 0)) ? 1u : 0u;
            for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
            {
                const RunQuestion *const question = half_question[half];
                unsigned long long host = 0ULL;
                (void)wide_answer(relation, low->word[place], question->cases_address, &host);
                const unsigned long long recorded = wide_recorded(relation, low->word[place], host, half);
                const AnswerBracket bracket = {1, recorded, recorded};
                fails |= ((EMBED_CALL(memor.cmp, MemoriaCfg, .src = question->word[place], .other = low->word[place],
                                      .bytes = WIDE_CASE_WORDS * sizeof(low->word[place][0])) != 0) ||
                          (answer_read(&bracket, question->outcome, question->answered[place]) != ANSWER_ALIKE))
                             ? 1u
                             : 0u;
                as_nothing = as_nothing && (half_nothing[half]->outcome == RUN_ANSWERED) &&
                             (half_nothing[half]->answered[place] == recorded);
            }
            s_fails[relation][place] = fails;
        }
        for (unsigned int place = 0u; as_nothing && (place < cases); place += 1u)
        {
            s_fails[relation][place] = 1u;
        }
    }
    unsigned char survives[GATE_CANDIDATES];
    form->survivors = gate_survivors(s_fails, (unsigned int)WIDE_RELATION_COUNT, cases, survives);
    for (unsigned int relation = 0u; relation < (unsigned int)WIDE_RELATION_COUNT; relation += 1u)
    {
        if (survives[relation] != 0u)
        {
            form->wide = relation;
            return 1;
        }
    }
    return 0;
}

int khw_wide_of(const RunQuestion *low, const RunQuestion *high, KhwAnswered *form)
{
    return khw_wide_read(low, high, NULL, NULL, 0, form);
}

int khw_wide_frame_of(const RunQuestion *low, const RunQuestion *high, const RunQuestion *nothing_low,
                      const RunQuestion *nothing_high, KhwAnswered *form)
{
    return khw_wide_read(low, high, nothing_low, nothing_high, 1, form);
}

// The relation the code in s_code answers, queried of the part in one query over the cases khw_union_written writes and
// read by the gate (khw_relation_of). 1 where one relation survived
static int khw_relation_read(KhwAnswered *form)
{
    static unsigned long long s_answered[RUN_CASES_MAX];
    khw_union_written();
    khw_question_put(s_union_word, s_union_cases, s_probe_place, s_answered);
    return khw_relation_of(&s_question, form, khw_store_is_guarded());
}

// 1 where `question`, put plain, answered the second word on every case. The probe did not change the register that
// the kernel stores, as a form that writes a predicate does. The call then puts the question again with the store
// guarded
int khw_second_word_located(const RunQuestion *question)
{
    if (question->outcome != RUN_ANSWERED)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < question->cases; place += 1u)
    {
        if (question->answered[place] != (unsigned long long)question->word[place][1])
        {
            return 0;
        }
    }
    return 1;
}

int khw_answer_predicate_kept(unsigned long long low)
{
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    unsigned long long at = 0ULL;
    KhwAnswered kept;
    while (khw_form_kept_next(&at, &kept))
    {
        if (((kept.low ^ low) & key) != 0ULL)
        {
            continue;
        }
        for (unsigned int run = 0u; run < kept.runs; run += 1u)
        {
            if ((kept.type[run] == KHW_TYPE_PREDICATE) && (kept.anchor < (unsigned int)LADDER_ANCHOR_COUNT) &&
                (kept.place[run] == s_ladder_words[kept.anchor]))
            {
                return 1;
            }
        }
    }
    return 0;
}

// A plain read that answers the second word on every case reads a copy of the second word. A form that writes a
// predicate and no register answers the same. Thus the guarded read decides. The guarded read puts the seed with P0 in
// the predicate that it writes (khw_predicates_kept). Thus the form keeps the encoding that the guarded read put.
//
// Where the guarded read answers none, the copy stays only for a key that writes no predicate. For a key that writes a
// predicate at the place of its answer, the copy is the answer of a probe that wrote no register. Then no relation
// stays
int khw_relation_settled(KhwAnswered *form, int plain_answered, const KhwAnswered *guarded, int guarded_answered,
                         int writes_predicate)
{
    if (guarded_answered)
    {
        *form = *guarded;
        return 1;
    }
    if (writes_predicate)
    {
        form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
        return 0;
    }
    return plain_answered;
}

// the relation that `low` and `high` at the probe place answers, read as khw_relation_read reads it. The call reads it
// plain. Where the second word stayed as it was on every case, it also reads it with the store guarded. Where the
// guarded read answers no relation, the call puts the guarded seed again with its not bit turned (khw_not_turned).
// Then khw_relation_settled keeps one of the reads, with the predicate writes of the key in the machine file
// (khw_answer_predicate_kept). The return is 1 where one relation answered
int khw_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form)
{
    form->low = low;
    form->high = high;
    khw_store_guarded(0);
    khw_code_put(s_code, s_probe_place, low, high);
    int answered = khw_relation_read(form);
    if (khw_second_word_located(&s_question))
    {
        const int writes_predicate = khw_answer_predicate_kept(low);
        KhwAnswered guarded = *form;
        unsigned int not_place = KHW_NOT_NONE;
        (void)khw_predicates_kept(KHW_TURN_FIRST, &guarded.low, &guarded.high, &not_place);
        khw_store_guarded(1);
        khw_code_put(s_code, s_probe_place, guarded.low, guarded.high);
        int guarded_answered = khw_relation_read(&guarded);
        if (!guarded_answered && khw_not_turned(not_place, &guarded.low, &guarded.high))
        {
            khw_code_put(s_code, s_probe_place, guarded.low, guarded.high);
            guarded_answered = khw_relation_read(&guarded);
        }
        khw_store_guarded(0);
        answered = khw_relation_settled(form, answered, &guarded, guarded_answered, writes_predicate);
    }
    return answered;
}

// The first round: the own relation of the kernel and the probe place, put together, because neither waits on the
// answer of the other. The question of the kernel is the kernel that the system accepted, over the cases that
// khw_union_written writes. Every instruction of it waits on all six barriers, with no other change. The gate reads
// its relation.
//
// Where the kernel listing names a probe place, that is the probe place, the answer of the part in its .ksc. The call
// puts nothing for it. Else the questions of the probe place are the kernel over one case. In turn, each place but the
// unreached ones holds the encoding of its unreached places. The probe place is the first place whose answer comes back
// as the second word of the case. Then nothing wrote the register that the kernel stores.
//
// The call then puts the relation that answered once more, over its own cases, and times its launches into
// `nanoseconds`, 0 where the part gave no time. The return is 1 where the kernel answered a relation, with its probe
// place through `kernel_place`. Where none answered so, the probe place is past every place
int khw_first_round(KhwAnswered *kernel, unsigned int *kernel_place, unsigned long long *nanoseconds)
{
    static unsigned int s_word[RUN_CASES_MAX][2];
    static unsigned int s_plain[RUN_CASES_MAX];
    static unsigned int s_signed[RUN_CASES_MAX];
    static unsigned long long s_answered[RUN_CASES_MAX];
    unsigned int place_of[SCHEDULER_ROUND_MAX];
    const unsigned int probed_case[1][2] = {{3u, 5u}};
    *nanoseconds = 0ULL;
    *kernel_place = s_kernel_places;
    s_unreached_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[(s_kernel_places - 1u) * KHW_INSTRUCTION],
                   .width = MMGR_ENDIAN_64);
    s_unreached_high =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[(s_kernel_places - 1u) * KHW_INSTRUCTION] + 8u,
                   .width = MMGR_ENDIAN_64);
    khw_union_written();
    khw_round_emptied();
    const unsigned int kernel_at = khw_pooled(s_kernel_places, 0ULL, 0ULL, s_union_word, s_union_cases);
    // the call puts the places only where the kernel listing names no probe place. A place put with the unreached
    // encoding runs the kernel without that place, and a place that the addresses depend on faults the part
    for (unsigned int place = 0u; (s_kernel_probe_place >= s_kernel_places) && (place < s_kernel_places); place += 1u)
    {
        const unsigned long long low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long high =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                       .width = MMGR_ENDIAN_64);
        if ((low == s_unreached_low) && (high == s_unreached_high))
        {
            continue;
        }
        const unsigned int at = khw_pooled(place, s_unreached_low, s_unreached_high, probed_case, 1u);
        if (at < SCHEDULER_ROUND_MAX)
        {
            place_of[at] = place;
        }
    }
    khw_round_carried();
    const int related = khw_relation_of(&s_pool[kernel_at], kernel, 0);
    *kernel_place = (s_kernel_probe_place < s_kernel_places) ? s_kernel_probe_place : *kernel_place;
    for (unsigned int at = kernel_at + 1u; (at < s_pooled) && (*kernel_place == s_kernel_places); at += 1u)
    {
        *kernel_place =
            ((s_pool[at].outcome == RUN_ANSWERED) && (s_pool[at].answered[0] == (unsigned long long)probed_case[0][1]))
                ? place_of[at]
                : *kernel_place;
    }
    khw_round_emptied();
    if (!related)
    {
        return 0;
    }
    khw_kernel_put(s_code);
    const unsigned int count = khw_anchor_cases(kernel->anchor, kernel->swapped, s_word, s_plain, s_signed);
    s_launches = KHW_LAUNCHES;
    const int timed = khw_question_put(s_word, count, s_probe_place, s_answered);
    s_launches = 0u;
    *nanoseconds = timed ? s_question.nanoseconds : 0ULL;
    return 1;
}
