// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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

// whether the questions pooled now go over wide cases (khw_wide_cases)
static int s_wide_cases;

void khw_wide_cases(int on)
{
    s_wide_cases = on;
}

// The wide arrangement of the kernel: the word of the answer that the store after the probe stores, or WIDE_NONE. It
// also holds the key of the load, the destination field of the load and the register field of the store
static unsigned int s_wide_half = WIDE_NONE;
static unsigned long long s_load_key;
static unsigned int s_load_first;
static unsigned int s_load_bits;
static unsigned int s_store_first;
static unsigned int s_store_bits;

// The field of the instruction word that covers the run at place `place` of the first frame form of `relation` in the
// kept machine file, into `first` and `bits`. The encoding of the form goes into `low`. The result is 1, or 0 where
// the form, its run or the field does not read
static int khw_wide_field(unsigned int relation, unsigned int place, unsigned long long *low, unsigned int *first,
                          unsigned int *bits)
{
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[relation]);
        (void)mmgr_line_finish(&buffer_line);
    }
    unsigned long long high = 0ULL;
    unsigned int run_first = 0u;
    unsigned int run_last = 0u;
    char field[64];
    return khw_frame_run_kept(named, place, low, &high, &run_first, &run_last) &&
           khw_field_covering(run_first, run_last, field, sizeof(field), first, bits);
}

int khw_wide_put(unsigned int half)
{
    // the two fields stay read for the pass, as the machine file and the .ksc do
    static int s_wide_fields_read;
    s_wide_half = WIDE_NONE;
    if ((half != WIDE_LOW) && (half != WIDE_HIGH))
    {
        return 1;
    }
    unsigned long long store_low = 0ULL;
    s_wide_fields_read = s_wide_fields_read ||
                         (khw_wide_field((unsigned int)FRAME_LOAD, frame_place_destination((unsigned int)FRAME_LOAD),
                                         &s_load_key, &s_load_first, &s_load_bits) &&
                          khw_wide_field((unsigned int)FRAME_STORE, frame_place_register((unsigned int)FRAME_STORE),
                                         &store_low, &s_store_first, &s_store_bits));
    if (!s_wide_fields_read)
    {
        return 0;
    }
    s_wide_half = half;
    return 1;
}

unsigned int khw_wide_frame_kept(unsigned int relation, unsigned long long *low, unsigned long long *high,
                                 unsigned int *first, unsigned int *last, unsigned int *place, unsigned int *type)
{
    if ((relation != (unsigned int)WIDE_LOAD) && (relation != (unsigned int)WIDE_STORE))
    {
        return 0u;
    }
    char named[64];
    {
        VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
        mmgr_line_put(&buffer_line, FRAME_READS);
        mmgr_line_put(&buffer_line, s_frame_text[(relation == (unsigned int)WIDE_LOAD) ? FRAME_LOAD : FRAME_STORE]);
        (void)mmgr_line_finish(&buffer_line);
    }
    return khw_frame_runs_kept(named, low, high, first, last, place, type);
}

// The call arranges the listing seed from the first frame form of the load or the store in the kept machine file. It
// does this where the seed has the key of that form. First, each field that a run of the form lies in comes from the
// form. A run that no
// field holds comes alone. Thus the seed reads and writes through the address and the offset of the kernel. Then the
// pair goes in:
//
// - The load writes the low register of the pair, and its first offset run holds word 2. An offset run counts words,
//   as the register pass reads it.
// - The store stores the low register of the pair, and its first offset run holds 0. Thus the store writes the
//   record's first two words (wide_recorded), at an offset that is a multiple of its size.
int khw_wide_frame_seeded(unsigned long long *low, unsigned long long *high, unsigned int *relation)
{
    static const unsigned int s_wide[2] = {(unsigned int)WIDE_LOAD, (unsigned int)WIDE_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const unsigned int frame =
            (s_wide[at] == (unsigned int)WIDE_LOAD) ? (unsigned int)FRAME_LOAD : (unsigned int)FRAME_STORE;
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        const unsigned int runs = khw_wide_frame_kept(s_wide[at], &kept_low, &kept_high, first, last, place, type);
        if ((runs == 0u) || (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        unsigned long long seeded_low = *low;
        unsigned long long seeded_high = *high;
        unsigned int field_first[KHW_RUNS];
        unsigned int field_bits[KHW_RUNS];
        int fielded[KHW_RUNS];
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            char field[64];
            fielded[run] =
                khw_field_covering(first[run], last[run], field, sizeof(field), &field_first[run], &field_bits[run]);
            const unsigned int from = fielded[run] ? field_first[run] : first[run];
            const unsigned int to = fielded[run] ? (field_first[run] + field_bits[run] - 1u) : last[run];
            khw_run_write(&seeded_low, &seeded_high, from, to, khw_run_read(kept_low, kept_high, from, to));
        }
        const unsigned int pair_place =
            (frame == (unsigned int)FRAME_LOAD) ? frame_place_destination(frame) : frame_place_register(frame);
        int offset_written = 0;
        for (unsigned int run = 0u; run < runs; run += 1u)
        {
            if ((place[run] == pair_place) && fielded[run])
            {
                khw_run_write(&seeded_low, &seeded_high, field_first[run], field_first[run] + field_bits[run] - 1u,
                              WIDE_LOW_REGISTER);
            }
            else if (!offset_written && (place[run] == frame_place_number(frame)))
            {
                khw_run_write(&seeded_low, &seeded_high, first[run], last[run],
                              (frame == (unsigned int)FRAME_LOAD) ? WIDE_LOAD_WORD : 0ULL);
                offset_written = 1;
            }
        }
        *low = seeded_low;
        *high = seeded_high;
        *relation = s_wide[at];
        return 1;
    }
    return 0;
}

// The call keeps the operation that the listing names apart from the kept form of its key. The seed holds every bit of
// the kept form except the qualifier bits. Those bits come from the listing (orior_sass_listing_seeds learns them). The
// seed and the kept form differ only in those bits, and the part answers each of the two
int khw_frame_qualified_seeded(unsigned long long *low, unsigned long long *high, unsigned long long qualifier_low,
                               unsigned long long qualifier_high)
{
    static const unsigned int s_frame[2] = {(unsigned int)FRAME_LOAD, (unsigned int)FRAME_STORE};
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int at = 0u; (at < 2u) && ((qualifier_low | qualifier_high) != 0ULL); at += 1u)
    {
        char named[64];
        {
            VerbaLinea buffer_line = mmgr_line_over(named, sizeof(named));
            mmgr_line_put(&buffer_line, FRAME_READS);
            mmgr_line_put(&buffer_line, s_frame_text[s_frame[at]]);
            (void)mmgr_line_finish(&buffer_line);
        }
        unsigned long long kept_low = 0ULL;
        unsigned long long kept_high = 0ULL;
        unsigned int first[KHW_RUNS];
        unsigned int last[KHW_RUNS];
        unsigned int place[KHW_RUNS];
        unsigned int type[KHW_RUNS];
        if ((khw_frame_runs_kept(named, &kept_low, &kept_high, first, last, place, type) == 0u) ||
            (((*low ^ kept_low) & key) != 0ULL))
        {
            continue;
        }
        const unsigned long long seeded_low = (kept_low & ~qualifier_low) | (*low & qualifier_low);
        const unsigned long long seeded_high = (kept_high & ~qualifier_high) | (*high & qualifier_high);
        if ((seeded_low == kept_low) && (seeded_high == kept_high))
        {
            return 0;
        }
        *low = seeded_low;
        *high = seeded_high;
        return 1;
    }
    return 0;
}

int khw_seed_table_marked(const char *rest)
{
    const char *cursor = rest;
    char mark[2];
    return line_word(&cursor, mark, sizeof(mark)) && (mark[0] == 'T');
}

// The kernel at `code` arranged for the wide half that khw_wide_put set. The first load is the first instruction before
// the probe with the key of the load. Its destination goes to the low register of the pair. The store after the
// probe stores the register of the half. The second load already writes the high register
static void khw_wide_arranged(unsigned char *code)
{
    if ((s_wide_half == WIDE_NONE) || ((s_probe_place + 1u) >= s_kernel_places))
    {
        return;
    }
    const unsigned long long key = (1ULL << KHW_TURN_FIRST) - 1ULL;
    for (unsigned int place = 0u; place < s_probe_place; place += 1u)
    {
        unsigned char *const load = &code[place * KHW_INSTRUCTION];
        unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load, .width = MMGR_ENDIAN_64);
        unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = load + 8u, .width = MMGR_ENDIAN_64);
        if (((low ^ s_load_key) & key) == 0ULL)
        {
            khw_run_write(&low, &high, s_load_first, s_load_first + s_load_bits - 1u, WIDE_LOW_REGISTER);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load, .val = low, .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = load + 8u, .val = high, .width = MMGR_ENDIAN_64);
            break;
        }
    }
    unsigned char *const store = &code[(s_probe_place + 1u) * KHW_INSTRUCTION];
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    khw_run_write(&low, &high, s_store_first, s_store_first + s_store_bits - 1u, wide_half_register(s_wide_half));
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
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
    khw_wide_arranged(code);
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
    unsigned long long low = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store, .width = MMGR_ENDIAN_64);
    unsigned long long high = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = store + 8u, .width = MMGR_ENDIAN_64);
    // P0, and the bit past the predicate's three, which negates the guard, clear
    khw_run_write(&low, &high, s_guard_first, s_guard_first + s_guard_bits, 0ULL);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store, .val = low, .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = store + 8u, .val = high, .width = MMGR_ENDIAN_64);
}

// The code of the question, into `code`: the kernel with `low` and `high` at `place`. The carrier gets the probe place
// that the question names. There, it makes the probe wait on all six barriers, stall the longest and use no barrier. A
// form that the part did not name then waits on all. The wait after a barrier that nothing releases never ends (P9,
// cubin_safe.h)
void khw_code_put(unsigned char *code, unsigned int place, unsigned long long low, unsigned long long high)
{
    khw_kernel_put(code);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[place * KHW_INSTRUCTION], .val = low,
                     .width = MMGR_ENDIAN_64);
    (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &code[place * KHW_INSTRUCTION] + 8u, .val = high,
                     .width = MMGR_ENDIAN_64);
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
    // a row holds its pair, then 0 in each word past it. While the wide cases are on, the words 2 and 3 are those of a
    // wide frame case
    EMBED_CALL(memor.set, MemoriaCfg, .dst = question->word, .bytes = (size_t)count * sizeof(question->word[0]),
               .val = 0);
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        question->word[each][0] = word[each][0];
        question->word[each][1] = word[each][1];
        if (s_wide_cases)
        {
            wide_case_words(question->word[each]);
        }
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
    // A stopped run carries no round, and a halted run carries no round while its line is open. The call reports each
    // once. The channel stops every round after it with that reason
    static int s_stop_traced = 0;
    static int s_halt_traced = 0;
    const unsigned long long on_line = qry_member_panicked();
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
    else if ((on_line != 0ULL) && !run_channel_panic_ruled() && !s_halt_traced)
    {
        s_halt_traced = 1;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  the run is halted: a panic is on the line at sequence ");
            mmgr_line_decimal(output_line, on_line, 0u);
            mmgr_line_put(output_line, ", no round after it reaches the part, and the pass ends with what the rounds "
                                       "before it left");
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

int khw_round_reached(unsigned int at, unsigned int count)
{
    int reached = 1;
    for (unsigned int question = at; (question < (at + count)) && (question < s_pooled); question += 1u)
    {
        reached = reached && (s_pool[question].outcome != RUN_NO_CHANNEL);
    }
    return reached;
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
