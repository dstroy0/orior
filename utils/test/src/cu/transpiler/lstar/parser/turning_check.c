// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// turning_check.c: the check of the turn case of a ladder form. That case is the first case of its relation whose
// three readings in the register pass are apart. Thus no run gets its place by a coincidence.
//
//   apart      For every relation that has one, the words of the case differ. The answer differs from both words.
//              The relation over each word twice differs from the second word and from the answer.
//
//   up         The case of the shift up is (3, 4). The check passes over (1, 2), because 1 shifted by 1 is the second
//              word. That case reads the run of the amount as the destination. Read swapped, the case is (2, 1).
//
//   none       A relation with no such case gives none.
//
//   predicate  The turn cases of a predicate form are the cases of its relation, in both orders, whose words differ.
//              The relation is true over each of them in the reading of the form. One of them has a first word
//              above 0.
//
//   cases      The turn cases of a predicate form are those, then the cases of equal words where the relation is true.
//              Then come the cases of words that differ where the relation is false. A false case expects the
//              unwritten word. Its second word is not the unwritten word.
//
//   tied       A tie round puts the one-bit runs with no place, other than the bit past the combined predicate. A run
//              ties to that bit where their turn answers as the form on the true case and on the false case. Then
//              that bit ties too.
//
//   whole      The runs of a form are whole where they carry every place of the tuple of its relation.
//
//   cut        The check gathers the turned bits into runs, and cuts them where the fields that the part names end.
//              Two adjacent turned bits are one run where one field contains both. That is the narrowest field where
//              fields nest. They are also one run where no field contains either.
//
//     turning_check
#include "../../../../../../../includes/platform/platform.h"
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

static unsigned int s_checks = 0u;
static unsigned int s_failed = 0u;

static void check_that(int passed, const char *what)
{
    s_checks += 1u;
    if (passed == 0)
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAILED: ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    for (unsigned int anchor = 0u; anchor < (unsigned int)LADDER_ANCHOR_COUNT; anchor += 1u)
    {
        unsigned int word[2] = {0u, 0u};
        unsigned int expected = 0u;
        if (!khw_turning_words(anchor, 0, word, &expected))
        {
            continue;
        }
        const unsigned int first_twice[2] = {word[0], word[0]};
        const unsigned int second_twice[2] = {word[1], word[1]};
        unsigned int first_answer = 0u;
        unsigned int second_answer = 0u;
        const int read = ladder_answer(anchor, first_twice, 2u, &first_answer) &&
                         ladder_answer(anchor, second_twice, 2u, &second_answer);
        char what[160];
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_put(&buffer_line, "relation ");
            mmgr_line_decimal(&buffer_line, anchor, 1u);
            mmgr_line_put(&buffer_line, ": the words (");
            mmgr_line_decimal(&buffer_line, word[0], 1u);
            mmgr_line_put(&buffer_line, ", ");
            mmgr_line_decimal(&buffer_line, word[1], 1u);
            mmgr_line_put(&buffer_line, ") and the answer ");
            mmgr_line_decimal(&buffer_line, expected, 1u);
            mmgr_line_put(&buffer_line, " are apart");
            (void)mmgr_line_finish(&buffer_line);
        }
        check_that((word[0] != word[1]) && (expected != word[0]) && (expected != word[1]), what);
        {
            VerbaLinea buffer_line = mmgr_line_over(what, EMBED_SIZEOF(what));
            mmgr_line_put(&buffer_line, "relation ");
            mmgr_line_decimal(&buffer_line, anchor, 1u);
            mmgr_line_put(&buffer_line, ": each word twice answers ");
            mmgr_line_decimal(&buffer_line, first_answer, 1u);
            mmgr_line_put(&buffer_line, " and ");
            mmgr_line_decimal(&buffer_line, second_answer, 1u);
            mmgr_line_put(&buffer_line, ", apart from the second word and the answer");
            (void)mmgr_line_finish(&buffer_line);
        }
        check_that(read && (first_answer != word[1]) && (second_answer != word[1]) && (first_answer != expected) &&
                       (second_answer != expected),
                   what);
    }
    unsigned int up[2] = {0u, 0u};
    unsigned int shifted = 0u;
    check_that(khw_turning_words((unsigned int)LADDER_UP, 0, up, &shifted) && (up[0] == 3u) && (up[1] == 4u) &&
                   (shifted == 48u),
               "the shift up's turning case is (3, 4) with the answer 48");
    unsigned int swapped[2] = {0u, 0u};
    check_that(khw_turning_words((unsigned int)LADDER_UP, 1, swapped, &shifted) && (swapped[0] == 2u) &&
                   (swapped[1] == 1u) && (shifted == 4u),
               "the shift up's turning case read swapped is (2, 1): 2 shifted by 2 and 1 by 1 are apart from 1 and 4");
    // The turn cases of a predicate form are the cases of its relation, in both orders, whose words differ. The
    // relation is true over each in the reading of the form. At max, read plain, is true over (0, 1), (1, 2), (3, 7)
    // and (0, 0xffffffff). One case among them has a first word above 0. Thus the second word moved to a register
    // that holds 0 breaks the relation. The first word moved to a register that holds more than the second also
    // breaks it
    const unsigned int at_max[4][2] = {{0u, 1u}, {1u, 2u}, {3u, 7u}, {0u, 0xffffffffu}};
    unsigned int cases = 0u;
    int every = 1;
    int raised = 0;
    unsigned int pair[2] = {0u, 0u};
    while (khw_predicate_words((unsigned int)LADDER_AT_MAX, 0, 0, cases, pair))
    {
        every = every && (cases < 4u) && (pair[0] == at_max[cases][0]) && (pair[1] == at_max[cases][1]);
        raised = raised || (pair[0] != 0u);
        cases += 1u;
    }
    check_that(every && (cases == 4u) && raised,
               "predicate: at max read plain turns over (0, 1), (1, 2), (3, 7) and (0, 0xffffffff), one first word "
               "above 0");
    unsigned int swapped_cases = 0u;
    int swapped_matches = 1;
    while (khw_predicate_words((unsigned int)LADDER_AT_MAX, 1, 0, swapped_cases, pair))
    {
        swapped_matches = swapped_matches && (pair[1] <= pair[0]) && (pair[0] != pair[1]);
        swapped_cases += 1u;
    }
    check_that((swapped_cases == 4u) && swapped_matches,
               "predicate: at max read swapped turns over the four cases with the words the other way round");
    unsigned int same_cases = 0u;
    while (khw_predicate_words((unsigned int)LADDER_SAME, 0, 0, same_cases, pair))
    {
        same_cases += 1u;
    }
    check_that(same_cases == 0u, "predicate: the same relation is true over no case whose words differ");
    check_that(!khw_predicate_words((unsigned int)LADDER_ADD, 0, 0, 0u, pair),
               "predicate: a relation that is no predicate has no predicate turning case");
    // The same relation is true over no case of words that differ. Its turn cases are the equal ones and then the
    // false ones
    unsigned int each_case = 0u;
    unsigned int equal_count = 0u;
    unsigned int false_count = 0u;
    int kinds_in_order = 1;
    unsigned long long expected = 0ULL;
    while (khw_predicate_case((unsigned int)LADDER_SAME, 0, 0, each_case, pair, &expected))
    {
        const int equal_true = (pair[0] == pair[1]) && (expected == (unsigned long long)pair[1]);
        const int differing_false = (pair[0] != pair[1]) && (expected == (unsigned long long)RUN_UNWRITTEN_WORD) &&
                                    (pair[1] != RUN_UNWRITTEN_WORD);
        kinds_in_order = kinds_in_order && (equal_true || differing_false) && !(equal_true && (false_count != 0u));
        equal_count += equal_true ? 1u : 0u;
        false_count += differing_false ? 1u : 0u;
        each_case += 1u;
    }
    check_that(kinds_in_order && (equal_count != 0u) && (false_count != 0u),
               "cases: the same relation turns over its equal cases, then over its false cases");
    check_that(khw_predicate_case((unsigned int)LADDER_SAME, 0, 0, 0u, pair, &expected) && (pair[0] == 1u) &&
                   (pair[1] == 1u) && (expected == 1ULL),
               "cases: the first case of the same relation is (1, 1), which writes 1");
    unsigned int max_case = 0u;
    int max_first = 1;
    while ((max_case < 4u) && khw_predicate_case((unsigned int)LADDER_AT_MAX, 0, 0, max_case, pair, &expected))
    {
        max_first = max_first && (pair[0] == at_max[max_case][0]) && (pair[1] == at_max[max_case][1]) &&
                    (expected == (unsigned long long)pair[1]);
        max_case += 1u;
    }
    check_that((max_case == 4u) && max_first,
               "cases: the first cases of at max are its turning cases of words that differ, in their order");
    check_that(!khw_predicate_case((unsigned int)LADDER_ADD, 0, 0, 0u, pair, &expected),
               "cases: a relation that is no predicate has no case");
    // A test form. Its guard is at 12 to 14, and the bit past it is at 15. Its words are at 24 and 32, and one-bit
    // runs are at 74 and 76. It writes a predicate at 81 to 83, and it combines the predicate at 87 to 89. The bit
    // past that predicate is at 90
    KhwAnswered test;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &test, .bytes = EMBED_SIZEOF(test), .val = 0);
    const unsigned int test_first[9] = {12u, 15u, 24u, 32u, 74u, 76u, 81u, 87u, 90u};
    const unsigned int test_last[9] = {14u, 15u, 31u, 39u, 74u, 76u, 83u, 89u, 90u};
    const unsigned int test_place[9] = {KHW_PLACE_NONE, KHW_PLACE_NONE, 0u, 1u, KHW_PLACE_NONE, KHW_PLACE_NONE, 2u,
                                        KHW_PLACE_NONE, KHW_PLACE_NONE};
    const unsigned int test_type[9] = {KHW_TYPE_PREDICATE, KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER,
                                       KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER,
                                       KHW_TYPE_PREDICATE, KHW_TYPE_PREDICATE, KHW_TYPE_REGISTER};
    test.runs = 9u;
    for (unsigned int run = 0u; run < 9u; run += 1u)
    {
        test.first[run] = test_first[run];
        test.last[run] = test_last[run];
        test.place[run] = test_place[run];
        test.type[run] = test_type[run];
    }
    unsigned int not_run = 0u;
    unsigned int candidate[KHW_RUNS];
    const unsigned int candidates = khw_tie_candidates(&test, 12u, 3u, &not_run, candidate);
    check_that((candidates == 3u) && (not_run == 8u) && (candidate[0] == 1u) && (candidate[1] == 4u) &&
                   (candidate[2] == 5u),
               "tied: the bit past the combined predicate is the run at 90, and the runs at 15, 74 and 76 are put");
    // the run at 74 turned with 90 answers as the form on both cases. The run at 15 writes nothing on the true case,
    // and the run at 76 writes nothing on either
    static RunQuestion s_tie_answers[6];
    static unsigned int s_tie_word[6][RUN_IN_WORDS];
    static unsigned long long s_tie_answered[6];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_tie_answers, .bytes = EMBED_SIZEOF(s_tie_answers), .val = 0);
    const unsigned long long tie_answer[6] = {RUN_UNWRITTEN_WORD, RUN_UNWRITTEN_WORD, 7ULL,
                                              RUN_UNWRITTEN_WORD, RUN_UNWRITTEN_WORD, RUN_UNWRITTEN_WORD};
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        s_tie_answers[at].word = &s_tie_word[at];
        s_tie_answers[at].answered = &s_tie_answered[at];
        s_tie_answers[at].outcome = RUN_ANSWERED;
        s_tie_answers[at].answered[0] = tie_answer[at];
    }
    check_that((khw_ties_read(&test, not_run, candidate, candidates, s_tie_answers, 7ULL) == 1u) &&
                   (test.type[4] == KHW_TYPE_TIED) && (test.type[8] == KHW_TYPE_TIED) &&
                   (test.type[1] == KHW_TYPE_REGISTER) && (test.type[5] == KHW_TYPE_REGISTER) &&
                   (test.place[4] == KHW_PLACE_NONE) && (test.place[8] == KHW_PLACE_NONE),
               "tied: the run at 74 and the run at 90 are tied, with no place, and 15 and 76 are not");
    test.type[4] = KHW_TYPE_REGISTER;
    test.type[8] = KHW_TYPE_REGISTER;
    s_tie_answers[2].outcome = RUN_NOTHING;
    check_that((khw_ties_read(&test, not_run, candidate, candidates, s_tie_answers, 7ULL) == 0u) &&
                   (test.type[4] == KHW_TYPE_REGISTER) && (test.type[8] == KHW_TYPE_REGISTER),
               "tied: a question that the part did not answer ties nothing");
    test.last[7] = 88u;
    check_that(khw_tie_candidates(&test, 12u, 3u, &not_run, candidate) == 0u,
               "tied: a form whose bit past the combined predicate is no one-bit run puts nothing");
    // The form of the part, `ISETP.EQ.AND P1, P0, R0, R1, P0`. A predicate run with no place is at 77 and 78, and no
    // one-bit run follows it. The combined predicate is at 87 to 89, and the bit past it is at 90
    KhwAnswered joined;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &joined, .bytes = EMBED_SIZEOF(joined), .val = 0);
    const unsigned int joined_first[10] = {12u, 15u, 24u, 32u, 74u, 76u, 77u, 81u, 87u, 90u};
    const unsigned int joined_last[10] = {14u, 15u, 27u, 34u, 74u, 76u, 78u, 83u, 89u, 90u};
    const unsigned int joined_place[10] = {
        KHW_PLACE_NONE, KHW_PLACE_NONE, 0u, 1u, KHW_PLACE_NONE, KHW_PLACE_NONE, KHW_PLACE_NONE, 2u,
        KHW_PLACE_NONE, KHW_PLACE_NONE};
    const unsigned int joined_type[10] = {KHW_TYPE_PREDICATE, KHW_TYPE_REGISTER, KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER,
                                          KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER, KHW_TYPE_PREDICATE, KHW_TYPE_PREDICATE,
                                          KHW_TYPE_PREDICATE, KHW_TYPE_REGISTER};
    joined.runs = 10u;
    for (unsigned int run = 0u; run < 10u; run += 1u)
    {
        joined.first[run] = joined_first[run];
        joined.last[run] = joined_last[run];
        joined.place[run] = joined_place[run];
        joined.type[run] = joined_type[run];
    }
    check_that((khw_tie_candidates(&joined, 12u, 3u, &not_run, candidate) == 3u) && (not_run == 9u) &&
                   (candidate[0] == 1u) && (candidate[1] == 4u) && (candidate[2] == 5u),
               "tied: a predicate run with no place and no one-bit run past it is not the combined predicate");
    // a form is whole where its runs carry every place of its relation's tuple, the words and the answer
    const unsigned int whole[3] = {0u, 1u, 2u};
    const unsigned int short_of_one[4] = {2u, 0u, 2u, KHW_PLACE_NONE};
    const unsigned int none[2] = {KHW_PLACE_NONE, KHW_PLACE_NONE};
    const unsigned int twice[4] = {0u, 1u, 2u, KHW_PLACE_NONE};
    check_that(khw_places_whole(whole, 3u, 2u), "runs at every place of a two-word relation are whole");
    check_that(!khw_places_whole(short_of_one, 4u, 2u), "runs short of a word's place are not whole");
    check_that(!khw_places_whole(none, 2u, 2u), "runs with no place are not whole");
    check_that(khw_places_whole(twice, 4u, 2u), "a run with no place beside the whole places leaves them whole");
    check_that(!khw_places_whole(whole, 0u, 2u), "no runs are not whole");
    // The turned bits 12 to 16 and 24 to 27, under a guard field at 12 of 3 bits and a destination field at 16 of 8.
    // The runs are the bits of the guard and the bit that no field contains. Then come the one bit of the destination
    // and the run of the second field
    int turned[KHW_TURN_LAST + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = turned, .bytes = EMBED_SIZEOF(turned), .val = 0);
    for (unsigned int bit = 12u; bit <= 16u; bit += 1u)
    {
        turned[bit] = 1;
    }
    for (unsigned int bit = 24u; bit <= 27u; bit += 1u)
    {
        turned[bit] = 1;
    }
    const unsigned int field_first[2] = {12u, 16u};
    const unsigned int field_bits[2] = {3u, 8u};
    KhwAnswered cut;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cut, .bytes = EMBED_SIZEOF(cut), .val = 0);
    check_that((khw_runs_gathered(turned, 2u, field_first, field_bits, &cut) == 4u) && (cut.runs == 4u) &&
                   (cut.first[0] == 12u) && (cut.last[0] == 14u) && (cut.first[1] == 15u) && (cut.last[1] == 15u) &&
                   (cut.first[2] == 16u) && (cut.last[2] == 16u) && (cut.first[3] == 24u) && (cut.last[3] == 27u),
               "cut: turned bits 12 to 16 under the guard and destination fields are three runs, and 24 to 27 one");
    check_that((cut.place[0] == KHW_PLACE_NONE) && (cut.type[0] == KHW_TYPE_REGISTER) &&
                   (cut.place[2] == KHW_PLACE_NONE) && (cut.type[2] == KHW_TYPE_REGISTER),
               "cut: each run gathered has no place yet and a register's type");
    KhwAnswered uncut;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &uncut, .bytes = EMBED_SIZEOF(uncut), .val = 0);
    check_that((khw_runs_gathered(turned, 0u, field_first, field_bits, &uncut) == 2u) && (uncut.first[0] == 12u) &&
                   (uncut.last[0] == 16u) && (uncut.first[1] == 24u) && (uncut.last[1] == 27u),
               "cut: with no fields named, adjacent turned bits are one run");
    // The field of the second word at 32 of 8 bits is inside the field of the immediate at 32 of 32. The narrowest
    // contains the bit. The turned bits 36 to 42 are 36 to 39 of the second word and 40 to 42 of the immediate
    EMBED_CALL(memor.set, MemoriaCfg, .dst = turned, .bytes = EMBED_SIZEOF(turned), .val = 0);
    for (unsigned int bit = 36u; bit <= 42u; bit += 1u)
    {
        turned[bit] = 1;
    }
    const unsigned int nested_first[2] = {32u, 32u};
    const unsigned int nested_bits[2] = {32u, 8u};
    KhwAnswered nested;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &nested, .bytes = EMBED_SIZEOF(nested), .val = 0);
    check_that((khw_runs_gathered(turned, 2u, nested_first, nested_bits, &nested) == 2u) && (nested.first[0] == 36u) &&
                   (nested.last[0] == 39u) && (nested.first[1] == 40u) && (nested.last[1] == 42u),
               "cut: where fields nest, the narrowest containing a bit is the bit's field");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "turning_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
