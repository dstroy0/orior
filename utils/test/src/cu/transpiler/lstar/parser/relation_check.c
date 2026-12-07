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
//   predicate  a predicate relation that the guarded read answers replaces the copy of the plain read.
//
//   copy       where the guarded read answers none, the copy of the plain read stays.
//
//   none       where neither read answers, the form has no relation.
//
//     relation_check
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
// as the host gives it. Else the second word of the case answers it
static void question_answered(RunQuestion *question, const KhwCandidate *candidate)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question, .bytes = sizeof(*question), .val = 0);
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

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    static RunQuestion s_plain;
    static RunQuestion s_guarded;
    KhwAnswered form;
    KhwAnswered guarded;
    khw_union_written();
    check_that(s_union_cases != 0u, "union: the union holds cases");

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
    const int guarded_answered = khw_relation_of(&s_guarded, &guarded, 1);
    check_that(guarded_answered && (guarded.anchor == (unsigned int)LADDER_LESS),
               "predicate: the guarded read answers less");
    check_that(khw_relation_settled(&form, plain_answered, &guarded, guarded_answered) &&
                   (form.anchor == (unsigned int)LADDER_LESS) && (form.low == 0x000000070007720cULL) &&
                   (form.high == 0x000fc80000702270ULL),
               "predicate: the guarded predicate relation replaces the copy, and the encoding stays");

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
