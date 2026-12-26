// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// costs_pass.c: the costs pass (passes.h)
#include "passes.h"
#include "../../../../../../includes/file_defs/kernel_blob/assembled_blob.h"
#include "../../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../vendor_bin_layouts/nvidia/sass_machine.h"
#include "lines_written.h"
#include "memoria_operor/memoria_operor.h"
#include "runs_cases.h"

// the code of a costs question. It has the kernel places before the position, then `copies` of the form `low` and
// `high` from the position on. Then come the kernel places after the position. Where `copies` is 0, it is the kernel as
// the part accepted it
static unsigned char s_cost_code[(KHW_PLACES + KHW_COST_COPIES) * KHW_INSTRUCTION];

// A form timed on the timer register. The call puts the costs question of `copies` copies over `count` cases from
// `word` at the position, for KHW_LAUNCHES launches. The advance of the clock in the least launch and in the max launch
// goes into `least` and `max`. `clock_address` is the address of the timer register where the call timed the launches
// on it. It is 0 where the call used the event timer of the driver.
//
// The return is 1 where the part answered. It is 0 where the part refused, the gate stopped it, or nothing carried it
static int khw_cost_timed(const KhwPassCfg *args, unsigned int copies, unsigned long long low, unsigned long long high,
                          const unsigned int word[][2], unsigned int count, unsigned long long *least,
                          unsigned long long *max, unsigned int *clock_address)
{
    static RunQuestion s_cost_question;
    static RunRows s_cost_rows;
    const unsigned int after = args->kernel_places - args->probe_place - 1u;
    unsigned int places = args->kernel_places;
    khw_kernel_put(s_cost_code);
    if (copies != 0u)
    {
        for (unsigned int copy = 0u; copy < copies; copy += 1u)
        {
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(args->probe_place + copy) * KHW_INSTRUCTION], .val = low,
                             .width = MMGR_ENDIAN_64);
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg,
                             .dst = &s_cost_code[(args->probe_place + copy) * KHW_INSTRUCTION] + 8u, .val = high,
                             .width = MMGR_ENDIAN_64);
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &s_cost_code[(args->probe_place + copies) * KHW_INSTRUCTION],
                   .src = &args->kernel_text[(args->probe_place + 1u) * KHW_INSTRUCTION],
                   .bytes = (size_t)after * KHW_INSTRUCTION);
        places = args->probe_place + copies + after;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &s_cost_question, .bytes = sizeof(s_cost_question), .val = 0);
    s_cost_question.word = s_cost_rows.word;
    s_cost_question.answered = s_cost_rows.answered;
    s_cost_question.code = s_cost_code;
    s_cost_question.code_size = (unsigned long long)places * KHW_INSTRUCTION;
    s_cost_question.registers = args->registers;
    s_cost_question.cases = count;
    s_cost_question.place = args->probe_place;
    s_cost_question.launches = KHW_LAUNCHES;
    for (unsigned int place = 0u; place < count; place += 1u)
    {
        s_cost_question.word[place][0] = word[place][0];
        s_cost_question.word[place][1] = word[place][1];
    }
    *args->query_count += 1ULL;
    unsigned long long before[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    run_channel_clocks(&before[0], &before[1], &before[2], &before[3]);
    const int answered = run_channel_put(&s_cost_question);
    khw_round_printed(1u, before);
    *least = s_cost_question.least;
    *max = s_cost_question.max;
    *clock_address = s_cost_question.clock_address;
    return answered && (s_cost_question.max != 0ULL);
}

unsigned int khw_costs_queried(const KhwPassCfg *args)
{
    static unsigned long long s_low[KHW_FORMS];
    static unsigned long long s_high[KHW_FORMS];
    static unsigned long long s_least[KHW_FORMS];
    static unsigned long long s_spread[KHW_FORMS];
    static unsigned int s_word[RUN_CASES_MAX][2];
    static unsigned int s_plain[RUN_CASES_MAX];
    static unsigned int s_signed[RUN_CASES_MAX];
    static unsigned int s_to_time[KHW_FORMS];
    unsigned int timed = 0u;
    // the machine file as the run carried it in, the first blob of its name. The gate uses the file as the run stores
    // it now for the costs questions. In it, the kernel places are forms before the forms that the part answered for.
    // The forms that write a word come from the carried-in file alone
    const unsigned char *machine = NULL;
    unsigned long long machine_size = 0ULL;
    char machine_name[QRY_NAME_MAX_LEN + 1u];
    const size_t named =
        qry_member_file_name(args->writer_read->path, machine_name, sizeof(machine_name))
            ? EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = machine_name, .cap = PLATFORM_TEXT_TO_TERMINATOR)
            : 0u;
    unsigned long long read_at = 0ULL;
    const QryRecord *record = NULL;
    while ((named != 0u) && (machine == NULL) && qry_member_read(&read_at, &record))
    {
        if ((record->name_length == named) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = QRY_RECORD_NAME(record),
                                                          .other = machine_name, .bytes = named) == 0))
        {
            machine = QRY_RECORD_BLOB(record);
            machine_size = record->blob_length;
        }
    }
    if (machine == NULL)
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
        const int fragment = (form->frame == (unsigned int)FRAME_RELATION_COUNT) &&
                             !khw_places_whole(form->place, form->runs, s_ladder_words[form->anchor]);
        if ((form->phase == KHW_PHASE_CLASSIFIED) && !fragment &&
            khw_form_listed(machine, machine_size, form->low, form->high))
        {
            s_to_time[to_time] = at;
            to_time += 1u;
        }
    }
    khw_plan_passed("costs", (unsigned long long)to_time + 1ULL);
    // the kernel alone, the reference, over the kernel's own relation's cases
    const unsigned int kernel_count =
        (args->names != 0u)
            ? khw_anchor_cases(args->named_read[s_to_time[0]].anchor, args->named_read[s_to_time[0]].swapped, s_word,
                               s_plain, s_signed)
            : 0u;
    unsigned long long kernel_least = 0ULL;
    unsigned long long kernel_max = 0ULL;
    unsigned int clock_address = 0u;
    if ((to_time == 0u) ||
        !khw_cost_timed(args, 0u, 0ULL, 0ULL, s_word, kernel_count, &kernel_least, &kernel_max, &clock_address))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the kernel alone could not be timed, and no form is");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    if (clock_address == 0u)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  costs: the launches were timed on the driver's clock, the part having named "
                                       "none; query the clock first (learn clock), and no cost is stored");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  costs: the kernel alone, the least launch ");
        mmgr_line_decimal(output_line, kernel_least, 1u);
        mmgr_line_put(output_line, " and the max ");
        mmgr_line_decimal(output_line, kernel_max, 1u);
        mmgr_line_put(output_line, " on the timer register");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    for (unsigned int each = 0u; each < to_time; each += 1u)
    {
        const KhwAnswered *const form = &args->named_read[s_to_time[each]];
        if (form->frame != (unsigned int)FRAME_RELATION_COUNT)
        {
            continue;
        }
        const unsigned int count = khw_anchor_cases(form->anchor, form->swapped, s_word, s_plain, s_signed);
        unsigned long long least = 0ULL;
        unsigned long long max = 0ULL;
        if (!khw_cost_timed(args, KHW_COST_COPIES, form->low, form->high, s_word, count, &least, &max,
                            &clock_address) ||
            (clock_address == 0u))
        {
            continue;
        }
        s_low[timed] = form->low;
        s_high[timed] = form->high;
        s_least[timed] = (least > kernel_least) ? (least - kernel_least) : 0ULL;
        s_spread[timed] = max - least;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  cost: ");
            mmgr_line_hex(output_line, form->low, 16u);
            mmgr_line_put(output_line, " ");
            mmgr_line_hex(output_line, form->high, 16u);
            mmgr_line_put(output_line, ", ");
            mmgr_line_decimal(output_line, s_least[timed], 1u);
            mmgr_line_put(output_line, " over ");
            mmgr_line_decimal(output_line, KHW_COST_COPIES, 1u);
            mmgr_line_put(output_line, " copies above the kernel alone, the spread ");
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
        // Each number is in hex, as every run row writes it. The word is the least launch's advance of the clock that
        // the part names over the copies, less the kernel's alone. The question is the form and the spread of the
        // launches.
        VerbaLinea row = mmgr_line_over(s_rows[at], sizeof(s_rows[at]));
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
        krf_path_beside(args->ksc_path, krf, sizeof(krf));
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
