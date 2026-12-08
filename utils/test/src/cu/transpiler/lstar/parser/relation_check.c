// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// relation_check.c: khw_relation_of reads the relation of a form over the cases of the union, and khw_relation_settled
// keeps the plain read or the guarded read.
//
//   add        the sum of the words on every case reads as an add.
//
//   located    the second word on every case reads as a copy of the second word. A form that writes a predicate and
//              no register answers the same.
//
//   predicate  a predicate relation that the guarded read answers replaces the copy of the plain read. The encoding
//              that the guarded read put replaces the encoding of the plain read.
//
//   copy       where the guarded read answers none, the copy of the plain read stays.
//
//   none       where neither read answers, the form has no relation.
//
//   listed     khw_predicates_listed changes a seed by the predicate runs of a form of the machine file. That form has
//              the operation key of the seed. P0 goes into the predicate run at the place of the answer. The bits of
//              the form go into each predicate run that has no place. A bit of no printed operand stays as the seed
//              has it. A seed of a key that no form has stays as it was.
//
//   kept       khw_predicates_kept does the same over the machine file that the pass keeps (khw_machine_kept). Before
//              the pass keeps one, the call lists no form.
//
//   tied       a form with tied runs goes before an earlier form of the key without them. The bit past the combined
//              predicate takes the bit of the form. The call turns it once for each other tied run where the seed
//              and the form differ. A tied run of the seed other than that bit stays as the seed has it.
//
//   untied     the registers pass puts again each classified predicate form of the working set with no tied run. A
//              form with a tied run, a form of no predicate, a form not yet classified and a frame form stay out. A
//              form that the list holds goes in once.
//
//   window     a question keeps its cases and its answers out of its record. A pooled question takes rows of the
//              round at its own count, after the rows of the question before it. The round is full when its rows
//              are, and an emptied round pools again from its first row.
//
//     relation_check <the part's .khw>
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

// A question over the cases of the union. Where `candidate` is not NULL, the candidate's own answer answers each case,
// as the host gives it. Else the second word of the case answers it. The question keeps its rows
static void question_answered(RunQuestion *question, const KhwCandidate *candidate)
{
    unsigned int (*const word)[RUN_IN_WORDS] = question->word;
    unsigned long long *const answered = question->answered;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question, .bytes = sizeof(*question), .val = 0);
    question->word = word;
    question->answered = answered;
    question->outcome = RUN_ANSWERED;
    question->cases = s_union_cases;
    for (unsigned int place = 0u; place < s_union_cases; place += 1u)
    {
        question->word[place][0] = s_union_word[place][0];
        question->word[place][1] = s_union_word[place][1];
        question->answered[place] = (candidate != NULL)
                                        ? (unsigned long long)khw_candidate_answer(candidate, s_union_word[place])
                                        : (unsigned long long)s_union_word[place][1];
    }
}

// a form of the encoding that the check settles, with no relation read yet
static void form_cleared(KhwAnswered *form)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = form, .bytes = sizeof(*form), .val = 0);
    form->low = 0x000000070007720cULL;
    form->high = 0x000fc80000702270ULL;
}

// the questions pooled over the window of the round: one case, the cases of the union and two cases, at their counts.
// Then the round filled with questions of the union until it is full, and emptied
static void window_checked(void)
{
    check_that(sizeof(RunQuestion) < 1024u, "window: a question keeps no case in its record");
    khw_round_emptied();
    const unsigned int first = khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_union_word, 1u);
    const unsigned int union_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_union_word, s_union_cases);
    const unsigned int two_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, &s_union_word[1], 2u);
    check_that((first == 0u) && (union_at == 1u) && (two_at == 2u), "window: three questions pool in order");
    check_that((s_pool[1].word == (s_pool[0].word + 1)) && (s_pool[2].word == (s_pool[1].word + s_union_cases)) &&
                   (s_pool[1].answered == (s_pool[0].answered + 1)) &&
                   (s_pool[2].answered == (s_pool[1].answered + s_union_cases)),
               "window: a pooled question takes rows at its count, after the rows of the one before it");
    check_that((s_pool[1].cases == s_union_cases) &&
                   (s_pool[1].word[s_union_cases - 1u][1] == s_union_word[s_union_cases - 1u][1]) &&
                   (s_pool[2].word[1][0] == s_union_word[2][0]),
               "window: a pooled question holds its cases in its rows");
    unsigned int (*const first_row)[RUN_IN_WORDS] = s_pool[0].word;
    unsigned int pooled = 3u;
    while (khw_round_room(1u, s_union_cases))
    {
        (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_union_word, s_union_cases);
        pooled += 1u;
    }
    check_that((pooled < SCHEDULER_ROUND_MAX) &&
                   (khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_union_word, s_union_cases) == SCHEDULER_ROUND_MAX),
               "window: the round is full when its rows are, before its count of questions");
    check_that((unsigned long long)(pooled - 3u) * s_union_cases <= KHW_ROUND_ROWS,
               "window: the rows of the round hold no more than their bound");
    khw_round_emptied();
    check_that((khw_pooled(KHW_PLACES, 0ULL, 0ULL, s_union_word, s_union_cases) == 0u) && (s_pool[0].word == first_row),
               "window: an emptied round pools again from its first row");
    khw_round_emptied();
}

// A working set of five forms of the same relation. The first has the classified phase and no tied run. The second has
// a tied run. The third is an add, the fourth has the turned phase and the fifth is a frame form. The list takes the
// first only, and once
static void untied_checked(void)
{
    static KhwAnswered *s_untied[KHW_FORMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 5u * sizeof(s_named[0]), .val = 0);
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        s_named[at].phase = KHW_PHASE_CLASSIFIED;
        s_named[at].frame = (unsigned int)FRAME_RELATION_COUNT;
        s_named[at].anchor = (unsigned int)LADDER_SAME;
        s_named[at].runs = 2u;
        s_named[at].type[0] = KHW_TYPE_PREDICATE;
        s_named[at].type[1] = KHW_TYPE_REGISTER;
    }
    s_named[1].type[1] = KHW_TYPE_TIED;
    s_named[2].anchor = (unsigned int)LADDER_ADD;
    s_named[3].phase = KHW_PHASE_TURNED;
    s_named[4].frame = 0u;
    s_names = 5u;
    check_that((khw_forms_untied(s_untied, 0u) == 1u) && (s_untied[0] == &s_named[0]),
               "untied: the classified predicate form with no tied run goes in, and no other");
    check_that(khw_forms_untied(s_untied, 1u) == 1u, "untied: a form that the list holds goes in once");
    s_names = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 5u * sizeof(s_named[0]), .val = 0);
}

int program_main(int argc, char **argv)
{
    static unsigned int s_plain_word[GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_plain_answered[GATE_CASES];
    static unsigned int s_guarded_word[GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_guarded_answered[GATE_CASES];
    static RunQuestion s_plain;
    static RunQuestion s_guarded;
    KhwAnswered form;
    KhwAnswered guarded;
    khw_union_written();
    check_that(s_union_cases != 0u, "union: the union holds cases");
    window_checked();
    untied_checked();
    s_plain.word = s_plain_word;
    s_plain.answered = s_plain_answered;
    s_guarded.word = s_guarded_word;
    s_guarded.answered = s_guarded_answered;

    const KhwCandidate add = {(unsigned int)LADDER_ADD, 0, 0};
    question_answered(&s_plain, &add);
    form_cleared(&form);
    check_that(khw_relation_of(&s_plain, &form, 0) && (form.anchor == (unsigned int)LADDER_ADD),
               "add: the sum of the words on every case reads as an add");

    question_answered(&s_plain, NULL);
    form_cleared(&form);
    check_that(khw_second_word_located(&s_plain), "located: the second word on every case is the second word located");
    const int plain_answered = khw_relation_of(&s_plain, &form, 0);
    check_that(plain_answered && (form.anchor == (unsigned int)LADDER_COPY) && form.swapped,
               "located: the second word on every case reads as a copy of the second word");

    const KhwCandidate less = {(unsigned int)LADDER_LESS, 0, 0};
    question_answered(&s_guarded, &less);
    form_cleared(&guarded);
    guarded.high = 0x000fc80003f02270ULL;
    const int guarded_answered = khw_relation_of(&s_guarded, &guarded, 1);
    check_that(guarded_answered && (guarded.anchor == (unsigned int)LADDER_LESS),
               "predicate: the guarded read answers less");
    check_that(khw_relation_settled(&form, plain_answered, &guarded, guarded_answered) &&
                   (form.anchor == (unsigned int)LADDER_LESS) && (form.low == 0x000000070007720cULL) &&
                   (form.high == 0x000fc80003f02270ULL),
               "predicate: the guarded predicate relation and the encoding that it read replace the copy");

    question_answered(&s_plain, NULL);
    form_cleared(&form);
    (void)khw_relation_of(&s_plain, &form, 0);
    form_cleared(&guarded);
    const int guarded_none = khw_relation_of(&s_plain, &guarded, 1);
    check_that(!guarded_none, "copy: the second word on every case reads no predicate relation");
    check_that(khw_relation_settled(&form, 1, &guarded, guarded_none) && (form.anchor == (unsigned int)LADDER_COPY) &&
                   form.swapped,
               "copy: where the guarded read answers none, the copy stays");

    form_cleared(&form);
    form_cleared(&guarded);
    check_that(!khw_relation_settled(&form, 0, &guarded, 0), "none: where neither read answers, no relation stays");

    // The seeds of the guarded read. The forms of key 0x20c in the part's .khw write the predicate at bits 81 to 83, at
    // the place of the answer. They combine a predicate at bits 87 to 89, with no place, and that is PT in the first
    // form. Bit 90 is a run of no printed operand. One form has bits 74 and 90 tied. NVIDIA's seeds
    // `ISETP.EQ.AND P0, PT, R8, R3, !P3` and `ISETP.EQ.AND P1, PT, R0, R7, !P5` combine a predicate under AND, and that
    // form puts them as P0 and PT
    static const unsigned long long s_seed_low[6] = {0x000000070007720cULL, 0x000000070007820cULL,
                                                     0x000000070007720cULL, 0x000000070007720cULL,
                                                     0x000000070007720cULL, 0x0000000700000fffULL};
    static const unsigned long long s_seed_high[6] = {0x000fc80003f22270ULL, 0x000fc80003f22270ULL,
                                                      0x000fc80000702270ULL, 0x000fda0005f02270ULL,
                                                      0x000fda0006f22270ULL, 0x000fc80003f22270ULL};
    static const unsigned long long s_listed_high[6] = {0x000fc80003f02270ULL, 0x000fc80003f02270ULL,
                                                        0x000fc80003f02270ULL, 0x000fda0003f02270ULL,
                                                        0x000fda0003f02270ULL, 0x000fc80003f22270ULL};
    static const int s_listed[6] = {1, 1, 1, 1, 1, 0};
    static const char *const s_listed_what[6] = {
        "listed: a seed that writes P1 and combines PT writes P0 and combines PT",
        "listed: a seed with other bits of the key turned writes P0 and combines PT",
        "listed: a seed that writes P0 and combines P0 writes P0 and combines PT",
        "listed: an AND seed that combines !P3 writes P0 and combines PT by the tied form",
        "listed: an AND seed that writes P1 and combines !P5 writes P0 and combines PT by the tied form",
        "listed: a seed of a key that no form has stays as it was"};
    check_that(argc >= 2, "listed: the part's .khw is named on the command line");
    const unsigned char *machine = NULL;
    unsigned long long machine_size = 0ULL;
    if ((argc >= 2) && qry_member_file_blob(argv[1], &machine, &machine_size))
    {
        for (unsigned int seed = 0u; seed < 6u; seed += 1u)
        {
            unsigned long long low = s_seed_low[seed];
            unsigned long long high = s_seed_high[seed];
            check_that((khw_predicates_listed(machine, machine_size, KHW_TURN_FIRST, &low, &high) == s_listed[seed]) &&
                           (low == s_seed_low[seed]) && (high == s_listed_high[seed]),
                       s_listed_what[seed]);
        }
        unsigned long long low = s_seed_low[0];
        unsigned long long high = s_seed_high[0];
        check_that(!khw_predicates_kept(KHW_TURN_FIRST, &low, &high) && (high == s_seed_high[0]),
                   "kept: before the pass keeps the machine file, the call lists no form");
        check_that(khw_machine_kept(argv[1]) && khw_predicates_kept(KHW_TURN_FIRST, &low, &high) &&
                       (low == s_seed_low[0]) && (high == s_listed_high[0]),
                   "kept: the machine file that the pass keeps gives P0 and PT");
    }
    else
    {
        check_that(0, "listed: the part's .khw reads");
    }

    // Two forms of key 0x20c. The first has no tied runs. The second combines PT under AND, and its bit 74 ties to
    // bit 90, the bit past its combined predicate
    static const char s_tied_machine[] =
        "form ISETP.NE.AND register,register,predicate,predicate 0x000000070007720c 0x000fc80003f05100 "
        "0:24-31:0;1:32-39:1;2:81-83:2;3:87-89:-;8:90-90:- ladder.apart 0 ISETP.NE.AND P0, PT, R0, R1, PT\n"
        "form ISETP.EQ.AND register,register,predicate,predicate 0x000000070007720c 0x000fc80003f02270 "
        "0:24-31:0;1:32-39:1;3:74-74:!;2:81-83:2;3:87-89:-;3:90-90:! ladder.same 0 ISETP.EQ.AND P0, PT, R0, R1, PT\n";
    static const unsigned long long s_tied_seed[3] = {0x000fda0005f02270ULL, 0x000fda0006f22270ULL,
                                                      0x000fda0004702670ULL};
    static const unsigned long long s_tied_listed[3] = {0x000fda0003f02270ULL, 0x000fda0003f02270ULL,
                                                        0x000fda0007f02670ULL};
    static const char *const s_tied_what[3] = {
        "tied: an AND seed that combines !P3 combines PT",
        "tied: an AND seed that writes P1 and combines !P5 writes P0 and combines PT",
        "tied: an OR seed that combines !P0 combines !PT, and its bit 74 stays"};
    for (unsigned int seed = 0u; seed < 3u; seed += 1u)
    {
        unsigned long long low = 0x000000070007720cULL;
        unsigned long long high = s_tied_seed[seed];
        check_that((khw_predicates_listed((const unsigned char *)s_tied_machine, sizeof(s_tied_machine) - 1u,
                                          KHW_TURN_FIRST, &low, &high) == 1) &&
                       (low == 0x000000070007720cULL) && (high == s_tied_listed[seed]),
                   s_tied_what[seed]);
    }
    // The two forms of key 0x20c that the part answered for. Each has a predicate run with no place at 77 and 78, and
    // no tied run follows it. The second combines the predicate at 87 to 89, and its bit 74 ties to bit 90
    static const char s_joined_machine[] =
        "form ISETP.EQ.AND register,register,register,predicate,predicate,predicate 0x000000070007820c "
        "0x000fc80003f02270 8:12-14:-;8:15-15:-;0:24-27:0;1:32-34:1;8:72-72:-;2:74-76:-;3:77-78:-;4:81-83:2;5:87-89:-;"
        "8:90-90:- ladder.same 0 ISETP.EQ.AND R0, R7, R0, P1, P0, PT\n"
        "form ISETP.EQ.AND predicate,predicate,register,register,predicate 0x000000070007720c 0x000fda0007f02670 "
        "8:12-14:-;8:15-15:-;2:24-27:0;3:32-34:1;8:72-72:-;4:74-74:!;8:76-76:-;0:77-78:-;1:81-83:2;4:87-89:-;4:90-90:! "
        "ladder.same 0 ISETP.EQ.AND P1, P0, R0, R7, PT\n";
    for (unsigned int seed = 0u; seed < 3u; seed += 1u)
    {
        unsigned long long low = 0x000000070007720cULL;
        unsigned long long high = s_tied_seed[seed];
        check_that((khw_predicates_listed((const unsigned char *)s_joined_machine, sizeof(s_joined_machine) - 1u,
                                          KHW_TURN_FIRST, &low, &high) == 1) &&
                       (low == 0x000000070007720cULL) && (high == s_tied_listed[seed]),
                   "joined: a predicate run with no place and no tied run past it is not the combined predicate");
    }

    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "relation_check: ");
        mmgr_line_decimal(output_line, s_checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}
