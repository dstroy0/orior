// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// khw_learn_queries.c: the queries. They are a question's words and runs read and written, the kernel and the code put,
// and a question queried and pooled. Also the round carried, the anchor cases and a candidate's answer.
#include "../../../../../../includes/platform/platform.h"
#include "khw_learn_internal.h"
#include "memoria_operor/memoria_operor.h"

// how many registers a thread of the kernel uses, read with the kernel
unsigned int s_registers;

// the kernel, the code of the question written from it, and how many places it holds. Then the place of the probe, and
// the encoding that its unreached places hold
unsigned char s_kernel_text[KHW_PLACES * KHW_INSTRUCTION];

unsigned char s_code[KHW_PLACES * KHW_INSTRUCTION];
unsigned int s_kernel_places;
unsigned char s_opening_text[KHW_PLACES * KHW_INSTRUCTION];
unsigned int s_opening_places;
unsigned int s_probe_place;
unsigned long long s_unreached_low;
unsigned long long s_unreached_high;

// the path that the program writes the file to, and the part named in it. Then the container layout and the table of
// the vendor that the writer of the vendor gets, and the writer of the vendor itself
const char *s_path;

const char *s_part;
const char *s_layout;
const char *s_mnemonics;

// the layout of the instruction word, and the fields that the .ksc of the part gets (sass_nvidia.tsv). Then the .ksc
// beside the machine file, which stores the answers of the part to the walks
const char *s_fields;

char s_ksc_path[1024];
const char *s_machine_writer;

// One question, and its rows at the max count of cases. Then how many the run put, and the launches that the program
// times the question over, 0 for none
RunQuestion s_question;

static RunRows s_question_rows;
unsigned long long s_query_count;
unsigned int s_launches;

// One round's questions, SCHEDULER_ROUND_MAX at max, each with the code it carries, how many it settles and its
// place in the round. How many the round contains
RunQuestion s_pool[SCHEDULER_ROUND_MAX];

static unsigned char s_pool_code[SCHEDULER_ROUND_MAX][KHW_PLACES * KHW_INSTRUCTION];
static RunQuestion *s_pool_question[SCHEDULER_ROUND_MAX];
static unsigned int s_pool_settles[SCHEDULER_ROUND_MAX];
unsigned int s_pooled;

// The rows of the round's cases and their answers, KHW_ROUND_ROWS at max, and how many the pooled questions hold. The
// questions take them in their order, each as many as its cases
static unsigned int s_round_word[KHW_ROUND_ROWS][RUN_IN_WORDS];

static unsigned long long s_round_answered[KHW_ROUND_ROWS];
static unsigned int s_round_rows;

// one word of an instruction, and one written back
unsigned long long khw_word_read(const unsigned char *instruction, unsigned int byte)
{
    unsigned long long value = 0ULL;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        value |= (unsigned long long)instruction[byte + at] << (8u * at);
    }
    return value;
}

void khw_word_write(unsigned char *instruction, unsigned int byte, unsigned long long value)
{
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        instruction[byte + at] = (unsigned char)((value >> (8u * at)) & 0xffULL);
    }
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

// whether the questions put now store through the predicate the probe writes: the store after the probe guarded by P0
static int s_store_guarded;

void khw_store_guarded(int on)
{
    s_store_guarded = on;
}

int khw_store_is_guarded(void)
{
    return s_store_guarded;
}

// the kernel into `code`, as the part accepted it. Where the question is a predicate one, P0 guards the store after the
// probe. The store then writes the second word of the probe where the predicate of the probe is true. Where it is not,
// the store leaves the fill word of the record. P0 is false at the probe for every lane that reached it.
//
// The carrier makes every instruction wait on all six barriers before the part sees it. The call sets nothing of the
// own word of the scheduler here (P9)
void khw_kernel_put(unsigned char *code)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code, .src = s_kernel_text,
               .bytes = (size_t)s_kernel_places * KHW_INSTRUCTION);
    static unsigned int s_guard_first;
    static unsigned int s_guard_bits;
    static int s_guard_read;
    if (!s_store_guarded || ((s_probe_place + 1u) >= s_kernel_places))
    {
        return;
    }
    if (!s_guard_read)
    {
        s_guard_read = khw_field_read("guard", &s_guard_first, &s_guard_bits) ? 1 : -1;
    }
    if (s_guard_read < 0)
    {
        return;
    }
    unsigned char *const store = &code[(s_probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = khw_word_read(store, 0u);
    unsigned long long high = khw_word_read(store, 8u);
    // P0, and the bit past the predicate's three, which negates the guard, clear
    khw_run_write(&low, &high, s_guard_first, s_guard_first + s_guard_bits, 0ULL);
    khw_word_write(store, 0u, low);
    khw_word_write(store, 8u, high);
}

// The code of the question, into `code`: the kernel with `low` and `high` at `place`. The carrier gets the probe place
// that the question names. There, it makes the probe wait on all six barriers, stall the longest and use no barrier. A
// form that the part did not name then waits on all. The wait after a barrier that nothing releases never ends (P9,
// cubin_safe.h)
void khw_code_put(unsigned char *code, unsigned int place, unsigned long long low, unsigned long long high)
{
    khw_kernel_put(code);
    khw_word_write(&code[place * KHW_INSTRUCTION], 0u, low);
    khw_word_write(&code[place * KHW_INSTRUCTION], 8u, high);
}

// The question in s_code, put over `count` cases, with the two words of each case from `word`. The carrier makes the
// probe at `kernel_place` conservative, RUN_PLACE_NONE where the code holds no probe place. Each answer goes into
// `answered`. The return is 1 where the part answered every case. It is 0 where the part refused the question, the
// gate blocked it from the part, or nothing carried it
int khw_question_put(const unsigned int word[][2], unsigned int count, unsigned int kernel_place,
                     unsigned long long *answered)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_question, .bytes = sizeof(s_question), .val = 0);
    s_question.word = s_question_rows.word;
    s_question.answered = s_question_rows.answered;
    s_question.code = s_code;
    s_question.code_size = (unsigned long long)s_kernel_places * KHW_INSTRUCTION;
    s_question.registers = s_registers;
    s_question.cases = count;
    s_question.place = kernel_place;
    s_question.launches = s_launches;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        s_question.word[place][0] = word[place][0];
        s_question.word[place][1] = word[place][1];
    }
    s_query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int put_answered = run_channel_put(&s_question);
    khw_round_printed(1u, before);
    if (!put_answered)
    {
        return 0;
    }
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        answered[place] = s_question.answered[place];
    }
    return 1;
}

// A question added to the round that the call now writes: the kernel with `low` and `high` at `place`. Where `place`
// is past its places, it is the kernel as it is. It goes over `count` cases from `word`, and settles one entry. It
// takes `count` rows of the round after the rows of the question before it. The return is its place in the round, or
// SCHEDULER_ROUND_MAX where the round has no room for it (khw_round_room)
unsigned int khw_pooled(unsigned int place, unsigned long long low, unsigned long long high,
                        const unsigned int word[][2], unsigned int count)
{
    if (!khw_round_room(1u, count))
    {
        return SCHEDULER_ROUND_MAX;
    }
    const unsigned int at = s_pooled;
    if (place < s_kernel_places)
    {
        khw_code_put(s_pool_code[at], place, low, high);
    }
    else
    {
        khw_kernel_put(s_pool_code[at]);
    }
    RunQuestion *const question = &s_pool[at];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question, .bytes = sizeof(*question), .val = 0);
    question->word = &s_round_word[s_round_rows];
    question->answered = &s_round_answered[s_round_rows];
    s_round_rows += count;
    question->code = s_pool_code[at];
    question->code_size = (unsigned long long)s_kernel_places * KHW_INSTRUCTION;
    question->registers = s_registers;
    question->cases = count;
    // the whole kernel names the probe point that the kernel listing gives, as every question does. Only a kernel
    // whose listing names none, before the program finds its probe point, names none
    question->place = (place < s_kernel_places)                  ? place
                      : (s_kernel_probe_place < s_kernel_places) ? s_kernel_probe_place
                                                                 : RUN_PLACE_NONE;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        question->word[each][0] = word[each][0];
        question->word[each][1] = word[each][1];
    }
    s_pool_question[at] = question;
    s_pool_settles[at] = 1u;
    s_pooled += 1u;
    return at;
}

int khw_round_room(unsigned int questions, unsigned int cases)
{
    // the product is in unsigned long long, which holds SCHEDULER_ROUND_MAX times RUN_CASES_MAX with no wrap
    return (questions <= (SCHEDULER_ROUND_MAX - s_pooled)) &&
           (((unsigned long long)questions * cases) <= (unsigned long long)(KHW_ROUND_ROWS - s_round_rows));
}

void khw_round_emptied(void)
{
    s_pooled = 0u;
    s_round_rows = 0u;
}

// the line of a round, printed. It has how many questions the round put, and the seconds that its airlock and its
// carrier took. The call reads them from the clocks of the channel against `airlock_before` and `carried_before`,
// which the program read before the round
void khw_round_printed(unsigned int count, const unsigned long long before[4])
{
    unsigned long long now[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&now[0], &now[1], &now[2], &now[3]);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  round: ");
        mmgr_line_decimal(output_line, count, 1u);
        mmgr_line_put(output_line, " question(s), airlock ");
        mmgr_line_fixed(output_line, (double)((double)(now[0] - before[0]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s (pop ");
        mmgr_line_fixed(output_line, (double)((double)(now[1] - before[1]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s, cross ");
        mmgr_line_fixed(output_line, (double)((double)(now[2] - before[2]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s), carrier ");
        mmgr_line_fixed(output_line, (double)((double)(now[3] - before[3]) / 1e9), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(output_line, " s");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    // the line reaches the console as the round ends, not when a pipe's block fills
    platform_line_flushed();
}

// The plan of a pass, passed to the run as the pass starts, the blob `plan.txt`. It is one line, `<pass> <questions>`:
// the count of questions that the pass will put. That is an upper bound, and a reader of the tap of the run measures
// the progress of the pass against it
void khw_plan_passed(const char *pass, unsigned long long questions)
{
    char line[128];
    VerbaLinea formed_line_1 = mmgr_line_over(line, sizeof(line));
    mmgr_line_put(&formed_line_1, pass);
    mmgr_line_put(&formed_line_1, " ");
    mmgr_line_decimal(&formed_line_1, questions, 1u);
    mmgr_line_put(&formed_line_1, "\n");
    (void)mmgr_line_finish(&formed_line_1);
    const int length = (int)formed_line_1.at;
    if ((length > 0) && (qry_member_run() != NULL))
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

// The round written carried as one (scheduler.h), its questions read after from s_pool, and the next round written
// in its place once they are
void khw_round_carried(void)
{
    // a stopped run carries no round. The call reports it once, and the channel stops every round after it with that
    // reason
    static int s_stop_traced = 0;
    if (run_channel_panic_ruled() && !s_stop_traced)
    {
        s_stop_traced = 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the run stopped on a panic: no round after it reaches the part, and the pass "
                                       "ends with what the rounds before it left");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    scheduler_round(s_pool_question, s_pool_settles, s_pooled);
    s_query_count += s_pooled;
    khw_round_printed(s_pooled, before);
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

// the answer of the host for `candidate` to the case of words `word`. For a predicate relation, it is as the guarded
// store reads it. It is the second word where the relation is true, and the fill word of the record where it is not
unsigned int khw_candidate_answer(const KhwCandidate *candidate, const unsigned int *word)
{
    const unsigned int read[2] = {(candidate->swapped != 0) ? word[1] : word[0],
                                  (candidate->swapped != 0) ? word[0] : word[1]};
    unsigned int answered = 0u;
    if (candidate->signed_read != 0)
    {
        answered = ladder_signed_answer(candidate->anchor, read);
    }
    else if (!ladder_answer(candidate->anchor, read, 2u, &answered))
    {
        answered = 0u;
    }
    if (ladder_predicate(candidate->anchor))
    {
        return (answered != 0u) ? word[1] : RUN_UNWRITTEN_WORD;
    }
    return answered;
}

// The cases that the program reads a relation over, written once. They are every two-word case of every relation of
// the ladder that is no measure, in both orders, each once. Then come the candidates: each such relation, with its
// words read in order or swapped. Where a case of it reads two ways, the program reads it signed beside plain
unsigned int s_union_word[GATE_CASES][2];

unsigned int s_union_cases;
KhwCandidate s_candidate[GATE_CANDIDATES];
unsigned int s_candidates;
