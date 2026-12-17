// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// turning.c: the turn case of a ladder form: the first case of its relation whose readings in the register pass
// are apart
#include "khw_learn_internal.h"

// The turn case of the relation `anchor`, read swapped where `swapped`, into `word`, with the answer of the relation
// to it in `expected`. It is the first case of the relation, in the order of the ladder, whose two words differ, and
// whose answer differs from both. Its answer to each word taken twice must also differ from the second word and from
// the answer.
//
// The register pass reads a run three ways over this case. It is the destination where it leaves the second word, and
// the first source where it reads the second word twice. It is the second where it reads the first twice. A case whose
// readings agree would place a run by a coincidence, and the call passes over it. The return is 1, or 0 where the
// relation holds no such case
int khw_turning_words(unsigned int anchor, int swapped, unsigned int word[2], unsigned int *expected)
{
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        unsigned int gave = 0u;
        if ((question->anchor != anchor) || (question->words < 2u) ||
            !ladder_answer(anchor, question->word, question->words, &gave) ||
            (question->word[0] == question->word[1]) || (gave == question->word[0]) || (gave == question->word[1]))
        {
            continue;
        }
        const unsigned int first = (swapped != 0) ? question->word[1] : question->word[0];
        const unsigned int second = (swapped != 0) ? question->word[0] : question->word[1];
        const unsigned int first_twice[2] = {first, first};
        const unsigned int second_twice[2] = {second, second};
        unsigned int first_answer = 0u;
        unsigned int second_answer = 0u;
        if (!ladder_answer(anchor, first_twice, 2u, &first_answer) ||
            !ladder_answer(anchor, second_twice, 2u, &second_answer) || (first_answer == second) ||
            (second_answer == second) || (first_answer == gave) || (second_answer == gave))
        {
            continue;
        }
        word[0] = first;
        word[1] = second;
        *expected = gave;
        return 1;
    }
    return 0;
}

// 1 where the predicate relation `anchor`, read swapped where `swapped` and signed where `signed_read`, is true over
// `first` and `second`
static int khw_predicate_matches(unsigned int anchor, int swapped, int signed_read, unsigned int first,
                                 unsigned int second)
{
    const unsigned int read[2] = {(swapped != 0) ? second : first, (swapped != 0) ? first : second};
    unsigned int answered = 0u;
    if (signed_read != 0)
    {
        answered = ladder_signed_answer(anchor, read);
    }
    else if (!ladder_answer(anchor, read, 2u, &answered))
    {
        answered = 0u;
    }
    return answered != 0u;
}

// the kinds of the turn cases of a predicate form, in their order. The first kind is words that differ where the
// relation is true. The second is equal words where it is true. The third is words that differ where it is false
#define KHW_CASE_TRUE_APART 0u
#define KHW_CASE_TRUE_EQUAL 1u
#define KHW_CASE_FALSE_APART 2u

// 1 where an earlier case of `anchor`, before the case `at` of the ladder, has the words `first` and `second` in
// either order
static int khw_pair_earlier(unsigned int anchor, unsigned int at, unsigned int first, unsigned int second)
{
    int earlier = 0;
    for (unsigned int before = 0u; before < at; before += 1u)
    {
        const LadderQuestion *const other = &s_ladder_cases[before];
        earlier = earlier || ((other->anchor == anchor) && (other->words >= 2u) &&
                              (((other->word[0] == first) && (other->word[1] == second)) ||
                               ((other->word[0] == second) && (other->word[1] == first))));
    }
    return earlier;
}

// The case `*which` of the kind `kind` (KHW_CASE_*) of a predicate form of the relation `anchor`, into `word`, with
// the answer of the guarded store in `expected`. The cases are those of the relation in the order of the ladder. Words
// that differ come in their order and then the other way. Each pair comes once.
//
// A true case writes the second word. A false case writes nothing, and the call passes over a case whose second word
// is the unwritten word. The return is 1. Where the kind holds fewer cases, the return is 0, and the call takes the
// count of the kind from `*which`
static int khw_predicate_kind(unsigned int anchor, int swapped, int signed_read, unsigned int kind, unsigned int *which,
                              unsigned int word[2], unsigned long long *expected)
{
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const question = &s_ladder_cases[at];
        const int equal = (question->words >= 2u) && (question->word[0] == question->word[1]);
        if ((question->anchor != anchor) || (question->words < 2u) || (equal != (kind == KHW_CASE_TRUE_EQUAL)))
        {
            continue;
        }
        for (unsigned int order = 0u; order < (equal ? 1u : 2u); order += 1u)
        {
            const unsigned int first = (order == 0u) ? question->word[0] : question->word[1];
            const unsigned int second = (order == 0u) ? question->word[1] : question->word[0];
            const int truth = khw_predicate_matches(anchor, swapped, signed_read, first, second);
            if ((truth != (kind != KHW_CASE_FALSE_APART)) ||
                ((kind == KHW_CASE_FALSE_APART) && (second == RUN_UNWRITTEN_WORD)) ||
                khw_pair_earlier(anchor, at, first, second))
            {
                continue;
            }
            if (found == *which)
            {
                word[0] = first;
                word[1] = second;
                *expected = (kind == KHW_CASE_FALSE_APART) ? (unsigned long long)RUN_UNWRITTEN_WORD : second;
                return 1;
            }
            found += 1u;
        }
    }
    *which -= found;
    return 0;
}

// The turn case `which` of a predicate form of the relation `anchor`, read swapped where `swapped` and signed where
// `signed_read`, into `word`. The cases are those of the relation in the order of the ladder, each in its order and
// then the other, each pair once. Their words differ, and the relation is true over them in the reading of the form,
// so that the guarded store writes the second word.
//
// A turn that moves a word to another register shows only where that register breaks the relation. A case does that
// for one word and not the other. The call puts the turns over every such case, and the bits that any of them turned
// read as one. The return is 1, or 0 where the relation holds fewer than `which + 1` such cases or is no predicate
int khw_predicate_words(unsigned int anchor, int swapped, int signed_read, unsigned int which, unsigned int word[2])
{
    if (!ladder_predicate(anchor))
    {
        return 0;
    }
    unsigned long long expected = 0ULL;
    return khw_predicate_kind(anchor, swapped, signed_read, KHW_CASE_TRUE_APART, &which, word, &expected);
}

int khw_predicate_case(unsigned int anchor, int swapped, int signed_read, unsigned int which, unsigned int word[2],
                       unsigned long long *expected)
{
    if (!ladder_predicate(anchor))
    {
        return 0;
    }
    for (unsigned int kind = KHW_CASE_TRUE_APART; kind <= KHW_CASE_FALSE_APART; kind += 1u)
    {
        if (khw_predicate_kind(anchor, swapped, signed_read, kind, &which, word, expected))
        {
            return 1;
        }
    }
    return 0;
}

unsigned int khw_tie_candidates(const KhwAnswered *form, unsigned int guard_first, unsigned int guard_bits,
                                unsigned int *not_run, unsigned int *candidate)
{
    // The predicate that the form combines is a predicate run with no place outside the guard field. A one-bit run with
    // no place follows it, and that run is the not bit. The round takes the first such pair
    *not_run = form->runs;
    for (unsigned int combined = 0u; (combined < form->runs) && (*not_run == form->runs); combined += 1u)
    {
        const int guard =
            (form->first[combined] >= guard_first) && (form->first[combined] < (guard_first + guard_bits));
        const int predicate =
            (form->type[combined] == KHW_TYPE_PREDICATE) && (form->place[combined] == KHW_PLACE_NONE) && !guard;
        for (unsigned int run = 0u; predicate && (run < form->runs); run += 1u)
        {
            *not_run = ((form->first[run] == (form->last[combined] + 1u)) && (form->last[run] == form->first[run]) &&
                        (form->place[run] == KHW_PLACE_NONE))
                           ? run
                           : *not_run;
        }
    }
    if (*not_run == form->runs)
    {
        return 0u;
    }
    unsigned int count = 0u;
    for (unsigned int run = 0u; run < form->runs; run += 1u)
    {
        if ((run != *not_run) && (form->first[run] == form->last[run]) && (form->place[run] == KHW_PLACE_NONE) &&
            (form->type[run] != KHW_TYPE_PREDICATE))
        {
            candidate[count] = run;
            count += 1u;
        }
    }
    return count;
}

unsigned int khw_ties_read(KhwAnswered *form, unsigned int not_run, const unsigned int *candidate,
                           unsigned int candidates, const RunQuestion *questions, unsigned long long written)
{
    unsigned int tied = 0u;
    for (unsigned int at = 0u; at < candidates; at += 1u)
    {
        const RunQuestion *const on_true = &questions[2u * at];
        const RunQuestion *const on_false = &questions[(2u * at) + 1u];
        if ((on_true->outcome == RUN_ANSWERED) && (on_false->outcome == RUN_ANSWERED) &&
            (on_true->answered[0] == written) && (on_false->answered[0] == (unsigned long long)RUN_UNWRITTEN_WORD))
        {
            form->type[candidate[at]] = KHW_TYPE_TIED;
            tied += 1u;
        }
    }
    if (tied != 0u)
    {
        form->type[not_run] = KHW_TYPE_TIED;
    }
    return tied;
}

// 1 where `runs` runs with the places `place` carry every place of the tuple of a relation, of `words` words, and its
// answer, the places 0 to `words`. A form placed so writes its relation whole, and it can write a word of the web. A
// form short of a place is a fragment that the widening found, and writes none
int khw_places_whole(const unsigned int *place, unsigned int runs, unsigned int words)
{
    for (unsigned int wanted = 0u; wanted <= words; wanted += 1u)
    {
        int found = 0;
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            found = found || (place[run] == wanted);
        }
        if (!found)
        {
            return 0;
        }
    }
    return 1;
}

// the field of `bit` among `fields`, the narrowest that holds it, or `fields` where none does
static unsigned int khw_field_of(unsigned int bit, unsigned int fields, const unsigned int *field_first,
                                 const unsigned int *field_bits)
{
    unsigned int found = fields;
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        if ((field_first[field] <= bit) && (bit < (field_first[field] + field_bits[field])) &&
            ((found == fields) || (field_bits[field] < field_bits[found])))
        {
            found = field;
        }
    }
    return found;
}

unsigned int khw_runs_gathered(const int *turned, unsigned int fields, const unsigned int *field_first,
                               const unsigned int *field_bits, KhwAnswered *form)
{
    form->runs = 0u;
    for (unsigned int bit = KHW_TURN_FIRST; (bit <= KHW_TURN_LAST) && (form->runs < KHW_RUNS); bit += 1u)
    {
        if (turned[bit] == 0)
        {
            continue;
        }
        const unsigned int field = khw_field_of(bit, fields, field_first, field_bits);
        unsigned int end = bit;
        while ((end < KHW_TURN_LAST) && (turned[end + 1u] != 0) &&
               (khw_field_of(end + 1u, fields, field_first, field_bits) == field))
        {
            end += 1u;
        }
        form->first[form->runs] = bit;
        form->last[form->runs] = end;
        form->place[form->runs] = KHW_PLACE_NONE;
        form->type[form->runs] = KHW_TYPE_REGISTER;
        form->runs += 1u;
        bit = end;
    }
    return form->runs;
}
