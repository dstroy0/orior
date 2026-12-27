// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
//              the form go into its combined predicate. Each other bit stays as the seed has it. A seed of a key that
//              no form has stays as it was.
//
//   joined     the combined predicate is the predicate run with no place that a tied run follows. Another predicate
//              run with no place keeps the bits of the seed.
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
//   cases      while the wide cases are on, a pooled row holds the words 2 and 3 of a wide case past its pair. While
//              they are off, each word of a row past its pair is 0.
//
//   wide       khw_wide_of reads a wide relation from two questions, the low word and the high word of the answer.
//              Questions that leave the loaded words read none. A wide form has the name wide.<relation>, and a
//              working-set line of that name reads back as that form.
//
//   wide frame khw_wide_frame_of reads the load, the store and the parameter from two questions over the wide cases.
//              It reads each at the cases' address of its question. A candidate that answers as nothing does reads
//              none. A refused half and a product also read none. An address that is not that of the cases reads
//              none. khw_wide_of reads no relation of the frame.
//
//   arranged   the wide kernel moves the destination of the first load to the low register of the pair. The store
//              after the probe stores the register of the half that the question reads. The fields come from the
//              runs of the frame forms in the machine file that the pass keeps. The plain kernel stays as it was.
//
//   seeded frame
//              a seed of nvcc's listing can have the key of the kept load or store. Such a seed takes each field that
//              a run of that form lies in. A run that no field holds goes in alone. Then the load writes R6 and reads
//              word 2, and the store stores R6. A seed of another key stays as it was.
//
//   table      the seed of the vendor's instruction set carries the mark T after its two words. A seed of the listing
//              carries no mark, or the runs of a load or a store. Another word after the two words is no mark.
//
//   wide fields
//              the turn case of a wide frame form answers the host's record of the low word at the cases' address of
//              each question. A wide load or store takes its address from the kept load or store. That address is
//              the field of the address operand, and the runs inside it give way to it. A parameter has no address.
//
//              In the second stage, an offset run takes its own value and the value one step past it. Each other run
//              takes the low register of the pair and the zero register. A load, a store and a parameter read their
//              places from the answers of the second stage. A parameter that answers another address reads void.
//              A load with no destination also reads void.
//
//              A question of a wide frame form goes over the wide cases, and one of a product does not.
//
//   free       the free register loads the first word one place after the first load, and the probe goes one place on.
//              A predicate form that holds that register goes again so, and other answers take its relation.
//
//   listed address
//              the listing names the address run of a load or a store. The address of the form is the register field
//              of the part's .ksc that holds it, whole. The runs inside it give way to it. The address of a
//              load is a place of its tuple, and that of a store has no place. It takes no setting. A form that holds
//              its address takes no second one, and a form of no frame load or store takes none.
//
//   seeded     a wide seed writes the low register of the pair at the answer. It reads the low register at the first
//              word and the high register at the second. An open field keeps the register of the seed. It also goes
//              in once with the zero register and once with the pair.
//
//   registers  a wide form turns over its turn words and reads the low word. Each register field of the part's .ksc
//              that holds a run and a register of the seed goes in whole. It takes the two registers of the pair and
//              the zero register. The vendor refuses the high register where the field holds a pair.
//
//              The answer is at the field that leaves the first word at the zero register. The first word is at the
//              field that reads the second word twice at the high register, and the second word is the reverse. The
//              third source of product_add is the pair that it adds.
//
//              A field that answers one word with every setting goes, and so does a run in no register field. A form
//              short of a place of its tuple is void. A question of a wide form reads the wide kernel.
//
//     relation_check <the part's .khw>
#include "../../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// the source of the program itself, whose main has a name of its own here
#define program_main khw_learn_main
#include "../../../../../../../src/cu/transpiler/lstar/protocol/khw_learn/khw_learn.c"
#undef program_main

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
    question->cases = khw_union_cases();
    for (unsigned int place = 0u; place < khw_union_cases(); place += 1u)
    {
        question->word[place][0] = khw_union_word()[place][0];
        question->word[place][1] = khw_union_word()[place][1];
        question->answered[place] = (candidate != NULL)
                                        ? (unsigned long long)khw_candidate_answer(candidate, khw_union_word()[place])
                                        : (unsigned long long)khw_union_word()[place][1];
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
    const unsigned int first = khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), 1u);
    const unsigned int union_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
    const unsigned int two_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, &khw_union_word()[1], 2u);
    check_that((first == 0u) && (union_at == 1u) && (two_at == 2u), "window: three questions pool in order");
    check_that((s_pool[1].word == (s_pool[0].word + 1)) && (s_pool[2].word == (s_pool[1].word + khw_union_cases())) &&
                   (s_pool[1].answered == (s_pool[0].answered + 1)) &&
                   (s_pool[2].answered == (s_pool[1].answered + khw_union_cases())),
               "window: a pooled question takes rows at its count, after the rows of the one before it");
    check_that((s_pool[1].cases == khw_union_cases()) &&
                   (s_pool[1].word[khw_union_cases() - 1u][1] == khw_union_word()[khw_union_cases() - 1u][1]) &&
                   (s_pool[2].word[1][0] == khw_union_word()[2][0]),
               "window: a pooled question holds its cases in its rows");
    unsigned int (*const first_row)[RUN_IN_WORDS] = s_pool[0].word;
    unsigned int pooled = 3u;
    while (khw_round_room(1u, khw_union_cases()))
    {
        (void)khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
        pooled += 1u;
    }
    check_that((pooled < SCHEDULER_ROUND_MAX) &&
                   (khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases()) == SCHEDULER_ROUND_MAX),
               "window: the round is full when its rows are, before its count of questions");
    check_that((unsigned long long)(pooled - 3u) * khw_union_cases() <= KHW_ROUND_ROWS,
               "window: the rows of the round hold no more than their bound");
    khw_round_emptied();
    check_that((khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases()) == 0u) &&
                   (s_pool[0].word == first_row),
               "window: an emptied round pools again from its first row");
    khw_round_emptied();
}

// The questions pooled while the wide cases are on, then on the same rows while they are off
static void wide_cases_checked(void)
{
    khw_round_emptied();
    khw_wide_cases(1);
    const unsigned int wide_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
    khw_wide_cases(0);
    int cased = (wide_at == 0u);
    for (unsigned int place = 0u; cased && (place < khw_union_cases()); place += 1u)
    {
        unsigned int expected[WIDE_CASE_WORDS] = {khw_union_word()[place][0], khw_union_word()[place][1], 0u, 0u};
        wide_case_words(expected);
        cased = (s_pool[wide_at].word[place][0] == expected[0]) && (s_pool[wide_at].word[place][1] == expected[1]) &&
                (s_pool[wide_at].word[place][2] == expected[2]) && (s_pool[wide_at].word[place][3] == expected[3]);
    }
    check_that(cased,
               "cases: while the wide cases are on, each row holds its pair and the words 2 and 3 of a wide case");
    khw_round_emptied();
    const unsigned int plain_at = khw_pooled(KHW_PLACES, 0ULL, 0ULL, khw_union_word(), khw_union_cases());
    int cleared = (plain_at == 0u);
    for (unsigned int place = 0u; cleared && (place < khw_union_cases()); place += 1u)
    {
        for (unsigned int word = 2u; word < RUN_IN_WORDS; word += 1u)
        {
            cleared = cleared && (s_pool[plain_at].word[place][word] == 0u);
        }
    }
    check_that(cleared, "cases: while the wide cases are off, each word of a row past its pair is 0");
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
    check_that((khw_forms_untied(s_named, s_names, s_untied, 0u) == 1u) && (s_untied[0] == &s_named[0]),
               "untied: the classified predicate form with no tied run goes in, and no other");
    check_that(khw_forms_untied(s_named, s_names, s_untied, 1u) == 1u,
               "untied: a form that the list holds goes in once");
    s_names = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 5u * sizeof(s_named[0]), .val = 0);
}

// `form` of the working set at the encoding `low` and `high`, classified, with the one run `first` to `last` at
// `place` of the type `type`
static void named_form(KhwAnswered *form, unsigned long long low, unsigned long long high, unsigned int first,
                       unsigned int last, unsigned int place, unsigned int type)
{
    form->phase = KHW_PHASE_CLASSIFIED;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->wide = (unsigned int)WIDE_RELATION_COUNT;
    form->low = low;
    form->high = high;
    form->runs = 1u;
    form->first[0] = first;
    form->last[0] = last;
    form->place[0] = place;
    form->type[0] = type;
}

// A working set of six forms. The first three are a wide store with its register at bit 15, the same store with its
// register at 32 to 39, and the first store turned. The last three are a ladder add with its answer at bit 18, at 16 to
// 23, and with a flag at bit 72. The list takes the first and the fourth, and each once
static void parted_checked(void)
{
    static KhwAnswered *s_parted[KHW_FORMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 6u * sizeof(s_named[0]), .val = 0);
    named_form(&s_named[0], 0x0000000604007986ULL, 0x000fe2000c101b24ULL, 15u, 15u, 1u, KHW_TYPE_REGISTER);
    named_form(&s_named[1], 0x0000000604007986ULL, 0x000fe2000c101b24ULL, 32u, 39u, 1u, KHW_TYPE_REGISTER);
    named_form(&s_named[2], 0x0000000604007986ULL, 0x000fe2000c101b24ULL, 15u, 15u, 1u, KHW_TYPE_REGISTER);
    named_form(&s_named[3], 0x0000000700077210ULL, 0x004fca0007ffe0ffULL, 18u, 18u, 2u, KHW_TYPE_REGISTER);
    named_form(&s_named[4], 0x0000000700077210ULL, 0x004fca0007ffe0ffULL, 16u, 23u, 2u, KHW_TYPE_REGISTER);
    named_form(&s_named[5], 0x0000000700077210ULL, 0x004fca0007ffe0ffULL, 72u, 72u, KHW_PLACE_NONE, KHW_TYPE_REGISTER);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_named[at].wide = (unsigned int)WIDE_STORE;
    }
    s_named[2].phase = KHW_PHASE_TURNED;
    for (unsigned int at = 3u; at < 6u; at += 1u)
    {
        s_named[at].anchor = (unsigned int)LADDER_ADD;
    }
    s_names = 6u;
    check_that((khw_forms_parted(s_named, s_names, s_parted, 0u) == 2u) && (s_parted[0] == &s_named[0]) &&
                   (s_parted[1] == &s_named[3]),
               "parted: a classified form with a placed register run in part of a register field goes in, no other");
    check_that(khw_forms_parted(s_named, s_names, s_parted, 2u) == 2u,
               "parted: a form that the list holds goes in once");
    s_names = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 6u * sizeof(s_named[0]), .val = 0);
}

// Lines of the machine file read back as forms (khw_machine_form_answered). One is a stored ladder take with its
// register runs in parts of the fields, and one is a predicate form with tied runs. The filter
// (khw_form_kept_asked) takes the take, and does not take it where a field is whole or the working set holds it. The
// line leaves the machine file (khw_form_kept_left) where the part answers it otherwise
static void kept_checked(void)
{
    static const char s_take[] = "form IADD register,register,register- 0x8000010700077210 0x004fca0007ffe0ff "
                                 "0:12-14:2;0:15-15:2;0:16-16:2;0:18-18:2;1:24-27:0;2:32-34:1;8:63-63:-;0:74-74:2 "
                                 "ladder.take 0 IADD R1, R0, -R7";
    static const char s_same[] =
        "form ISETP.EQ.AND predicate,predicate,register,register,predicate 0x000000070007720c "
        "0x000fda0007f02670 8:12-14:-;8:15-15:-;2:24-27:0;3:32-34:1;4:74-74:!;8:76-76:-;"
        "0:77-78:-;1:81-83:2;4:87-89:-;4:90-90:! ladder.same 1 ISETP.EQ.AND P1, P0, R0, R7, PT";
    KhwAnswered kept;
    check_that(khw_machine_form_answered(s_take, &kept) && (kept.low == 0x8000010700077210ULL) &&
                   (kept.high == 0x004fca0007ffe0ffULL) && (kept.anchor == (unsigned int)LADDER_TAKE) &&
                   (kept.frame == (unsigned int)FRAME_RELATION_COUNT) &&
                   (kept.wide == (unsigned int)WIDE_RELATION_COUNT) && (kept.phase == KHW_PHASE_CLASSIFIED) &&
                   (kept.signed_read == 0) && (kept.runs == 8u) && (kept.first[4] == 24u) && (kept.last[4] == 27u) &&
                   (kept.place[4] == 0u) && (kept.type[4] == KHW_TYPE_REGISTER) && (kept.place[6] == KHW_PLACE_NONE) &&
                   (kept.type[6] == KHW_TYPE_REGISTER),
               "kept: a stored ladder form reads back with its encoding, relation and runs");
    check_that(khw_machine_form_answered(s_same, &kept) && (kept.anchor == (unsigned int)LADDER_SAME) &&
                   (kept.signed_read == 1) && (kept.runs == 10u) && (kept.type[2] == KHW_TYPE_REGISTER) &&
                   (kept.place[2] == 0u) && (kept.type[4] == KHW_TYPE_TIED) && (kept.place[4] == KHW_PLACE_NONE) &&
                   (kept.type[6] == KHW_TYPE_PREDICATE) && (kept.type[7] == KHW_TYPE_PREDICATE) &&
                   (kept.place[7] == 2u),
               "kept: a stored predicate form reads its predicate and tied runs by their operand types");
    check_that(!khw_machine_form_answered("forms 2", &kept) && !khw_machine_form_answered("part sm_86", &kept),
               "kept: a line that is no form reads as none");
    (void)khw_machine_form_answered(s_take, &kept);
    s_names = 0u;
    check_that(khw_form_kept_asked(&kept), "kept: a stored ladder form with a register run in part of a field goes in");
    s_named[0] = kept;
    s_names = 1u;
    check_that(!khw_form_kept_asked(&kept), "kept: a stored form that the working set holds does not go in");
    s_names = 0u;
    kept.runs = 3u;
    kept.first[0] = 16u;
    kept.last[0] = 23u;
    kept.place[0] = 2u;
    kept.first[1] = 24u;
    kept.last[1] = 31u;
    kept.first[2] = 32u;
    kept.last[2] = 39u;
    kept.place[2] = 1u;
    kept.type[2] = KHW_TYPE_REGISTER;
    check_that(!khw_form_kept_asked(&kept), "kept: a stored form with whole register fields does not go in");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = sizeof(s_named[0]), .val = 0);
    // the stored line leaves where the part answers no relation for it, or another relation, or answers at another
    // encoding. It stays where the part answers its relation at its encoding
    KhwAnswered asked = kept;
    check_that(!khw_form_kept_left(&kept, 1, &asked), "kept: a line answered at its relation and encoding stays");
    check_that(khw_form_kept_left(&kept, 0, &asked), "kept: a line that answers no relation leaves");
    asked.anchor = (unsigned int)LADDER_COPY;
    check_that(khw_form_kept_left(&kept, 1, &asked), "kept: a line that answers another relation leaves");
    asked.anchor = kept.anchor;
    asked.high = kept.high ^ 0x0000000007800000ULL;
    check_that(khw_form_kept_left(&kept, 1, &asked), "kept: a line that answers at another encoding leaves");
    // A copy is the answer of the plain read where the probe writes no register. Thus a stored predicate line that
    // answers copy answers no relation. A stored register line that answers copy answers it
    asked = kept;
    asked.anchor = (unsigned int)LADDER_COPY;
    check_that(khw_form_kept_answered(&kept, 1, &asked), "kept: a register line that answers copy answers it");
    check_that(!khw_form_kept_answered(&kept, 0, &asked), "kept: a line that answers nothing answers no relation");
    KhwAnswered predicate;
    (void)khw_machine_form_answered(s_same, &predicate);
    asked = predicate;
    asked.anchor = (unsigned int)LADDER_COPY;
    check_that(!khw_form_kept_answered(&predicate, 1, &asked),
               "kept: a predicate line that answers copy answers no relation");
    asked.anchor = (unsigned int)LADDER_LESS;
    check_that(khw_form_kept_answered(&predicate, 1, &asked),
               "kept: a predicate line that answers a predicate relation answers it");
    // a stored frame line with its destination at bit 18 alone goes in, and leaves where the part answers another
    // frame relation. The same line with its destination whole does not go in
    static const char s_block[] =
        "form S2R register,register 0x0000000000077919 0x000e280000002500 0:18-18:0;1:72-79:- "
        "frame.block 0 S2R R1, R37";
    KhwAnswered block;
    check_that(khw_machine_form_answered(s_block, &block) && (block.frame == (unsigned int)FRAME_BLOCK) &&
                   khw_form_kept_asked(&block),
               "kept: a stored frame form with a register run in part of a field goes in");
    asked = block;
    check_that(khw_form_kept_answered(&block, 1, &asked) && !khw_form_kept_left(&block, 1, &asked),
               "kept: a frame line that answers its frame relation at its encoding stays");
    asked.frame = (unsigned int)FRAME_LANE;
    check_that(khw_form_kept_left(&block, 1, &asked), "kept: a frame line that answers another frame relation leaves");
    block.first[0] = 16u;
    block.last[0] = 23u;
    check_that(!khw_form_kept_asked(&block), "kept: a stored frame form with whole register fields does not go in");
    // the runs of EXIT are in no register field. Thus EXIT does not go in
    static const char s_exit[] =
        "form EXIT none 0x000000000000794d 0x000fea0003800000 8:12-15:0;8:87-90:0 frame.exit 0 EXIT";
    KhwAnswered exit_form;
    check_that(khw_machine_form_answered(s_exit, &exit_form) && !khw_form_kept_asked(&exit_form),
               "kept: a stored frame form with its runs in no register field does not go in");
}

// The questions of the register pass of a ladder form, two for each of its three register fields, pooled over the
// case. Each field answers `answered` with the first register, then the second register
static unsigned int ladder_settings_answered(const KhwStaged *stage, const unsigned long long answered[3][2])
{
    khw_round_emptied();
    const unsigned int at = s_pooled;
    for (unsigned int field = 0u; field < 3u; field += 1u)
    {
        for (unsigned int setting = 0u; setting < 2u; setting += 1u)
        {
            const unsigned int pooled = khw_pooled(KHW_PLACES, 0ULL, 0ULL, stage->word, 1u);
            s_pool[pooled].outcome = RUN_ANSWERED;
            s_pool[pooled].answered[0] = answered[field][setting];
        }
    }
    return at;
}

// The register read of the ladder add `IADD R7, R0, R7` with its runs as the turns found them. They are the guard,
// the bit that negates it, bits 16 and 18 of the destination, part of each source and a flag at bit 72. Its register
// fields are the destination at 16 to 23 and the sources at 24 to 31 and 32 to 39. Each goes whole to the first and
// the second register. The case is 3 and 5: the add answers 8, the first word twice 6 and the second word twice 10
static void ladder_registers_checked(void)
{
    static const unsigned int s_first[7] = {12u, 15u, 16u, 18u, 24u, 32u, 72u};
    static const unsigned int s_last[7] = {14u, 15u, 16u, 18u, 27u, 34u, 72u};
    KhwAnswered form;
    form_cleared(&form);
    form.low = 0x0000000700077210ULL;
    form.high = 0x004fca0007ffe0ffULL;
    form.anchor = (unsigned int)LADDER_ADD;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.wide = (unsigned int)WIDE_RELATION_COUNT;
    form.phase = KHW_PHASE_TURNED;
    form.runs = 7u;
    for (unsigned int run = 0u; run < 7u; run += 1u)
    {
        form.first[run] = s_first[run];
        form.last[run] = s_last[run];
        form.place[run] = KHW_PLACE_NONE;
    }
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    check_that((khw_register_fields(&form, field_first, field_bits) == 3u) && (field_first[0] == 16u) &&
                   (field_first[1] == 24u) && (field_first[2] == 32u) && (field_bits[0] == 8u),
               "ladder: the register fields of a ladder form hold its runs and a register of the kernel");
    KhwStaged stage;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
    stage.form = &form;
    stage.count = 1u;
    stage.word[0][0] = 3u;
    stage.word[0][1] = 5u;
    const unsigned long long answered[3][2] = {{5ULL, 8ULL}, {8ULL, 10ULL}, {6ULL, 8ULL}};
    khw_ladder_registers_read(&form, &s_pool[ladder_settings_answered(&stage, answered)], &stage);
    check_that((form.phase == KHW_PHASE_CLASSIFIED) && (form.runs == 3u) && (form.first[0] == 16u) &&
                   (form.last[0] == 23u) && (form.place[0] == 2u) && (form.first[1] == 24u) && (form.last[1] == 31u) &&
                   (form.place[1] == 0u) && (form.first[2] == 32u) && (form.last[2] == 39u) && (form.place[2] == 1u),
               "ladder: the destination and the two sources read whole, and no run outside a register field stays");
    khw_round_emptied();
    // `ISETP.NE.AND P0, PT, R0, R7, PT` with its runs as the predicate read keeps them. Its sources are at bit 27 and
    // bit 32. They go whole to 24 to 31 and 32 to 39, and every other run stays as it is
    static const unsigned int s_predicate_first[7] = {12u, 15u, 27u, 32u, 75u, 81u, 87u};
    static const unsigned int s_predicate_last[7] = {14u, 15u, 27u, 32u, 76u, 83u, 89u};
    static const unsigned int s_predicate_place[7] = {KHW_PLACE_NONE, KHW_PLACE_NONE, 0u, 1u, KHW_PLACE_NONE, 2u,
                                                      KHW_PLACE_NONE};
    static const unsigned int s_predicate_type[7] = {KHW_TYPE_PREDICATE, KHW_TYPE_REGISTER, KHW_TYPE_REGISTER,
                                                     KHW_TYPE_REGISTER,  KHW_TYPE_REGISTER, KHW_TYPE_PREDICATE,
                                                     KHW_TYPE_PREDICATE};
    form_cleared(&form);
    form.high = 0x000fc80003f05100ULL;
    form.anchor = (unsigned int)LADDER_APART;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.wide = (unsigned int)WIDE_RELATION_COUNT;
    form.runs = 7u;
    for (unsigned int run = 0u; run < 7u; run += 1u)
    {
        form.first[run] = s_predicate_first[run];
        form.last[run] = s_predicate_last[run];
        form.place[run] = s_predicate_place[run];
        form.type[run] = s_predicate_type[run];
    }
    khw_register_runs_whole(&form);
    check_that((form.runs == 7u) && (form.first[2] == 24u) && (form.last[2] == 31u) && (form.place[2] == 0u) &&
                   (form.first[3] == 32u) && (form.last[3] == 39u) && (form.place[3] == 1u) && (form.first[0] == 12u) &&
                   (form.last[1] == 15u) && (form.first[4] == 75u) && (form.place[5] == 2u) && (form.first[6] == 87u),
               "ladder: the register runs of a predicate form go whole to their fields, and the other runs stay");
}

// A working set of four forms: turned with no run, turned with a run, discovered, and classified with no run. The list
// of the turns pass takes the first only, after the forms that it holds
static void runless_checked(void)
{
    static KhwAnswered *s_runless[KHW_FORMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 5u * sizeof(s_named[0]), .val = 0);
    s_named[0].phase = KHW_PHASE_TURNED;
    s_named[1].phase = KHW_PHASE_TURNED;
    s_named[1].runs = 1u;
    s_named[2].phase = KHW_PHASE_DISCOVERED;
    s_named[3].phase = KHW_PHASE_CLASSIFIED;
    // a turned load that holds the address from the listing alone, and no run that the turns read
    s_named[4].phase = KHW_PHASE_TURNED;
    s_named[4].frame = (unsigned int)FRAME_LOAD;
    s_named[4].runs = 1u;
    s_named[4].first[0] = 24u;
    s_named[4].last[0] = 31u;
    s_named[4].type[0] = KHW_TYPE_ADDRESS;
    s_names = 5u;
    s_runless[0] = &s_named[2];
    check_that((khw_forms_runless(s_named, s_names, s_runless, 1u) == 3u) && (s_runless[0] == &s_named[2]) &&
                   (s_runless[1] == &s_named[0]) && (s_runless[2] == &s_named[4]),
               "runless: a turned form with no run that the turns read goes in after the list, and no other");
    s_names = 0u;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = 5u * sizeof(s_named[0]), .val = 0);
}

// Two questions over the cases of the union, the low word and the high word of the answer. Where `relation` is a wide
// relation, the host's 64-bit answer of it answers each case. Else each question answers the word that the kernel
// loaded into the register of its half, as a form that writes no register leaves it
static void wide_answered(RunQuestion *low, RunQuestion *high, unsigned int relation)
{
    RunQuestion *const question[2] = {low, high};
    for (unsigned int half = 0u; half < 2u; half += 1u)
    {
        unsigned int (*const word)[RUN_IN_WORDS] = question[half]->word;
        unsigned long long *const answered = question[half]->answered;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = question[half], .bytes = sizeof(*question[half]), .val = 0);
        question[half]->word = word;
        question[half]->answered = answered;
        question[half]->outcome = RUN_ANSWERED;
        question[half]->cases = khw_union_cases();
        for (unsigned int place = 0u; place < khw_union_cases(); place += 1u)
        {
            question[half]->word[place][0] = khw_union_word()[place][0];
            question[half]->word[place][1] = khw_union_word()[place][1];
            unsigned long long host = 0ULL;
            question[half]->answered[place] = wide_answer(relation, question[half]->word[place], 0ULL, &host)
                                                  ? (unsigned long long)wide_half(host, half)
                                                  : (unsigned long long)khw_union_word()[place][half];
        }
    }
}

// the wide read, the name of a wide form and its working-set line read back
static void wide_checked(void)
{
    static unsigned int s_low_word[GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_low_answered[GATE_CASES];
    static unsigned int s_high_word[GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_high_answered[GATE_CASES];
    static RunQuestion s_low;
    static RunQuestion s_high;
    s_low.word = s_low_word;
    s_low.answered = s_low_answered;
    s_high.word = s_high_word;
    s_high.answered = s_high_answered;
    KhwAnswered form;
    wide_answered(&s_low, &s_high, WIDE_PRODUCT_ADD);
    form_cleared(&form);
    check_that(khw_wide_of(&s_low, &s_high, &form) && (form.wide == WIDE_PRODUCT_ADD) &&
                   (form.anchor == (unsigned int)LADDER_ANCHOR_COUNT) &&
                   (form.frame == (unsigned int)FRAME_RELATION_COUNT),
               "wide: the halves of the product added to the pair read as product_add");
    wide_answered(&s_low, &s_high, WIDE_PRODUCT);
    form_cleared(&form);
    check_that(khw_wide_of(&s_low, &s_high, &form) && (form.wide == WIDE_PRODUCT),
               "wide: the halves of the product read as product");
    wide_answered(&s_low, &s_high, WIDE_RELATION_COUNT);
    form_cleared(&form);
    check_that(!khw_wide_of(&s_low, &s_high, &form), "wide: questions that leave the loaded words read none");
    wide_answered(&s_low, &s_high, WIDE_PRODUCT_ADD);
    s_high.outcome = RUN_ILLEGAL;
    form_cleared(&form);
    check_that(!khw_wide_of(&s_low, &s_high, &form), "wide: a refused half reads none");

    form_cleared(&form);
    form.anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.wide = WIDE_PRODUCT_ADD;
    char named[64];
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = khw_relation_named(&form, 1, named, sizeof(named)),
                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "wide.product_add", .ci = EMBED_FALSE),
               "wide: a wide form has the name wide.<relation>");
    form_cleared(&form);
    form.anchor = (unsigned int)LADDER_ADD;
    form.frame = (unsigned int)FRAME_RELATION_COUNT;
    form.wide = WIDE_RELATION_COUNT;
    check_that(EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = khw_relation_named(&form, 1, named, sizeof(named)),
                          .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = "ladder.add", .ci = EMBED_FALSE),
               "wide: a ladder form keeps the name ladder.<anchor>");
    KhwAnswered read;
    check_that(
        khw_form_line_answered("1 0 wide.product_add 0 0 0x00000006060672a5 0x000fe400078e0006 1 16 23 2", &read) &&
            (read.wide == WIDE_PRODUCT_ADD) && (read.anchor == (unsigned int)LADDER_ANCHOR_COUNT) &&
            (read.frame == (unsigned int)FRAME_RELATION_COUNT) && (read.phase == KHW_PHASE_TURNED) &&
            (read.low == 0x00000006060672a5ULL) && (read.runs == 1u),
        "wide: a working-set line of a wide form reads back as that form");
    check_that(khw_form_line_answered("1 0 ladder.add 0 0 0x0000000700077210 0x004fca0007ffe0ff 1 18 18 2", &read) &&
                   (read.wide == WIDE_RELATION_COUNT) && (read.anchor == (unsigned int)LADDER_ADD),
               "wide: a working-set line of a ladder form reads no wide relation");
}

// Two questions over the wide cases of the union, the low word and the high word of the record, launched with the cases
// at `address`. Where `relation` is a relation of the frame in two words, each record is the host's (wide_recorded).
// Else each record holds the word that the kernel loaded into the register of its half, as nothing leaves it
static void wide_frame_answered(RunQuestion *low, RunQuestion *high, unsigned int relation, unsigned long long address)
{
    RunQuestion *const question[2] = {low, high};
    for (unsigned int half = 0u; half < 2u; half += 1u)
    {
        unsigned int (*const word)[RUN_IN_WORDS] = question[half]->word;
        unsigned long long *const answered = question[half]->answered;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = question[half], .bytes = sizeof(*question[half]), .val = 0);
        question[half]->word = word;
        question[half]->answered = answered;
        question[half]->outcome = RUN_ANSWERED;
        question[half]->cases = khw_union_cases();
        question[half]->cases_address = address;
        for (unsigned int place = 0u; place < khw_union_cases(); place += 1u)
        {
            EMBED_CALL(memor.set, MemoriaCfg, .dst = question[half]->word[place],
                       .bytes = sizeof(question[half]->word[place]), .val = 0);
            question[half]->word[place][0] = khw_union_word()[place][0];
            question[half]->word[place][1] = khw_union_word()[place][1];
            wide_case_words(question[half]->word[place]);
            unsigned long long host = 0ULL;
            question[half]->answered[place] =
                (wide_frame(relation) && wide_answer(relation, question[half]->word[place], address, &host))
                    ? wide_recorded(relation, question[half]->word[place], host, half)
                    : (unsigned long long)khw_union_word()[place][half];
        }
    }
}

// The wide frame read: the load, the store and the parameter read apart from nothing. A candidate that answers as
// nothing does, a refused half, a product and a parameter at another address read none. The wide read of the products
// reads no relation of the frame
static void wide_frame_checked(void)
{
    static unsigned int s_word[4][GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_answered[4][GATE_CASES];
    static RunQuestion s_question[4];
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_question[at].word = s_word[at];
        s_question[at].answered = s_answered[at];
    }
    RunQuestion *const low = &s_question[0];
    RunQuestion *const high = &s_question[1];
    RunQuestion *const nothing_low = &s_question[2];
    RunQuestion *const nothing_high = &s_question[3];
    const unsigned long long address = 0x00007f0012345600ULL;
    wide_frame_answered(nothing_low, nothing_high, WIDE_RELATION_COUNT, address);
    static const char *const s_read_what[3] = {"wide frame: the load of the case's words 2 and 3 reads as load",
                                               "wide frame: the store of the case's pair reads as store",
                                               "wide frame: the address of the cases reads as parameter"};
    for (unsigned int relation = WIDE_LOAD; relation <= WIDE_PARAMETER; relation += 1u)
    {
        KhwAnswered form;
        form_cleared(&form);
        wide_frame_answered(low, high, relation, address);
        check_that(khw_wide_frame_of(low, high, nothing_low, nothing_high, &form) && (form.wide == relation) &&
                       (form.anchor == (unsigned int)LADDER_ANCHOR_COUNT) &&
                       (form.frame == (unsigned int)FRAME_RELATION_COUNT),
                   s_read_what[relation - WIDE_LOAD]);
        form_cleared(&form);
        check_that(!khw_wide_of(low, high, &form), "wide frame: the wide read of the products reads no frame relation");
    }
    KhwAnswered form;
    wide_frame_answered(low, high, WIDE_RELATION_COUNT, address);
    form_cleared(&form);
    check_that(!khw_wide_frame_of(low, high, nothing_low, nothing_high, &form),
               "wide frame: questions that answer as nothing does read none");
    wide_frame_answered(low, high, WIDE_LOAD, address);
    high->outcome = RUN_ILLEGAL;
    form_cleared(&form);
    check_that(!khw_wide_frame_of(low, high, nothing_low, nothing_high, &form),
               "wide frame: a refused half reads none");
    wide_frame_answered(low, high, WIDE_PARAMETER, address);
    low->cases_address = address + 0x100ULL;
    high->cases_address = address + 0x100ULL;
    form_cleared(&form);
    check_that(!khw_wide_frame_of(low, high, nothing_low, nothing_high, &form),
               "wide frame: an address that is not the cases' address of the question reads none");
    for (unsigned int half = 0u; half < 2u; half += 1u)
    {
        RunQuestion *const question = (half == 0u) ? low : high;
        question->outcome = RUN_ANSWERED;
        question->cases_address = address;
        for (unsigned int place = 0u; place < khw_union_cases(); place += 1u)
        {
            unsigned long long host = 0ULL;
            (void)wide_answer(WIDE_PRODUCT_ADD, question->word[place], 0ULL, &host);
            question->answered[place] = (unsigned long long)wide_half(host, half);
        }
    }
    form_cleared(&form);
    check_that(!khw_wide_frame_of(low, high, nothing_low, nothing_high, &form),
               "wide frame: the halves of a product read no frame relation");
}

// The wide variants of an IMAD.WIDE seed, over the runs of the probe form. The answer is at bit 18, the first word at
// 24 to 31 and the second word at 32 to 39. The register fields are those of the destination and of the two sources.
// The third source is at 64 to 71
static void seeded_checked(void)
{
    KhwAnswered kernel;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &kernel, .bytes = sizeof(kernel), .val = 0);
    kernel.runs = 3u;
    kernel.first[0] = 18u;
    kernel.last[0] = 18u;
    kernel.place[0] = 2u;
    kernel.first[1] = 24u;
    kernel.last[1] = 31u;
    kernel.place[1] = 0u;
    kernel.first[2] = 32u;
    kernel.last[2] = 39u;
    kernel.place[2] = 1u;
    static const unsigned int s_first[4] = {16u, 24u, 32u, 64u};
    static const unsigned int s_last[4] = {23u, 31u, 39u, 71u};
    unsigned long long low[KHW_WIDE_VARIANTS];
    unsigned long long high[KHW_WIDE_VARIANTS];
    const unsigned long long seed_low = 0x0000000302047225ULL;
    const unsigned long long seed_high = 0x000fe200078e0005ULL;
    const unsigned int variants = khw_wide_seeded(&kernel, s_first, s_last, 4u, seed_low, seed_high, 255u, low, high);
    check_that(variants == 3u, "seeded: a wide seed of one open field has three variants");
    int registers = (variants == 3u);
    for (unsigned int at = 0u; registers && (at < variants); at += 1u)
    {
        registers = (khw_run_read(low[at], high[at], 16u, 23u) == WIDE_LOW_REGISTER) &&
                    (khw_run_read(low[at], high[at], 24u, 31u) == WIDE_LOW_REGISTER) &&
                    (khw_run_read(low[at], high[at], 32u, 39u) == WIDE_HIGH_REGISTER) &&
                    ((low[at] & 0xffffULL) == (seed_low & 0xffffULL));
    }
    check_that(registers, "seeded: each variant writes the low register and reads the low and the high registers");
    check_that((variants == 3u) && (khw_run_read(low[0], high[0], 64u, 71u) == 5u) &&
                   (khw_run_read(low[1], high[1], 64u, 71u) == 255u) &&
                   (khw_run_read(low[2], high[2], 64u, 71u) == WIDE_LOW_REGISTER),
               "seeded: the open field keeps the seed's register, then the zero register, then the pair");
    check_that(khw_wide_seeded(&kernel, s_first, s_last, 4u, seed_low, seed_high, KHW_FIXED_NONE, low, high) == 2u,
               "seeded: where the part answered no zero register, the open field has no zero variant");
}

// A wide form of `relation` over the IMAD.WIDE seed, with its runs as the turns found them. The destination is at 16 to
// 23, and the two sources are at 24 to 31 and 32 to 39. The third source is at 64 to 71, and a modifier is at bit 72
static void wide_form_turned(KhwAnswered *form, unsigned int relation)
{
    static const unsigned int s_first[5] = {16u, 24u, 32u, 64u, 72u};
    static const unsigned int s_last[5] = {23u, 31u, 39u, 71u, 72u};
    form_cleared(form);
    form->low = 0x0000000706067225ULL;
    form->high = 0x000fe200078e0006ULL;
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = relation;
    form->phase = KHW_PHASE_TURNED;
    form->runs = 5u;
    for (unsigned int run = 0u; run < 5u; run += 1u)
    {
        form->first[run] = s_first[run];
        form->last[run] = s_last[run];
        form->place[run] = KHW_PLACE_NONE;
    }
}

// the answer of a question that the vendor's reader refuses. The gate holds it from the part
#define WIDE_GATED 0xffffffffffffffffULL

// The questions of the register pass of a wide form, three for each of its four register fields, pooled over the turn
// case. Each field answers `answered` with the low register of the pair, the high register, then the zero register. A
// question that answers WIDE_GATED reads RUN_GATED
static unsigned int wide_settings_answered(const KhwStaged *stage, const unsigned long long answered[4][3])
{
    khw_round_emptied();
    const unsigned int at = s_pooled;
    for (unsigned int field = 0u; field < 4u; field += 1u)
    {
        for (unsigned int setting = 0u; setting < 3u; setting += 1u)
        {
            const unsigned int pooled = khw_pooled(KHW_PLACES, 0ULL, 0ULL, stage->word, 1u);
            s_pool[pooled].outcome = (answered[field][setting] == WIDE_GATED) ? RUN_GATED : RUN_ANSWERED;
            s_pool[pooled].answered[0] = answered[field][setting];
        }
    }
    return at;
}

// The turn case, the settings and the register read of a wide form, over the fields of the part's .ksc. The part's
// answers are those of the host where a field reads the register of the setting. The vendor refuses the high register
// in the destination and in the third source, which each hold a pair. The destination at the zero register leaves the
// first word in the low one. The run at bit 72 lies in no register field, and takes no question
static void wide_registers_checked(void)
{
    KhwAnswered form;
    KhwStaged stage;
    wide_form_turned(&form, WIDE_PRODUCT_ADD);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
    const unsigned int turn[WIDE_CASE_WORDS] = {WIDE_TURN_FIRST, WIDE_TURN_SECOND, 0u, 0u};
    unsigned long long host = 0ULL;
    (void)wide_answer(WIDE_PRODUCT_ADD, turn, 0ULL, &host);
    check_that(khw_turning_case(&form, &stage) && (stage.word[0][0] == WIDE_TURN_FIRST) &&
                   (stage.word[0][1] == WIDE_TURN_SECOND) && (stage.count == 1u) && (stage.read_at == 0u) &&
                   (stage.expected == wide_half(host, WIDE_LOW)),
               "registers: the turn case of a wide form is its turn words, read in the low word");
    const unsigned int zero = khw_fixed_register("zero");
    unsigned int settings[KHW_SETTINGS];
    check_that((zero != KHW_FIXED_NONE) && (khw_run_settings(&form, 0u, 0u, settings) == 3u) &&
                   (settings[0] == WIDE_LOW_REGISTER) && (settings[1] == WIDE_HIGH_REGISTER) && (settings[2] == zero) &&
                   (khw_run_settings(&form, 1u, 0u, settings) == 0u),
               "registers: each field of a wide form takes the pair's two registers and the zero register, first "
               "stage alone");
    unsigned int field_first[KHW_RUNS];
    unsigned int field_bits[KHW_RUNS];
    check_that((khw_register_fields(&form, field_first, field_bits) == 4u) && (field_first[0] == 16u) &&
                   (field_first[1] == 24u) && (field_first[2] == 32u) && (field_first[3] == 64u) &&
                   (field_bits[0] == 8u) && (field_bits[3] == 8u),
               "registers: a wide form's register fields hold its runs and a register of the seed, the byte none");
    for (unsigned int relation = 0u; relation < WIDE_RELATION_COUNT; relation += 1u)
    {
        // a relation of the frame takes the fields of the frame, and the register pass of the pair does not read it
        if (wide_frame(relation))
        {
            continue;
        }
        wide_form_turned(&form, relation);
        (void)khw_turning_case(&form, &stage);
        unsigned long long first_twice = 0ULL;
        unsigned long long second_twice = 0ULL;
        unsigned long long first_zero = 0ULL;
        unsigned long long second_zero = 0ULL;
        unsigned long long product = 0ULL;
        (void)wide_read_as(relation, turn, turn[1], turn[1], &first_twice);
        (void)wide_read_as(relation, turn, turn[0], turn[0], &second_twice);
        (void)wide_read_as(relation, turn, 0u, turn[1], &first_zero);
        (void)wide_read_as(relation, turn, turn[0], 0u, &second_zero);
        (void)wide_read_as(WIDE_PRODUCT, turn, turn[0], turn[1], &product);
        const unsigned long long expected = stage.expected;
        // The third source of the product reads the zero register as the seed has it. At the low register, it adds
        // the pair that the host does not add. The third source of product_add at the zero register adds nothing
        const int product_add = (relation == WIDE_PRODUCT_ADD);
        const unsigned long long third[3] = {product_add ? expected : (expected + turn[0]), WIDE_GATED,
                                             product_add ? wide_half(product, WIDE_LOW) : expected};
        const unsigned long long answered[4][3] = {
            {expected, WIDE_GATED, turn[0]},
            {expected, wide_half(first_twice, WIDE_LOW), wide_half(first_zero, WIDE_LOW)},
            {wide_half(second_twice, WIDE_LOW), expected, wide_half(second_zero, WIDE_LOW)},
            {third[0], third[1], third[2]}};
        khw_wide_registers_read(&form, &s_pool[wide_settings_answered(&stage, answered)], &stage);
        check_that((form.phase == KHW_PHASE_CLASSIFIED) && (form.runs == 4u) && (form.place[0] == WIDE_PLACE_ANSWER) &&
                       (form.first[0] == 16u) && (form.last[0] == 23u) && (form.place[1] == WIDE_PLACE_FIRST) &&
                       (form.place[2] == WIDE_PLACE_SECOND) &&
                       (form.place[3] == (product_add ? WIDE_PLACE_ADDED : KHW_PLACE_NONE)) && (form.first[3] == 64u) &&
                       (form.last[3] == 71u) && (form.type[3] == KHW_TYPE_REGISTER),
                   product_add ? "registers: product_add reads its answer, its two words and the pair that it adds"
                               : "registers: product reads its answer and its two words, the third source no place");
    }
    wide_form_turned(&form, WIDE_PRODUCT);
    (void)khw_turning_case(&form, &stage);
    const unsigned long long none[4][3] = {
        {1ULL, 2ULL, 3ULL}, {4ULL, 5ULL, 6ULL}, {7ULL, 8ULL, 9ULL}, {10ULL, 11ULL, 12ULL}};
    khw_wide_registers_read(&form, &s_pool[wide_settings_answered(&stage, none)], &stage);
    check_that((form.phase == KHW_PHASE_VOID) && (form.runs == 4u),
               "registers: a wide form with no run at a place of its tuple reads void, its operands kept");
    khw_round_emptied();
}

// The wide frame seeds of three seeds of nvcc's listing, over the frame forms of the part's .khw that the pass keeps.
// `LDG.E.64 R6, [R8.64]` takes the address and the run past the offset of the kept load. Then its destination goes to
// R6 and its offset to word 2. `STG.E.64 [R2.64], R4` takes the address of the kept store, and stores R6 at offset 0.
// `IMAD.WIDE R2, R3, R4, R2` has the key of no frame form
static void wide_frame_seeded_checked(void)
{
    unsigned long long low = 0x0000000408067981ULL;
    unsigned long long high = 0x000ea2000c1e1b00ULL;
    unsigned int relation = WIDE_RELATION_COUNT;
    check_that(khw_wide_frame_seeded(&low, &high, &relation) && (relation == WIDE_LOAD) &&
                   (low == 0x0000080402067981ULL) && (high == 0x000ea2000c1e1b00ULL),
               "seeded frame: the wide load reads through the kept address at word 2, into R6");
    low = 0x0000000402007986ULL;
    high = 0x000fe2000c101b24ULL;
    relation = WIDE_RELATION_COUNT;
    check_that(khw_wide_frame_seeded(&low, &high, &relation) && (relation == WIDE_STORE) &&
                   (low == 0x0000000604007986ULL) && (high == 0x000fe2000c101b24ULL),
               "seeded frame: the wide store stores R6 through the kept address at offset 0");
    low = 0x0000000302047225ULL;
    high = 0x000fe200078e0005ULL;
    relation = WIDE_RELATION_COUNT;
    check_that(!khw_wide_frame_seeded(&low, &high, &relation) && (relation == WIDE_RELATION_COUNT) &&
                   (low == 0x0000000302047225ULL) && (high == 0x000fe200078e0005ULL),
               "seeded frame: a seed of the key of no frame form stays as it was");
}

// The words after the two words of four seed lines. The vendor's LDC.64 seed carries the mark. A load of the listing
// carries its runs, and a bare seed carries nothing. The word TT is no mark
static void table_marked_checked(void)
{
    check_that(khw_seed_table_marked(" T"), "table: the seed of the instruction set carries the mark");
    check_that(!khw_seed_table_marked(" L 24 8 40 24 00000000ffff0000 0000000000000000"),
               "table: a load of the listing carries no mark");
    check_that(!khw_seed_table_marked(""), "table: a bare seed carries no mark");
    check_that(!khw_seed_table_marked(" TT"), "table: another word is no mark");
}

// A wide frame form of `relation` at `low` and `high`, with the runs `first` to `last` as the turns found them, `runs`
// of them
static void wide_frame_form_turned(KhwAnswered *form, unsigned int relation, unsigned long long low,
                                   unsigned long long high, const unsigned int *first, const unsigned int *last,
                                   unsigned int runs)
{
    form_cleared(form);
    form->low = low;
    form->high = high;
    form->anchor = (unsigned int)LADDER_ANCHOR_COUNT;
    form->frame = (unsigned int)FRAME_RELATION_COUNT;
    form->wide = relation;
    form->phase = KHW_PHASE_TURNED;
    form->runs = runs;
    for (unsigned int run = 0u; run < runs; run += 1u)
    {
        form->first[run] = first[run];
        form->last[run] = last[run];
        form->place[run] = KHW_PLACE_NONE;
        form->type[run] = KHW_TYPE_REGISTER;
    }
}

// The questions of the second stage of a wide frame form, two for each of its `count` runs with settings, pooled over
// the turn case of `stage`. Each question answers its entry of `answered`, launched with the cases at `address`
static unsigned int wide_frame_stage_answered(const KhwStaged *stage, unsigned int count,
                                              const unsigned long long answered[][2], unsigned long long address)
{
    khw_round_emptied();
    const unsigned int at = s_pooled;
    for (unsigned int run = 0u; run < count; run += 1u)
    {
        for (unsigned int setting = 0u; setting < 2u; setting += 1u)
        {
            const unsigned int pooled = khw_pooled(KHW_PLACES, 0ULL, 0ULL, stage->word, 1u);
            s_pool[pooled].outcome = RUN_ANSWERED;
            s_pool[pooled].cases_address = address;
            s_pool[pooled].answered[0] = answered[run][setting];
        }
    }
    return at;
}

// The fields of a wide load, a wide store and a wide parameter over the frame forms of the part's .khw that the pass
// keeps. The load is `LDG.E.64 R6, [R2.64+0x8]` as the wide frame round seeds it, and the store is
// `STG.E.64 [R4.64], R6`. The parameter is `LDC.64 R6, c[0x0][0x160]`
static void wide_frame_fields_checked(void)
{
    const unsigned long long address = 0x00007f0012345600ULL;
    const unsigned int turn[WIDE_CASE_WORDS] = {WIDE_TURN_FIRST, WIDE_TURN_SECOND, ~WIDE_TURN_SECOND, ~WIDE_TURN_FIRST};
    const unsigned long long load_expected = (unsigned long long)turn[2];
    const unsigned long long store_expected = wide_pair(turn);
    const unsigned long long parameter_expected = address & 0xffffffffULL;
    unsigned long long kept_low = 0ULL;
    unsigned long long kept_high = 0ULL;
    unsigned int kept_first[KHW_RUNS];
    unsigned int kept_last[KHW_RUNS];
    unsigned int kept_place[KHW_RUNS];
    unsigned int kept_type[KHW_RUNS];
    const unsigned int kept =
        khw_frame_runs_kept("frame.store", &kept_low, &kept_high, kept_first, kept_last, kept_place, kept_type);
    int typed = (kept != 0u);
    for (unsigned int run = 0u; run < kept; run += 1u)
    {
        typed = typed && (kept_type[run] == ((kept_first[run] == 24u) ? KHW_TYPE_ADDRESS : KHW_TYPE_REGISTER));
    }
    check_that(typed, "wide fields: the run of the address operand of the kept store is typed an address");

    // the turn case and the answer that each question expects
    KhwAnswered form;
    KhwStaged stage;
    static const unsigned int s_load_first[4] = {16u, 25u, 43u, 72u};
    static const unsigned int s_load_last[4] = {23u, 27u, 45u, 72u};
    wide_frame_form_turned(&form, WIDE_LOAD, 0x0000080402067981ULL, 0x000ea2000c1e1b00ULL, s_load_first, s_load_last,
                           4u);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stage, .bytes = sizeof(stage), .val = 0);
    check_that(khw_turning_case(&form, &stage) && (stage.word[0][0] == WIDE_TURN_FIRST) &&
                   (stage.word[0][1] == WIDE_TURN_SECOND) && (stage.count == 1u) && (stage.read_at == 0u) &&
                   (stage.expected == load_expected),
               "wide fields: the turn case of a wide load reads word 2 of the turn words in the low word");
    RunQuestion asked;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &asked, .bytes = sizeof(asked), .val = 0);
    asked.cases_address = address;
    KhwAnswered store_form = form;
    store_form.wide = WIDE_STORE;
    KhwStaged store_stage = stage;
    store_stage.form = &store_form;
    KhwAnswered parameter_form = form;
    parameter_form.wide = WIDE_PARAMETER;
    KhwStaged parameter_stage = stage;
    parameter_stage.form = &parameter_form;
    check_that((khw_stage_expected(&stage, &asked) == load_expected) &&
                   (khw_stage_expected(&store_stage, &asked) == store_expected) &&
                   (khw_stage_expected(&parameter_stage, &asked) == parameter_expected),
               "wide fields: each question expects the host's record of the low word at its own cases' address");

    // the address from the kept load, and the settings of the second stage
    check_that(khw_wide_address_read(&form) && (form.runs == 4u) && (form.first[1] == 24u) && (form.last[1] == 31u) &&
                   (form.place[1] == wide_frame_place_address(WIDE_LOAD)) && (form.type[1] == KHW_TYPE_ADDRESS) &&
                   (form.first[0] == 16u) && (form.first[2] == 43u),
               "wide fields: the address of a wide load is the field of the address operand of the kept load");
    unsigned int settings[KHW_SETTINGS];
    check_that((khw_run_settings(&form, 0u, 0u, settings) == 0u) && (khw_run_settings(&form, 1u, 1u, settings) == 0u),
               "wide fields: no run of a wide frame form takes a setting in the first stage, nor its address");
    // the offset run from bit 43 counts units of 8 bytes, and the seed reads at offset 8, one unit
    check_that((khw_run_settings(&form, 1u, 2u, settings) == 2u) && (settings[0] == 1u) &&
                   (settings[1] == (1u + WIDE_OFFSET_STEP)),
               "wide fields: an offset run takes its own value and the value one step past it");
    check_that((khw_run_settings(&form, 1u, 0u, settings) == 2u) && (settings[0] == WIDE_LOW_REGISTER) &&
                   (settings[1] == khw_fixed_register("zero")),
               "wide fields: the register field of the pair takes the low register of the pair and the zero register");

    // the load: the destination, the offset, and a modifier that answers one word with both settings
    const unsigned long long load_answered[3][2] = {
        {load_expected, turn[0]}, {load_expected, 0ULL}, {load_expected, load_expected}};
    khw_wide_frame_registers_read(&form,
                                  &s_pool[wide_frame_stage_answered(&stage, 3u, load_answered, address)], &stage);
    check_that((form.phase == KHW_PHASE_CLASSIFIED) && (form.runs == 3u) &&
                   (form.place[0] == wide_frame_place_destination(WIDE_LOAD)) && (form.type[0] == KHW_TYPE_REGISTER) &&
                   (form.place[1] == wide_frame_place_address(WIDE_LOAD)) &&
                   (form.place[2] == wide_frame_place_offset(WIDE_LOAD)) && (form.type[2] == KHW_TYPE_IMMEDIATE),
               "wide fields: a wide load reads its destination, its address and its offset");

    // the store: the address from the kept store, the register that it stores and the offset
    static const unsigned int s_store_first[3] = {26u, 32u, 43u};
    static const unsigned int s_store_last[3] = {27u, 39u, 51u};
    wide_frame_form_turned(&store_form, WIDE_STORE, 0x0000000604007986ULL, 0x000fe2000c101b24ULL, s_store_first,
                           s_store_last, 3u);
    (void)khw_turning_case(&store_form, &store_stage);
    const int store_addressed = khw_wide_address_read(&store_form) && (store_form.runs == 3u) &&
                                (store_form.first[0] == 24u) &&
                                (store_form.place[0] == wide_frame_place_address(WIDE_STORE));
    const unsigned long long store_answered[2][2] = {{store_expected, turn[0]}, {store_expected, turn[0]}};
    khw_wide_frame_registers_read(&store_form,
                                  &s_pool[wide_frame_stage_answered(&store_stage, 2u, store_answered, address)],
                                  &store_stage);
    check_that(store_addressed && (store_form.phase == KHW_PHASE_CLASSIFIED) && (store_form.runs == 3u) &&
                   (store_form.place[1] == wide_frame_place_register(WIDE_STORE)) &&
                   (store_form.place[2] == wide_frame_place_offset(WIDE_STORE)),
               "wide fields: a wide store reads its address, the register that it stores and its offset");

    // the store as the turns found it on the part. Its runs are the guard and the bit that negates it. Then come part
    // of the address, part of the register that it stores, one bit of the offset and one bit of the byte field
    static const unsigned int s_turned_first[6] = {12u, 15u, 26u, 33u, 43u, 75u};
    static const unsigned int s_turned_last[6] = {14u, 15u, 27u, 34u, 43u, 75u};
    wide_frame_form_turned(&store_form, WIDE_STORE, 0x0000000604007986ULL, 0x000fe2000c101b24ULL, s_turned_first,
                           s_turned_last, 6u);
    (void)khw_turning_case(&store_form, &store_stage);
    const int turned_fielded = khw_wide_address_read(&store_form) && khw_wide_frame_fields_read(&store_form) &&
                               (store_form.runs == 6u) && (store_form.first[3] == 32u) && (store_form.last[3] == 39u);
    check_that(turned_fielded, "wide fields: a run in the register field of the pair widens to the whole field");
    check_that((khw_run_settings(&store_form, 1u, 0u, settings) == 0u) &&
                   (khw_run_settings(&store_form, 1u, 1u, settings) == 0u) &&
                   (khw_run_settings(&store_form, 1u, 5u, settings) == 0u) &&
                   (khw_run_settings(&store_form, 1u, 3u, settings) == 2u),
               "wide fields: the guard, the bit that negates it and the byte field take no setting");
    khw_wide_frame_registers_read(&store_form,
                                  &s_pool[wide_frame_stage_answered(&store_stage, 2u, store_answered, address)],
                                  &store_stage);
    check_that((store_form.phase == KHW_PHASE_CLASSIFIED) && (store_form.runs == 4u) && (store_form.first[0] == 12u) &&
                   (store_form.type[0] == KHW_TYPE_PREDICATE) && (store_form.place[0] == KHW_PLACE_NONE) &&
                   (store_form.first[1] == 24u) && (store_form.first[2] == 32u) &&
                   (store_form.place[2] == wide_frame_place_register(WIDE_STORE)) && (store_form.first[3] == 43u) &&
                   (store_form.place[3] == wide_frame_place_offset(WIDE_STORE)),
               "wide fields: the turned store reads the register that it stores, and the runs of no field leave it");

    // the parameter: no address, the destination at the cases' address of its question, and the offset in the bank
    static const unsigned int s_parameter_first[2] = {16u, 41u};
    static const unsigned int s_parameter_last[2] = {23u, 58u};
    wide_frame_form_turned(&parameter_form, WIDE_PARAMETER, 0x00005800ff067b82ULL, 0x000e660000000a00ULL,
                           s_parameter_first, s_parameter_last, 2u);
    (void)khw_turning_case(&parameter_form, &parameter_stage);
    const int parameter_unaddressed = !khw_wide_address_read(&parameter_form) && (parameter_form.runs == 2u);
    const unsigned long long parameter_answered[2][2] = {{parameter_expected, turn[0]}, {parameter_expected, 0ULL}};
    khw_wide_frame_registers_read(&parameter_form,
                                  &s_pool[wide_frame_stage_answered(&parameter_stage, 2u, parameter_answered, address)],
                                  &parameter_stage);
    check_that(parameter_unaddressed && (parameter_form.phase == KHW_PHASE_CLASSIFIED) &&
                   (parameter_form.place[0] == wide_frame_place_destination(WIDE_PARAMETER)) &&
                   (parameter_form.place[1] == wide_frame_place_offset(WIDE_PARAMETER)) &&
                   (parameter_form.type[1] == KHW_TYPE_CONSTANT),
               "wide fields: a wide parameter has no address, and reads its destination and its offset in the bank");
    wide_frame_form_turned(&parameter_form, WIDE_PARAMETER, 0x00005800ff067b82ULL, 0x000e660000000a00ULL,
                           s_parameter_first, s_parameter_last, 2u);
    khw_wide_frame_registers_read(
        &parameter_form,
        &s_pool[wide_frame_stage_answered(&parameter_stage, 2u, parameter_answered, address + 0x100ULL)],
        &parameter_stage);
    check_that(parameter_form.phase == KHW_PHASE_VOID,
               "wide fields: a parameter that answers the address of other cases reads void");

    // a load whose destination answers neither setting as the host does
    wide_frame_form_turned(&form, WIDE_LOAD, 0x0000080402067981ULL, 0x000ea2000c1e1b00ULL, s_load_first, s_load_last,
                           4u);
    (void)khw_wide_address_read(&form);
    const unsigned long long void_answered[3][2] = {{1ULL, 2ULL}, {load_expected, 0ULL}, {3ULL, 3ULL}};
    khw_wide_frame_registers_read(&form,
                                  &s_pool[wide_frame_stage_answered(&stage, 3u, void_answered, address)], &stage);
    check_that(form.phase == KHW_PHASE_VOID, "wide fields: a wide load with no destination reads void");

    // the cases of a question of a wide frame form, and of a product
    khw_round_emptied();
    const unsigned int frame_at = khw_staged_pooled(&stage, form.low, form.high);
    KhwAnswered product;
    KhwStaged product_stage;
    wide_form_turned(&product, WIDE_PRODUCT);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &product_stage, .bytes = sizeof(product_stage), .val = 0);
    (void)khw_turning_case(&product, &product_stage);
    const unsigned int product_at = khw_staged_pooled(&product_stage, product.low, product.high);
    check_that((s_pool[frame_at].word[0][2] == turn[2]) && (s_pool[frame_at].word[0][3] == turn[3]) &&
                   (s_pool[product_at].word[0][2] == 0u) && (s_pool[product_at].word[0][3] == 0u),
               "wide fields: a question of a wide frame form goes over the wide cases, and one of a product does not");
    khw_round_emptied();
}

// The address of a frame load and of a frame store from the listing. The listing names the address run, and the
// register field of the part's .ksc that holds it is the address, whole. A turned run inside it gives way. A form that
// holds its address takes no second one
static void frame_listed_checked(void)
{
    KhwAnswered load;
    form_cleared(&load);
    load.low = 0x0000000402077981ULL;
    load.high = 0x000ea8000c1e9900ULL;
    load.frame = (unsigned int)FRAME_LOAD;
    load.phase = KHW_PHASE_VOID;
    static const unsigned int s_load_first[4] = {16u, 25u, 42u, 64u};
    static const unsigned int s_load_last[4] = {16u, 27u, 44u, 66u};
    load.runs = 4u;
    for (unsigned int run = 0u; run < load.runs; run += 1u)
    {
        load.first[run] = s_load_first[run];
        load.last[run] = s_load_last[run];
        load.place[run] = KHW_PLACE_NONE;
        load.type[run] = KHW_TYPE_REGISTER;
    }
    check_that(!khw_frame_addressed(&load), "listed address: a load with no address run holds no address");
    check_that(khw_frame_address_listed(&load, 26u, 2u) && khw_frame_addressed(&load) && (load.runs == 4u) &&
                   (load.first[1] == 24u) && (load.last[1] == 31u) && (load.type[1] == KHW_TYPE_ADDRESS) &&
                   (load.place[1] == frame_place_address(FRAME_LOAD)) && (load.first[2] == 42u),
               "listed address: the register field that holds the listing's run is the address of a load, whole");
    unsigned int settings[KHW_SETTINGS];
    check_that(khw_run_settings(&load, 1u, 1u, settings) == 0u,
               "listed address: the address from the listing takes no setting");
    KhwAnswered again = load;
    check_that(!khw_frame_address_listed(&again, 32u, 8u) && (again.runs == 4u) && (again.first[2] == 42u),
               "listed address: a load that holds its address takes no second one");
    KhwAnswered store;
    form_cleared(&store);
    store.low = 0x0000040704007986ULL;
    store.high = 0x000fe8000c101904ULL;
    store.frame = (unsigned int)FRAME_STORE;
    check_that(khw_frame_address_listed(&store, 24u, 8u) && (store.runs == 1u) && (store.first[0] == 24u) &&
                   (store.last[0] == 31u) && (store.type[0] == KHW_TYPE_ADDRESS) && (store.place[0] == KHW_PLACE_NONE),
               "listed address: the address of a store is an operand with no place");
    KhwAnswered ladder;
    form_cleared(&ladder);
    ladder.frame = (unsigned int)FRAME_RELATION_COUNT;
    check_that(!khw_frame_address_listed(&ladder, 24u, 8u) && (ladder.runs == 0u),
               "listed address: a form of no frame load or store takes no address");
}

// The register fields of a frame form before the second stage. The load `LD.E R7, [R2.64], 0x0, R0` holds the guard,
// bits 16 and 18 of its destination, its address whole, the offset and bits 64 to 66 of the lane register. The
// destination and the lane register go whole to their fields. The address, the guard and the offset stay as they are
static void frame_fields_checked(void)
{
    static const unsigned int s_first[6] = {12u, 16u, 18u, 24u, 42u, 64u};
    static const unsigned int s_last[6] = {14u, 16u, 18u, 31u, 44u, 66u};
    static const unsigned int s_type[6] = {KHW_TYPE_REGISTER, KHW_TYPE_REGISTER, KHW_TYPE_REGISTER,
                                           KHW_TYPE_ADDRESS,  KHW_TYPE_REGISTER, KHW_TYPE_REGISTER};
    KhwAnswered load;
    form_cleared(&load);
    load.low = 0x0000000402077981ULL;
    load.high = 0x000ea8000c1e1900ULL;
    load.frame = (unsigned int)FRAME_LOAD;
    load.phase = KHW_PHASE_TURNED;
    load.runs = 6u;
    for (unsigned int run = 0u; run < load.runs; run += 1u)
    {
        load.first[run] = s_first[run];
        load.last[run] = s_last[run];
        load.place[run] = (s_type[run] == KHW_TYPE_ADDRESS) ? frame_place_address(FRAME_LOAD) : KHW_PLACE_NONE;
        load.type[run] = s_type[run];
    }
    check_that((khw_frame_fields_read(&load) == 2u) && (load.runs == 5u) && (load.first[0] == 12u) &&
                   (load.last[0] == 14u) && (load.first[1] == 16u) && (load.last[1] == 23u) &&
                   (load.type[1] == KHW_TYPE_REGISTER) && (load.place[1] == KHW_PLACE_NONE) && (load.first[2] == 24u) &&
                   (load.last[2] == 31u) && (load.type[2] == KHW_TYPE_ADDRESS) &&
                   (load.place[2] == frame_place_address(FRAME_LOAD)) && (load.first[3] == 42u) &&
                   (load.last[3] == 44u) && (load.first[4] == 64u) && (load.last[4] == 71u),
               "frame fields: the destination and the lane register of a frame load go whole to their fields");
    unsigned int settings[KHW_SETTINGS];
    check_that((khw_run_settings(&load, 1u, 1u, settings) == 2u) && (settings[0] == KHW_FIRST_REGISTER) &&
                   (settings[1] == KHW_SECOND_REGISTER) && (khw_run_settings(&load, 1u, 2u, settings) == 0u),
               "frame fields: a whole field takes the two registers, and the address takes no setting");
    KhwAnswered ladder;
    form_cleared(&ladder);
    ladder.frame = (unsigned int)FRAME_RELATION_COUNT;
    ladder.low = load.low;
    ladder.high = load.high;
    ladder.runs = 1u;
    ladder.first[0] = 18u;
    ladder.last[0] = 18u;
    check_that((khw_frame_fields_read(&ladder) == 0u) && (ladder.runs == 1u) && (ladder.last[0] == 18u),
               "frame fields: a form of no frame keeps its runs");
}

// The kernel that the arrangement reads: the first load at R0, the second at R7, the probe, the store of R7 and the
// exit. The loads and the store are the frame forms of the part's .khw. The call arranges it plain, then for each half
static void arranged_checked(void)
{
    static const unsigned long long s_text[5][2] = {{0x0000000402007981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000402077981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000700077210ULL, 0x004fca0007ffe0ffULL},
                                                    {0x0000040704007986ULL, 0x000fe8000c101904ULL},
                                                    {0x000000000000794dULL, 0x000fea0003800000ULL}};
    static unsigned char s_arranged[KHW_PLACES * KHW_INSTRUCTION];
    for (unsigned int place = 0u; place < 5u; place += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION],
                         .val = s_text[place][0], .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                         .val = s_text[place][1], .width = MMGR_ENDIAN_64);
    }
    s_kernel_places = 5u;
    s_probe_place = 2u;
    khw_wide_put(WIDE_NONE);
    khw_kernel_put(s_arranged);
    check_that(EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_arranged, .other = s_kernel_text,
                          .bytes = 5u * KHW_INSTRUCTION) == 0,
               "arranged: the plain kernel stays as it was");
    for (unsigned int half = WIDE_LOW; half <= WIDE_HIGH; half += 1u)
    {
        khw_wide_put(half);
        khw_kernel_put(s_arranged);
        const unsigned long long first_low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_arranged[0u], .width = MMGR_ENDIAN_64);
        const unsigned long long second_low =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_arranged[KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        const unsigned long long store_low = EMBED_CALL(
            parva_extremitas.rd, EndianCfg, .src = &s_arranged[3u * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
        check_that((khw_run_read(first_low, 0ULL, 16u, 23u) == WIDE_LOW_REGISTER) &&
                       (khw_run_read(second_low, 0ULL, 16u, 23u) == WIDE_HIGH_REGISTER),
                   "arranged: the first load writes the low register of the pair, and the second the high");
        check_that((khw_run_read(store_low, 0ULL, 32u, 39u) == wide_half_register(half)) &&
                       ((first_low & ~(0xffULL << 16u)) == (s_text[0][0] & ~(0xffULL << 16u))) &&
                       ((store_low & ~(0xffULL << 32u)) == (s_text[3][0] & ~(0xffULL << 32u))),
                   (half == WIDE_LOW) ? "arranged: the store of the low half stores the low register, no bit else"
                                      : "arranged: the store of the high half stores the high register, no bit else");
    }
    khw_wide_put(WIDE_NONE);
    // a question of a wide form pooled through its stage, then one of a ladder form
    KhwAnswered wide_form;
    KhwAnswered plain_form;
    KhwStaged wide_stage;
    KhwStaged plain_stage;
    wide_form_turned(&wide_form, WIDE_PRODUCT_ADD);
    form_cleared(&plain_form);
    plain_form.anchor = (unsigned int)LADDER_ADD;
    plain_form.frame = (unsigned int)FRAME_RELATION_COUNT;
    plain_form.wide = WIDE_RELATION_COUNT;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &wide_stage, .bytes = sizeof(wide_stage), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &plain_stage, .bytes = sizeof(plain_stage), .val = 0);
    (void)khw_turning_case(&wide_form, &wide_stage);
    (void)khw_turning_case(&plain_form, &plain_stage);
    khw_round_emptied();
    const unsigned int wide_at = khw_staged_pooled(&wide_stage, wide_form.low, wide_form.high);
    const unsigned int plain_at = khw_staged_pooled(&plain_stage, plain_form.low, plain_form.high);
    check_that(khw_run_read(EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                       .src = &s_pool[wide_at].code[3u * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64),
                            0ULL, 32u, 39u) == WIDE_LOW_REGISTER,
               "arranged: a question of a wide form reads the low word in the wide kernel");
    check_that(khw_run_read(EMBED_CALL(parva_extremitas.rd, EndianCfg,
                                       .src = &s_pool[plain_at].code[3u * KHW_INSTRUCTION], .width = MMGR_ENDIAN_64),
                            0ULL, 32u, 39u) == khw_run_read(s_text[3][0], 0ULL, 32u, 39u),
               "arranged: a question of a ladder form after it reads the plain kernel");
    khw_round_emptied();
    s_kernel_places = 0u;
    s_probe_place = 0u;
}

// The kernel arranged with the free register loaded, and the forms that it asks again. The kernel holds two loads, the
// probe, the store, the exit and one place after the exit. The bad form is the line of the part's .khw that reads R6
// and writes R6, and its text names no R6
static void free_checked(void)
{
    static const unsigned long long s_text[6][2] = {{0x0000000402007981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000402077981ULL, 0x000ea8000c1e9900ULL},
                                                    {0x0000000700077210ULL, 0x004fca0007ffe0ffULL},
                                                    {0x0000040704007986ULL, 0x000fe8000c101904ULL},
                                                    {0x000000000000794dULL, 0x000fea0003800000ULL},
                                                    {0x0000000000007918ULL, 0x000fc00000000000ULL}};
    static unsigned char s_arranged[KHW_PLACES * KHW_INSTRUCTION];
    static unsigned int s_free_word[GATE_CASES][RUN_IN_WORDS];
    static unsigned long long s_free_answered[GATE_CASES];
    static RunQuestion s_free;
    for (unsigned int place = 0u; place < 6u; place += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION],
                         .val = s_text[place][0], .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_kernel_text[place * KHW_INSTRUCTION] + 8u,
                         .val = s_text[place][1], .width = MMGR_ENDIAN_64);
    }
    s_probe_place = 2u;
    s_kernel_places = 5u;
    check_that(!khw_free_loaded(1) && (khw_free_placed(2u) == 2u),
               "free: a kernel with no place after its exit takes no free load");
    s_kernel_places = 6u;
    check_that(khw_free_loaded(1) && (khw_free_placed(2u) == 3u), "free: the probe goes one place on");
    khw_code_put(s_arranged, s_probe_place, s_text[2][0], s_text[2][1]);
    const unsigned long long free_low =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = &s_arranged[KHW_INSTRUCTION], .width = MMGR_ENDIAN_64);
    check_that((khw_run_read(free_low, 0ULL, 16u, 23u) == KHW_FREE_REGISTER) &&
                   ((free_low & ~(0xffULL << 16u)) == (s_text[0][0] & ~(0xffULL << 16u))),
               "free: the second place loads the first word into the free register, no bit else");
    check_that((EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_arranged, .other = s_kernel_text,
                           .bytes = KHW_INSTRUCTION) == 0) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_arranged[2u * KHW_INSTRUCTION],
                               .other = &s_kernel_text[KHW_INSTRUCTION], .bytes = KHW_INSTRUCTION) == 0) &&
                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &s_arranged[4u * KHW_INSTRUCTION],
                               .other = &s_kernel_text[3u * KHW_INSTRUCTION], .bytes = 2u * KHW_INSTRUCTION) == 0),
               "free: the loads, the store and the exit stay in their order, and the last place goes out");
    check_that(khw_free_loaded(0) && (khw_free_placed(2u) == 2u), "free: with no free load, the probe stays");

    s_free.word = s_free_word;
    s_free.answered = s_free_answered;
    const KhwCandidate at_max = {(unsigned int)LADDER_AT_MAX, 0, 0};
    question_answered(&s_free, &at_max);
    KhwAnswered held;
    form_cleared(&held);
    held.low = 0x0800000700067210ULL;
    held.high = 0x000fc8000791e106ULL;
    check_that(khw_relation_of(&s_free, &held, 1) && (held.anchor == (unsigned int)LADDER_AT_MAX) &&
                   khw_form_free_held(&held),
               "free: the carry form that reads R6 goes again with the register loaded");
    KhwAnswered other = held;
    other.low = 0x000000070007720cULL;
    other.high = 0x000fda0007f05670ULL;
    check_that(!khw_form_free_held(&other), "free: a compare that names its registers does not go again");
    check_that(!khw_free_apart(&s_free, &held), "free: the same answers keep the relation");
    question_answered(&s_free, NULL);
    check_that(khw_free_apart(&s_free, &held), "free: other answers take the relation");
    s_free.outcome = RUN_NO_CHANNEL;
    check_that(!khw_free_apart(&s_free, &held), "free: a question that did not reach the part shows nothing");
    s_kernel_places = 0u;
    s_probe_place = 0u;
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
    check_that(khw_union_cases() != 0u, "union: the union holds cases");
    window_checked();
    wide_cases_checked();
    untied_checked();
    runless_checked();
    wide_checked();
    wide_frame_checked();
    seeded_checked();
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
    check_that(khw_relation_settled(&form, plain_answered, &guarded, guarded_answered, 1) &&
                   (form.anchor == (unsigned int)LADDER_LESS) && (form.low == 0x000000070007720cULL) &&
                   (form.high == 0x000fc80003f02270ULL),
               "predicate: the guarded predicate relation and the encoding that it read replace the copy");

    question_answered(&s_plain, NULL);
    form_cleared(&form);
    (void)khw_relation_of(&s_plain, &form, 0);
    form_cleared(&guarded);
    const int guarded_none = khw_relation_of(&s_plain, &guarded, 1);
    check_that(!guarded_none, "copy: the second word on every case reads no predicate relation");
    check_that(khw_relation_settled(&form, 1, &guarded, guarded_none, 0) &&
                   (form.anchor == (unsigned int)LADDER_COPY) && form.swapped,
               "copy: where the guarded read answers none and the key writes no predicate, the copy stays");
    check_that(!khw_relation_settled(&form, 1, &guarded, guarded_none, 1) &&
                   (form.anchor == (unsigned int)LADDER_ANCHOR_COUNT),
               "copy: where the guarded read answers none and the key writes a predicate, no relation stays");

    form_cleared(&form);
    form_cleared(&guarded);
    check_that(!khw_relation_settled(&form, 0, &guarded, 0, 0), "none: where neither read answers, no relation stays");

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
        unsigned int not_place = 0u;
        for (unsigned int seed = 0u; seed < 6u; seed += 1u)
        {
            unsigned long long low = s_seed_low[seed];
            unsigned long long high = s_seed_high[seed];
            check_that((khw_predicates_listed(machine, machine_size, KHW_TURN_FIRST, &low, &high, &not_place) ==
                        s_listed[seed]) &&
                           (low == s_seed_low[seed]) && (high == s_listed_high[seed]),
                       s_listed_what[seed]);
        }
        check_that(not_place == KHW_NOT_NONE, "listed: a seed of a key that no form has names no not bit");
        unsigned long long low = s_seed_low[0];
        unsigned long long high = s_seed_high[0];
        check_that(!khw_predicates_kept(KHW_TURN_FIRST, &low, &high, &not_place) && (high == s_seed_high[0]),
                   "kept: before the pass keeps the machine file, the call lists no form");
        check_that(khw_machine_kept(argv[1]) && khw_predicates_kept(KHW_TURN_FIRST, &low, &high, &not_place) &&
                       (low == s_seed_low[0]) && (high == s_listed_high[0]),
                   "kept: the machine file that the pass keeps gives P0 and PT");
        // The forms of key 0x20c write a predicate at the place of their answer. No form has the key of the last seed
        check_that(khw_answer_predicate_kept(s_seed_low[0]) && !khw_answer_predicate_kept(s_seed_low[5]),
                   "kept: a key with a form that writes a predicate at its answer reads as one, and a key of no form "
                   "reads as none");
        // A run of a stored line that prints no operand reads back as the guard, a qualifier or a flag. It is never a
        // register operand
        {
            static const char s_load[] =
                "form LD.E register,address,immediate,register 0x0000000402077981 0x000ea8000c1e1900 "
                "8:12-14:-;8:15-15:-;0:16-23:2;1:24-31:0;2:42-44:1;3:64-71:-;8:73-75:-;8:78-80:- frame.load 0 "
                "LD.E R7, [R2.64], 0x0, R0";
            char ksc_path[1024];
            khw_path_beside(argv[1], ".ksc", ksc_path, sizeof(ksc_path));
            khw_part_fields_begun(ksc_path);
            KhwAnswered stored;
            check_that(khw_machine_form_answered(s_load, &stored) && (stored.type[0] == KHW_TYPE_PREDICATE) &&
                           (stored.type[1] == KHW_TYPE_REGISTER) && (stored.type[3] == KHW_TYPE_ADDRESS) &&
                           (stored.type[5] == KHW_TYPE_REGISTER) && (stored.type[6] == KHW_TYPE_QUALIFIER) &&
                           (stored.type[7] == KHW_TYPE_QUALIFIER),
                       "kept: the guard and the qualifiers of a stored load read back as such");
            check_that(khw_machine_form_answered("form EXIT none 0x000000000000794d 0x000fea0003800000 "
                                                 "8:12-15:0;8:87-90:0 frame.exit 0 EXIT",
                                                 &stored) &&
                           (stored.type[0] == KHW_TYPE_PREDICATE) && (stored.type[1] == KHW_TYPE_PREDICATE),
                       "kept: the guard of a stored exit reads back as a predicate");
            check_that(khw_machine_form_answered("form ISHF.U32 register,register,register 0x0000000700077219 "
                                                 "0x004fc40000001eff 0:16-23:2;1:24-31:0;2:32-39:1 ladder.down 0 "
                                                 "ISHF.U32 R7, R0, R7",
                                                 &stored) &&
                           (stored.signedness_queried != 0) && (stored.signed_read == 0),
                       "kept: a stored form with an unsigned name reads back as one whose sign the part answered");
            check_that(khw_machine_form_answered("form ISHF register,register,register 0x0000000700077219 "
                                                 "0x004fc40000000eff 0:16-23:2;1:24-31:0;2:32-39:1 ladder.up 0 "
                                                 "ISHF R7, R0, R7",
                                                 &stored) &&
                           (stored.signedness_queried == 0),
                       "kept: a stored form with no sign in its name reads back with none");
        }
        // a void form of the working set hides no kept form at its encoding, and a classified form does
        {
            static const unsigned long long s_number_low = 0x0000002000077802ULL;
            static const unsigned long long s_number_high = 0x000fe20000000f00ULL;
            s_names = 0u;
            const unsigned int every = khw_kept_forms_named();
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = (size_t)s_names * sizeof(s_named[0]), .val = 0);
            s_named[0].low = s_number_low;
            s_named[0].high = s_number_high;
            s_named[0].phase = KHW_PHASE_VOID;
            s_named[0].runs = 1u;
            s_names = 1u;
            check_that((khw_kept_forms_named() == every) &&
                           (khw_classified_form_at(s_named, s_names, s_number_low, s_number_high) != NULL),
                       "kept: a void form of the working set leaves the kept form at its encoding in the gate's file");
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = (size_t)s_names * sizeof(s_named[0]), .val = 0);
            s_named[0].low = s_number_low;
            s_named[0].high = s_number_high;
            s_named[0].phase = KHW_PHASE_CLASSIFIED;
            s_named[0].runs = 1u;
            s_names = 1u;
            check_that(khw_kept_forms_named() == (every - 1u),
                       "kept: a classified form of the working set takes the place of the kept form at its encoding");
            EMBED_CALL(memor.set, MemoriaCfg, .dst = s_named, .bytes = (size_t)s_names * sizeof(s_named[0]), .val = 0);
            s_names = 0u;
        }
        // A copy of key 0x20c leaves the working set. A copy of a key of no form and a zero of key 0x20c stay
        {
            KhwAnswered held[3];
            for (unsigned int at = 0u; at < 3u; at += 1u)
            {
                form_cleared(&held[at]);
                held[at].anchor = (unsigned int)LADDER_COPY;
                held[at].frame = (unsigned int)FRAME_RELATION_COUNT;
                held[at].wide = (unsigned int)WIDE_RELATION_COUNT;
            }
            held[1].low = s_seed_low[5];
            held[2].anchor = (unsigned int)LADDER_ZERO;
            check_that(
                (khw_forms_copies_let_go(held, 3u) == 2u) && (held[0].low == s_seed_low[5]) &&
                    (held[1].anchor == (unsigned int)LADDER_ZERO),
                "kept: a copy of a key that writes a predicate leaves the working set, and the rest stay in order");
        }
        // the fields of the instruction word from the part's .ksc beside its .khw
        const size_t stem = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = argv[1], .cap = PLATFORM_TEXT_TO_TERMINATOR);
        {
            char ksc_path[1024];
            VerbaLinea buffer_line = mmgr_line_over(ksc_path, sizeof(ksc_path));
            mmgr_line_put_max(&buffer_line, argv[1], (stem > 4u) ? (stem - 4u) : stem);
            mmgr_line_put(&buffer_line, ".ksc");
            (void)mmgr_line_finish(&buffer_line);
            khw_part_fields_begun(ksc_path);
        }
        arranged_checked();
        free_checked();
        wide_registers_checked();
        wide_frame_seeded_checked();
        table_marked_checked();
        wide_frame_fields_checked();
        frame_listed_checked();
        frame_fields_checked();
        parted_checked();
        ladder_registers_checked();
        kept_checked();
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
        unsigned int not_place = KHW_NOT_NONE;
        check_that((khw_predicates_listed((const unsigned char *)s_tied_machine, sizeof(s_tied_machine) - 1u,
                                          KHW_TURN_FIRST, &low, &high, &not_place) == 1) &&
                       (low == 0x000000070007720cULL) && (high == s_tied_listed[seed]) && (not_place == 90u),
                   s_tied_what[seed]);
    }
    // The turned seed of a guarded read that answers none. Bit 90 of the seed of run 282 turns, and the seed then
    // reads as the encoding that the part answered apart for in run 281. No not bit turns nothing
    {
        unsigned long long low = 0x000000070007720cULL;
        unsigned long long high = 0x03ffde0003f05670ULL;
        check_that(khw_not_turned(90u, &low, &high) && (low == 0x000000070007720cULL) &&
                       (high == 0x03ffde0007f05670ULL),
                   "turned: the not bit at 90 turns in the high word");
        check_that(!khw_not_turned(KHW_NOT_NONE, &low, &high) && (high == 0x03ffde0007f05670ULL),
                   "turned: a seed with no not bit stays as it was");
        low = 0x0000000000000000ULL;
        check_that(khw_not_turned(12u, &low, &high) && (low == 0x0000000000001000ULL),
                   "turned: a not bit in the low word turns in the low word");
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
        unsigned int not_place = KHW_NOT_NONE;
        check_that((khw_predicates_listed((const unsigned char *)s_joined_machine, sizeof(s_joined_machine) - 1u,
                                          KHW_TURN_FIRST, &low, &high, &not_place) == 1) &&
                       (low == 0x000000070007720cULL) && (high == s_tied_listed[seed]) && (not_place == 90u),
                   "joined: a predicate run with no place and no tied run past it is not the combined predicate");
    }
    // A seed of another comparison, NE, at bits 76 to 78. The run at 77 and 78 is no combined predicate, and its bits
    // stay as the seed has them
    {
        unsigned long long low = 0x000000070007720cULL;
        unsigned long long high = 0x000fda0005f05270ULL;
        unsigned int not_place = KHW_NOT_NONE;
        check_that(
            (khw_predicates_listed((const unsigned char *)s_joined_machine, sizeof(s_joined_machine) - 1u,
                                   KHW_TURN_FIRST, &low, &high, &not_place) == 1) &&
                (low == 0x000000070007720cULL) && (high == 0x000fda0003f05270ULL),
            "joined: a predicate run with no place that is not the combined predicate keeps the bits of the seed");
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
