// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// costs_pass.c: the costs pass (passes.h)
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "forms_read.h"
#include "kernel_head.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "passes.h"
#include "runs_cases.h"

// The costs pass. A question reads the cycle counter of the part, runs the copies of a form, and reads the counter
// again. Each thread stores the difference. The same question with no copy gives the cycles of the two reads alone

// The shape of a costs question: the threads of a block, its blocks, and a case for each thread
#define KHW_COST_THREADS 256u
#define KHW_COST_BLOCKS 4u
#define KHW_COST_CASES (KHW_COST_THREADS * KHW_COST_BLOCKS)

// the bits of an encoding that name its operation
#define KHW_COST_OPERATION 0xfffULL

// The texts of a costs question. The first two go before the copies, and the last two after them
typedef enum
{
    KHW_COST_BEGIN,
    KHW_COST_SETTLE,
    KHW_COST_END,
    KHW_COST_TAKE,
    KHW_COST_TEXTS
} KhwCostText;

// The two reads of the counter. Register 80 of the special registers is the low word of the cycles of the
// multiprocessor (SR_CLOCKLO). The first read goes in the register that the kernel does not write (KHW_FREE_REGISTER)
#define KHW_COST_BEGIN_TEXT "S2R R6, R80\n"
#define KHW_COST_END_TEXT "S2R R7, R80\n"

// The forms around the reads. The first adds nothing to R7. It waits for the first read, and thus the copies start
// after that read is back. The second takes the first read from the second, and the store of the kernel writes R7
static const KhwComposedForm s_cost_forms[] = {
    {KHW_COST_SETTLE, "word_add", {"R7", "R7", "RZ"}, 3u},
    {KHW_COST_TAKE, "word_sub", {"R7", "R7", "R6"}, 3u},
};

// the code of each text as the vendor's writer assembled it, and its count of places
static unsigned char s_cost_piece[KHW_COST_TEXTS][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
static unsigned int s_cost_places[KHW_COST_TEXTS];

// The code of a costs question. The places of the kernel before the probe come first. The four texts around the copies
// come next, and then the places of the kernel after the probe
static unsigned char
    s_cost_code[(KHW_PLACES + KHW_COST_COPIES + (KHW_COST_TEXTS * KHW_COMPOSED_PLACES)) * KHW_INSTRUCTION];

// the text `text` put in the code from the place `place`, and the place after it
static unsigned int khw_cost_put(unsigned int place, unsigned int text)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_cost_code[place * KHW_INSTRUCTION], .src = s_cost_piece[text],
               .bytes = (embed_word)s_cost_places[text] * KHW_INSTRUCTION);
    return place + s_cost_places[text];
}

// The texts of a costs question composed from the ruleset of the part and assembled. The result is 1, or 0 with the
// reason printed
static int khw_cost_composed(const KhwPassCfg *args)
{
    static char s_texts[KHW_COST_TEXTS][KHW_COMPOSED_TEXT_BYTES];
    const unsigned char *ruleset = EMBED_NULL;
    unsigned long long ruleset_size = 0ULL;
    // no form of the question takes a fixed register of the schema
    if (!qry_member_file_blob(args->krs_path, &ruleset, &ruleset_size) ||
        !khw_forms_composed((const char *)ruleset, (embed_word)ruleset_size, "", 0u, s_cost_forms,
                            (unsigned int)(EMBED_SIZEOF(s_cost_forms) / EMBED_SIZEOF(s_cost_forms[0])), s_texts,
                            KHW_COST_TEXTS))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: ");
        mmgr_line_put(output_line, args->krs_path);
        mmgr_line_put(output_line, " composes no costs question, and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_texts[KHW_COST_BEGIN], .src = KHW_COST_BEGIN_TEXT,
               .bytes = EMBED_SIZEOF(KHW_COST_BEGIN_TEXT));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_texts[KHW_COST_END], .src = KHW_COST_END_TEXT,
               .bytes = EMBED_SIZEOF(KHW_COST_END_TEXT));
    if (!khw_texts_assembled(args->writer_read, s_texts, KHW_COST_TEXTS, s_cost_piece, s_cost_places))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the vendor's writer did not assemble the texts (" ASSEMBLED_BLOB_REASON
                                   "), and nothing is asked");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    return 1;
}

// The high word of the form `form`, with the bits of the scheduler that the engine writes for it, into `*scheduled`.
// The bits are those of a copy before the next copy. The stall that the form was first seen with belongs to
// the listing that it came from. The writer of the vendor assembles the text of the form twice, and the first of the
// two has the bits. The result is 1, or 0 where the machine file at `machine` gives no text that assembles to the form
static int khw_cost_scheduled(const KhwPassCfg *args, const unsigned char *machine, unsigned long long machine_size,
                              const KhwAnswered *form, unsigned long long *scheduled)
{
    static char s_text[1][KHW_COMPOSED_TEXT_BYTES];
    static unsigned char s_piece[1][KHW_COMPOSED_PLACES * KHW_INSTRUCTION];
    char listed[256];
    unsigned int places[1] = {0u};
    if (!khw_form_listed_text(machine, machine_size, form->low, form->high, listed, EMBED_SIZEOF(listed)))
    {
        return 0;
    }
    VerbaLinea line = mmgr_line_over(s_text[0], EMBED_SIZEOF(s_text[0]));
    mmgr_line_put(&line, listed);
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, listed);
    mmgr_line_put(&line, "\nEXIT\n");
    const int fits = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    if (!fits || !khw_texts_assembled(args->writer_read, s_text, 1u, s_piece, places) || (places[0] != 3u))
    {
        return 0;
    }
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    khw_place_read(s_piece[0], 0u, &low, &high);
    const unsigned long long scheduler = ~((1ULL << (SASS_STALL_FIRST - 64u)) - 1ULL);
    *scheduled = (form->high & ~scheduler) | (high & scheduler);
    return ((low ^ form->low) & KHW_COST_OPERATION) == 0ULL;
}

// The costs question of `copies` copies of the form `low` and `high` put. The least cycles that a thread stored go in
// `*least`, and the most in `*max`. The result is 1 where the part answered
static int khw_cost_counted(const KhwPassCfg *args, unsigned int copies, unsigned long long low,
                            unsigned long long high, unsigned int *least, unsigned int *max)
{
    static RunQuestion s_cost_question;
    static RunRows s_cost_rows;
    const unsigned int after = args->kernel_places - args->probe_place - 1u;
    khw_kernel_put(s_cost_code);
    unsigned int place = khw_cost_put(args->probe_place, KHW_COST_BEGIN);
    place = khw_cost_put(place, KHW_COST_SETTLE);
    for (unsigned int copy = 0u; copy < copies; copy += 1u)
    {
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_cost_code[place * KHW_INSTRUCTION], .val = low,
                         .width = MMGR_ENDIAN_64);
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = &s_cost_code[place * KHW_INSTRUCTION] + 8u, .val = high,
                         .width = MMGR_ENDIAN_64);
        place += 1u;
    }
    place = khw_cost_put(place, KHW_COST_END);
    place = khw_cost_put(place, KHW_COST_TAKE);
    const unsigned int composed = place - args->probe_place;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_cost_code[place * KHW_INSTRUCTION],
               .src = &args->kernel_text[(args->probe_place + 1u) * KHW_INSTRUCTION],
               .bytes = (embed_word)after * KHW_INSTRUCTION);
    place += after;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_cost_question, .bytes = EMBED_SIZEOF(s_cost_question), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_cost_rows.word,
               .bytes = EMBED_SIZEOF(s_cost_rows.word[0]) * KHW_COST_CASES, .val = 0);
    s_cost_question.word = s_cost_rows.word;
    s_cost_question.answered = s_cost_rows.answered;
    s_cost_question.code = s_cost_code;
    s_cost_question.code_size = (unsigned long long)place * KHW_INSTRUCTION;
    s_cost_question.registers = args->registers;
    s_cost_question.cases = KHW_COST_CASES;
    s_cost_question.place = args->probe_place;
    // a timed question is never answered from R, and the counter gives another word at each launch
    s_cost_question.launches = 1u;
    s_cost_question.threads = KHW_COST_THREADS;
    s_cost_question.blocks = KHW_COST_BLOCKS;
    s_cost_question.composed_places = composed;
    *args->query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_cost_question);
    khw_round_printed(1u, before);
    if (!answered)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: not answered: ");
        mmgr_line_put(output_line, s_cost_question.refused);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0;
    }
    *least = 0xffffffffu;
    *max = 0u;
    for (unsigned int item = 0u; item < KHW_COST_CASES; item += 1u)
    {
        // The low word of an answer is R7. The counter goes round at 32 bits, and the difference is right across that
        const unsigned int cycles = (unsigned int)(s_cost_rows.answered[item] & 0xffffffffULL);
        *least = (cycles < *least) ? cycles : *least;
        *max = (cycles > *max) ? cycles : *max;
    }
    return 1;
}

unsigned int khw_costs_queried(const KhwPassCfg *args)
{
    static unsigned long long s_low[KHW_FORMS];
    static unsigned long long s_high[KHW_FORMS];
    static unsigned long long s_least[KHW_FORMS];
    static unsigned long long s_spread[KHW_FORMS];
    static unsigned int s_to_time[KHW_FORMS];
    unsigned int timed = 0u;
    // the machine file as the run carried it in, the first blob of its name. The gate uses the file as the run stores
    // it now for the costs questions. In it, the kernel places are forms before the forms that the part answered for.
    // The forms that write a word come from the carried-in file alone
    const unsigned char *machine = EMBED_NULL;
    unsigned long long machine_size = 0ULL;
    char machine_name[QRY_NAME_MAX_LEN + 1u];
    const embed_word named =
        qry_member_file_name(args->writer_read->path, machine_name, EMBED_SIZEOF(machine_name))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_name, .cap = PLATFORM_TEXT_TO_TERMINATOR)
            : 0u;
    unsigned long long read_at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while ((named != 0u) && (machine == EMBED_NULL) && qry_member_read(&read_at, &record))
    {
        if ((record->name_length == named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record),
                                                          .other = machine_name, .bytes = named) == 0))
        {
            machine = QRY_RECORD_BLOB(record);
            machine_size = record->blob_length;
        }
    }
    if (machine == EMBED_NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: the run carried no ");
            mmgr_line_put(output_line, args->writer_read->path);
            mmgr_line_put(output_line, " in, and no form is timed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        machine_size = 0ULL;
    }
    unsigned int to_time = 0u;
    for (unsigned int at = 0u; at < args->names; at += 1u)
    {
        const KhwAnswered *const form = &args->named_read[at];
        const int counted = (form->frame == (unsigned int)FRAME_RELATION_COUNT) && !khw_form_is_wide(form) &&
                            khw_places_whole(form->place, form->runs, s_ladder_words[form->anchor]);
        if ((form->phase == KHW_PHASE_CLASSIFIED) && counted &&
            khw_form_listed(machine, machine_size, form->low, form->high))
        {
            s_to_time[to_time] = at;
            to_time += 1u;
        }
    }
    khw_plan_passed("costs", (unsigned long long)to_time + 1ULL);
    if ((to_time == 0u) || !khw_cost_composed(args))
    {
        return 0u;
    }
    // The two reads of the counter with no copy between them, the reference. A register that is no counter gives one
    // word at both reads, and their difference is 0
    unsigned int alone_least = 0u;
    unsigned int alone_max = 0u;
    if (!khw_cost_counted(args, 0u, 0ULL, 0ULL, &alone_least, &alone_max) || (alone_least == 0u))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the two reads of the counter alone gave no cycles, and no form counts");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the two reads of the counter alone, the least ");
        mmgr_line_decimal(output_line, alone_least, 1u);
        mmgr_line_put(output_line, " cycles and the max ");
        mmgr_line_decimal(output_line, alone_max, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int each = 0u; each < to_time; each += 1u)
    {
        const KhwAnswered *const form = &args->named_read[s_to_time[each]];
        unsigned int least = 0u;
        unsigned int max = 0u;
        unsigned long long scheduled = 0ULL;
        if (!khw_cost_scheduled(args, machine, machine_size, form, &scheduled))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the engine writes no copy of ");
            mmgr_line_hex(output_line, form->low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form->high, 16u);
            mmgr_line_put(output_line, ", and it has no cost");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
            continue;
        }
        if (!khw_cost_counted(args, KHW_COST_COPIES, form->low, scheduled, &least, &max))
        {
            continue;
        }
        s_low[timed] = form->low;
        s_high[timed] = form->high;
        s_least[timed] = (least > alone_least) ? (unsigned long long)(least - alone_least) : 0ULL;
        s_spread[timed] = (unsigned long long)(max - least);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cost: ");
            mmgr_line_hex(output_line, form->low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form->high, 16u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, s_least[timed], 1u);
            mmgr_line_put(output_line, " cycles over ");
            mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
            mmgr_line_put(output_line, " copies, the spread ");
            mmgr_line_decimal(output_line, s_spread[timed], 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        timed += 1u;
    }
    // the .ksc as the run stores it, with every earlier cost row let go and the rows timed now put in. The call passes
    // it whole to the writer of the run (ksc.h). It records the rows that it let go in the .krf of the part beside it
    // (krf.h)
    static KscFile s_file;
    KfileLineTable removed = {0};
    static char s_rows[KHW_FORMS][128];
    static const char *s_row[KHW_FORMS];
    const Who who = WHO_HERE;
    for (unsigned int at = 0u; at < timed; at += 1u)
    {
        // The part's .ksc keeps the cost of a form under the row `run answers <least> cost <low> <high> <spread>`.
        // Each number is in hex, as every run row writes it. The word is the least cycles over the copies, less those
        // of the two reads alone. The question is the form and the spread of the threads
        VerbaLinea row = mmgr_line_over(s_rows[at], EMBED_SIZEOF(s_rows[at]));
        mmgr_line_put(&row, "run answers ");
        mmgr_line_hex(&row, s_least[at], 16u);
        mmgr_line_put(&row, " cost ");
        mmgr_line_hex(&row, s_low[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_high[at], 16u);
        mmgr_line_ch(&row, ' ');
        mmgr_line_hex(&row, s_spread[at], 16u);
        (void)mmgr_line_finish(&row);
        s_row[at] = s_rows[at];
    }
    const int written = (timed != 0u) && ksc_read(&s_file, args->ksc_path) &&
                        ksc_rows_replaced_traced_by(&s_file, "run", "cost", s_row, timed, who, &removed) &&
                        ksc_write_by(&s_file, args->ksc_path, who);
    if ((timed != 0u) && !written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  khw_write: ");
        mmgr_line_put(output_line, args->ksc_path);
        mmgr_line_put(output_line, " could not be written through the run's writer");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    else if (removed.lines != 0u)
    {
        char krf[1200];
        krf_path_beside(args->ksc_path, krf, EMBED_SIZEOF(krf));
        if (!krf_removed_by(krf, "ksc", "replaced", removed.line, removed.lines, who))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  khw_write: ");
            mmgr_line_decimal(output_line, removed.lines, 1u);
            mmgr_line_put(output_line, " cost rows let go from ");
            mmgr_line_put(output_line, args->ksc_path);
            mmgr_line_put(output_line, " could not be recorded in ");
            mmgr_line_put(output_line, krf);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    kfile_line_table_free(&removed);
    ksc_free(&s_file);
    return timed;
}
