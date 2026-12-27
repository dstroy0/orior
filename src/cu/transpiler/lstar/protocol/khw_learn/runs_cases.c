// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runs_cases.c: the calls of runs_cases.h, with the steps that only they take
#include "runs_cases.h"
#include "../../../../../../includes/compute/transpiler/transpiler_frame_relation/transpiler_frame_relation_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_ladder/transpiler_ladder_calls.h"
#include "../../../../../../includes/compute/transpiler/transpiler_wide_relation/transpiler_wide_relation_calls.h"
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/kernel_blob/kernel_blob.h"
#include "../../../../../../includes/file_defs/khw/khw_write/khw_write.h"
#include "../../../../../../includes/file_defs/krf/krf.h"
#include "../../../../../../includes/file_defs/ksc/ksc.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/file_defs/vendor_writer_run.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/text/parsers/line_read.h"
#include "../../../../../../includes/text/parsers/who.h"
#include "../../../vendor_bin_layouts/container_layout.h"
#include "../../../vendor_bin_layouts/nvidia/cubin_safe.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "../gate/survivors.h"
#include "../order/scheduler.h"
#include "../query/answer_read.h"
#include "../teacher/run_channel.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "endian/endian.h"
#include "forms_read.h"
#include "frame_relation.h"
#include "khw_learn_internal.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_scribo.h"
#include "wide_relation.h"

// The pool of the program. A round of questions and its rows are static tables at their bounds, and the pool holds none
// of them. The record of the part keeps one place for each record, and its bytes stay where the run holds them. The
// records that each pass writes grow on the movable tier
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28u;
}

// the bits `first` to `last` of the instruction `low` and `high` make, and the pair with that run set to `value`
unsigned long long khw_run_read(unsigned long long low, unsigned long long high, unsigned int first, unsigned int last)
{
    unsigned long long value = 0ULL;
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        const unsigned long long word = (bit < 64u) ? low : high;
        value |= ((word >> (bit % 64u)) & 1ULL) << (bit - first);
    }
    return value;
}

void khw_run_write(unsigned long long *low, unsigned long long *high, unsigned int first, unsigned int last,
                   unsigned long long value)
{
    for (unsigned int bit = first; bit <= last; bit += 1u)
    {
        unsigned long long *const word = (bit < 64u) ? low : high;
        const unsigned long long one = (value >> (bit - first)) & 1ULL;
        *word = (*word & ~(1ULL << (bit % 64u))) | (one << (bit % 64u));
    }
}

// The plan of a pass, passed to the run as the pass starts, the blob `plan.txt`. It is one line, `<pass> <questions>`:
// the count of questions that the pass will put. That is an upper bound, and a reader of the tap of the run measures
// the progress of the pass against it
void khw_plan_passed(const char *pass, unsigned long long questions)
{
    char line[128];
    VerbaLinea formed_line_1 = mmgr_line_over(line, EMBED_SIZEOF(line));
    mmgr_line_put(&formed_line_1, pass);
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_decimal(&formed_line_1, questions, 1u);
    mmgr_line_put(&formed_line_1, "\n");
    (void)mmgr_line_finish(&formed_line_1);
    const int length = (int)formed_line_1.at;
    if ((length > 0) && (qry_member_run() != EMBED_NULL))
    {
        // the line fits its room, and its length is positive
        qry_member_append("plan.txt", line, (unsigned long long)length, QRY_ORDINARY);
    }
    // the plan on the console as well, for a reader of the console that has no hand on the run
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  plan: ");
        mmgr_line_put(output_line, pass);
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, questions, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// the cases of `anchor` the host computes both readings of, their words into `word` in the order `swapped` specifies,
// and each reading into `plain` and `signed_read`. The count found
unsigned int khw_anchor_cases(unsigned int anchor, int swapped, unsigned int word[][2], unsigned int *plain,
                              unsigned int *signed_read)
{
    unsigned int found = 0u;
    for (unsigned int at = 0u; at < LADDER_CASE_COUNT; at += 1u)
    {
        const LadderQuestion *const anchor_case = &s_ladder_cases[at];
        unsigned int answered = 0u;
        if ((anchor_case->anchor != anchor) || (anchor_case->words < 2u) ||
            !ladder_answer(anchor, anchor_case->word, anchor_case->words, &answered) || (found == RUN_CASES_MAX))
        {
            continue;
        }
        word[found][0] = (swapped != 0) ? anchor_case->word[1] : anchor_case->word[0];
        word[found][1] = (swapped != 0) ? anchor_case->word[0] : anchor_case->word[1];
        plain[found] = answered;
        signed_read[found] = ladder_signed_answer(anchor, anchor_case->word);
        found += 1u;
    }
    return found;
}

// The first true case and the first false case of the predicate form `form` (khw_predicate_case), into `on_true` and
// `on_false`, with what the true case writes in `written`. The return is 1, or 0 where the form has no case of either
int khw_tie_cases(const KhwAnswered *form, unsigned int on_true[1][2], unsigned int on_false[1][2],
                  unsigned long long *written)
{
    int found_true = 0;
    int found_false = 0;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    for (unsigned int which = 0u;
         !(found_true && found_false) &&
         khw_predicate_case(form->anchor, form->swapped, form->signed_read, which, word, &expected);
         which += 1u)
    {
        const int is_false = (expected == (unsigned long long)RUN_UNWRITTEN_WORD);
        if (!is_false && !found_true)
        {
            on_true[0][0] = word[0];
            on_true[0][1] = word[1];
            *written = expected;
            found_true = 1;
        }
        if (is_false && !found_false)
        {
            on_false[0][0] = word[0];
            on_false[0][1] = word[1];
            found_false = 1;
        }
    }
    return found_true && found_false;
}

// The turn case of `form` into `stage`. For a ladder form, it is the first case of its relation that the register
// pass reads apart (khw_turning_words). The words go in the order that the form reads them. Thus a changed answer is
// a real change and not a coincidence. For a frame form, it is the words 3 and 5 over the shape of the frame, and for a
// parameter over every case of the frame. For a wide form, it is the turn words of the wide relations
// (WIDE_TURN_FIRST), read in the low word.
//
// The return is 1, or 0 where the relation holds no such case
int khw_turning_case(KhwAnswered *form, KhwStaged *stage)
{
    stage->form = form;
    stage->at = 0u;
    stage->base = 0ULL;
    if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
    {
        stage->word[0][0] = 3u;
        stage->word[0][1] = 5u;
        // a parameter's answer is the count the launch passes the kernel, which the frame's cases set
        stage->count = (form->frame == (unsigned int)FRAME_PARAMETER) ? FRAME_CASES : (FRAME_READ_AT + 1u);
        stage->read_at = FRAME_READ_AT;
        return frame_answer(form->frame, FRAME_READ_AT, stage->word[0], form->reading, &stage->expected);
    }
    stage->count = 1u;
    stage->read_at = 0u;
    if (khw_form_is_wide(form))
    {
        // the turn words of a wide form, read in the low word of the answer
        stage->word[0][0] = WIDE_TURN_FIRST;
        stage->word[0][1] = WIDE_TURN_SECOND;
        stage->expected = khw_stage_expected(stage, EMBED_NULL);
        return 1;
    }
    unsigned int gave = 0u;
    if (ladder_predicate(form->anchor))
    {
        // the case of a predicate form: the turn case of the stage for its relation (khw_predicate_case). On a true
        // case the guarded store writes the second word, and on a false case it writes nothing. A turn that changes
        // the result, or moves a word, changes what the store writes
        return khw_predicate_case(form->anchor, form->swapped, form->signed_read, stage->turning, stage->word[0],
                                  &stage->expected);
    }
    const int found = khw_turning_words(form->anchor, form->swapped, stage->word[0], &gave);
    stage->expected = gave;
    return found;
}

unsigned long long khw_stage_expected(const KhwStaged *stage, const RunQuestion *question)
{
    if (!khw_form_is_wide(stage->form))
    {
        return stage->expected;
    }
    unsigned int word[WIDE_CASE_WORDS] = {stage->word[0][0], stage->word[0][1], 0u, 0u};
    wide_case_words(word);
    unsigned long long answered = 0ULL;
    (void)wide_answer(stage->form->wide, word, (question != EMBED_NULL) ? question->cases_address : 0ULL, &answered);
    return wide_recorded(stage->form->wide, word, answered, WIDE_LOW);
}

unsigned int khw_turning_cases(const KhwAnswered *form)
{
    if ((form->frame != (unsigned int)FRAME_RELATION_COUNT) || !ladder_predicate(form->anchor))
    {
        return 1u;
    }
    unsigned int cases = 0u;
    unsigned int word[2] = {0u, 0u};
    unsigned long long expected = 0ULL;
    while (khw_predicate_case(form->anchor, form->swapped, form->signed_read, cases, word, &expected))
    {
        cases += 1u;
    }
    return cases;
}

int khw_run_answer(const char *ksc, const char *question, unsigned long long *value)
{
    static KscFile s_file;
    static KscRow s_row;
    int answered = 0;
    ksc_read(&s_file, ksc);
    KfileLinesWalk walk = {0};
    for (unsigned int line = 0u; line < s_file.lines; line += 1u)
    {
        const char *const text = kfile_lines_line(&s_file, &walk, line);
        if ((text != EMBED_NULL) && ksc_row_read(text, "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = question, .ci = EMBED_FALSE)))
        {
            *value = s_row.value;
            answered = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return answered;
}

// The writer of the vendor in `writer`, run through the interface in `mode` (vendor_writer_run.h). It gets the part,
// the file to write, the container layout, the table of the vendor and the answers file.
// Its output goes to the run as KHW_MACHINE_NAME. A clean run records what the mode left at the machine file
// (khw_machine_arranged). The result is 1 where it ended clean
int khw_vendor_run(const KhwVendorWriter *writer, const char *mode, const char *answers)
{
    const char *const command[] = {writer->machine_writer, writer->part, writer->path, writer->layout,
                                   writer->mnemonics,      answers,      mode,         EMBED_NULL};
    const int clean = vendor_writer_run(command, KHW_MACHINE_NAME, "khw_write", mode);
    if (clean)
    {
        khw_machine_arranged(mode);
    }
    return clean;
}

// the runs of `form` read from `text`, `form->runs` of them:
//   - three words a run: its first bit, its last, and its place with the character of its type after it, a register
//     where none.
//   - or two words, its first bit and its last, where the line holds no place. Each run then holds none.
//
// The result is 1, or 0 where the words are neither
int khw_runs_read(KhwAnswered *answered, const char *text)
{
    unsigned int words = 0u;
    for (const char *at = text; *at != '\0';)
    {
        at +=
            EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        const embed_word length = EMBED_CALL(cellul.span_not, CatenaFinitaCfg, .src = at,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = " \t\r\n");
        words += (length != 0u) ? 1u : 0u;
        at += length;
    }
    const unsigned int each = (words == (3u * answered->runs)) ? 3u : ((words == (2u * answered->runs)) ? 2u : 0u);
    if (each == 0u)
    {
        return 0;
    }
    const char *rest = text;
    for (unsigned int run = 0u; run < answered->runs; run += 1u)
    {
        char place[16];
        answered->place[run] = KHW_PLACE_NONE;
        if (each == 2u)
        {
            if (!line_unsigned(&rest, &answered->first[run]) || !line_unsigned(&rest, &answered->last[run]))
            {
                return 0;
            }
        }
        else
        {
            if (!line_unsigned(&rest, &answered->first[run]) || !line_unsigned(&rest, &answered->last[run]) ||
                !line_word(&rest, place, EMBED_SIZEOF(place)))
            {
                return 0;
            }
            // the none mark, with its type's character after it where the run is no register's, or the place with its
            // character after it. The character's place among the four is its type, and no character is a register's
            const char *end = EMBED_NULL;
            const int none =
                (khw_written_text_order(place, KHW_PLACE_NONE_TEXT,
                                        (embed_word)(EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_PLACE_NONE_TEXT,
                                                                .cap = PLATFORM_TEXT_TO_TERMINATOR))) == 0);
            answered->place[run] = none ? KHW_PLACE_NONE
                                        : (unsigned int)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = place,
                                                                   .end = &end, .base = 10);
            end = none ? (place + EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = KHW_PLACE_NONE_TEXT,
                                             .cap = PLATFORM_TEXT_TO_TERMINATOR))
                       : end;
            // Explicit cast reads the character as the byte that the search takes
            const char *const character = ((end != EMBED_NULL) && (*end != '\0'))
                                              ? EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = KHW_TYPE_CHARACTERS,
                                                           .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = (embed_u8)*end)
                                              : EMBED_NULL;
            answered->type[run] =
                (character != EMBED_NULL) ? (unsigned int)(character - KHW_TYPE_CHARACTERS) : KHW_TYPE_REGISTER;
        }
    }
    return 1;
}
