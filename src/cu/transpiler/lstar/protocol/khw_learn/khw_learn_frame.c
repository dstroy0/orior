// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_learn_frame.c: the frame round: the frame relation each place answers read by the gate (Open 6.4)
#include "../../../../../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "khw_learn_internal.h"

// the register the part's .ksc names fixed `name`, `run answers <n> fixed <name>`, or KHW_FIXED_NONE where it names
// none
unsigned int khw_fixed_register(const char *name)
{
    static KscFile s_file;
    static KscRow s_row;
    char query_text[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(query_text, sizeof(query_text));
        mmgr_line_put(&buffer_line, "fixed ");
        mmgr_line_put(&buffer_line, name);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned int found = KHW_FIXED_NONE;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        if (ksc_row_read(kfile_lines_line(&s_file, &walk, at), "run", &s_row) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.answer, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = "answers", .ci = EMBED_FALSE)) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_row.question, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                        .other = query_text, .ci = EMBED_FALSE)))
        {
            // a register's number is at max eight hex digits
            found = (unsigned int)s_row.value;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

// the field `name` of the instruction word as the part's .ksc gives it, `field <name> <first> <bits>`: 1 with its
// first bit and its width, 0 where the .ksc gives none
int khw_field_read(const char *name, unsigned int *first, unsigned int *bits)
{
    static KscFile s_file;
    int found = 0;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) &&
            (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = read, .cap = PLATFORM_TEXT_TO_TERMINATOR, .other = name,
                        .ci = EMBED_FALSE)))
        {
            *first = from;
            *bits = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

int khw_field_covering(unsigned int first, unsigned int last, char *name, size_t room, unsigned int *field_first,
                       unsigned int *field_bits)
{
    static KscFile s_file;
    int found = 0;
    unsigned int narrowest = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; at < s_file.lines; at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) && (width != 0u) &&
            (from <= first) && (last < (from + width)) && (!found || (width < narrowest)))
        {
            {
                VerbaLinea buffer_line = mmgr_line_over(name, room);
                mmgr_line_put(&buffer_line, read);
                (void)mmgr_line_finish(&buffer_line);
            }
            *field_first = from;
            *field_bits = width;
            narrowest = width;
            found = 1;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return found;
}

unsigned int khw_fields_listed(unsigned int *first, unsigned int *bits, unsigned int room)
{
    static KscFile s_file;
    unsigned int count = 0u;
    ksc_read(&s_file, s_ksc_path);
    KfileLinesWalk walk = {0};
    for (unsigned int at = 0u; (at < s_file.lines) && (count < room); at += 1u)
    {
        char read[64];
        unsigned int from = 0u;
        unsigned int width = 0u;
        if (ksc_field_read(kfile_lines_line(&s_file, &walk, at), read, sizeof(read), &from, &width) && (width != 0u))
        {
            first[count] = from;
            bits[count] = width;
            count += 1u;
        }
    }
    kfile_lines_walk_end(&walk);
    ksc_free(&s_file);
    return count;
}

// 1 where the instruction `low` and `high` holds `value` in some run of its bits, with `value` not 0. A number that a
// form writes is in the instruction, and a constant that it computes is not
static int khw_encoding_matches(unsigned long long low, unsigned long long high, unsigned long long value)
{
    if ((value == 0ULL) || (value > 0xffffffffULL))
    {
        return 0;
    }
    unsigned int bits = 0u;
    for (unsigned long long rest = value; rest != 0ULL; rest >>= 1u)
    {
        bits += 1u;
    }
    for (unsigned int width = bits; width <= 32u; width += 1u)
    {
        for (unsigned int first = 0u; (first + width) <= 128u; first += 1u)
        {
            if (khw_run_read(low, high, first, first + width - 1u) == value)
            {
                return 1;
            }
        }
    }
    return 0;
}

// the frame's cases: the union's cases taken round over FRAME_CASES threads, written once
unsigned int s_frame_word[FRAME_CASES][2];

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
        s_frame_word[at][0] = s_union_word[at % s_union_cases][0];
        s_frame_word[at][1] = s_union_word[at % s_union_cases][1];
    }
    s_frame_cases = FRAME_CASES;
}

// the frame's cases, written where they are not yet, and their count through `count`
const unsigned int (*khw_frame_cases(unsigned int *count))[2]
{
    khw_frame_cases_written();
    *count = s_frame_cases;
    return s_frame_word;
}

// `low` and `high`, stalled the longest, with the yield bit after the stall clear. That is the only schedule with which
// the gate lets through an instruction that no form encodes, and that the reader of the vendor takes. The call reads
// the stall field once, as the .ksc of the part gives it
void khw_frame_stalled(unsigned long long *low, unsigned long long *high)
{
    static int s_read = 0;
    static int s_given = 0;
    static unsigned int s_first = 0u;
    static unsigned int s_bits = 0u;
    if (s_read == 0)
    {
        s_given = khw_field_read("stall", &s_first, &s_bits);
        s_read = 1;
    }
    if (s_given == 0)
    {
        return;
    }
    khw_run_write(low, high, s_first, s_first + s_bits - 1u, (1ULL << s_bits) - 1ULL);
    khw_run_write(low, high, s_first + s_bits, s_first + s_bits, 0ULL);
}

// The question of the frame, added to the round that the call now writes: the kernel with `low` and `high` at the probe
// point. The changed place stalls the longest, and the call names it at the probe point, as with every question. The
// cross and the gate read it as they read every question. The program records a fault that it causes as it records
// every fault. It goes over `count` cases from `word`. The return is its place in the round, or SCHEDULER_ROUND_MAX
// where the round is full
unsigned int khw_frame_pooled(unsigned long long low, unsigned long long high, const unsigned int word[][2],
                              unsigned int count)
{
    unsigned long long stalled_low = low;
    unsigned long long stalled_high = high;
    khw_frame_stalled(&stalled_low, &stalled_high);
    return khw_pooled(s_probe_place, stalled_low, stalled_high, word, count);
}

// the thread of the frame cases that the gate reads as its case `read`. The first half of the gate cases come from the
// first block, and the second half from the second. Thus the gate reads both blocks within its room
static unsigned int khw_frame_thread(unsigned int read)
{
    const unsigned int half = GATE_CASES / 2u;
    return (read < half) ? read : (RUN_THREADS_A_BLOCK + (read - half));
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

int khw_frame_relation_queried(unsigned long long low, unsigned long long high, KhwAnswered *form)
{
    form->low = low;
    form->high = high;
    khw_frame_cases_written();
    khw_round_emptied();
    const unsigned int nothing_at = khw_frame_pooled(s_unreached_low, s_unreached_high, s_frame_word, FRAME_CASES);
    const unsigned int asked_at = khw_frame_pooled(low, high, s_frame_word, FRAME_CASES);
    khw_round_carried();
    int answered = 0;
    if ((nothing_at < SCHEDULER_ROUND_MAX) && (asked_at < SCHEDULER_ROUND_MAX))
    {
        khw_frame_nothing_read(&s_pool[nothing_at]);
        answered = khw_frame_of(&s_pool[asked_at], form);
    }
    khw_round_emptied();
    return answered;
}
